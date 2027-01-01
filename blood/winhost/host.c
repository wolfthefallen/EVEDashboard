/* The few things Windows has and Blood does not. Nothing else in the project may call Windows.
   Text crosses as UTF-8 with a length. Functions that fill a buffer return the length they need. */
#define COBJMACROS
#define INITGUID
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <knownfolders.h>
#include <mmsystem.h>
#include <shellapi.h>
#include <shlobj.h>
#include <shobjidl.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <winhttp.h>

/* Blood starts at main(); without this a windowed program would look for WinMain and fail to link. */
#pragma comment(linker, "/SUBSYSTEM:WINDOWS")
#pragma comment(linker, "/ENTRY:mainCRTStartup")

/* Calling this from the app is what pulls the two linker settings above into the exe. */
int wh_marker(void) { return 1; }

static const uint8_t SDE[] = {
#embed "../sde/sde-fallback.sqlite"
};
static const uint8_t STOPPED[] = {
#embed "../../audio/Miners_have_stopped.wav"
};
static const uint8_t DETECTED[] = {
#embed "../../audio/Mining_detected.wav"
};

static const uint8_t *asset(int32_t which, size_t *len) {
    switch (which) {
    case 0: *len = sizeof SDE; return SDE;
    case 1: *len = sizeof STOPPED; return STOPPED;
    case 2: *len = sizeof DETECTED; return DETECTED;
    default: *len = 0; return NULL;
    }
}

uint64_t wh_asset_len(int32_t which) {
    size_t len;
    asset(which, &len);
    return len;
}

/* 1 when the whole file fitted into `out`, otherwise 0 and `out` is untouched. */
int32_t wh_asset_copy(int32_t which, uint8_t *out, size_t cap) {
    size_t len;
    const uint8_t *src = asset(which, &len);
    if (!src || cap < len) return 0;
    memcpy(out, src, len);
    return 1;
}

static int32_t to_utf8(const wchar_t *from, uint8_t *out, size_t cap) {
    int need = WideCharToMultiByte(CP_UTF8, 0, from, -1, NULL, 0, NULL, NULL) - 1;
    if (need < 0) return -1;
    if ((size_t)need < cap) WideCharToMultiByte(CP_UTF8, 0, from, -1, (char *)out, (int)cap, NULL, NULL);
    return need;
}

static int to_wide(const uint8_t *from, size_t len, wchar_t *out, int cap) {
    int n = len ? MultiByteToWideChar(CP_UTF8, 0, (const char *)from, (int)len, out, cap - 1) : 0;
    out[n] = 0;
    return n;
}

/* Free bytes for this user on the disk a folder is on, or -1. */
int64_t wh_disk_free(const uint8_t *folder, size_t len) {
    wchar_t path[1024];
    ULARGE_INTEGER room;
    if (!to_wide(folder, len, path, 1024) || !GetDiskFreeSpaceExW(path, &room, NULL, NULL)) return -1;
    return (int64_t)room.QuadPart;
}

/* The Documents folder can be moved, so it cannot be worked out from the user name. */
int32_t wh_documents_folder(uint8_t *out, size_t cap) {
    PWSTR path = NULL;
    int32_t n = -1;
    if (SUCCEEDED(SHGetKnownFolderPath(&FOLDERID_Documents, 0, NULL, &path))) n = to_utf8(path, out, cap);
    CoTaskMemFree(path);
    return n;
}

struct find { const wchar_t *title; HWND hit; };

static BOOL CALLBACK match_title(HWND w, LPARAM l) {
    struct find *f = (struct find *)l;
    wchar_t t[128];
    GetWindowTextW(w, t, 128);
    if (!IsWindowVisible(w) || wcscmp(t, f->title) != 0) return TRUE;
    f->hit = w;
    return FALSE;
}

