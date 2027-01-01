// Windows x86 ASI. Let the system IME window own composition and candidates.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <commctrl.h>
#include <imm.h>
#include <cwchar>

namespace {
constexpr wchar_t statusKey[] = L"TS3ImeFix.Status";
enum Status : ULONG_PTR { Attached = 1, Composition = 2, Candidates = 4, Commit = 8 };

// Expose only first-seen event types on the game window for local diagnostics.
void Mark(HWND window, Status eventType)
{
    const auto flags = reinterpret_cast<ULONG_PTR>(GetPropW(window, statusKey));
    if (!(flags & eventType))
        SetPropW(window, statusKey, reinterpret_cast<HANDLE>(flags | eventType));
}

LRESULT CALLBACK ImeProc(HWND window, UINT message, WPARAM w, LPARAM l,
                         UINT_PTR id, DWORD_PTR)
{
    switch (message) {
    case WM_IME_SETCONTEXT:
        if (w) l |= ISC_SHOWUIALL;
        return DefWindowProcW(window, message, w, l);
    case WM_IME_STARTCOMPOSITION:
    case WM_IME_COMPOSITION:
        Mark(window, Composition);
        return DefWindowProcW(window, message, w, l);
    case WM_IME_NOTIFY:
        if (w == IMN_OPENCANDIDATE || w == IMN_CHANGECANDIDATE)
            Mark(window, Candidates);
        return DefWindowProcW(window, message, w, l);
    case WM_IME_ENDCOMPOSITION:
    case WM_IME_COMPOSITIONFULL:
    case WM_IME_REQUEST:
    case WM_IME_SELECT:
        return DefWindowProcW(window, message, w, l);
    case WM_IME_CHAR:
        // Unicode only. Give the existing input chain a single committed unit.
        // Never also extract GCS_RESULTSTR or replay the key that chose it.
        Mark(window, Commit);
        return DefSubclassProc(window, WM_CHAR, w, l);
    case WM_NCDESTROY:
        RemovePropW(window, statusKey);
        RemoveWindowSubclass(window, ImeProc, id);
        break;
    }
    return DefSubclassProc(window, message, w, l);
}

bool GameProcess()
{
    wchar_t path[MAX_PATH];
    const DWORD size = GetModuleFileNameW(nullptr, path, MAX_PATH);
    if (!size || size >= MAX_PATH) return false;
    const wchar_t* name = wcsrchr(path, L'\\');
    return name && (!_wcsicmp(name + 1, L"TS3W.exe") || !_wcsicmp(name + 1, L"TS3.exe"));
}

struct GameWindow {
    HWND handle = nullptr;
    LONG area = 0;
};

BOOL CALLBACK FindGameWindow(HWND window, LPARAM data)
{
    DWORD pid = 0;
    GetWindowThreadProcessId(window, &pid);
    if (pid != GetCurrentProcessId() || !IsWindowVisible(window) ||
        !IsWindowUnicode(window) || GetWindow(window, GW_OWNER) ||
        (GetWindowLongW(window, GWL_EXSTYLE) & WS_EX_TOOLWINDOW))
        return TRUE;

    RECT client{};
    if (!GetClientRect(window, &client) || client.right < 640 || client.bottom < 400)
        return TRUE;
    auto& best = *reinterpret_cast<GameWindow*>(data);
    const LONG area = client.right * client.bottom;
    if (area > best.area) best = {window, area};
    return TRUE;
}

// SetWindowSubclass must run on the window's own thread. The temporary
// callback is restricted to that one TS3 thread and our private startup ping.
constexpr WPARAM startupTag = 0x53494D33;
LRESULT CALLBACK OnStartup(int code, WPARAM w, LPARAM l)
{
    if (code == HC_ACTION) {
        const auto& msg = *reinterpret_cast<const CWPSTRUCT*>(l);
        if (msg.message == WM_NULL && msg.wParam == startupTag &&
            msg.lParam == reinterpret_cast<LPARAM>(&OnStartup) &&
            IsWindowUnicode(msg.hwnd) && !GetPropW(msg.hwnd, statusKey) &&
            SetWindowSubclass(msg.hwnd, ImeProc, 1, 0)) {
            Mark(msg.hwnd, Attached);
            // ASI loaders may start after the game has already taken focus.
            if (GetFocus() == msg.hwnd)
                DefWindowProcW(msg.hwnd, WM_IME_SETCONTEXT, TRUE, ISC_SHOWUIALL);
        }
    }
    return CallNextHookEx(nullptr, code, w, l);
}

DWORD WINAPI Attach(void*)
{
    if (!GameProcess()) return 0;
    HMODULE module = nullptr;
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                           GET_MODULE_HANDLE_EX_FLAG_PIN,
                           reinterpret_cast<LPCWSTR>(&OnStartup), &module))
        return 0;

    // Loaders can also start before the canvas exists. Bound startup work.
    int pings = 0;
    for (int attempt = 0; attempt < 120; ++attempt) {
        GameWindow game;
        EnumWindows(FindGameWindow, reinterpret_cast<LPARAM>(&game));
        if (game.handle) {
            DWORD pid = 0;
            DWORD thread = GetWindowThreadProcessId(game.handle, &pid);
            if (!thread || pid != GetCurrentProcessId()) continue;
            if (GetPropW(game.handle, statusKey)) return 0;
            HHOOK init = SetWindowsHookExW(WH_CALLWNDPROC, OnStartup, nullptr, thread);
            if (!init) return 0;
            // The UI thread can still be loading a world. Retry only a timeout.
            const auto sent = SendMessageTimeoutW(game.handle, WM_NULL, startupTag,
                reinterpret_cast<LPARAM>(&OnStartup), SMTO_BLOCK, 3000, nullptr);
            UnhookWindowsHookEx(init);
            if (sent || GetPropW(game.handle, statusKey) || ++pings >= 3) return 0;
        }
        Sleep(500);
    }
    return 0;
}
}

BOOL WINAPI DllMain(HINSTANCE, DWORD reason, LPVOID)
{
    if (reason == DLL_PROCESS_ATTACH) {
        HANDLE worker = CreateThread(nullptr, 0, Attach, nullptr, 0, nullptr);
        if (worker) CloseHandle(worker);
    }
    return TRUE;
}
