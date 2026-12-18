#pragma once

#include "CandidateUiLessPolicy.h"
#include "Key/CaretAnchorPolicy.h"
#include <Windows.h>
#include <imm.h>
#include <shellapi.h>

namespace CandidateUiLessPolicy
{
// A game overlay can share its host's TSF text store. GetTextExt then describes the field behind the overlay.
inline std::optional<Point> ResolveGameAnchor()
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

    // Only read our own focused IMM context. No IME messages are synthesized.
    const HWND focus = GetFocus();
    if (!caret && focus && focus == info.hwndFocus && GetAncestor(focus, GA_ROOT) == foreground)
    {
        if (const HIMC context = ImmGetContext(focus))
        {
            CANDIDATEFORM form{};
            const bool positioned = ImmGetCandidateWindow(context, 0, &form) && form.dwStyle == CFS_EXCLUDE;
            ImmReleaseContext(focus, context);
            POINT first{form.rcArea.left, form.rcArea.top}, last{form.rcArea.right - 1, form.rcArea.bottom - 1};
            if (positioned && !IsRectEmpty(&form.rcArea) && toScreen(focus, first) && toScreen(focus, last) &&
                toScreen(focus, form.ptCurrentPos))
            {
                caret =
                    InputAreaAnchor(bounds, {first.x, first.y, last.x + 1, last.y + 1},
                                    {form.ptCurrentPos.x, form.ptCurrentPos.y}, messagePoint ? messagePoint : mouse);
            }
        }
    }

    const UINT dpi = GetDpiForWindow(foreground);
    if (!dpi || GetForegroundWindow() != foreground || GetFocus() != focus)
        return std::nullopt;
    return GameAnchor(bounds, caret, mouse, static_cast<int>(dpi), messagePoint);
}
} // namespace CandidateUiLessPolicy
