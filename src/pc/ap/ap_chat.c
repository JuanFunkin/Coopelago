#include <string.h>

#include "ap_chat.h"

static char sLines[AP_CHAT_LINES][AP_CHAT_LINE_LENGTH];
static int sFirst = 0;
static int sCount = 0;
static unsigned int sVersion = 0;

void ap_chat_clear(void) {
    sFirst = 0;
    sCount = 0;
    sVersion++;
}

static const char* push(const char* text, size_t length) {
    int index = (sFirst + sCount) % AP_CHAT_LINES;
    if (sCount < AP_CHAT_LINES) {
        sCount++;
    } else {
        sFirst = (sFirst + 1) % AP_CHAT_LINES;
    }
    memcpy(sLines[index], text, length);
    sLines[index][length] = '\0';
    sVersion++;
    return sLines[index];
}

void ap_chat_add(const char* text, void (*each)(const char* line)) {
    while (text && *text) {
        size_t length = strcspn(text, "\n");
        size_t next = length + (text[length] == '\n' ? 1 : 0);
        if (length >= AP_CHAT_LINE_LENGTH) {
            // break long lines at a space, never inside a UTF-8 character
            length = AP_CHAT_LINE_LENGTH - 1;
            while (length > AP_CHAT_LINE_LENGTH / 2 && text[length] != ' ') { length--; }
            if (text[length] != ' ') {
                length = AP_CHAT_LINE_LENGTH - 1;
                while (length > 1 && (text[length] & 0xC0) == 0x80) { length--; }
            }
            next = length + (text[length] == ' ' ? 1 : 0);
        }
        if (length > 0) {
            const char* line = push(text, length);
            if (each) { each(line); }
        }
        text += next;
    }
}

int ap_chat_count(void) { return sCount; }

const char* ap_chat_line(int index) {
    if (index < 0 || index >= sCount) { return ""; }
    return sLines[(sFirst + index) % AP_CHAT_LINES];
}

unsigned int ap_chat_version(void) { return sVersion; }
