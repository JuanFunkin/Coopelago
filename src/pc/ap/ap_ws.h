#ifndef AP_WS_H
#define AP_WS_H

// Minimal WebSocket client for Archipelago (ws:// and wss://).
// Windows uses WinHTTP, everything else uses libcurl. All I/O runs on its own thread.

enum ApWsState { AP_WS_CONNECTING, AP_WS_OPEN, AP_WS_CLOSED };

struct ApWs;

struct ApWs* ap_ws_open(const char* host, int port, int secure);
enum ApWsState ap_ws_state(struct ApWs* ws);
void ap_ws_send(struct ApWs* ws, const char* text);
// Returns the next received message (free() it), or NULL.
char* ap_ws_poll(struct ApWs* ws);
void ap_ws_close(struct ApWs* ws);

#endif
