#include "story_text.h"
#include <stddef.h>

static const struct {
    const char *speaker;
    const char *text;
} lines[LINE_COUNT] = {
    [LINE_NONE] = {NULL, ""},
#include "story_text_lines.inc"
};

const char *story_text(int id) {
    return (unsigned)id < LINE_COUNT ? lines[id].text : "";
}

const char *story_speaker(int id) {
    return (unsigned)id < LINE_COUNT ? lines[id].speaker : NULL;
}