/* Only windows made by the calling thread, so another program with the same title is never touched. */
static HWND own_window(const uint8_t *title, size_t len) {
    wchar_t want[128];
    struct find f = { want, NULL };
    to_wide(title, len, want, 128);
    EnumThreadWindows(GetCurrentThreadId(), match_title, (LPARAM)&f);
    return f.hit;
}

/* out = left, top, width, height of the un-maximised window in pixels, then 1 if maximised. */
int32_t wh_window_place(const uint8_t *title, size_t len, int32_t *out, size_t cap) {
    WINDOWPLACEMENT p = { sizeof p };
    HWND w = own_window(title, len);
    if (!w || cap < 5 || !GetWindowPlacement(w, &p)) return 0;
    out[0] = p.rcNormalPosition.left;
    out[1] = p.rcNormalPosition.top;
    out[2] = p.rcNormalPosition.right - p.rcNormalPosition.left;
    out[3] = p.rcNormalPosition.bottom - p.rcNormalPosition.top;
    out[4] = p.showCmd == SW_SHOWMAXIMIZED || (p.showCmd == SW_SHOWMINIMIZED && (p.flags & WPF_RESTORETOMAXIMIZED));
    return 1;
}

/* Puts a window back. A place that is on no connected screen is left alone and returns 0. */
int32_t wh_window_restore(const uint8_t *title, size_t len, int32_t x, int32_t y, int32_t w, int32_t h, int32_t maximised) {
    WINDOWPLACEMENT p = { sizeof p };
    HWND win = own_window(title, len);
    RECT r = { x, y, x + w, y + h };
    if (!win || w < 1 || h < 1 || !MonitorFromRect(&r, MONITOR_DEFAULTTONULL)) return 0;
    if (!GetWindowPlacement(win, &p)) return 0;
    p.rcNormalPosition = r;
    p.showCmd = maximised ? SW_SHOWMAXIMIZED : SW_SHOWNORMAL;
    p.flags = 0;
    return SetWindowPlacement(win, &p) != 0;
}

/* Brings a window of this program in front of the others, also when it was minimised. */
int32_t wh_window_front(const uint8_t *title, size_t len) {
    HWND win = own_window(title, len);
    if (!win) return 0;
    if (IsIconic(win)) ShowWindow(win, SW_RESTORE);
    return SetForegroundWindow(win) != 0;
}

/* Saved sizes are in 96-per-inch units, as version 0.1 wrote them; this is the other half of the sum. */
int32_t wh_system_dpi(void) { return (int32_t)GetDpiForSystem(); }

/* The icon beside the clock. A hidden window of our own receives its clicks, and also the message a second
   copy of the program sends, so starting the program again just brings this one forward. */
#define TRAY_CLASS L"EveDashboardTray"
enum { TRAY_CLICK = WM_APP + 1, TRAY_WAKE, TRAY_OPEN = 1, TRAY_QUIT = 2 };
static HWND tray;
static NOTIFYICONDATAW tray_icon;
static int32_t tray_asked;
static UINT taskbar_made;
/* Set while Windows is shutting down, and signalled once everything is saved. */
static volatile LONG tray_ending;
static HANDLE tray_saved;
/* The file dialog that is open, if any. It holds up the whole program until it closes. */
static IFileDialog *picking;

/* The user wants the program to end: an open file dialog is cancelled, or it would wait for that. */
static void ask_quit(void) {
    IOleWindow *o;
    HWND w;
    tray_asked = TRAY_QUIT;
    if (!picking || FAILED(IFileDialog_QueryInterface(picking, &IID_IOleWindow, (void **)&o))) return;
    if (SUCCEEDED(IOleWindow_GetWindow(o, &w))) PostMessageW(w, WM_COMMAND, IDCANCEL, 0);
    IOleWindow_Release(o);
}

