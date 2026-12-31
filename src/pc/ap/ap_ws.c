#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>

#ifdef _WIN32
#include <winsock2.h>
#include <windows.h>
#include <winhttp.h>
#else
#include <curl/curl.h>
#include <sys/select.h>
#include <unistd.h>
#endif

#include "ap_ws.h"

#define AP_WS_MAX_MESSAGE (32 * 1024 * 1024)

struct Message {
    char* text;
    struct Message* next;
};

struct Queue {
    struct Message* head;
    struct Message* tail;
};

struct ApWs {
    pthread_mutex_t lock;
    char host[256];
    int port;
    int secure;
    enum ApWsState state;
    bool abort;
    int refs; // the owner and the thread
    struct Queue in;
    struct Queue out;
#ifdef _WIN32
    HINTERNET socket;
#endif
};

static void queue_push(struct Queue* q, char* text) {
    struct Message* m = calloc(1, sizeof(*m));
    if (!m) { free(text); return; }
    m->text = text;
    if (q->tail) { q->tail->next = m; } else { q->head = m; }
    q->tail = m;
}

static char* queue_pop(struct Queue* q) {
    struct Message* m = q->head;
    if (!m) { return NULL; }
    q->head = m->next;
    if (!q->head) { q->tail = NULL; }
    char* text = m->text;
    free(m);
    return text;
}

static void release(struct ApWs* ws) {
    pthread_mutex_lock(&ws->lock);
    int refs = --ws->refs;
    pthread_mutex_unlock(&ws->lock);
    if (refs > 0) { return; }
    char* text;
    while ((text = queue_pop(&ws->in))) { free(text); }
    while ((text = queue_pop(&ws->out))) { free(text); }
    pthread_mutex_destroy(&ws->lock);
    free(ws);
}

static void set_state(struct ApWs* ws, enum ApWsState state) {
    pthread_mutex_lock(&ws->lock);
    ws->state = state;
    pthread_mutex_unlock(&ws->lock);
}

static bool aborted(struct ApWs* ws) {
    pthread_mutex_lock(&ws->lock);
    bool abort = ws->abort;
    pthread_mutex_unlock(&ws->lock);
    return abort;
}

static void deliver(struct ApWs* ws, char* text) {
    pthread_mutex_lock(&ws->lock);
    queue_push(&ws->in, text);
    pthread_mutex_unlock(&ws->lock);
}

// Growable buffer for a fragmented message
struct Buffer {
    char* data;
    size_t length;
    size_t capacity;
};

static bool buffer_append(struct Buffer* b, const void* data, size_t length) {
    if (b->length + length + 1 > AP_WS_MAX_MESSAGE) { return false; }
    if (b->length + length + 1 > b->capacity) {
        size_t capacity = b->capacity ? b->capacity : 4096;
        while (capacity < b->length + length + 1) { capacity *= 2; }
        char* grown = realloc(b->data, capacity);
        if (!grown) { return false; }
        b->data = grown;
        b->capacity = capacity;
    }
    memcpy(b->data + b->length, data, length);
    b->length += length;
    b->data[b->length] = '\0';
    return true;
}

#ifdef _WIN32

