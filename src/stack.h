#ifndef STACK_H
#define STACK_H
#include <stddef.h>

#define STACK_CAP 100   /* undo depth */

/* One reversible edit: at byte `pos`, `removed` was replaced by `inserted`. */
typedef struct {
    size_t pos;
    char *removed;
    char *inserted;
    long when;   /* Unix time of the edit, shown in History */
} Operation;

/* Array-based stack in a circular buffer: when full, the OLDEST item is
   discarded in O(1), so memory stays bounded. */
typedef struct {
    Operation *items[STACK_CAP];
    int base;   /* index of the bottom element */
    int size;
} Stack;

void       stack_init(Stack *s);
void       stack_push(Stack *s, Operation *op);   /* takes ownership */
Operation *stack_pop(Stack *s);                   /* NULL if empty */
Operation *stack_peek(const Stack *s, int depth); /* 0 = top */
void       stack_clear(Stack *s);

Operation *op_new(size_t pos, const char *rem, size_t rlen,
                  const char *ins, size_t ilen);
void       op_free(Operation *op);
#endif
