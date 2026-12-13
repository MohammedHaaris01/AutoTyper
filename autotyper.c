#include <windows.h>
#include <stdlib.h>
#include <dwmapi.h>
#include <uxtheme.h>
static HWND win, box, paste, clear, speed, indent, status;
static HFONT ui, title, mono;
static HWND theme;
static int dpi = 96, delay = 80, fixIndent = 1, dark = 1, level = 1;
static HBRUSH bg, field;
#define TEXT_COLOR (dark ? RGB(226,232,240) : RGB(30,41,59))
#define BG_COLOR (dark ? RGB(17,24,39) : RGB(248,250,252))
#define FIELD_COLOR (dark ? RGB(30,41,59) : RGB(255,255,255))
#define S(v) MulDiv(v, dpi, 96)
static volatile LONG busy;

static void key(WORD vk, WORD ch) {
    INPUT in[2] = {0};
    in[0].type = in[1].type = INPUT_KEYBOARD;
    in[0].ki.wVk = in[1].ki.wVk = vk;
    in[0].ki.wScan = in[1].ki.wScan = ch;
    if (!vk) in[0].ki.dwFlags = in[1].ki.dwFlags = KEYEVENTF_UNICODE;
    in[1].ki.dwFlags |= KEYEVENTF_KEYUP;
    SendInput(2, in, sizeof(INPUT));
}

/* Shift+Home: select the editor's auto-indent so the next key replaces it */
static void selectIndent(void) {
    INPUT in[4] = {0};
    for (int i = 0; i < 4; i++) in[i].type = INPUT_KEYBOARD;
    in[0].ki.wVk = in[3].ki.wVk = VK_SHIFT;
    in[1].ki.wVk = in[2].ki.wVk = VK_HOME;
    in[1].ki.dwFlags = KEYEVENTF_EXTENDEDKEY;
    in[2].ki.dwFlags = KEYEVENTF_EXTENDEDKEY | KEYEVENTF_KEYUP;
    in[3].ki.dwFlags = KEYEVENTF_KEYUP;
    SendInput(4, in, sizeof(INPUT));
}

static DWORD WINAPI typeText(LPVOID p) {
    wchar_t *s = p;
    const wchar_t *result = L"Done. Ready for the next run.";
    while ((GetAsyncKeyState(VK_CONTROL) | GetAsyncKeyState('O')) & 0x8000) Sleep(10);
    Sleep(150);
    for (int i = 0; s[i]; i++) {
        if (GetAsyncKeyState(VK_ESCAPE) & 0x8000) { result = L"Stopped."; break; }
        if (s[i] == L'\r') continue;
        if (s[i] == L'\n') {
            Sleep(delay);
            key(VK_RETURN, 0);
            Sleep(150);
            if (fixIndent) { selectIndent(); Sleep(60); }
            continue;
        }
        if (s[i] == L'\t') key(VK_TAB, 0);
        else key(0, s[i]);
        Sleep(delay);
    }
    free(s);
    PostMessageW(win, WM_APP, 0, (LPARAM)result);
    return 0;
}

static HWND child(const wchar_t *cls, const wchar_t *text, DWORD style, int id) {
    HWND h = CreateWindowW(cls, text, WS_CHILD | WS_VISIBLE | style, 0, 0, 0, 0,
        win, (HMENU)(INT_PTR)id, GetModuleHandleW(NULL), 0);
    SendMessageW(h, WM_SETFONT, (WPARAM)ui, TRUE);
    return h;
}

static HFONT font(int size, int weight, const wchar_t *face) {
    return CreateFontW(-S(size), 0, 0, 0, weight, 0, 0, 0, DEFAULT_CHARSET, 0, 0,
        CLEARTYPE_QUALITY, 0, face);
}

static void applyTheme(void) {
    if (bg) { DeleteObject(bg); DeleteObject(field); }
    bg = CreateSolidBrush(BG_COLOR);
    field = CreateSolidBrush(FIELD_COLOR);
    BOOL d = dark;
    DwmSetWindowAttribute(win, 20, &d, sizeof d);
    SetWindowTheme(box, dark ? L"DarkMode_Explorer" : L"Explorer", NULL);
    SetWindowTextW(theme, dark ? L"Light mode" : L"Dark mode");
    RedrawWindow(win, NULL, NULL, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN | RDW_FRAME);
}