static void tray_menu(void) {
    POINT at;
    HMENU m = CreatePopupMenu();
    if (!m) return;
    AppendMenuW(m, MF_STRING, TRAY_OPEN, L"Open EVE Dashboard");
    AppendMenuW(m, MF_SEPARATOR, 0, NULL);
    AppendMenuW(m, MF_STRING, TRAY_QUIT, L"Quit");
    SetMenuDefaultItem(m, TRAY_OPEN, FALSE);
    GetCursorPos(&at);
    /* Without this the menu stays open when the user clicks elsewhere. */
    SetForegroundWindow(tray);
    int32_t pick = TrackPopupMenu(m, TPM_RETURNCMD | TPM_NONOTIFY | TPM_RIGHTBUTTON, at.x, at.y, 0, tray, NULL);
    DestroyMenu(m);
    if (pick == TRAY_QUIT) ask_quit(); else if (pick) tray_asked = pick;
}

static LRESULT CALLBACK tray_proc(HWND w, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == TRAY_CLICK) {
        if (LOWORD(lp) == WM_LBUTTONUP || LOWORD(lp) == NIN_BALLOONUSERCLICK) tray_asked = TRAY_OPEN;
        if (LOWORD(lp) == WM_RBUTTONUP) tray_menu();
        return 0;
    }
    if (msg == TRAY_WAKE) { tray_asked = TRAY_OPEN; return 0; }
    /* Windows asks this way when something wants the program to end. */
    if (msg == WM_CLOSE) { ask_quit(); return 0; }
    /* Windows ends the program as soon as this returns, so the last lines are waited for. */
    if (msg == WM_ENDSESSION && wp) {
        InterlockedExchange(&tray_ending, 1);
        tray_asked = TRAY_QUIT;
        if (tray_saved) WaitForSingleObject(tray_saved, 4000);
        return 0;
    }
    /* Explorer restarted and forgot every icon. */
    if (msg == taskbar_made && taskbar_made) Shell_NotifyIconW(NIM_ADD, &tray_icon);
    return DefWindowProcW(w, msg, wp, lp);
}

/* The window's title is the data folder, so that copies with different data do not wake each other. */
static void tray_title(const uint8_t *folder, size_t len, wchar_t *out) {
    wchar_t given[1024];
    to_wide(folder, len, given, 1024);
    if (!GetFullPathNameW(given, 1024, out, NULL)) out[0] = 0;
}

int32_t wh_tray_show(const uint8_t *tip, size_t len, const uint8_t *folder, size_t folder_len) {
    WNDCLASSW c = { .lpfnWndProc = tray_proc, .hInstance = GetModuleHandleW(NULL), .lpszClassName = TRAY_CLASS };
    wchar_t exe[MAX_PATH], title[1024];
    if (tray) return 1;
    tray_title(folder, folder_len, title);
    tray_saved = CreateEventW(NULL, TRUE, FALSE, NULL);
    RegisterClassW(&c);
    taskbar_made = RegisterWindowMessageW(L"TaskbarCreated");
    tray = CreateWindowExW(0, TRAY_CLASS, title, WS_OVERLAPPED, 0, 0, 0, 0, NULL, NULL, c.hInstance, NULL);
    if (!tray) return 0;
    tray_icon.cbSize = sizeof tray_icon;
    tray_icon.hWnd = tray;
    tray_icon.uID = 1;
    tray_icon.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP | NIF_SHOWTIP;
    tray_icon.uCallbackMessage = TRAY_CLICK;
    GetModuleFileNameW(NULL, exe, MAX_PATH);
    ExtractIconExW(exe, 0, NULL, &tray_icon.hIcon, 1);
    to_wide(tip, len, tray_icon.szTip, 128);
    return Shell_NotifyIconW(NIM_ADD, &tray_icon) != 0;
}

/* What the user asked of the icon since the last call: 0 nothing, 1 open the window, 2 quit. */
int32_t wh_tray_asked(void) { int32_t a = tray_asked; tray_asked = 0; return a; }

