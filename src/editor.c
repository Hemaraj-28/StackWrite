#include <string.h>
#include "editor.h"

/* True if `i` does not fall inside a multi-byte UTF-8 character. */
static int boundary(const Editor *e, size_t i) {
    return i == e->len || ((unsigned char)e->text[i] & 0xC0) != 0x80;
}

static void splice(Editor *e, size_t pos, size_t del, const char *ins, size_t ilen) {
    memmove(e->text + pos + ilen, e->text + pos + del, e->len - pos - del);
    if (ilen) memcpy(e->text + pos, ins, ilen);
    e->len = e->len - del + ilen;
    e->text[e->len] = '\0';
}

void editor_init(Editor *e) {
    e->len = 0;
    e->text[0] = '\0';
    stack_init(&e->undo);
    stack_init(&e->redo);
}

void editor_free(Editor *e) {
    stack_clear(&e->undo);
    stack_clear(&e->redo);
}

int editor_edit(Editor *e, size_t pos, size_t del, const char *ins, size_t ilen) {
    if (pos > e->len || del > e->len - pos) return -1;
    if (ilen > DOC_MAX || e->len - del + ilen > DOC_MAX) return -1;
    if (!boundary(e, pos) || !boundary(e, pos + del)) return -1;
    if (ilen && memchr(ins, '\0', ilen)) return -1;
    if (del == 0 && ilen == 0) return 0;     /* nothing changed */

    Operation *op = op_new(pos, e->text + pos, del, ins, ilen);
    if (!op) return -1;
    splice(e, pos, del, ins, ilen);
    stack_push(&e->undo, op);
    stack_clear(&e->redo);                   /* new edit kills redo history */
    return 0;
}

int editor_undo(Editor *e) {
    Operation *op = stack_pop(&e->undo);
    if (!op) return -1;
    splice(e, op->pos, strlen(op->inserted), op->removed, strlen(op->removed));
    stack_push(&e->redo, op);
    return 0;
}

int editor_redo(Editor *e) {
    Operation *op = stack_pop(&e->redo);
    if (!op) return -1;
    splice(e, op->pos, strlen(op->removed), op->inserted, strlen(op->inserted));
    stack_push(&e->undo, op);
    return 0;
}

int editor_jump(Editor *e, size_t n) {
    if (n > (size_t)(e->undo.size + e->redo.size)) return -1;
    while ((size_t)e->undo.size > n) editor_undo(e);
    while ((size_t)e->undo.size < n) editor_redo(e);
    return 0;
}
