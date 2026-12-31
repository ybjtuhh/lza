#define UNICODE
#define _UNICODE
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <wchar.h>

enum { WIDTH = 436, HEIGHT = 404, TOGGLE = 1, STOP = 2, TICK = 3 };
enum { MOUSE = 101, KEYBOARD, DELAY, LIMIT, START };
static HWND window, mouse, keyboard, delay, limit, start;
static HFONT normal, heading, bold, small;
static int dpi;
static BOOL active, toggleOK, stopOK;
static unsigned interval, maximum, count;
static int button;
static WORD key;
static ULONGLONG next;
static const WCHAR *status = L"就绪";
static const COLORREF ink = RGB(22,37,65), blue = RGB(37,86,211);

static int px(int value) { return MulDiv(value, dpi, 96); }

static HFONT font(int size, int weight) {
    return CreateFontW(-px(size), 0, 0, 0, weight, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Microsoft YaHei UI");
}

static void label(HDC dc, HFONT f, COLORREF color, int x, int y, const WCHAR *s) {
    SelectObject(dc, f);
    SetTextColor(dc, color);
    SetBkMode(dc, TRANSPARENT);
    TextOutW(dc, px(x), px(y), s, (int)wcslen(s));
}

static void paint(HDC dc) {
    const COLORREF muted = RGB(79,95,121);
    label(dc, heading, ink, 24, 18, L"轻点");
    label(dc, bold, blue, 92, 29, L"QuickTap");
    WCHAR total[64];
    swprintf(total, 64, L"已发送  %u 次", count);
    label(dc, small, muted, 272, 31, total);
    label(dc, bold, ink, 24, 81, L"点击类型");
    label(dc, bold, ink, 230, 81, L"键盘按键");
    label(dc, bold, ink, 24, 162, L"间隔 (毫秒)");
    label(dc, bold, ink, 230, 162, L"次数 (0 为不限)");
    label(dc, small, muted, 24, 232, L"间隔 20 至 60000 毫秒，开始后有 2 秒准备时间。");
    label(dc, bold, active ? RGB(0,119,89) : blue, 24, 270, status);
    label(dc, small, muted, 24, 365,
        !stopOK ? L"未注册急停键，已禁用连点功能" :
        toggleOK ? L"F6  开始 / 停止                            F8  全局急停"
                 : L"F6 不可用，请用按钮启动。F8 全局急停");
}

static void drawButton(DRAWITEMSTRUCT *item) {
    BOOL pressed = item->itemState & ODS_SELECTED;
    COLORREF color = active ? RGB(190,46,58) : blue;
    if (pressed) color = ink;
    if (!stopOK) color = RGB(110,120,138);
    HBRUSH bg = CreateSolidBrush(color);
    FillRect(item->hDC, &item->rcItem, bg);
    DeleteObject(bg);
    SelectObject(item->hDC, bold);
    SetTextColor(item->hDC, RGB(255,255,255));
    SetBkMode(item->hDC, TRANSPARENT);
    DrawTextW(item->hDC, active ? L"停止连点" : L"开始连点", -1,
              &item->rcItem, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    if (item->itemState & ODS_FOCUS) DrawFocusRect(item->hDC, &item->rcItem);
}

static HWND control(int id, LPCWSTR cls, LPCWSTR text, DWORD style,
                    int x, int y, int w, int h) {
    HWND child = CreateWindowExW(0, cls, text, WS_CHILD | WS_VISIBLE | WS_TABSTOP | style,
        px(x), px(y), px(w), px(h), window, (HMENU)(INT_PTR)id, NULL, NULL);
    SendMessageW(child, WM_SETFONT, (WPARAM)normal, TRUE);
    return child;
}

static void addKey(const WCHAR *name, WORD code) {
    LRESULT row = SendMessageW(keyboard, CB_ADDSTRING, 0, (LPARAM)name);
    SendMessageW(keyboard, CB_SETITEMDATA, row, code);
}

static int selected(HWND combo) {
    return (int)SendMessageW(combo, CB_GETCURSEL, 0, 0);
}

static void refresh(void) {
    EnableWindow(mouse, !active);
    EnableWindow(keyboard, !active && selected(mouse) == 3);
    EnableWindow(delay, !active);
    EnableWindow(limit, !active);
    EnableWindow(start, stopOK);
    SetWindowTextW(start, active ? L"停止连点" : L"开始连点");
    InvalidateRect(start, NULL, TRUE);
    InvalidateRect(window, NULL, TRUE);
}

static void setup(void) {
    DWORD combo = CBS_DROPDOWNLIST | WS_VSCROLL;
    mouse = control(MOUSE, L"COMBOBOX", L"", combo, 24, 110, 182, 240);
    keyboard = control(KEYBOARD, L"COMBOBOX", L"", combo, 230, 110, 182, 240);
    const WCHAR *modes[] = {L"鼠标左键", L"鼠标右键", L"鼠标中键", L"键盘"};
    for (int i = 0; i < 4; i++)
        SendMessageW(mouse, CB_ADDSTRING, 0, (LPARAM)modes[i]);
    addKey(L"空格", VK_SPACE);
    addKey(L"回车", VK_RETURN);
    addKey(L"Tab", VK_TAB);
    addKey(L"退格", VK_BACK);
    addKey(L"上", VK_UP);
    addKey(L"下", VK_DOWN);
    addKey(L"左", VK_LEFT);
    addKey(L"右", VK_RIGHT);
    for (WCHAR c = L'0'; c <= L'Z'; c++) {
        if (c > L'9' && c < L'A') continue;
        WCHAR name[] = {c, 0};
        addKey(name, c);
    }
    SendMessageW(mouse, CB_SETCURSEL, 0, 0);
    SendMessageW(keyboard, CB_SETCURSEL, 0, 0);
    DWORD edit = WS_BORDER | ES_NUMBER | ES_CENTER | ES_AUTOHSCROLL;
    delay = control(DELAY, L"EDIT", L"100", edit, 24, 190, 182, 30);
    limit = control(LIMIT, L"EDIT", L"10", edit, 230, 190, 182, 30);
    SendMessageW(delay, EM_SETLIMITTEXT, 9, 0);
    SendMessageW(limit, EM_SETLIMITTEXT, 9, 0);
    start = control(START, L"BUTTON", L"开始连点", BS_OWNERDRAW, 24, 306, 388, 44);
    stopOK = RegisterHotKey(window, STOP, MOD_NOREPEAT, VK_F8);
    toggleOK = stopOK && RegisterHotKey(window, TOGGLE, MOD_NOREPEAT, VK_F6);
    if (!stopOK) status = L"F8 急停键不可用，请释放后重启程序";
    refresh();
}

static BOOL number(HWND edit, unsigned minVal, unsigned maxVal, unsigned *out) {
    WCHAR buf[12];
    int len = GetWindowTextW(edit, buf, 12);
    if (len < 1 || len > 9) return FALSE;
    unsigned v = 0;
    for (int i = 0; i < len; i++) {
        if (buf[i] < L'0' || buf[i] > L'9') return FALSE;
        v = v * 10 + buf[i] - L'0';
    }
    if (v < minVal || v > maxVal) return FALSE;
    *out = v;
    return TRUE;
}

static void stop(const WCHAR *message) {
    KillTimer(window, TICK);
    active = FALSE;
    status = message;
    SetWindowTextW(window, L"轻点 QuickTap");
    refresh();
}

static void toggle(void) {
    if (!stopOK) return;
    if (active) { stop(L"已停止"); return; }
    if (!number(delay, 20, 60000, &interval)) {
        stop(L"请输入 20 至 60000 之间的间隔"); return;
    }
    if (!number(limit, 0, 999999, &maximum)) {
        stop(L"请输入 0 至 999999 之间的次数"); return;
    }
    button = selected(mouse);
    key = (WORD)SendMessageW(keyboard, CB_GETITEMDATA, selected(keyboard), 0);
    if (button < 0 || button > 3 || (button == 3 && selected(keyboard) < 0)) {
        stop(L"请选择点击类型和按键"); return;
    }
    count = 0;
    next = GetTickCount64() + 2000;
    if (!SetTimer(window, TICK, 15, NULL)) {
        stop(L"无法启动计时器"); return;
    }
    active = TRUE;
    status = L"准备中，按 F8 可取消";
    refresh();
    SetWindowTextW(window, L"轻点 QuickTap · F8 停止");
    if (GetForegroundWindow() == window) ShowWindow(window, SW_MINIMIZE);
}

static BOOL sendPair(void) {
    INPUT input[2] = {0};
    if (button == 3) {
        input[0].type = INPUT_KEYBOARD;
        input[0].ki.wVk = key;
        input[0].ki.wScan = (WORD)MapVirtualKeyW(key, MAPVK_VK_TO_VSC);
        if (key >= VK_LEFT && key <= VK_DOWN) input[0].ki.dwFlags = KEYEVENTF_EXTENDEDKEY;
        input[1] = input[0];
        input[1].ki.dwFlags |= KEYEVENTF_KEYUP;
    } else {
        static const DWORD down[] = {MOUSEEVENTF_LEFTDOWN, MOUSEEVENTF_RIGHTDOWN, MOUSEEVENTF_MIDDLEDOWN};
        static const DWORD up[] = {MOUSEEVENTF_LEFTUP, MOUSEEVENTF_RIGHTUP, MOUSEEVENTF_MIDDLEUP};
        input[0].type = input[1].type = INPUT_MOUSE;
        input[0].mi.dwFlags = down[button];
        input[1].mi.dwFlags = up[button];
    }
    UINT sent = SendInput(2, input, sizeof(INPUT));
    if (sent == 1) SendInput(1, &input[1], sizeof(INPUT));
    return sent == 2;
}

static void tick(void) {
    if (!active) return;
    if (GetAsyncKeyState(VK_F8) & 0x8000) { stop(L"已急停"); return; }
    if (GetTickCount64() < next) return;
    // Avoid triggering shortcuts or clicking our own controls.
    int modifiers[] = {VK_CONTROL, VK_MENU, VK_SHIFT, VK_LWIN, VK_RWIN};
    for (int i = 0; i < 5; i++) {
        if (GetAsyncKeyState(modifiers[i]) & 0x8000) {
            stop(L"检测到组合键，已停止"); return;
        }
    }
    HWND target = GetForegroundWindow();
    if (button != 3) {
        POINT p;
        target = GetCursorPos(&p) ? GetAncestor(WindowFromPoint(p), GA_ROOT) : NULL;
    }
    if (!target || target == window) {
        stop(L"请切换到目标窗口后重试"); return;
    }
    if (!sendPair()) { stop(L"发送失败，请检查目标窗口权限"); return; }
    count++;
    if (maximum && count >= maximum) { stop(L"已完成"); return; }
    status = L"正在连点，按 F8 急停";
    next = GetTickCount64() + interval;
    if (!IsIconic(window)) InvalidateRect(window, NULL, TRUE);
}

static LRESULT CALLBACK proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_COMMAND:
        if (LOWORD(wp) == MOUSE && HIWORD(wp) == CBN_SELCHANGE) refresh();
        if (LOWORD(wp) == START && HIWORD(wp) == BN_CLICKED) toggle();
        return 0;
    case WM_HOTKEY:
        if (wp == STOP && active) stop(L"已急停");
        if (wp == TOGGLE) toggle();
        return 0;
    case WM_TIMER:
        if (wp == TICK) tick();
        return 0;
    case WM_DRAWITEM:
        if (wp == START) { drawButton((DRAWITEMSTRUCT *)lp); return TRUE; }
        break;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(hwnd, &ps);
        paint(dc);
        EndPaint(hwnd, &ps);
        return 0;
    }
    case WM_DESTROY:
        KillTimer(hwnd, TICK);
        UnregisterHotKey(hwnd, TOGGLE);
        UnregisterHotKey(hwnd, STOP);
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

int main(void) {
    SetProcessDPIAware();
    HDC screen = GetDC(NULL);
    dpi = GetDeviceCaps(screen, LOGPIXELSX);
    ReleaseDC(NULL, screen);
    normal = font(17, FW_NORMAL);
    heading = font(28, FW_BOLD);
    bold = font(16, FW_BOLD);
    small = font(14, FW_NORMAL);
    WNDCLASSW wc = {0};
    wc.lpfnWndProc = proc;
    wc.hInstance = GetModuleHandleW(NULL);
    wc.hIcon = LoadIconW(wc.hInstance, MAKEINTRESOURCEW(1));
    wc.hCursor = LoadCursorW(NULL, IDC_ARROW);
    wc.hbrBackground = GetStockObject(WHITE_BRUSH);
    wc.lpszClassName = L"QuickTapWindow";
    if (!RegisterClassW(&wc)) return 1;
    DWORD style = WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX | WS_CLIPCHILDREN;
    RECT rect = {0, 0, px(WIDTH), px(HEIGHT)};
    AdjustWindowRect(&rect, style, FALSE);
    window = CreateWindowW(wc.lpszClassName, L"轻点 QuickTap", style,
        CW_USEDEFAULT, CW_USEDEFAULT, rect.right - rect.left, rect.bottom - rect.top,
        NULL, NULL, wc.hInstance, NULL);
    if (!window) return 1;
    setup();
    ShowWindow(window, SW_SHOW);
    MSG msg;
    while (GetMessageW(&msg, NULL, 0, 0) > 0) {
        if (IsDialogMessageW(window, &msg)) continue;
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    DeleteObject(normal);
    DeleteObject(heading);
    DeleteObject(bold);
    DeleteObject(small);
    return 0;
}
