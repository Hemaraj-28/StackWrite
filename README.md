# Smart Undo/Redo System (Stacks, C)

## Concept
A stack is Last-In-First-Out: the last edit made is the first one undone.
Two stacks are used (the Command pattern):

| Action   | Stack effect                                   |
|----------|------------------------------------------------|
| New edit | push to UNDO, clear REDO                       |
| Undo     | pop UNDO, apply the inverse, push to REDO      |
| Redo     | pop REDO, apply again, push to UNDO            |

Each entry stores only the change `(pos, removed, inserted)`, not a full copy
of the document. Insert, delete and replace are all this one operation.

## What makes it "smart"
- Typing is grouped into words/pauses, so one undo removes a chunk, not a letter.
- Bounded history (100 steps): a circular-array stack drops the oldest in O(1).
- Live view of both stacks.
- Version history: click any version to jump to it (repeated undo/redo).
- Find and replace as a single undo step.

## Complexity
Push, pop, peek: O(1). Applying an edit: O(n) in document length (memmove).
History memory: proportional to the text changed in at most 100 operations.

## Architecture
Browser (HTML/JS) -> HTTP -> C server -> Editor -> two Stacks

| Method | Path       | Params               |
|--------|------------|----------------------|
| GET    | /api/state | sid                  |
| POST   | /api/edit  | sid,pos,del,base; body = inserted text |
| POST   | /api/undo  | sid                  |
| POST   | /api/redo  | sid                  |
| POST   | /api/jump  | sid,to (version number) |

## Run on Windows
Double-click run.bat, or run this in the VS Code terminal. It rebuilds with GCC if installed, otherwise uses the included server.exe:

    .\\run.bat

Then open http://localhost:8080. Do not use Live Server: it cannot run the C backend.

## Run on Linux, macOS or WSL
    make test
    make run      # open http://localhost:8080

## Deploy (Render + Docker)
1. Create a GitHub repository and push this folder:
       git init && git add . && git commit -m "Smart undo/redo"
       git branch -M main
       git remote add origin <your-repo-url> && git push -u origin main
2. On render.com: New > Blueprint, select the repository, apply.
3. Open the URL Render gives you.

## Limitations
- State is in memory: it is lost on server restart, and closing the tab starts a new document.
- 16 KB per document, 64 sessions (least recently used is recycled).
- Single-threaded demo server, not meant for production traffic.

## Possible extensions
Saving to disk, branching history (undo tree), collaborative editing.
