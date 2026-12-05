CC      ?= cc
CFLAGS  ?= -std=c11 -O2 -Wall -Wextra
CORE     = src/stack.c src/editor.c

server: $(CORE) src/server.c src/stack.h src/editor.h
	$(CC) $(CFLAGS) -o $@ $(CORE) src/server.c

test: $(CORE) tests/test_editor.c
	$(CC) $(CFLAGS) -o test_editor $(CORE) tests/test_editor.c && ./test_editor

run: server
	./server

clean:
	rm -f server test_editor
