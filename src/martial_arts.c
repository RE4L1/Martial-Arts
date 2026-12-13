/*
 * Martial Arts - restores Mirror's Edge (2009, PC) achievements, offline and local.
 *
 * Built as dinput8.dll. Drop it next to MirrorsEdge.exe (the Binaries folder).
 *
 *  1. DirectInput proxy: every dinput8 export is forwarded to the real system
 *     dinput8.dll, so input behaves exactly as before.
 *  2. Hook: the game still decides when an achievement is earned and calls the
 *     native UTpAchievementManager::execGrantAward, which hands the award to
 *     EA's long-dead online service. Inside it, at RVA 0xD96CF5:
 *         push ebp      ; ebp -> FAchBind { int Id; FString AchCode; int XboxId; int TrophyId; }
 *         mov  ecx, edi ; this = achievement manager
 *         call eax      ; this->GrantAward(&Award)   (vtable + 0x11C)
 *     Those 5 bytes become a call to GrantAwardStub, which records the award and
 *     then runs the very same three instructions. The bytes are verified first;
 *     on any other exe nothing is patched.
 *  3. Local record: every award is appended to
 *         Documents\EA Games\Mirror's Edge\TdGame\LocalAchievements.txt
 *  4. Popups: a "You've earned a trophy." popup with a chime, a
 *     platinum popup when all are earned, and a list window on Ctrl+Alt+M.
 *
 * Optional settings: MartialArts.ini next to the DLL (see README).
 */
#define WIN32_LEAN_AND_MEAN
#define _CRT_SECURE_NO_WARNINGS
#include <windows.h>
#include <mmsystem.h>
#include <shlobj.h>
#include <wchar.h>
#include <math.h>
#include <stdlib.h>
#include "achievements_table.h"

#define MA_VERSION L"1.1.0"

/* ======================================================================
 * dinput8 forwarding
 * ==================================================================== */
static HMODULE g_real;
static FARPROC p_DirectInput8Create, p_DllCanUnloadNow, p_DllGetClassObject,
               p_DllRegisterServer, p_DllUnregisterServer, p_GetdfDIJoystick;

static void load_real(void)
{
    wchar_t path[MAX_PATH];
    if (g_real) return;
    GetSystemDirectoryW(path, MAX_PATH);            /* SysWOW64 for a 32-bit process */
    wcscat_s(path, MAX_PATH, L"\\dinput8.dll");
    g_real = LoadLibraryW(path);
    if (!g_real) return;
    p_DirectInput8Create  = GetProcAddress(g_real, "DirectInput8Create");
    p_DllCanUnloadNow     = GetProcAddress(g_real, "DllCanUnloadNow");
    p_DllGetClassObject   = GetProcAddress(g_real, "DllGetClassObject");
    p_DllRegisterServer   = GetProcAddress(g_real, "DllRegisterServer");
    p_DllUnregisterServer = GetProcAddress(g_real, "DllUnregisterServer");
    p_GetdfDIJoystick     = GetProcAddress(g_real, "GetdfDIJoystick");
}

typedef HRESULT (WINAPI *DI8Create_t)(HINSTANCE, DWORD, REFIID, LPVOID *, LPUNKNOWN);
HRESULT WINAPI Proxy_DirectInput8Create(HINSTANCE h, DWORD v, REFIID r, LPVOID *o, LPUNKNOWN u)
{
    load_real();
    return p_DirectInput8Create ? ((DI8Create_t)p_DirectInput8Create)(h, v, r, o, u) : E_FAIL;
}
HRESULT WINAPI Proxy_DllCanUnloadNow(void)
{ load_real(); return p_DllCanUnloadNow ? ((HRESULT (WINAPI *)(void))p_DllCanUnloadNow)() : S_FALSE; }
HRESULT WINAPI Proxy_DllGetClassObject(REFCLSID c, REFIID r, LPVOID *o)
{ load_real(); return p_DllGetClassObject ? ((HRESULT (WINAPI *)(REFCLSID, REFIID, LPVOID *))p_DllGetClassObject)(c, r, o) : E_FAIL; }
HRESULT WINAPI Proxy_DllRegisterServer(void)
{ load_real(); return p_DllRegisterServer ? ((HRESULT (WINAPI *)(void))p_DllRegisterServer)() : E_FAIL; }
HRESULT WINAPI Proxy_DllUnregisterServer(void)
{ load_real(); return p_DllUnregisterServer ? ((HRESULT (WINAPI *)(void))p_DllUnregisterServer)() : E_FAIL; }
void *WINAPI Proxy_GetdfDIJoystick(void)
{ load_real(); return p_GetdfDIJoystick ? ((void *(WINAPI *)(void))p_GetdfDIJoystick)() : NULL; }