static void drawButton(DRAWITEMSTRUCT *d) {
    int on = d->CtlID == 1 || (d->CtlID == 4 && fixIndent);
    int down = d->itemState & ODS_SELECTED;
    COLORREF fill = on ? (down ? RGB(67,56,202) : RGB(79,70,229))
        : dark ? (down ? RGB(71,85,105) : RGB(51,65,85))
               : (down ? RGB(203,213,225) : RGB(226,232,240));
    FillRect(d->hDC, &d->rcItem, bg);
    HBRUSH b = CreateSolidBrush(fill);
    HGDIOBJ oldB = SelectObject(d->hDC, b), oldP = SelectObject(d->hDC, GetStockObject(NULL_PEN));
    RoundRect(d->hDC, 0, 0, d->rcItem.right, d->rcItem.bottom, S(10), S(10));
    SelectObject(d->hDC, oldB);
    SelectObject(d->hDC, oldP);
    DeleteObject(b);
    wchar_t text[40];
    GetWindowTextW(d->hwndItem, text, 40);
    SetBkMode(d->hDC, TRANSPARENT);
    SetTextColor(d->hDC, on ? RGB(255,255,255) : TEXT_COLOR);
    SelectObject(d->hDC, ui);
    DrawTextW(d->hDC, text, -1, &d->rcItem, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
}

static LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    switch (m) {
    case WM_SIZE: {
        int W = LOWORD(l), H = HIWORD(l);
        MoveWindow(paste, S(16), S(76), S(90), S(30), TRUE);
        MoveWindow(clear, S(114), S(76), S(90), S(30), TRUE);
        MoveWindow(speed, S(212), S(76), S(130), S(30), TRUE);
        MoveWindow(indent, S(350), S(76), S(130), S(30), TRUE);
        MoveWindow(theme, W - S(106), S(76), S(90), S(30), TRUE);
        MoveWindow(box, S(16), S(118), W - S(32), H - S(160), TRUE);
        MoveWindow(status, S(16), H - S(30), W - S(32), S(22), TRUE);
        InvalidateRect(h, NULL, TRUE);
        return 0;
    }
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(h, &ps);
        RECT r;
        GetClientRect(h, &r);
        r.bottom = S(62);
        HBRUSH b = CreateSolidBrush(RGB(49, 46, 129));
        FillRect(dc, &r, b);
        DeleteObject(b);
        SetBkMode(dc, TRANSPARENT);
        SelectObject(dc, title);
        SetTextColor(dc, RGB(255, 255, 255));
        DrawIconEx(dc, S(14), S(10), (HICON)LoadImageW(GetModuleHandleW(NULL), MAKEINTRESOURCEW(2), IMAGE_ICON, S(42), S(42), LR_SHARED), S(42), S(42), 0, NULL, DI_NORMAL);
        TextOutW(dc, S(68), S(8), L"Auto Typer", 10);
        SelectObject(dc, ui);
        SetTextColor(dc, RGB(190, 200, 215));
        const wchar_t *sub = L"Paste text, click the target box, press Ctrl+O. Esc stops.";
        TextOutW(dc, S(68), S(38), sub, lstrlenW(sub));
        EndPaint(h, &ps);
        return 0;
    }
    case WM_ERASEBKGND: {
        RECT r;
        GetClientRect(h, &r);
        FillRect((HDC)w, &r, bg ? bg : (HBRUSH)GetStockObject(WHITE_BRUSH));
        return 1;
    }
    case WM_CTLCOLORSTATIC:
    case WM_CTLCOLOREDIT: {
        int edit = (HWND)l == box;
        SetTextColor((HDC)w, TEXT_COLOR);
        SetBkColor((HDC)w, edit ? FIELD_COLOR : BG_COLOR);
        return (LRESULT)(edit ? field : bg);
    }
    case WM_DRAWITEM: drawButton((DRAWITEMSTRUCT *)l); return TRUE;
    case WM_GETMINMAXINFO:
        ((MINMAXINFO *)l)->ptMinTrackSize.x = S(600);
        ((MINMAXINFO *)l)->ptMinTrackSize.y = S(400);
        return 0;
    case WM_COMMAND:
        if (LOWORD(w) == 1) { SetWindowTextW(box, L""); SendMessageW(box, EM_REPLACESEL, TRUE, (LPARAM)L""); SendMessageW(box, WM_PASTE, 0, 0); SetFocus(box); }
        if (LOWORD(w) == 2) { SetWindowTextW(box, L""); SetFocus(box); }
        if (LOWORD(w) == 3) {
            const wchar_t *names[] = { L"Speed: Fast", L"Speed: Reliable", L"Speed: Slow" };
            level = (level + 1) % 3;
            SetWindowTextW(speed, names[level]);
        }
        if (LOWORD(w) == 4) {
            fixIndent = !fixIndent;
            SetWindowTextW(indent, fixIndent ? L"Indent fix: On" : L"Indent fix: Off");
        }
        if (LOWORD(w) == 7) { dark = !dark; applyTheme(); }
        return 0;
    case WM_HOTKEY: {
        if (GetForegroundWindow() == win || busy) return 0;
        int n = GetWindowTextLengthW(box) + 1;
        wchar_t *s = malloc(n * sizeof(wchar_t));
        GetWindowTextW(box, s, n);
        delay = level == 0 ? 30 : level == 1 ? 80 : 150;
        busy = 1;
        SetWindowTextW(status, L"Typing... press Esc to stop.");
        CloseHandle(CreateThread(NULL, 0, typeText, s, 0, NULL));
        return 0;
    }
    case WM_APP: busy = 0; SetWindowTextW(status, (const wchar_t *)l); return 0;
    case WM_DESTROY: PostQuitMessage(0); return 0;
    }
    return DefWindowProcW(h, m, w, l);
}