static void* ws_thread(void* arg) {
    struct ApWs* ws = arg;
    HINTERNET session = NULL, connection = NULL, request = NULL, socket = NULL;
    struct Buffer message = { 0 };
    wchar_t host[256];
    MultiByteToWideChar(CP_UTF8, 0, ws->host, -1, host, 256);

    session = WinHttpOpen(L"sm64coopelago", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!session) { goto done; }
    WinHttpSetTimeouts(session, 8000, 8000, 8000, 8000);
    connection = WinHttpConnect(session, host, (INTERNET_PORT) ws->port, 0);
    if (!connection) { goto done; }
    request = WinHttpOpenRequest(connection, L"GET", L"/", NULL, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, ws->secure ? WINHTTP_FLAG_SECURE : 0);
    if (!request) { goto done; }
    if (!WinHttpSetOption(request, WINHTTP_OPTION_UPGRADE_TO_WEB_SOCKET, NULL, 0)) { goto done; }
    if (!WinHttpSendRequest(request, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0)) { goto done; }
    if (!WinHttpReceiveResponse(request, NULL)) { goto done; }
    socket = WinHttpWebSocketCompleteUpgrade(request, 0);
    if (!socket) { goto done; }

    DWORD noTimeout = 0;
    WinHttpSetOption(socket, WINHTTP_OPTION_RECEIVE_TIMEOUT, &noTimeout, sizeof(noTimeout));

    pthread_mutex_lock(&ws->lock);
    ws->socket = socket;
    ws->state = AP_WS_OPEN;
    bool abort = ws->abort;
    pthread_mutex_unlock(&ws->lock);

    char chunk[8192];
    while (!abort) {
        DWORD read = 0;
        WINHTTP_WEB_SOCKET_BUFFER_TYPE type;
        if (WinHttpWebSocketReceive(socket, chunk, sizeof(chunk), &read, &type) != NO_ERROR) { break; }
        if (type == WINHTTP_WEB_SOCKET_CLOSE_BUFFER_TYPE) { break; }
        if (!buffer_append(&message, chunk, read)) { break; }
        if (type == WINHTTP_WEB_SOCKET_UTF8_MESSAGE_BUFFER_TYPE || type == WINHTTP_WEB_SOCKET_BINARY_MESSAGE_BUFFER_TYPE) {
            deliver(ws, message.data);
            memset(&message, 0, sizeof(message));
        }
        abort = aborted(ws);
    }

done:
    pthread_mutex_lock(&ws->lock);
    ws->socket = NULL;
    ws->state = AP_WS_CLOSED;
    pthread_mutex_unlock(&ws->lock);
    free(message.data);
    if (socket) { WinHttpCloseHandle(socket); }
    if (request) { WinHttpCloseHandle(request); }
    if (connection) { WinHttpCloseHandle(connection); }
    if (session) { WinHttpCloseHandle(session); }
    release(ws);
    return NULL;
}

void ap_ws_send(struct ApWs* ws, const char* text) {
    if (!ws) { return; }
    pthread_mutex_lock(&ws->lock);
    if (ws->socket && ws->state == AP_WS_OPEN) {
        WinHttpWebSocketSend(ws->socket, WINHTTP_WEB_SOCKET_UTF8_MESSAGE_BUFFER_TYPE, (void*) text, (DWORD) strlen(text));
    }
    pthread_mutex_unlock(&ws->lock);
}

static void ws_interrupt(struct ApWs* ws) {
    // unblocks the pending receive
    if (ws->socket) { WinHttpWebSocketShutdown(ws->socket, WINHTTP_WEB_SOCKET_SUCCESS_CLOSE_STATUS, NULL, 0); }
}

#else

static void wait_socket(curl_socket_t sock, bool forWrite, int milliseconds) {
    fd_set set;
    FD_ZERO(&set);
    FD_SET(sock, &set);
    struct timeval tv = { milliseconds / 1000, (milliseconds % 1000) * 1000 };
    select((int) sock + 1, forWrite ? NULL : &set, forWrite ? &set : NULL, NULL, &tv);
}

static bool send_all(struct ApWs* ws, CURL* curl, curl_socket_t sock, const void* data, size_t length) {
    size_t offset = 0;
    while (offset < length) {
        size_t sent = 0;
        CURLcode rc = curl_easy_send(curl, (const char*) data + offset, length - offset, &sent);
        offset += sent;
        if (rc == CURLE_AGAIN) {
            if (aborted(ws)) { return false; }
            wait_socket(sock, true, 20);
        } else if (rc != CURLE_OK) {
            return false;
        }
    }
    return true;
}