/* ======================================================================
 * state, settings, local record
 * ==================================================================== */
typedef struct { int Id; wchar_t *Data; int Num; int Max; int XboxId; int TrophyId; } FAchBind;

static HMODULE g_self;
static wchar_t g_file[MAX_PATH];          /* LocalAchievements.txt */
static wchar_t g_dir[MAX_PATH];           /* folder of this DLL     */
static CRITICAL_SECTION g_lock;
static volatile LONG g_unlocked[64];      /* indexed by achievement id */
static int g_opt_popups = 1, g_opt_sound = 1, g_opt_hotkey = 1, g_opt_x = 32, g_opt_y = 32, g_opt_seconds = 5;
static char g_status[160] = "starting";
static DWORD g_ui_tid;
static HANDLE g_ui_ready;

#define WM_ME_AWARD   (WM_APP + 1)        /* wParam = achievement id */
#define WM_ME_INFO    (WM_APP + 2)
#define ID_INFO       (-1)
#define ID_PLATINUM   (-2)

static const Achievement *find_ach(int id)
{
    int i;
    for (i = 0; i < ACH_COUNT; i++) if (ACH_TABLE[i].id == id) return &ACH_TABLE[i];
    return NULL;
}

static int unlocked_count(void)
{
    int i, n = 0;
    for (i = 0; i < ACH_COUNT; i++) if (g_unlocked[ACH_TABLE[i].id]) n++;
    return n;
}

static void init_paths(void)
{
    wchar_t docs[MAX_PATH], ini[MAX_PATH], *slash;
    GetModuleFileNameW(g_self, g_dir, MAX_PATH);
    slash = wcsrchr(g_dir, L'\\');
    if (slash) *slash = 0;

    swprintf_s(ini, MAX_PATH, L"%s\\MartialArts.ini", g_dir);
    g_opt_popups  = GetPrivateProfileIntW(L"Popups", L"Enabled", 1, ini);
    g_opt_sound   = GetPrivateProfileIntW(L"Popups", L"Sound", 1, ini);
    g_opt_seconds = GetPrivateProfileIntW(L"Popups", L"Seconds", 5, ini);
    g_opt_x       = GetPrivateProfileIntW(L"Popups", L"X", 32, ini);
    g_opt_y       = GetPrivateProfileIntW(L"Popups", L"Y", 32, ini);
    g_opt_hotkey  = GetPrivateProfileIntW(L"List", L"Hotkey", 1, ini);
    if (g_opt_seconds < 1) g_opt_seconds = 1;

    if (GetEnvironmentVariableW(L"ME_LOCALACH_FILE", g_file, MAX_PATH)) return;   /* test override */
    if (SHGetFolderPathW(NULL, CSIDL_PERSONAL, NULL, 0, docs) != S_OK) return;
    swprintf_s(g_file, MAX_PATH, L"%s\\EA Games\\Mirror's Edge\\TdGame\\LocalAchievements.txt", docs);
}