/* Changes the text shown when the mouse is over the icon. */
int32_t wh_tray_tip(const uint8_t *tip, size_t len) {
    if (!tray) return 0;
    to_wide(tip, len, tray_icon.szTip, 128);
    return Shell_NotifyIconW(NIM_MODIFY, &tray_icon) != 0;
}

/* Shows a Windows notification from the icon. A click on it opens the window. */
int32_t wh_tray_say(const uint8_t *title, size_t title_len, const uint8_t *text, size_t text_len) {
    NOTIFYICONDATAW say = tray_icon;
    if (!tray) return 0;
    say.uFlags = NIF_INFO;
    say.dwInfoFlags = NIIF_USER;
    to_wide(title, title_len, say.szInfoTitle, 64);
    to_wide(text, text_len, say.szInfo, 256);
    return Shell_NotifyIconW(NIM_MODIFY, &say) != 0;
}

/* 1 once Windows is shutting down. `wh_tray_saved` then lets it go on. Both may be called from any thread. */
int32_t wh_tray_ending(void) { return tray_ending; }
void wh_tray_saved(void) { if (tray_saved) SetEvent(tray_saved); }

void wh_tray_remove(void) {
    if (!tray) return;
    Shell_NotifyIconW(NIM_DELETE, &tray_icon);
    if (tray_icon.hIcon) DestroyIcon(tray_icon.hIcon);
    DestroyWindow(tray);
    tray = NULL;
}

/* 1 when another copy with the same data folder is running; it has then been asked to show its window. */
int32_t wh_wake_other(const uint8_t *folder, size_t len) {
    wchar_t title[1024];
    tray_title(folder, len, title);
    HWND w = FindWindowW(TRAY_CLASS, title);
    DWORD pid;
    if (!w || w == tray) return 0;
    GetWindowThreadProcessId(w, &pid);
    AllowSetForegroundWindow(pid);
    return PostMessageW(w, TRAY_WAKE, 0, 0) != 0;
}

/* Gives memory Windows can reload later back to it. Used when the last window closes. */
int32_t wh_trim(void) { HeapCompact(GetProcessHeap(), 0); return SetProcessWorkingSetSize(GetCurrentProcess(), (SIZE_T)-1, (SIZE_T)-1) != 0; }

/* The text on the clipboard as UTF-8. The length, 0 when there is no text, or -1 when Windows will not say.
   A length of `cap` or more means that it did not fit. */
int32_t wh_clipboard_text(uint8_t *out, size_t cap) {
    int32_t n = -1;
    /* Another program may hold it for a moment. */
    for (int i = 0; i < 10; i++) {
        if (OpenClipboard(tray)) {
            HANDLE h = GetClipboardData(CF_UNICODETEXT);
            const wchar_t *w = h ? GlobalLock(h) : NULL;
            n = 0;
            if (w) { n = to_utf8(w, out, cap); GlobalUnlock(h); }
            CloseClipboard();
            return n;
        }
        Sleep(20);
    }
    return n;
}

/* Opens a web page in the user's browser or a folder in Explorer. Anything else is refused, so nothing read
   from the web or a file can start a program. */
int32_t wh_open(const uint8_t *what, size_t len) {
    wchar_t w[2048], full[2048];
    if (len >= 2048 || !to_wide(what, len, w, 2048)) return 0;
    if (!wcsncmp(w, L"https://", 8)) return (INT_PTR)ShellExecuteW(NULL, L"open", w, NULL, NULL, SW_SHOWNORMAL) > 32;
    if (!GetFullPathNameW(w, 2048, full, NULL)) return 0;
    DWORD kind = GetFileAttributesW(full);
    if (kind == INVALID_FILE_ATTRIBUTES || !(kind & FILE_ATTRIBUTE_DIRECTORY)) return 0;
    return (INT_PTR)ShellExecuteW(NULL, L"explore", full, NULL, NULL, SW_SHOWNORMAL) > 32;
}

