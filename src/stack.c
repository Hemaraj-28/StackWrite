#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "stack.h"

static char *copy(const char *s, size_t n) {
    char *p = malloc(n + 1);
    if (!p) return NULL;
    if (n) memcpy(p, s, n);
    p[n] = '\0';
    return p;
}

Operation *op_new(size_t pos, const char *rem, size_t rlen,
                  const char *ins, size_t ilen) {
    Operation *op = malloc(sizeof *op);
    if (!op) return NULL;
    op->pos = pos;
    op->when = (long)time(NULL);
    op->removed = copy(rem, rlen);
    op->inserted = copy(ins, ilen);
    if (!op->removed || !op->inserted) { op_free(op); return NULL; }
    return op;
}

void op_free(Operation *op) {
    if (!op) return;
    free(op->removed);
    free(op->inserted);
    free(op);
}

void stack_init(Stack *s) { memset(s, 0, sizeof *s); }

void stack_push(Stack *s, Operation *op) {
    if (s->size == STACK_CAP) {              /* drop the oldest */
        op_free(s->items[s->base]);
        s->base = (s->base + 1) % STACK_CAP;
        s->size--;
    }
    s->items[(s->base + s->size) % STACK_CAP] = op;
    s->size++;
}

Operation *stack_peek(const Stack *s, int depth) {
    if (depth < 0 || depth >= s->size) return NULL;
    return s->items[(s->base + s->size - 1 - depth) % STACK_CAP];
}

Operation *stack_pop(Stack *s) {
    Operation *op = stack_peek(s, 0);
    if (op) s->size--;
    return op;
}

void stack_clear(Stack *s) {
    Operation *op;
    while ((op = stack_pop(s)) != NULL) op_free(op);
    s->base = 0;
}
