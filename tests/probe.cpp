#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <commctrl.h>
#include <imm.h>
#include <cassert>
#include <cstdio>
#include <string>

namespace {
std::wstring text;
int imeEvents = 0;
int keyEvents = 0;
int priorLayerChars = 0;
WNDPROC nextProc = nullptr;

LRESULT CALLBACK Overlay(HWND hwnd, UINT msg, WPARAM w, LPARAM l)
{
    return CallWindowProcW(nextProc, hwnd, msg, w, l);
}

void InstallOverlay(HWND canvas)
{
    nextProc = reinterpret_cast<WNDPROC>(SetWindowLongPtrW(
        canvas, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(&Overlay)));
    assert(nextProc);
}

LRESULT CALLBACK WindowProc(HWND hwnd, UINT msg, WPARAM w, LPARAM l)
{
    switch (msg) {
    case WM_IME_STARTCOMPOSITION:
    case WM_IME_COMPOSITION:
    case WM_IME_ENDCOMPOSITION:
    case WM_IME_NOTIFY:
    case WM_IME_CHAR:
        ++imeEvents;
        return 0;
    case WM_CHAR:
        text.push_back(static_cast<wchar_t>(w));
        return 0;
    case WM_KEYDOWN:
    case WM_KEYUP:
        ++keyEvents;
        return 0;
    }
    return DefWindowProcW(hwnd, msg, w, l);
}

LRESULT CALLBACK PriorLayer(HWND hwnd, UINT msg, WPARAM w, LPARAM l, UINT_PTR, DWORD_PTR)
{
    if (msg == WM_CHAR) ++priorLayerChars;
    return DefSubclassProc(hwnd, msg, w, l);
}

ULONG_PTR Status(HWND hwnd)
{
    return reinterpret_cast<ULONG_PTR>(GetPropW(hwnd, L"TS3ImeFix.Status"));
}

void Pump(DWORD ms)
{
    const ULONGLONG until = GetTickCount64() + ms;
    while (GetTickCount64() < until) {
        MSG m{};
        while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) {
            TranslateMessage(&m);
            DispatchMessageW(&m);
        }
        Sleep(5);
    }
}
}

int wmain(int argc, wchar_t**)
{
    SetErrorMode(SEM_NOGPFAULTERRORBOX);
    WNDCLASSW cls{};
    cls.hInstance = GetModuleHandleW(nullptr);
    cls.lpszClassName = L"TS3ImeFixProbe";
    cls.lpfnWndProc = WindowProc;
    assert(RegisterClassW(&cls));
    HWND tool = CreateWindowExW(WS_EX_TOOLWINDOW, cls.lpszClassName, L"", WS_POPUP,
        -20000, -20000, 1200, 900, nullptr, nullptr, cls.hInstance, nullptr);
    assert(tool);
    ShowWindow(tool, SW_SHOWNOACTIVATE);
    const bool lateLoad = argc > 2;
    if (!lateLoad) {
        assert(LoadLibraryW(L".\\TS3ImeFix.asi"));
        Pump(120);
    }
    HWND canvas = CreateWindowExW(0, cls.lpszClassName, L"", WS_POPUP,
        -20000, -20000, 800, 600, nullptr, nullptr, cls.hInstance, nullptr);
    assert(canvas);
    assert(SetWindowSubclass(canvas, PriorLayer, 10, 0));
    ShowWindow(canvas, SW_SHOWNOACTIVATE);
    if (lateLoad) {
        InstallOverlay(canvas);
        assert(LoadLibraryW(L".\\TS3ImeFix.asi"));
    }
    for (int i = 0; i < 40 && !Status(canvas); ++i) Pump(50);
    assert(!Status(tool));
    if (argc == 1) {
        assert(!Status(canvas));
        puts("Non-game host ignored");
    } else {
        assert(Status(canvas) & 1);
        if (!lateLoad) InstallOverlay(canvas);
        imeEvents = 0;
        SendMessageW(canvas, WM_IME_STARTCOMPOSITION, 0, 0);
        SendMessageW(canvas, WM_IME_COMPOSITION, 0, 0);
        SendMessageW(canvas, WM_IME_NOTIFY, IMN_OPENCANDIDATE, 1);
        SendMessageW(canvas, WM_IME_NOTIFY, IMN_CHANGECANDIDATE, 1);
        SendMessageW(canvas, WM_IME_NOTIFY, IMN_CLOSECANDIDATE, 1);
        SendMessageW(canvas, WM_IME_ENDCOMPOSITION, 0, 0);
        Pump(30);
        assert((Status(canvas) & 7) == 7 && text.empty() && imeEvents == 0);
        SendMessageW(canvas, WM_KEYDOWN, VK_LEFT, 1);
        SendMessageW(canvas, WM_KEYUP, VK_LEFT, 1);
        SendMessageW(canvas, WM_CHAR, L'A', 1);
        const std::wstring committed = L"中文简繁體。こんにちは世界、カタカナ";
        for (wchar_t ch : committed) SendMessageW(canvas, WM_IME_CHAR, ch, 1);
        Pump(30);
        assert(text == L"A" + committed && imeEvents == 0);
        assert(keyEvents == 2 && priorLayerChars == static_cast<int>(text.size()));
        assert(Status(canvas) == 15);
        puts(lateLoad ? "Overlay before plugin passed" : "Overlay after plugin passed");
        puts("Tool exclusion, IME routing, cancellation, Unicode commits and prior layer passed");
    }
    DestroyWindow(canvas);
    DestroyWindow(tool);
    return 0;
}