static bool send_frame(struct ApWs* ws, CURL* curl, curl_socket_t sock, int opcode, const void* data, size_t length) {
    uint8_t* frame = malloc(length + 14);
    if (!frame) { return false; }
    size_t n = 0;
    frame[n++] = 0x80 | opcode;
    if (length < 126) {
        frame[n++] = 0x80 | length;
    } else if (length < 65536) {
        frame[n++] = 0x80 | 126;
        frame[n++] = length >> 8;
        frame[n++] = length & 0xFF;
    } else {
        frame[n++] = 0x80 | 127;
        for (int i = 7; i >= 0; i--) { frame[n++] = ((uint64_t) length >> (i * 8)) & 0xFF; }
    }
    uint8_t mask[4];
    for (int i = 0; i < 4; i++) { mask[i] = rand() & 0xFF; frame[n++] = mask[i]; }
    for (size_t i = 0; i < length; i++) { frame[n++] = ((const uint8_t*) data)[i] ^ mask[i & 3]; }
    bool ok = send_all(ws, curl, sock, frame, n);
    free(frame);
    return ok;
}

// Consumes complete frames from `raw`. Returns false when the connection must close.
static bool parse_frames(struct ApWs* ws, CURL* curl, curl_socket_t sock, struct Buffer* raw, struct Buffer* message) {
    while (raw->length >= 2) {
        const uint8_t* p = (const uint8_t*) raw->data;
        bool fin = p[0] & 0x80;
        int opcode = p[0] & 0x0F;
        uint64_t length = p[1] & 0x7F;
        size_t header = 2;
        if (p[1] & 0x80) { return false; } // servers never mask
        if (length == 126) {
            if (raw->length < 4) { return true; }
            length = ((uint64_t) p[2] << 8) | p[3];
            header = 4;
        } else if (length == 127) {
            if (raw->length < 10) { return true; }
            length = 0;
            for (int i = 0; i < 8; i++) { length = (length << 8) | p[2 + i]; }
            header = 10;
        }
        if (length > AP_WS_MAX_MESSAGE) { return false; }
        if (raw->length < header + length) { return true; }

        if (opcode == 0x8) { return false; }
        if (opcode == 0x9) {
            if (!send_frame(ws, curl, sock, 0xA, p + header, length)) { return false; }
        } else if (opcode <= 0x2) {
            if (!buffer_append(message, p + header, length)) { return false; }
            if (fin) {
                deliver(ws, message->data);
                memset(message, 0, sizeof(*message));
            }
        }

        size_t used = header + length;
        memmove(raw->data, raw->data + used, raw->length - used);
        raw->length -= used;
    }
    return true;
}

