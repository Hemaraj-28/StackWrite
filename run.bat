@echo off
cd /d "%~dp0"
where gcc >nul 2>nul && (gcc -std=c11 -O2 -D__USE_MINGW_ANSI_STDIO=1 -o server.exe src/stack.c src/editor.c src/server.c -lws2_32 || exit /b 1)
if not exist server.exe (echo server.exe is missing and GCC was not found. & pause & exit /b 1)
start "" http://localhost:8080
server.exe
pause