/* "Start with Windows" is one line for this user. Windows is the only record of it. */
#define RUN_KEY L"Software\\Microsoft\\Windows\\CurrentVersion\\Run"
/* Where Task Manager writes that the user switched a line off: an odd first byte. */
#define APPROVED_KEY L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\StartupApproved\\Run"
#define RUN_NAME L"EVE Dashboard"
static HKEY user_registry = HKEY_CURRENT_USER;

/* For tests: the calls below use this file instead of the user's registry. */
int32_t wh_registry_file(const uint8_t *path, size_t len) {
    wchar_t p[1024];
    HKEY k;
    to_wide(path, len, p, 1024);
    if (RegLoadAppKeyW(p, &k, KEY_ALL_ACCESS, 0, 0) != ERROR_SUCCESS) return 0;
    user_registry = k;
    return 1;
}

static void run_line(wchar_t *out, size_t cap) {
    wchar_t exe[1024];
    GetModuleFileNameW(NULL, exe, 1024);
    _snwprintf_s(out, cap, _TRUNCATE, L"\"%s\" --background", exe);
}

/* 0 when the app does not start with Windows, 1 when it does, 2 when the line names another exe. */
int32_t wh_autostart(void) {
    wchar_t is[1100], want[1100];
    BYTE state[64];
    DWORD size = sizeof is, state_size = sizeof state;
    if (RegGetValueW(user_registry, RUN_KEY, RUN_NAME, RRF_RT_REG_SZ, NULL, is, &size) != ERROR_SUCCESS) return 0;
    if (RegGetValueW(user_registry, APPROVED_KEY, RUN_NAME, RRF_RT_REG_BINARY, NULL, state, &state_size) == ERROR_SUCCESS
        && state_size && (state[0] & 1)) return 0;
    run_line(want, 1100);
    return lstrcmpiW(is, want) ? 2 : 1;
}

/* Adds, corrects or removes the line. 1 when it is as asked afterwards. */
int32_t wh_set_autostart(int32_t on) {
    wchar_t line[1100];
    if (!on) {
        LSTATUS gone = RegDeleteKeyValueW(user_registry, RUN_KEY, RUN_NAME);
        return gone == ERROR_SUCCESS || gone == ERROR_FILE_NOT_FOUND;
    }
    run_line(line, 1100);
    RegDeleteKeyValueW(user_registry, APPROVED_KEY, RUN_NAME);
    return RegSetKeyValueW(user_registry, RUN_KEY, RUN_NAME, REG_SZ, line, (DWORD)((wcslen(line) + 1) * sizeof *line)) == ERROR_SUCCESS;
}

/* Windows' own file dialog. kind: 0 open a file, 1 pick a folder, 2 save a file. `ext` is an extension
   without the dot, or empty for any file. Returns the path length, 0 when cancelled, -1 on failure. */