int WINAPI wWinMain(HINSTANCE inst, HINSTANCE prev, PWSTR cmd, int show) {
    HDC dc = GetDC(NULL);
    dpi = GetDeviceCaps(dc, LOGPIXELSY);
    ReleaseDC(NULL, dc);
    ui = font(14, FW_NORMAL, L"Segoe UI");
    title = font(22, FW_SEMIBOLD, L"Segoe UI");
    mono = font(15, FW_NORMAL, L"Consolas");
    WNDCLASSW wc = {0};
    wc.lpfnWndProc = proc;
    wc.hInstance = inst;
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.hIcon = LoadIconW(inst, MAKEINTRESOURCEW(2));
    wc.lpszClassName = L"AutoTyper";
    RegisterClassW(&wc);
    win = CreateWindowW(L"AutoTyper", L"Auto Typer", WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
        CW_USEDEFAULT, CW_USEDEFAULT, S(680), S(500), 0, 0, inst, 0);
    paste = child(L"BUTTON", L"Paste", BS_OWNERDRAW, 1);
    clear = child(L"BUTTON", L"Clear", BS_OWNERDRAW, 2);
    speed = child(L"BUTTON", L"Speed: Reliable", BS_OWNERDRAW, 3);
    indent = child(L"BUTTON", L"Indent fix: On", BS_OWNERDRAW, 4);
    theme = child(L"BUTTON", L"", BS_OWNERDRAW, 7);
    box = child(L"EDIT", L"", WS_BORDER | WS_VSCROLL | WS_HSCROLL | ES_MULTILINE |
        ES_AUTOVSCROLL | ES_AUTOHSCROLL | ES_WANTRETURN, 5);
    SendMessageW(box, EM_SETLIMITTEXT, 0x7FFFFFFE, 0);
    SendMessageW(box, WM_SETFONT, (WPARAM)mono, TRUE);
    status = child(L"STATIC", L"Ready.", 0, 6);
    if (!RegisterHotKey(win, 1, MOD_CONTROL | 0x4000, 'O')) {
        MessageBoxW(0, L"Ctrl+O is already in use. Is an old AutoTyper still open?", L"Auto Typer", MB_ICONERROR);
        return 1;
    }
    applyTheme();
    ShowWindow(win, show);
    SetFocus(box);
    MSG msg;
    while (GetMessageW(&msg, 0, 0, 0) > 0) { TranslateMessage(&msg); DispatchMessageW(&msg); }
    return 0;
}
