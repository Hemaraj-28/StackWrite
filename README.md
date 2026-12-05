# StackWrite

**A smart undo/redo text editor powered by two stacks written in C.**

## [Open StackWrite](https://smart-undo-redo.onrender.com)

https://smart-undo-redo.onrender.com

(The free server sleeps when idle, so the first load can take 50 seconds or more.)

Built for the DSA Data Quest hackathon, topic *Stacks: Concepts and Applications*.

## Problem
People editing a document need to recover earlier versions of their work.
Saving a full copy after every change wastes memory, so StackWrite stores only
what changed.

## Features
- Undo and redo (buttons, Ctrl+Z, Ctrl+Y or Ctrl+Shift+Z)
- Typing grouped by words and pauses, so one undo removes a chunk, not a letter
- Version history with timestamps: click any version to jump to it
- Live view of the undo and redo stacks
- Find and replace all, undone in a single step
- Light and dark themes, word and byte counts, download as `.txt`

## How it works
A stack is Last-In, First-Out: the latest edit is the first one undone.

| Action   | Stack effect                                  |
|----------|-----------------------------------------------|
| New edit | Push to undo, clear redo                      |
| Undo     | Pop from undo, reverse the edit, push to redo |
| Redo     | Pop from redo, apply it again, push to undo   |

Each entry stores the position, the removed text, the inserted text and the
time. Insert, delete and replace all use this one structure.

Each stack is a fixed array used as a circular buffer. History holds 100 steps;
after that the oldest step is freed.

| Operation              | Time cost                                  |
|------------------------|--------------------------------------------|
| Push, pop, peek        | O(1)                                       |
| Edit, undo, redo       | O(n + m): document length and edit length  |
| Jump across k versions | k undo or redo steps                       |
| Clear redo             | At most 100 entries                        |

## Architecture
    Browser (HTML/CSS/JS) -> HTTP -> C server -> Editor -> Undo and Redo stacks

| Method | Path       | Parameters                                    |
|--------|------------|-----------------------------------------------|
| GET    | /api/state | sid                                           |
| POST   | /api/edit  | sid, pos, del, base (body: inserted text)     |
| POST   | /api/undo  | sid                                           |
| POST   | /api/redo  | sid                                           |
| POST   | /api/jump  | sid, to (version number)                      |

Positions and lengths are in bytes (UTF-8).

## Project structure
    src/stack.c      bounded stack of edit operations
    src/editor.c     edit, undo, redo and jump
    src/server.c     small HTTP server and sessions
    public/          web interface
    tests/           editor tests
    Dockerfile       container build
    render.yaml      Render deployment settings

## Use it
1. Open https://smart-undo-redo.onrender.com. Nothing needs to be installed.
2. Wait for **C backend connected** at the top.
3. Type a few words, then try **Undo**, **Redo** and the **History** tab.

## Test the code
In GitHub Codespaces or a Linux terminal:

    make test

## Deploy
1. Push this repository to GitHub.
2. On Render, choose **New > Blueprint** and select the repository.
3. Apply. Render builds the `Dockerfile` and gives you a public URL.
4. Later commits to `main` redeploy the site automatically.

## Limitations
- History is kept in memory and is lost when the server restarts.
- Closing the tab starts a new document.
- 16 KB per document and 64 sessions (the least recently used is recycled).
- The server handles one request at a time; it is built for demonstration.

## Future work
Permanent storage, branching history (undo tree) and collaborative editing.
