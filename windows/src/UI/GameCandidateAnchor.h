#pragma once

#include "CandidateUiLessPolicy.h"
#include "Key/CaretAnchorPolicy.h"
#include <Windows.h>
#include <imm.h>
#include <shellapi.h>

namespace CandidateUiLessPolicy
{
inline bool IsGameTextWindow(HWND window)
{
    if (!window || window != GetFocus() || window != GetForegroundWindow() ||
        GetWindowThreadProcessId(window, nullptr) != GetCurrentThreadId() || !IsWindowUnicode(window))
        return false;
    wchar_t name[32]{};
    return GetClassNameW(window, name, ARRAYSIZE(name)) && wcscmp(name, L"SDL_app") == 0;
}

// A game overlay can share its host's TSF text store. GetTextExt then describes the field behind the overlay.
inline std::optional<GamePlacement> ResolveGameAnchor()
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

    // Games often draw their own pointer. CURSOR_SHOWING only describes the system cursor.
    // GameAnchor still requires a physical position inside the current foreground client.
    POINT position{};
    if (GetPhysicalCursorPos(&position))
    {
        mouse = Point{position.x, position.y};
        if (position.x == start.x && position.y == start.y)
        {
            const DWORD packed = GetMessagePos();
            const POINTS snapshot = MAKEPOINTS(packed);
            POINT point{snapshot.x, snapshot.y};
            if (LogicalToPhysicalPointForPerMonitorDPI(foreground, &point))
                messagePoint = Point{point.x, point.y};
        }
    }

    CURSORINFO cursor{sizeof(cursor)};
    const auto pointer = messagePoint ? messagePoint : mouse;
    const bool pointing = GetCursorInfo(&cursor) && (cursor.flags & CURSOR_SHOWING) && pointer &&
                          bounds.Contains(*pointer) && (pointer->x != start.x || pointer->y != start.y);
    const int lineHeight = MulDiv(24, dpi, 96);
    auto sameLine = [&](Point p) {
        return !pointing || (pointer->y >= p.y - lineHeight && pointer->y <= p.y + lineHeight);
    };
    if (caret && !sameLine(*caret))
        caret.reset();

    // Only read our own focused IMM context. No IME messages are synthesized.
    const HWND focus = GetFocus();
    if (!caret && focus && focus == info.hwndFocus && GetAncestor(focus, GA_ROOT) == foreground)
    {
        if (const HIMC context = ImmGetContext(focus))
        {
            CANDIDATEFORM form{};
            COMPOSITIONFORM composition{};
            const bool gotForm = ImmGetCandidateWindow(context, 0, &form) != FALSE;
            const bool gotComposition = ImmGetCompositionWindow(context, &composition) != FALSE;
            ImmReleaseContext(focus, context);
            auto useLine = [&](RECT area, POINT pos) {
                if (IsRectEmpty(&area))
                    return;
                POINT first{area.left, area.top}, last{area.right - 1, area.bottom - 1};
                if (toScreen(focus, first) && toScreen(focus, last) && toScreen(focus, pos))
                    caret = InputAreaAnchor(bounds, {first.x, first.y, last.x + 1, last.y + 1}, {pos.x, pos.y},
                                            pointing ? pointer : std::nullopt);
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
    return GamePlacement{bounds, *anchor, !caret && !pointing};
}
} // namespace CandidateUiLessPolicy