int32_t wh_pick(int32_t kind, const uint8_t *owner, size_t owner_len, const uint8_t *title, size_t title_len,
                const uint8_t *ext, size_t ext_len, const uint8_t *name, size_t name_len, uint8_t *out, size_t cap) {
    wchar_t t[128], e[16], pattern[20] = L"*.", n[260];
    IFileDialog *d = NULL;
    IShellItem *item = NULL;
    PWSTR path = NULL;
    FILEOPENDIALOGOPTIONS o;
    int32_t result = -1;
    HRESULT started = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    if (FAILED(CoCreateInstance(kind == 2 ? &CLSID_FileSaveDialog : &CLSID_FileOpenDialog, NULL, CLSCTX_INPROC_SERVER,
                                &IID_IFileDialog, (void **)&d))) goto done;
    to_wide(title, title_len, t, 128);
    to_wide(name, name_len, n, 260);
    IFileDialog_SetTitle(d, t);
    if (name_len) IFileDialog_SetFileName(d, n);
    if (kind == 1 && SUCCEEDED(IFileDialog_GetOptions(d, &o))) IFileDialog_SetOptions(d, o | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM);
    if (kind != 1 && ext_len && ext_len < 16) {
        to_wide(ext, ext_len, e, 16);
        lstrcatW(pattern, e);
        COMDLG_FILTERSPEC f = { e, pattern };
        IFileDialog_SetFileTypes(d, 1, &f);
        IFileDialog_SetDefaultExtension(d, e);
    }
    picking = d;
    HRESULT shown = IFileDialog_Show(d, own_window(owner, owner_len));
    picking = NULL;
    if (shown == HRESULT_FROM_WIN32(ERROR_CANCELLED)) { result = 0; goto done; }
    if (FAILED(shown) || FAILED(IFileDialog_GetResult(d, &item))) goto done;
    if (SUCCEEDED(IShellItem_GetDisplayName(item, SIGDN_FILESYSPATH, &path))) result = to_utf8(path, out, cap);
done:
    CoTaskMemFree(path);
    if (item) IShellItem_Release(item);
    if (d) IFileDialog_Release(d);
    if (SUCCEEDED(started)) CoUninitialize();
    return result;
}

static uint32_t le32(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }

/* Plays a 16-bit sound at 0 to 100 percent without waiting for it. The samples are scaled in a copy,
   because Windows' own volume control would change every sound the program makes. */
int32_t wh_play_wav(int32_t which, int32_t volume) {
    static uint8_t *playing;
    size_t len, at = 12;
    const uint8_t *src = asset(which, &len);
    if (which < 1 || !src || len < 44) return 0;
    uint8_t *copy = HeapAlloc(GetProcessHeap(), 0, len);
    if (!copy) return 0;
    memcpy(copy, src, len);
    volume = volume < 0 ? 0 : volume > 100 ? 100 : volume;
    int bits = 0;
    while (at + 8 <= len) {
        uint32_t size = le32(copy + at + 4);
        if (size > len - at - 8) size = (uint32_t)(len - at - 8);
        if (!memcmp(copy + at, "fmt ", 4) && size >= 16) bits = copy[at + 22] | copy[at + 23] << 8;
        if (!memcmp(copy + at, "data", 4) && bits == 16) {
            for (uint32_t i = 0; i + 1 < size; i += 2) {
                int16_t s;
                memcpy(&s, copy + at + 8 + i, 2);
                s = (int16_t)(s * volume / 100);
                memcpy(copy + at + 8 + i, &s, 2);
            }
        }
        at += 8 + (size_t)size + (size & 1);
    }
    PlaySoundW(NULL, NULL, 0);
    if (playing) HeapFree(GetProcessHeap(), 0, playing);
    playing = copy;
    return bits == 16 && PlaySoundW((LPCWSTR)copy, NULL, SND_MEMORY | SND_ASYNC | SND_NODEFAULT) != 0;
}

/* HTTPS through Windows itself, which trusts what Windows trusts. The requests under way are kept here, so
   that `wh_http_stop` can end them from another thread. */
#define HTTP_AT_ONCE 8
static SRWLOCK http_lock = SRWLOCK_INIT;
static HINTERNET http_now[HTTP_AT_ONCE];
static int http_stopped;

typedef struct { HINTERNET s, con, r; DWORD status; } http_t;

static void http_close(HINTERNET h) { if (h) WinHttpCloseHandle(h); }

static void http_end(http_t *h) {
    /* A request that is no longer in the list was closed by `wh_http_stop`. */
    AcquireSRWLockExclusive(&http_lock);
    for (int i = 0; h->r && i < HTTP_AT_ONCE; i++)
        if (http_now[i] == h->r) { http_now[i] = NULL; http_close(h->r); break; }
    ReleaseSRWLockExclusive(&http_lock);
    http_close(h->con);
    http_close(h->s);
}

