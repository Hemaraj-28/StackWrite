#ifndef EDITOR_H
#define EDITOR_H
#include "stack.h"

#define DOC_MAX 16384   /* bytes */

typedef struct {
    char text[DOC_MAX + 1];
    size_t len;
    Stack undo, redo;
} Editor;

void editor_init(Editor *e);
void editor_free(Editor *e);
/* Replace `del` bytes at `pos` with `ins`. Covers insert, delete and replace.
   Returns 0 on success, -1 if the request is invalid. */
int editor_edit(Editor *e, size_t pos, size_t del, const char *ins, size_t ilen);
int editor_undo(Editor *e);   /* -1 if nothing to undo */
int editor_redo(Editor *e);   /* -1 if nothing to redo */
/* Move through history until the undo stack holds `n` entries. */
int editor_jump(Editor *e, size_t n);   /* -1 if there is no such version */
#endif
