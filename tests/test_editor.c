#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../src/editor.h"

int main(void) {
    static Editor e;
    editor_init(&e);
    assert(editor_undo(&e) == -1 && editor_redo(&e) == -1);

    assert(editor_edit(&e, 0, 0, "Hello", 5) == 0);
    assert(editor_edit(&e, 5, 0, " World", 6) == 0);
    assert(editor_edit(&e, 0, 5, "Howdy", 5) == 0);
    assert(strcmp(e.text, "Howdy World") == 0);

    editor_undo(&e); assert(strcmp(e.text, "Hello World") == 0);
    editor_undo(&e); assert(strcmp(e.text, "Hello") == 0);
    editor_redo(&e); assert(strcmp(e.text, "Hello World") == 0);

    editor_edit(&e, 11, 0, "!", 1);             /* new edit clears redo */
    assert(e.redo.size == 0 && editor_redo(&e) == -1);

    assert(editor_edit(&e, 99, 0, "x", 1) == -1);   /* bad position */
    assert(editor_edit(&e, 0, 99, "", 0) == -1);    /* bad length */

    for (int i = 0; i < STACK_CAP + 20; i++) editor_edit(&e, e.len, 0, "a", 1);
    assert(e.undo.size == STACK_CAP);               /* oldest dropped */
    while (editor_undo(&e) == 0) {}
    assert(e.redo.size == STACK_CAP);
    while (editor_redo(&e) == 0) {}
    assert(e.len == strlen("Hello World!") + STACK_CAP + 20);

    editor_free(&e);
    puts("All tests passed");
    return 0;
}