/* Ends the requests under way and refuses all later ones. For when the program closes. */
void wh_http_stop(void) {
    AcquireSRWLockExclusive(&http_lock);
    http_stopped = 1;
    for (int i = 0; i < HTTP_AT_ONCE; i++) { http_close(http_now[i]); http_now[i] = NULL; }
    ReleaseSRWLockExclusive(&http_lock);
}

/* Sends the request and waits for the headers. `patience` is how long, in ms, the server may stay silent. */
static int http_begin(http_t *h, const wchar_t *verb, const uint8_t *url, size_t url_len, const uint8_t *agent,
                      size_t agent_len, const uint8_t *headers, size_t headers_len, int patience) {
    wchar_t a[256], host[256], more[1024], *u;
    URL_COMPONENTS c = { sizeof c };
    DWORD size = sizeof h->status, err;
    int ok = 0, slot = 0;
    memset(h, 0, sizeof *h);
    if (url_len >= 32768 || agent_len >= 256 || headers_len >= 1024) { SetLastError(ERROR_INVALID_PARAMETER); return 0; }
    if (!(u = HeapAlloc(GetProcessHeap(), 0, (url_len + 1) * sizeof *u))) { SetLastError(ERROR_OUTOFMEMORY); return 0; }
    to_wide(url, url_len, u, (int)url_len + 1);
    to_wide(agent, agent_len, a, 256);
    to_wide(headers, headers_len, more, 1024);
    c.lpszHostName = host;
    c.dwHostNameLength = 256;
    c.dwUrlPathLength = (DWORD)-1;
    if (!WinHttpCrackUrl(u, 0, 0, &c)) goto done;
    if (!(h->s = WinHttpOpen(a, WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, NULL, NULL, 0))) goto done;
    WinHttpSetTimeouts(h->s, 15000, 15000, 15000, patience);
    if (!(h->con = WinHttpConnect(h->s, host, c.nPort, 0))) goto done;
    AcquireSRWLockExclusive(&http_lock);
    while (slot < HTTP_AT_ONCE && http_now[slot]) slot++;
    if (http_stopped) SetLastError(ERROR_CANCELLED);
    else if (slot == HTTP_AT_ONCE) SetLastError(ERROR_BUSY);
    else http_now[slot] = h->r = WinHttpOpenRequest(h->con, verb, c.lpszUrlPath, NULL, NULL, NULL,
                                              c.nScheme == INTERNET_SCHEME_HTTPS ? WINHTTP_FLAG_SECURE : 0);
    err = GetLastError();
    ReleaseSRWLockExclusive(&http_lock);
    SetLastError(err);
    if (!h->r) goto done;
    ok = WinHttpSendRequest(h->r, headers_len ? more : NULL, headers_len ? (DWORD)-1 : 0, NULL, 0, 0, 0)
      && WinHttpReceiveResponse(h->r, NULL)
      && WinHttpQueryHeaders(h->r, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, NULL, &h->status, &size, NULL);
done:
    err = GetLastError();
    HeapFree(GetProcessHeap(), 0, u);
    SetLastError(err);
    return ok;
}

/* The file's length in the answer's headers, or -1 when they do not say. */
static int64_t http_length(http_t *h) {
    wchar_t t[32];
    DWORD size = sizeof t;
    return WinHttpQueryHeaders(h->r, WINHTTP_QUERY_CONTENT_LENGTH, NULL, t, &size, NULL) ? _wtoi64(t) : -1;
}

/* Whatever a request that was ended by `wh_http_stop` complains of, being stopped is the reason. */
static int64_t http_error(void) {
    int64_t e = GetLastError();
    AcquireSRWLockShared(&http_lock);
    if (http_stopped) e = ERROR_CANCELLED;
    ReleaseSRWLockShared(&http_lock);
    return e ? -e : -ERROR_GEN_FAILURE;
}

