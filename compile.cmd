@echo off
setlocal

set ROOT=%~dp0

echo Compiling Fidelis...

gcc -g -O0 -I"%ROOT%include" "%ROOT%src\main.c" "%ROOT%src\lexer.c" "%ROOT%src\helper.c" "%ROOT%src\syntax.c" "%ROOT%src\parser_core.c" "%ROOT%src\semantic.c" "%ROOT%src\interpreter.c" -o "%ROOT%fidelis.exe"

if errorlevel 1 (
    echo Compilation failed.
    exit /b %errorlevel%
)

echo Build succeeded: %ROOT%fidelis.exe
echo Run with: .\fidelis.exe