static void* ws_thread(void* arg) {
    struct ApWs* ws = arg;
    struct Buffer raw = { 0 }, message = { 0 };
    char chunk[8192];

    CURL* curl = curl_easy_init();
    if (!curl) { goto done; }

    char url[320];
    snprintf(url, sizeof(url), "%s://%s:%d", ws->secure ? "https" : "http", ws->host, ws->port);
    curl_easy_setopt(curl, CURLOPT_URL, url);
    curl_easy_setopt(curl, CURLOPT_CONNECT_ONLY, 1L);
    curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 8L);
    curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);
    curl_easy_setopt(curl, CURLOPT_HTTP_VERSION, (long) CURL_HTTP_VERSION_1_1);
    curl_easy_setopt(curl, CURLOPT_SSL_ENABLE_ALPN, 0L);
    if (curl_easy_perform(curl) != CURLE_OK) { goto done; }

    curl_socket_t sock;
    if (curl_easy_getinfo(curl, CURLINFO_ACTIVESOCKET, &sock) != CURLE_OK) { goto done; }

    char request[512];
    snprintf(request, sizeof(request),
             "GET / HTTP/1.1\r\nHost: %s:%d\r\nUpgrade: websocket\r\nConnection: Upgrade\r\n"
             "Sec-WebSocket-Key: c202NGNvb3BlbGFnbzEyMw==\r\nSec-WebSocket-Version: 13\r\n\r\n",
             ws->host, ws->port);
    if (!send_all(ws, curl, sock, request, strlen(request))) { goto done; }

    // read the handshake response
    char* end = NULL;
    for (int waited = 0; !end && waited < 400 && !aborted(ws); ) {
        size_t read = 0;
        CURLcode rc = curl_easy_recv(curl, chunk, sizeof(chunk), &read);
        if (rc == CURLE_AGAIN) { wait_socket(sock, false, 20); waited++; continue; }
        if (rc != CURLE_OK || read == 0 || !buffer_append(&raw, chunk, read)) { goto done; }
        end = strstr(raw.data, "\r\n\r\n");
    }
    if (!end || strncmp(raw.data, "HTTP/1.1 101", 12) != 0) { goto done; }
    size_t used = (end + 4) - raw.data;
    memmove(raw.data, raw.data + used, raw.length - used);
    raw.length -= used;

    set_state(ws, AP_WS_OPEN);

    while (!aborted(ws)) {
        if (!parse_frames(ws, curl, sock, &raw, &message)) { break; }

        for (;;) {
            pthread_mutex_lock(&ws->lock);
            char* text = queue_pop(&ws->out);
            pthread_mutex_unlock(&ws->lock);
            if (!text) { break; }
            bool ok = send_frame(ws, curl, sock, 0x1, text, strlen(text));
            free(text);
            if (!ok) { goto done; }
        }

        size_t read = 0;
        CURLcode rc = curl_easy_recv(curl, chunk, sizeof(chunk), &read);
        if (rc == CURLE_AGAIN) { wait_socket(sock, false, 20); continue; }
        if (rc != CURLE_OK || read == 0 || !buffer_append(&raw, chunk, read)) { break; }
    }

done:
    set_state(ws, AP_WS_CLOSED);
    free(raw.data);
    free(message.data);
    if (curl) { curl_easy_cleanup(curl); }
    release(ws);
    return NULL;
}

void ap_ws_send(struct ApWs* ws, const char* text) {
    if (!ws) { return; }
    pthread_mutex_lock(&ws->lock);
    if (ws->state == AP_WS_OPEN) {
        char* copy = strdup(text);
        if (copy) { queue_push(&ws->out, copy); }
    }
    pthread_mutex_unlock(&ws->lock);
}

static void ws_interrupt(struct ApWs* ws) {
    (void) ws; // the thread polls the abort flag
}

#endif

struct ApWs* ap_ws_open(const char* host, int port, int secure) {
#ifndef _WIN32
    static bool curlReady = false;
    if (!curlReady) { curl_global_init(CURL_GLOBAL_ALL); curlReady = true; }
#endif
    struct ApWs* ws = calloc(1, sizeof(*ws));
    if (!ws) { return NULL; }
    pthread_mutex_init(&ws->lock, NULL);
    snprintf(ws->host, sizeof(ws->host), "%s", host);
    ws->port = port;
    ws->secure = secure;
    ws->state = AP_WS_CONNECTING;
    ws->refs = 2;
    pthread_t thread;
    if (pthread_create(&thread, NULL, ws_thread, ws) != 0) {
        pthread_mutex_destroy(&ws->lock);
        free(ws);
        return NULL;
    }
    pthread_detach(thread);
    return ws;
}

enum ApWsState ap_ws_state(struct ApWs* ws) {
    if (!ws) { return AP_WS_CLOSED; }
    pthread_mutex_lock(&ws->lock);
    enum ApWsState state = ws->state;
    pthread_mutex_unlock(&ws->lock);
    return state;
}

char* ap_ws_poll(struct ApWs* ws) {
    if (!ws) { return NULL; }
    pthread_mutex_lock(&ws->lock);
    char* text = queue_pop(&ws->in);
    pthread_mutex_unlock(&ws->lock);
    return text;
}

void ap_ws_close(struct ApWs* ws) {
    if (!ws) { return; }
    pthread_mutex_lock(&ws->lock);
    ws->abort = true;
    ws_interrupt(ws);
    pthread_mutex_unlock(&ws->lock);
    release(ws);
}