static void append_line(const char *line, int len)
{
    HANDLE f;
    DWORD w;
    if (!g_file[0]) return;
    f = CreateFileW(g_file, FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (f == INVALID_HANDLE_VALUE) return;
    WriteFile(f, line, (DWORD)len, &w, NULL);
    CloseHandle(f);
}

static void log_status(const char *msg)
{
    char line[200];
    int n;
    lstrcpynA(g_status, msg, sizeof g_status);
    n = wsprintfA(line, "#\t%s\r\n", msg);
    append_line(line, n);
}

/* read earlier unlocks: lines "date<TAB>id<TAB>code..."; '#' lines are status */
static void load_unlocked(void)
{
    HANDLE f;
    DWORD size, got;
    char *buf, *p, *tab;
    if (!g_file[0]) return;
    f = CreateFileW(g_file, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    if (f == INVALID_HANDLE_VALUE) return;
    size = GetFileSize(f, NULL);
    buf = (char *)HeapAlloc(GetProcessHeap(), 0, size + 1);
    if (buf && ReadFile(f, buf, size, &got, NULL)) {
        buf[got] = 0;
        for (p = buf; *p; ) {
            char *eol = strchr(p, '\n');
            if (eol) *eol = 0;
            if (*p != '#' && (tab = strchr(p, '\t')) != NULL) {
                int id = atoi(tab + 1);
                if (id > 0 && id < 64) g_unlocked[id] = 1;
            }
            if (!eol) break;
            p = eol + 1;
        }
    }
    if (buf) HeapFree(GetProcessHeap(), 0, buf);
    CloseHandle(f);
}

/* Called from the stub, on the game thread, with the award being granted. */
void __cdecl RecordAward(FAchBind *a)
{
    char line[256], code[96] = "";
    SYSTEMTIME t;
    int i, n, id;
    __try {
        if (a->Data && a->Num > 1)
            for (i = 0; i < a->Num - 1 && i < 95 && a->Data[i]; i++)
                code[i] = (char)(a->Data[i] < 128 ? a->Data[i] : '?');
        GetLocalTime(&t);
        n = wsprintfA(line, "%04d-%02d-%02d %02d:%02d:%02d\t%d\t%s\t%d\t%d\r\n",
                      t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond, a->Id, code, a->XboxId, a->TrophyId);
        EnterCriticalSection(&g_lock);
        append_line(line, n);
        LeaveCriticalSection(&g_lock);
        id = a->Id;
        if (id > 0 && id < 64 && InterlockedExchange(&g_unlocked[id], 1) == 0 && g_ui_tid) {
            PostThreadMessageW(g_ui_tid, WM_ME_AWARD, (WPARAM)id, 0);
            if (unlocked_count() == ACH_COUNT)
                PostThreadMessageW(g_ui_tid, WM_ME_AWARD, (WPARAM)ID_PLATINUM, 0);
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }
}

/* Replaces: push ebp / mov ecx, edi / call eax  (entered through a 5-byte call). */
__declspec(naked) void GrantAwardStub(void)
{
    __asm {
        pushad
        pushfd
        push ebp
        call RecordAward
        add  esp, 4
        popfd
        popad
        push ebp
        mov  ecx, edi
        call eax
        ret
    }
}

/* ======================================================================
 * sound
 * ==================================================================== */
static BYTE *g_chime;

static void build_chime(void)
{
    const int rate = 44100, n = (int)(44100 * 1.1);
    const double starts[2] = { 0.0, 0.11 }, freqs[2] = { 1174.66, 1567.98 };   /* D6, G6 */
    DWORD data = (DWORD)n * 2, *d32;
    short *pcm;
    int i, k;
    g_chime = (BYTE *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, 44 + data);
    if (!g_chime) return;
    memcpy(g_chime, "RIFF", 4); d32 = (DWORD *)(g_chime + 4); *d32 = 36 + data;
    memcpy(g_chime + 8, "WAVEfmt ", 8);
    *(DWORD *)(g_chime + 16) = 16; *(WORD *)(g_chime + 20) = 1; *(WORD *)(g_chime + 22) = 1;
    *(DWORD *)(g_chime + 24) = rate; *(DWORD *)(g_chime + 28) = rate * 2;
    *(WORD *)(g_chime + 32) = 2; *(WORD *)(g_chime + 34) = 16;
    memcpy(g_chime + 36, "data", 4); *(DWORD *)(g_chime + 40) = data;
    pcm = (short *)(g_chime + 44);
    for (i = 0; i < n; i++) {
        double t = (double)i / rate, v = 0;
        for (k = 0; k < 2; k++) {
            if (t >= starts[k]) {
                double dt = t - starts[k], f = freqs[k];
                double env = exp(-dt * 5.5) * (dt * 400 < 1 ? dt * 400 : 1);
                v += env * (sin(6.283185307 * f * dt) + 0.35 * sin(6.283185307 * f * 2.01 * dt) + 0.12 * sin(6.283185307 * f * 3.02 * dt));
            }
        }
        v *= 0.28;
        if (v > 1) v = 1; if (v < -1) v = -1;
        pcm[i] = (short)(v * 32767);
    }
}

static void play_chime(void)
{
    wchar_t custom[MAX_PATH];
    if (!g_opt_sound) return;
    swprintf_s(custom, MAX_PATH, L"%s\\trophy.wav", g_dir);
    if (GetFileAttributesW(custom) != INVALID_FILE_ATTRIBUTES)
        PlaySoundW(custom, NULL, SND_FILENAME | SND_ASYNC | SND_NODEFAULT);
    else if (g_chime)
        PlaySoundW((LPCWSTR)g_chime, NULL, SND_MEMORY | SND_ASYNC | SND_NODEFAULT);
}

/* ======================================================================
 * drawing helpers (GDI)
 * ==================================================================== */
static COLORREF grade_color(char g)
{
    switch (g) {
    case 'g': return RGB(0xf2, 0xc1, 0x4e);
    case 's': return RGB(0xc9, 0xce, 0xd6);
    case 'p': return RGB(0xbf, 0xe0, 0xf2);
    case 'i': return RGB(0x8f, 0xa3, 0xb8);
    default:  return RGB(0xc9, 0x85, 0x52);
    }
}

static COLORREF shade(COLORREF c, double f)
{
    int r = (int)(GetRValue(c) * f), g = (int)(GetGValue(c) * f), b = (int)(GetBValue(c) * f);
    return RGB(r > 255 ? 255 : r, g > 255 ? 255 : g, b > 255 ? 255 : b);
}

static void fill_round(HDC dc, int x1, int y1, int x2, int y2, int r, COLORREF fill, COLORREF edge)
{
    HBRUSH b = CreateSolidBrush(fill);
    HPEN p = CreatePen(PS_SOLID, 1, edge);
    HGDIOBJ ob = SelectObject(dc, b), op = SelectObject(dc, p);
    RoundRect(dc, x1, y1, x2, y2, r, r);
    SelectObject(dc, ob); SelectObject(dc, op);
    DeleteObject(b); DeleteObject(p);
}

static void draw_cup(HDC dc, int cx, int cy, int s, COLORREF col)
{
    double u = s / 10.0;
    COLORREF dark = shade(col, 0.62);
    int pw = (int)(u * 0.9 + 0.5);
    HPEN pen = CreatePen(PS_SOLID, pw < 1 ? 1 : pw, dark), thin = CreatePen(PS_SOLID, 1, dark);
    HBRUSH fill = CreateSolidBrush(col), dk = CreateSolidBrush(dark);
    HGDIOBJ op = SelectObject(dc, pen), ob = SelectObject(dc, GetStockObject(NULL_BRUSH));
    POINT bowl[6];
    Ellipse(dc, (int)(cx - 5.2 * u), (int)(cy - 4.2 * u), (int)(cx - 1.6 * u), (int)(cy - 0.2 * u));
    Ellipse(dc, (int)(cx + 1.6 * u), (int)(cy - 4.2 * u), (int)(cx + 5.2 * u), (int)(cy - 0.2 * u));
    SelectObject(dc, thin); SelectObject(dc, fill);
    bowl[0].x = (int)(cx - 3.6 * u); bowl[0].y = (int)(cy - 5 * u);
    bowl[1].x = (int)(cx + 3.6 * u); bowl[1].y = (int)(cy - 5 * u);
    bowl[2].x = (int)(cx + 3.1 * u); bowl[2].y = (int)(cy - 1.2 * u);
    bowl[3].x = (int)(cx + 1.2 * u); bowl[3].y = (int)(cy + 1.2 * u);
    bowl[4].x = (int)(cx - 1.2 * u); bowl[4].y = (int)(cy + 1.2 * u);
    bowl[5].x = (int)(cx - 3.1 * u); bowl[5].y = (int)(cy - 1.2 * u);
    Polygon(dc, bowl, 6);
    SelectObject(dc, dk);
    Rectangle(dc, (int)(cx - 0.6 * u), (int)(cy + 1.2 * u), (int)(cx + 0.6 * u) + 1, (int)(cy + 3 * u));
    SelectObject(dc, fill);
    Rectangle(dc, (int)(cx - 2.6 * u), (int)(cy + 3 * u), (int)(cx + 2.6 * u), (int)(cy + 4.6 * u));
    SelectObject(dc, op); SelectObject(dc, ob);
    DeleteObject(pen); DeleteObject(thin); DeleteObject(fill); DeleteObject(dk);
}

static HFONT make_font(int px, int weight)
{
    return CreateFontW(-px, 0, 0, 0, weight, 0, 0, 0, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                       CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Segoe UI");
}

static void text_at(HDC dc, const wchar_t *s, int x, int y, int w, int h, HFONT f, COLORREF c)
{
    RECT r = { x, y, x + w, y + h };
    HGDIOBJ of = SelectObject(dc, f);
    SetTextColor(dc, c); SetBkMode(dc, TRANSPARENT);
    DrawTextW(dc, s, -1, &r, DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS | DT_NOPREFIX);
    SelectObject(dc, of);
}

/* ======================================================================
 * popup
 * ==================================================================== */
#define POP_W 420
#define POP_H 84
static HWND g_pop;
static int g_queue[128], g_qhead, g_qtail;
static int g_pop_id, g_pop_frame;
static HFONT g_f10, g_f12b, g_f14b, g_f9;

static void show_next_popup(void);

static void popup_paint(HDC dc)
{
    const Achievement *a = g_pop_id > 0 ? find_ach(g_pop_id) : NULL;
    char grade = g_pop_id == ID_PLATINUM ? 'p' : g_pop_id == ID_INFO ? 'i' : (a ? a->grade : 'b');
    wchar_t l1[128], l2[160];
    RECT all = { 0, 0, POP_W, POP_H };
    HBRUSH bg = CreateSolidBrush(RGB(0x1c, 0x1c, 0x20));
    FillRect(dc, &all, bg);
    DeleteObject(bg);
    fill_round(dc, 2, 2, POP_W - 2, POP_H / 2 + 6, 24, RGB(0x23, 0x23, 0x28), RGB(0x23, 0x23, 0x28));
    fill_round(dc, 0, 0, POP_W, POP_H, 28, RGB(0x1c, 0x1c, 0x20), RGB(0x34, 0x34, 0x3a));
    fill_round(dc, 2, 2, POP_W - 2, POP_H / 2, 24, RGB(0x23, 0x23, 0x28), RGB(0x23, 0x23, 0x28));
    fill_round(dc, 12, 12, 72, 72, 16, RGB(0x2c, 0x2c, 0x33), RGB(0x3d, 0x3d, 0x45));
    draw_cup(dc, 42, 42, 44, grade_color(grade));
    if (g_pop_id == ID_INFO) {
        swprintf_s(l1, 128, L"Martial Arts v%s \x2014 trophies restored", MA_VERSION);
        swprintf_s(l2, 160, L"%d / %d earned  \x00B7  Ctrl+Alt+M for the list", unlocked_count(), ACH_COUNT);
        text_at(dc, l1, 88, 14, POP_W - 100, 24, g_f10, RGB(0xcf, 0xcf, 0xd4));
        text_at(dc, l2, 88, 42, POP_W - 100, 26, g_f10, RGB(0xff, 0xff, 0xff));
        return;
    }
    if (g_pop_id == ID_PLATINUM) swprintf_s(l2, 160, L"Mirror's Edge \x2014 Platinum");
    else swprintf_s(l2, 160, L"%s", a ? a->name : L"Trophy");
    text_at(dc, L"You've earned a trophy.", 88, 14, POP_W - 100, 24, g_f10, RGB(0xcf, 0xcf, 0xd4));
    draw_cup(dc, 96, 55, 14, grade_color(grade));
    text_at(dc, l2, 108, 42, POP_W - 120, 26, g_f12b, RGB(0xff, 0xff, 0xff));
}

static LRESULT CALLBACK popup_proc(HWND h, UINT m, WPARAM w, LPARAM l)
{
    switch (m) {
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(h, &ps);
        popup_paint(dc);
        EndPaint(h, &ps);
        return 0;
    }
    case WM_TIMER: {
        const int in = 12, hold = g_opt_seconds * 60, out = 12;
        int f = ++g_pop_frame, x;
        double p, e;
        BYTE alpha;
        if (f <= in) {
            p = (double)f / in; e = 1 - (1 - p) * (1 - p) * (1 - p);
            x = (int)(-POP_W + (g_opt_x + POP_W) * e); alpha = (BYTE)(e * 247);
        } else if (f <= in + hold) {
            x = g_opt_x; alpha = 247;
        } else if (f <= in + hold + out) {
            p = (double)(f - in - hold) / out; e = 1 - (1 - p) * (1 - p) * (1 - p);
            x = (int)(g_opt_x - (g_opt_x + POP_W) * e); alpha = (BYTE)((1 - e) * 247);
        } else {
            KillTimer(h, 1);
            DestroyWindow(h);
            g_pop = NULL;
            show_next_popup();
            return 0;
        }
        SetWindowPos(h, HWND_TOPMOST, x, g_opt_y, 0, 0, SWP_NOSIZE | SWP_NOACTIVATE);
        SetLayeredWindowAttributes(h, 0, alpha, LWA_ALPHA);
        return 0;
    }
    }
    return DefWindowProcW(h, m, w, l);
}

static void show_next_popup(void)
{
    if (g_pop || g_qhead == g_qtail) return;
    g_pop_id = g_queue[g_qhead];
    g_qhead = (g_qhead + 1) % 128;
    g_pop_frame = 0;
    g_pop = CreateWindowExW(WS_EX_LAYERED | WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE | WS_EX_TRANSPARENT,
                            L"MartialArtsPopup", L"", WS_POPUP, -POP_W, g_opt_y, POP_W, POP_H, NULL, NULL, g_self, NULL);
    if (!g_pop) return;
    SetWindowRgn(g_pop, CreateRoundRectRgn(0, 0, POP_W + 1, POP_H + 1, 28, 28), FALSE);
    SetLayeredWindowAttributes(g_pop, 0, 0, LWA_ALPHA);
    ShowWindow(g_pop, SW_SHOWNOACTIVATE);
    SetTimer(g_pop, 1, 16, NULL);
    if (g_pop_id != ID_INFO) play_chime();
}

static void queue_popup(int id)
{
    int next = (g_qtail + 1) % 128;
    if (!g_opt_popups || next == g_qhead) return;
    g_queue[g_qtail] = id;
    g_qtail = next;
    show_next_popup();
}

/* ======================================================================
 * list window (Ctrl+Alt+M)
 * ==================================================================== */
#define LIST_W 480
#define LIST_H 660
#define ROW_H 50
static HWND g_list;
static int g_scroll;

static void list_paint(HWND h, HDC out)
{
    RECT rc;
    HDC dc;
    HBITMAP bmp;
    HGDIOBJ old;
    HBRUSH bg;
    wchar_t s[160];
    int i, y, total = ACH_COUNT * ROW_H + 90, maxs;
    GetClientRect(h, &rc);
    maxs = total - rc.bottom; if (maxs < 0) maxs = 0;
    if (g_scroll > maxs) g_scroll = maxs;
    if (g_scroll < 0) g_scroll = 0;
    dc = CreateCompatibleDC(out);
    bmp = CreateCompatibleBitmap(out, rc.right, rc.bottom);
    old = SelectObject(dc, bmp);
    bg = CreateSolidBrush(RGB(0x11, 0x12, 0x14));
    FillRect(dc, &rc, bg);
    DeleteObject(bg);
    y = 10 - g_scroll;
    swprintf_s(s, 160, L"%d / %d trophies", unlocked_count(), ACH_COUNT);
    text_at(dc, s, 14, y, rc.right - 28, 30, g_f14b, RGB(0xe8, 0xe8, 0xec));
    {
        wchar_t st[200];
        MultiByteToWideChar(CP_ACP, 0, g_status, -1, st, 200);
        swprintf_s(s, 160, L"%s  \x00B7  Ctrl+Alt+M to hide", st);
    }
    text_at(dc, s, 14, y + 32, rc.right - 28, 20, g_f9, RGB(0x9a, 0x9c, 0xa5));
    y += 64;
    for (i = 0; i < ACH_COUNT; i++, y += ROW_H) {
        const Achievement *a = &ACH_TABLE[i];
        int on = g_unlocked[a->id] != 0;
        if (y + ROW_H < 0 || y > rc.bottom) continue;
        fill_round(dc, 10, y, rc.right - 10, y + ROW_H - 4, 10, RGB(0x1c, 0x1d, 0x21), RGB(0x1c, 0x1d, 0x21));
        draw_cup(dc, 34, y + ROW_H / 2 - 2, 22, on ? grade_color(a->grade) : RGB(0x4f, 0x51, 0x59));
        text_at(dc, a->name, 58, y + 4, rc.right - 76, 22, g_f12b, on ? RGB(0xf2, 0xf2, 0xf4) : RGB(0x9a, 0x9c, 0xa5));
        text_at(dc, a->desc, 58, y + 24, rc.right - 76, 18, g_f9, on ? RGB(0x9a, 0x9c, 0xa5) : RGB(0x4f, 0x51, 0x59));
    }
    BitBlt(out, 0, 0, rc.right, rc.bottom, dc, 0, 0, SRCCOPY);
    SelectObject(dc, old);
    DeleteObject(bmp);
    DeleteDC(dc);
}

static LRESULT CALLBACK list_proc(HWND h, UINT m, WPARAM w, LPARAM l)
{
    switch (m) {
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(h, &ps);
        list_paint(h, dc);
        EndPaint(h, &ps);
        return 0;
    }
    case WM_ERASEBKGND:
        return 1;
    case WM_MOUSEWHEEL:
        g_scroll -= GET_WHEEL_DELTA_WPARAM(w) / 120 * ROW_H;
        InvalidateRect(h, NULL, FALSE);
        return 0;
    case WM_KEYDOWN:
        if (w == VK_ESCAPE) ShowWindow(h, SW_HIDE);
        return 0;
    case WM_CLOSE:
        ShowWindow(h, SW_HIDE);
        return 0;
    }
    return DefWindowProcW(h, m, w, l);
}

static void toggle_list(void)
{
    if (!g_list) {
        RECT r = { 0, 0, LIST_W, LIST_H };
        AdjustWindowRectEx(&r, WS_CAPTION | WS_SYSMENU, FALSE, WS_EX_TOPMOST | WS_EX_TOOLWINDOW);
        g_list = CreateWindowExW(WS_EX_TOPMOST | WS_EX_TOOLWINDOW, L"MartialArtsList", L"Martial Arts \x2014 Mirror's Edge Trophies",
                                 WS_CAPTION | WS_SYSMENU, 40, 40, r.right - r.left, r.bottom - r.top, NULL, NULL, g_self, NULL);
    }
    if (!g_list) return;
    if (IsWindowVisible(g_list)) {
        ShowWindow(g_list, SW_HIDE);
    } else {
        InvalidateRect(g_list, NULL, FALSE);
        ShowWindow(g_list, SW_SHOW);
        SetForegroundWindow(g_list);
    }
}

/* ======================================================================
 * UI thread
 * ==================================================================== */
static DWORD WINAPI ui_thread(LPVOID unused)
{
    WNDCLASSW wc;
    MSG msg;
    (void)unused;
    PeekMessageW(&msg, NULL, WM_USER, WM_USER, PM_NOREMOVE);   /* create the queue */
    ZeroMemory(&wc, sizeof wc);
    wc.lpfnWndProc = popup_proc; wc.hInstance = g_self; wc.lpszClassName = L"MartialArtsPopup";
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    RegisterClassW(&wc);
    wc.lpfnWndProc = list_proc; wc.lpszClassName = L"MartialArtsList";
    RegisterClassW(&wc);
    g_f9 = make_font(12, FW_NORMAL);
    g_f10 = make_font(14, FW_NORMAL);
    g_f12b = make_font(16, FW_SEMIBOLD);
    g_f14b = make_font(19, FW_BOLD);
    build_chime();
    if (g_opt_hotkey) RegisterHotKey(NULL, 0x4D45, MOD_CONTROL | MOD_ALT, 'M');
    SetEvent(g_ui_ready);
    while (GetMessageW(&msg, NULL, 0, 0) > 0) {
        if (msg.hwnd == NULL) {
            if (msg.message == WM_ME_AWARD) {
                queue_popup((int)msg.wParam);
                if (g_list) InvalidateRect(g_list, NULL, FALSE);
                continue;
            }
            if (msg.message == WM_ME_INFO) { queue_popup(ID_INFO); continue; }
            if (msg.message == WM_HOTKEY) { toggle_list(); continue; }
        }
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return 0;
}

/* ======================================================================
 * patching
 * ==================================================================== */
#define RVA_EXEC_GRANTAWARD 0x00D96C30
#define RVA_CALLSITE        0x00D96CF5

static const BYTE kProlog[]   = { 0x6A, 0xFF, 0x68, 0xB8, 0x2A, 0x9D, 0x01, 0x64, 0xA1 };
static const BYTE kCallSite[] = { 0x55, 0x8B, 0xCF, 0xFF, 0xD0 };

static DWORD WINAPI patch_thread(LPVOID unused)
{
    BYTE *base = (BYTE *)GetModuleHandleW(NULL);
    BYTE *fn = base + RVA_EXEC_GRANTAWARD, *site = base + RVA_CALLSITE;
    DWORD old;
    int tries;
    (void)unused;
    load_unlocked();
    g_ui_ready = CreateEventW(NULL, TRUE, FALSE, NULL);
    CloseHandle(CreateThread(NULL, 0, ui_thread, NULL, 0, &g_ui_tid));
    WaitForSingleObject(g_ui_ready, 5000);
    /* Steam's DRM wrapper unpacks the game before running it: wait until the code is in place */
    for (tries = 0; tries < 600; tries++) {
        __try {
            if (memcmp(fn, kProlog, sizeof kProlog) == 0 && memcmp(site, kCallSite, sizeof kCallSite) == 0) {
                if (!VirtualProtect(site, 5, PAGE_EXECUTE_READWRITE, &old)) {
                    log_status("hook: VirtualProtect failed, nothing patched");
                    return 0;
                }
                site[0] = 0xE8;
                *(DWORD *)(site + 1) = (DWORD)((BYTE *)GrantAwardStub - (site + 5));
                VirtualProtect(site, 5, old, &old);
                FlushInstructionCache(GetCurrentProcess(), site, 5);
                log_status("hook: installed, achievements are recorded locally");
                PostThreadMessageW(g_ui_tid, WM_ME_INFO, 0, 0);
                return 0;
            }
            if (memcmp(site, "\xE8", 1) == 0 && memcmp(fn, kProlog, sizeof kProlog) == 0) {
                log_status("hook: call site already patched (another copy of this DLL?), skipping");
                return 0;
            }
        } __except (EXCEPTION_EXECUTE_HANDLER) {
        }
        Sleep(100);
    }
    log_status("hook: game code not recognised (unsupported exe version), nothing patched");
    return 0;
}

BOOL WINAPI DllMain(HINSTANCE h, DWORD reason, LPVOID r)
{
    (void)r;
    if (reason == DLL_PROCESS_ATTACH) {
        g_self = h;
        DisableThreadLibraryCalls(h);
        InitializeCriticalSection(&g_lock);
        init_paths();
        CloseHandle(CreateThread(NULL, 0, patch_thread, NULL, 0, NULL));
    }
    return TRUE;
}
