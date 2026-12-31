#ifndef AP_CHAT_H
#define AP_CHAT_H

#include <stdbool.h>

// Archipelago chat log, kept apart from the game chat.

#define AP_CHAT_LINES 300
#define AP_CHAT_LINE_LENGTH 240

void ap_chat_clear(void);
// splits `text` into lines; `each` (optional) is called for every stored line
void ap_chat_add(const char* text, void (*each)(const char* line));
int ap_chat_count(void);
// 0 is the oldest line
const char* ap_chat_line(int index);
// changes every time a line is added or the log is cleared
unsigned int ap_chat_version(void);

#endif
