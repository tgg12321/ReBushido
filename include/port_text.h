#ifndef PORT_TEXT_H
#define PORT_TEXT_H
/* The small text helpers the port's readers of its own files share (the
 * mods' manifests, the dressing, the lights, the weapons, the music, the
 * arenas): no C library's, as src/port/ has none. */
#include "common.h"

/* A letter in lower case; anything else as it is. */
static inline char port_TextLower(char character) {
    return character >= 'A' && character <= 'Z' ? (char)(character - 'A' + 'a')
                                                : character;
}

/* A space, a tab or a carriage return: what lies between a line's words. */
static inline s32 port_TextIsBlank(char character) {
    return character == ' ' || character == '\t' || character == '\r';
}

/* ... or a line's end. */
static inline s32 port_TextIsSpace(char character) {
    return port_TextIsBlank(character) || character == '\n';
}

/* Whether the `length` characters at `text` are `word` (lower case), of
 * either case. */
static inline s32 port_TextWordIs(
    const char *text, u32 length, const char *word) {
    u32 i;

    for (i = 0; i < length; i++) {
        if (word[i] == 0 || port_TextLower(text[i]) != word[i]) {
            return FALSE;
        }
    }
    return word[length] == 0;
}

#endif /* PORT_TEXT_H */