/* Returns the body length and fills `status`; a failure is minus the Windows error. A body longer than
   `cap` is an error, never cut off. `warning` gets the server's Warning header, ending in 0. */
int64_t wh_http_get(const uint8_t *url, size_t url_len, const uint8_t *agent, size_t agent_len, const uint8_t *headers,
                    size_t headers_len, uint8_t *out, size_t cap, uint8_t *warning, size_t warning_cap, int32_t *status) {
    http_t h;
    size_t total = 0;
    int64_t result;
    wchar_t w[512];
    DWORD size = sizeof w;
    *status = 0;
    if (warning_cap) warning[0] = 0;
    if (!http_begin(&h, L"GET", url, url_len, agent, agent_len, headers, headers_len, 30000)) goto failed;
    *status = (int32_t)h.status;
    if (warning_cap && WinHttpQueryHeaders(h.r, WINHTTP_QUERY_WARNING, NULL, w, &size, NULL)
        && to_utf8(w, warning, warning_cap) >= (int32_t)warning_cap) warning[0] = 0;
    for (;;) {
        DWORD got = 0;
        uint8_t spare;
        BOOL full = total == cap;
        if (!WinHttpReadData(h.r, full ? &spare : out + total, full ? 1 : (DWORD)min(cap - total, 65536), &got)) goto failed;
        if (!got) break;
        if (full) { SetLastError(ERROR_INSUFFICIENT_BUFFER); goto failed; }
        total += got;
    }
    result = (int64_t)total;
    goto done;
failed:
    result = http_error();
done:
    http_end(&h);
    return result;
}

/* How long a file is, without fetching it: 0 when the server does not say. */
int64_t wh_http_length(const uint8_t *url, size_t url_len, const uint8_t *agent, size_t agent_len, int32_t *status) {
    http_t h;
    int64_t result = 0;
    *status = 0;
    if (http_begin(&h, L"HEAD", url, url_len, agent, agent_len, NULL, 0, 30000)) {
        *status = (int32_t)h.status;
        result = http_length(&h);
        if (result < 0) result = 0;
    } else result = http_error();
    http_end(&h);
    return result;
}

/* Fetches a file to `path`, giving up after a minute without a single byte. A shorter file than the server
   promised is a failure. Nothing is written when the answer is not 200. */
int64_t wh_http_save(const uint8_t *url, size_t url_len, const uint8_t *agent, size_t agent_len,
                     const uint8_t *path, size_t path_len, int32_t *status) {
    const DWORD piece_size = 65536;
    uint8_t *piece = HeapAlloc(GetProcessHeap(), 0, piece_size);
    http_t h;
    wchar_t p[1024];
    HANDLE f = INVALID_HANDLE_VALUE;
    int64_t total = 0, promised;
    *status = 0;
    if (!piece) return -ERROR_OUTOFMEMORY;
    if (!http_begin(&h, L"GET", url, url_len, agent, agent_len, NULL, 0, 60000)) goto failed;
    *status = (int32_t)h.status;
    if (h.status != 200) goto done;
    promised = http_length(&h);
    if (!to_wide(path, path_len, p, 1024)) { SetLastError(ERROR_INVALID_PARAMETER); goto failed; }
    f = CreateFileW(p, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (f == INVALID_HANDLE_VALUE) goto failed;
    for (;;) {
        DWORD got = 0, put = 0;
        if (!WinHttpReadData(h.r, piece, piece_size, &got)) goto failed;
        if (!got) break;
        if (!WriteFile(f, piece, got, &put, NULL) || put != got) goto failed;
        total += got;
    }
    if (promised >= 0 && total != promised) { SetLastError(ERROR_HANDLE_EOF); goto failed; }
    goto done;
failed:
    total = http_error();
done:
    if (f != INVALID_HANDLE_VALUE) CloseHandle(f);
    http_end(&h);
    HeapFree(GetProcessHeap(), 0, piece);
    return total;
}
