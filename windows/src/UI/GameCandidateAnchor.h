#pragma once

#include "CandidateUiLessPolicy.h"
#include "Key/CaretAnchorPolicy.h"
#include <Windows.h>
#include <imm.h>
#include <shellapi.h>

namespace CandidateUiLessPolicy
{
inline bool IsForegroundTextWindow(HWND window)
{
    return window && window == GetFocus() && window == GetForegroundWindow() &&
           GetWindowThreadProcessId(window, nullptr) == GetCurrentThreadId() && IsWindowUnicode(window);
}

inline bool IsGameTextWindow(HWND window)
{
    if (!IsForegroundTextWindow(window))
        return false;
    wchar_t name[32]{};
    return GetClassNameW(window, name, ARRAYSIZE(name)) && wcscmp(name, L"SDL_app") == 0;
}

inline bool IsSteamOverlayTextWindow(HWND window)
{
    // The overlay borrows the game's window, including in non-SDL games. An installed or
    // even loaded renderer does not mean the overlay is currently consuming keyboard input.
    constexpr auto renderer = sizeof(void *) == 8 ? L"GameOverlayRenderer64.dll" : L"GameOverlayRenderer.dll";
    HMODULE module = nullptr;
    if (!window || !GetModuleHandleExW(0, renderer, &module))
        return false;
    const auto ownsKeyboard =
        reinterpret_cast<BOOL(__cdecl *)()>(GetProcAddress(module, "SteamOverlayIsUsingKeyboard"));
    const bool active = ownsKeyboard && IsForegroundTextWindow(window) && ownsKeyboard();
    FreeLibrary(module);
    return active;
}

// Resolve only the host's already loaded SDL3 API, on its main thread. Other games
// and hosts without a published text area retain the Windows caret/IMM fallback.
inline void ReadSdlPlacement(HWND focus, Bounds bounds, std::optional<Point> &input, std::optional<Point> &mouse)
{
    const HMODULE sdl = GetModuleHandleW(L"SDL3.dll");
    if (!sdl || !IsGameTextWindow(focus))
        return;
    struct SdlRect
    {
        int x, y, w, h;
    };
    const auto isMain = reinterpret_cast<bool(__cdecl *)()>(GetProcAddress(sdl, "SDL_IsMainThread"));
    const auto keyboard = reinterpret_cast<void *(__cdecl *)()>(GetProcAddress(sdl, "SDL_GetKeyboardFocus"));
    const auto properties = reinterpret_cast<UINT(__cdecl *)(void *)>(GetProcAddress(sdl, "SDL_GetWindowProperties"));
    const auto pointer =
        reinterpret_cast<void *(__cdecl *)(UINT, const char *, void *)>(GetProcAddress(sdl, "SDL_GetPointerProperty"));
    const auto active = reinterpret_cast<bool(__cdecl *)(void *)>(GetProcAddress(sdl, "SDL_TextInputActive"));
    const auto windowSize =
        reinterpret_cast<bool(__cdecl *)(void *, int *, int *)>(GetProcAddress(sdl, "SDL_GetWindowSize"));
    const auto area =
        reinterpret_cast<bool(__cdecl *)(void *, SdlRect *, int *)>(GetProcAddress(sdl, "SDL_GetTextInputArea"));
    const auto mouseState =
        reinterpret_cast<UINT(__cdecl *)(float *, float *)>(GetProcAddress(sdl, "SDL_GetMouseState"));
    if (!isMain || !keyboard || !properties || !pointer || !active || !windowSize || !area || !isMain())
        return;
    void *window = keyboard();
    Point size{};
    if (!window || pointer(properties(window), "SDL.window.win32.hwnd", nullptr) != focus ||
        !windowSize(window, &size.x, &size.y) || size.x <= 0 || size.y <= 0)
        return;
    SdlRect rect{};
    int cursor = 0;
    if (active(window) && area(window, &rect, &cursor))
        input = SdlInputAnchor(bounds, size, {rect.x, rect.y}, {rect.w, rect.h}, cursor);
    if (mouseState)
    {
        float x = 0, y = 0;
        mouseState(&x, &y);
        if (x >= 0 && x < size.x && y >= 0 && y < size.y && (x > 0 || y > 0))
            mouse = SdlScreenPoint(bounds, size, {static_cast<int>(x), static_cast<int>(y)});
    }
}

// A game overlay can share its host's TSF text store. GetTextExt then describes the field behind the overlay.
inline std::optional<GamePlacement> ResolveGameAnchor(const GamePlacement *previous = nullptr)
{
    const HWND foreground = GetForegroundWindow();
    DWORD pid = 0;
    const DWORD thread = GetWindowThreadProcessId(foreground, &pid);
    if (!thread || pid != GetCurrentProcessId())
        return std::nullopt;

    QUERY_USER_NOTIFICATION_STATE state{};
    if (FAILED(SHQueryUserNotificationState(&state)) || state == QUNS_RUNNING_D3D_FULL_SCREEN ||
        state == QUNS_PRESENTATION_MODE)
        return std::nullopt;

    RECT client{};
    if (!GetClientRect(foreground, &client) || IsRectEmpty(&client))
        return std::nullopt;
    auto toScreen = [](HWND window, POINT &point) {
        return ClientToScreen(window, &point) && LogicalToPhysicalPointForPerMonitorDPI(window, &point);
    };
    // Convert pixels inside the client. The exclusive right/bottom edges may already be on another display.
    POINT start{client.left, client.top}, end{client.right - 1, client.bottom - 1};
    if (!toScreen(foreground, start) || !toScreen(foreground, end))
        return std::nullopt;

    const Bounds bounds{start.x, start.y, end.x + 1, end.y + 1};
    const UINT dpi = GetDpiForWindow(foreground);
    if (!dpi)
        return std::nullopt;
    std::optional<Point> caret, mouse, messagePoint;
    GUITHREADINFO info{sizeof(info)};
    if (!GetGUIThreadInfo(thread, &info))
        return std::nullopt;
    if (info.hwndCaret && info.hwndCaret == info.hwndFocus && GetAncestor(info.hwndCaret, GA_ROOT) == foreground &&
        IsWindowVisible(info.hwndCaret) &&
        IsUsableCaretExtent(info.rcCaret.left, info.rcCaret.top, info.rcCaret.right, info.rcCaret.bottom))
    {
        POINT top{info.rcCaret.left, info.rcCaret.top}, bottom{info.rcCaret.left, info.rcCaret.bottom};
        if (toScreen(info.hwndCaret, top) && (top.x != start.x || top.y != start.y) &&
            toScreen(info.hwndCaret, bottom) && bounds.Contains({bottom.x, bottom.y}))
            caret = Point{bottom.x, bottom.y};
    }

    const HWND focus = GetFocus();
    std::optional<Point> sdlInput, sdlMouse;
    if (focus && focus == info.hwndFocus)
        ReadSdlPlacement(focus, bounds, sdlInput, sdlMouse);

    POINT position{};
    if (GetPhysicalCursorPos(&position))
        mouse = Point{position.x, position.y};
    const DWORD packed = GetMessagePos();
    const POINTS snapshot = MAKEPOINTS(packed);
    POINT point{snapshot.x, snapshot.y};
    if (LogicalToPhysicalPointForPerMonitorDPI(foreground, &point))
        messagePoint = Point{point.x, point.y};

    CURSORINFO cursor{sizeof(cursor)};
    const int lineHeight = MulDiv(24, dpi, 96);
    const auto overlay = sdlMouse ? OverlayPointer(bounds, *sdlMouse, mouse, messagePoint, lineHeight) : std::nullopt;
    if (previous && previous->overlayPointer && (overlay || !previous->CanReplaceOverlay(sdlInput, sdlMouse, mouse)))
        return std::nullopt;
    if (overlay)
    {
        mouse = overlay;
        caret.reset();
    }
    else if (sdlInput)
        caret = sdlInput;
    const auto pointer = mouse && (mouse->x != start.x || mouse->y != start.y) ? mouse : messagePoint;
    const bool tracking = sdlMouse && mouse && Near(*sdlMouse, *mouse, 1);
    const bool pointing =
        (overlay || (!sdlInput && !tracking && GetCursorInfo(&cursor) && (cursor.flags & CURSOR_SHOWING))) && pointer &&
        bounds.Contains(*pointer) && (pointer->x != start.x || pointer->y != start.y);
    auto sameLine = [&](Point p) {
        return !pointing || (pointer->y >= p.y - lineHeight && pointer->y <= p.y + lineHeight);
    };
    if (caret && !sameLine(*caret))
        caret.reset();

    // Only read our own focused IMM context. No IME messages are synthesized.
    if (!overlay && !caret && focus && focus == info.hwndFocus && GetAncestor(focus, GA_ROOT) == foreground)
    {
        if (const HIMC context = ImmGetContext(focus))
        {
            CANDIDATEFORM form{};
            COMPOSITIONFORM composition{};
            const bool gotForm = ImmGetCandidateWindow(context, 0, &form) != FALSE;
            const bool gotComposition = ImmGetCompositionWindow(context, &composition) != FALSE;
            ImmReleaseContext(focus, context);
            auto useLine = [&](RECT area, POINT pos) {
                if (area.right < area.left || area.bottom <= area.top)
                    return;
                const bool collapsed = area.left == area.right;
                POINT first{area.left, area.top}, last{collapsed ? area.left : area.right - 1, area.bottom - 1};
                if (toScreen(focus, first) && toScreen(focus, last) && toScreen(focus, pos))
                    caret = InputAreaAnchor(bounds, {first.x, first.y, collapsed ? last.x : last.x + 1, last.y + 1},
                                            {pos.x, pos.y}, pointing ? pointer : std::nullopt);
            };
            auto usePoint = [&](POINT pos, int gap) {
                if (!toScreen(focus, pos) || (pos.x == start.x && pos.y == start.y) || !bounds.Contains({pos.x, pos.y}))
                    return;
                const Point bottom{pos.x, pos.y + gap};
                if (bounds.Contains(bottom) && sameLine(bottom))
                    caret = bottom;
            };
            if (gotForm && form.dwStyle == CFS_EXCLUDE)
                useLine(form.rcArea, form.ptCurrentPos);
            else if (gotForm && form.dwStyle == CFS_CANDIDATEPOS)
                usePoint(form.ptCurrentPos, 0);
            if (!caret && gotComposition && composition.dwStyle == CFS_RECT)
            {
                const auto &area = composition.rcArea;
                const POINT pos =
                    PtInRect(&area, composition.ptCurrentPos) ? composition.ptCurrentPos : POINT{area.left, area.top};
                useLine(area, pos);
            }
            if (!caret && gotComposition &&
                (composition.dwStyle == CFS_POINT || composition.dwStyle == CFS_FORCE_POSITION))
                usePoint(composition.ptCurrentPos, lineHeight);
        }
    }

    if (GetForegroundWindow() != foreground || GetFocus() != focus)
        return std::nullopt;
    const auto anchor = GameAnchor(bounds, caret, mouse, static_cast<int>(dpi), messagePoint);
    if (!anchor)
        return std::nullopt;
    return GamePlacement{bounds, *anchor, !caret && !pointing, overlay, sdlInput};
}
} // namespace CandidateUiLessPolicy
