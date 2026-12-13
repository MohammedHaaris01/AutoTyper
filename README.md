# Auto Typer

A small Windows app that types your pasted text into any text box, keeping spaces, tabs and line breaks. Written in C with the Win32 API.

![Screenshot](Screenshot.png)

## Features
- Global **Ctrl+O** hotkey to type, **Esc** to stop
- Unicode support
- Auto-indent fix for code editors
- Three typing speeds
- Dark and light mode

## Usage
1. Download `AutoTyper.exe` from the Releases page.
2. Paste your text into the app.
3. Click the target text box and press **Ctrl+O**.

## Build (MinGW-w64)
```
windres app.rc app.o
gcc autotyper.c app.o -o AutoTyper.exe -municode -mwindows -O2 -s -static -lgdi32 -ldwmapi -luxtheme
```

## Limitations
Editors with auto-closing brackets or autocomplete may change the typed text.
