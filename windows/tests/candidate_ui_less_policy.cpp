#include "UI/CandidateUiLessPolicy.h"

// Do not use assert: Release builds must execute these checks too.
int main()
{
    using namespace CandidateUiLessPolicy;

    if (!ShouldUseIndependentCandidatePath(true, false) || !ShouldUseIndependentCandidatePath(false, true) ||
        ShouldUseIndependentCandidatePath(false, false))
    {
        return 40;
    }

    // A normal host asks for the UI element, so the IME draws it.
    if (!ImeDrawsElement(true, false))
    {
        return 1;
    }
    // A host that answers pbShow=FALSE draws the candidates itself. This is the
    // Overwatch case: activation flags did not carry UIELEMENTENABLEDONLY.
    if (ImeDrawsElement(false, false))
    {
        return 2;
    }
    // A game with a usable anchor can use the IME window regardless of the registered name.
    if (!ImeDrawsElement(false, true, true, true))
    {
        return 3;
    }
    // Activation flags still force UI-less for hosts that never answer.
    if (ImeDrawsElement(true, true))
    {
        return 4;
    }
    // Exclusive fullscreen remains host-drawn even when the host allows an IME window.
    if (ImeDrawsElement(true, false, true, false))
    {
        return 5;
    }

    // Every composition starts before BeginUIElement can report the host's
    // choice. The session-level flag is cleared at EndUIElement, so the page
    // request runs again for the next composition instead of relying on a
    // latch that could leak into a password field or another document.
    if (!ShouldRequestPageAfterBegin(false, false))
    {
        return 6;
    }
    if (ShouldRequestPageAfterBegin(true, false))
    {
        return 7;
    }
    if (ShouldRequestPageAfterBegin(false, true))
    {
        return 8;
    }
    if (ShouldRequestPageAfterBegin(true, true))
    {
        return 9;
    }

    // A game can switch input fields without reactivating TSF. The first key must use the new owner.
    if (UseHostPage(false, false, false, false) || !UseHostPage(false, true, false, false) ||
        !UseHostPage(true, false, false, false))
        return 10;
    // A non-listed game can give its keyboard to Steam without reactivating the TIP.
    if (UseHostPage(true, true, false, true) || !ImeDrawsElement(false, true, false, true))
        return 41;
    if (!UseHostPage(false, false, true, false) || UseHostPage(false, true, true, true) ||
        UseHostPage(false, false, true, true) || !UseHostPage(false, true, true, false))
        return 11;

    const Bounds client{-3840, 0, 0, 2160};
    const Point caret{-3250, 164};
    const Point mouse{-3200, 150};
    const auto atCaret = GameAnchor(client, caret, mouse, 192);
    if (!atCaret || atCaret->x != caret.x || atCaret->y != caret.y)
        return 12;
    for (const int dpi : {96, 120, 144, 192})
    {
        const auto atMouse = GameAnchor(client, Point{0, 0}, mouse, dpi);
        if (!atMouse || atMouse->x != mouse.x || atMouse->y != mouse.y + dpi / 8)
            return 13;
    }
    if (GameAnchor(client, std::nullopt, Point{40, 90}, 96) || GameAnchor(client, std::nullopt, std::nullopt, 96))
        return 14;
    const auto edge = GameAnchor(client, std::nullopt, Point{-1, 2158}, 192);
    if (!edge || edge->y != 2159)
        return 15;
    // A UI-less activation in game compatibility mode can alternate between a windowed
    // overlay with a usable pointer and exclusive fullscreen without an anchor.
    if (UseHostPage(true, true, true, true) || !UseHostPage(true, true, true, false))
        return 16;
    const auto pointer = GameAnchor({0, 0, 3840, 2160}, std::nullopt, Point{450, 350}, 192);
    if (!pointer || pointer->x != 450 || pointer->y != 374)
        return 17;
    const Bounds primary{0, 0, 3840, 2160};
    const Point origin{0, 0};
    const auto saved = GameAnchor(primary, std::nullopt, origin, 192, Point{950, 576});
    if (!saved || saved->x != 950 || saved->y != 600)
        return 18;
    for (const Point stale : {origin, Point{-20, 800}})
    {
        const auto fallback = GameAnchor(primary, std::nullopt, origin, 192, stale);
        if (!fallback || fallback->x != 1920 || fallback->y != 1620)
            return 19;
    }
    const auto left = GameAnchor(client, std::nullopt, Point{-3840, 0}, 192, mouse);
    if (!left || left->x != mouse.x || left->y != mouse.y + 24)
        return 20;
    const auto text = GameAnchor(primary, Point{20, 30}, origin, 192, Point{950, 576});
    if (!text || text->x != 20 || text->y != 30)
        return 21;
    if (GameAnchor(primary, std::nullopt, Point{-10, 100}, 192, Point{950, 576}))
        return 22;
    // The BeginUIElement answer must not swap the renderer chosen on the first game key.
    for (bool hostShow : {false, true})
    {
        for (bool uiOnly : {false, true})
        {
            if (!ImeDrawsElement(hostShow, uiOnly, true, true) || ImeDrawsElement(hostShow, uiOnly, true, false))
                return 23;
        }
    }
    const Bounds line{180, 120, 1050, 164};
    const auto imm = InputAreaAnchor(primary, line, {410, 120}, Point{830, 130});
    if (!imm || imm->x != 410 || imm->y != 164)
        return 24;
    if (InputAreaAnchor(primary, line, {410, 120}, Point{780, 940}) ||
        InputAreaAnchor(primary, line, {410, 940}, origin) || InputAreaAnchor(primary, {0, 0, 1, 24}, origin, origin) ||
        InputAreaAnchor(primary, {1, 1, 12, 1}, {2, 1}, origin) ||
        InputAreaAnchor(primary, {1, 1, 4000, 22}, {20, 1}, origin))
        return 25;
    const auto secondMonitor = InputAreaAnchor(client, {-3500, 100, -3000, 164}, {-3250, 100}, std::nullopt);
    if (!secondMonitor || secondMonitor->x != -3250 || secondMonitor->y != 164)
        return 26;
    // A game may report no text position until the first inline preedit is laid out.
    GamePlacement pending{primary, {1920, 1620}, true};
    if (pending.AcceptLayout({0, 24}, 24) || pending.AcceptLayout({0, -100000}, 24) ||
        pending.AcceptLayout({3900, 390}, 24) || pending.AcceptLayout({450, 420}, 0))
        return 27;
    if (!pending.AcceptLayout({450, 420}, 40) || pending.AcceptLayout({940, 640}, 40) || pending.point.x != 450 ||
        pending.point.y != 420)
        return 28;
    // A late notification from the underlying game must not displace the overlay pointer.
    GamePlacement overlay{primary, {850, 162}, false};
    if (overlay.AcceptLayout({1300, 1500}, 32) || overlay.point.x != 850 || overlay.point.y != 162)
        return 29;
    const auto inLine = InputAreaAnchor(primary, line, {410, 135}, std::nullopt);
    if (!inLine || inLine->x != 410 || inLine->y != 164)
        return 30;
    // A collapsed insertion point is a valid text area, including on a monitor left of the primary.
    const auto collapsed = InputAreaAnchor(client, {-3250, 100, -3250, 164}, {-3250, 100}, std::nullopt);
    if (!collapsed || collapsed->x != -3250 || collapsed->y != 164 ||
        InputAreaAnchor(primary, {0, 0, 0, 24}, origin, std::nullopt))
        return 31;
    for (const int dpi : {96, 120, 144, 192})
    {
        const int width = 1920 * dpi / 96, height = 1080 * dpi / 96;
        const Bounds screen{-width, 0, 0, height};
        const auto input = SdlInputAnchor(screen, {1920, 1080}, {320, 80}, {1200, 40}, 144);
        if (!input || input->x != -width + 464 * dpi / 96 || input->y != 120 * dpi / 96)
            return 32;
        const auto narrow = SdlInputAnchor(screen, {1920, 1080}, {464, 80}, {0, 40}, 0);
        if (!narrow || narrow->x != input->x || narrow->y != input->y)
            return 33;
    }
    const Point size{1920, 1080};
    if (SdlInputAnchor(primary, size, origin, {1, 24}, 0) || SdlInputAnchor(primary, size, {30, 70}, {14, 20}, 15) ||
        SdlInputAnchor(primary, size, {50, 70}, {7, 0}, 0) || SdlInputAnchor(primary, size, {1900, 70}, {50, 30}, 10) ||
        SdlInputAnchor(primary, size, {30, 1070}, {100, 10}, 20) ||
        SdlInputAnchor(primary, origin, {30, 70}, {100, 30}, 10))
        return 34;
    // A visible pointer parked away from the chat does not invalidate a live SDL caret.
    const Point parked{1400, 900};
    if (OverlayPointer(primary, parked, parked, parked, 48) ||
        OverlayPointer(primary, parked, Point{1410, 900}, parked, 48) ||
        OverlayPointer(primary, parked, origin, Point{-40, 40}, 48))
        return 35;
    // When the overlay consumes pointer movement the game retains an older mouse position.
    const Point chat{180, 110};
    for (const auto physical : {parked, chat, origin})
    {
        const auto p = OverlayPointer(primary, parked, physical, chat, 48);
        if (!p || p->x != chat.x || p->y != chat.y)
            return 36;
    }
    GamePlacement provisional{primary, {180, 134}, false, chat, Point{462, 124}};
    const Point updated{498, 124};
    if (provisional.CanReplaceOverlay(provisional.initialGameCaret, chat, chat) ||
        provisional.CanReplaceOverlay(updated, parked, chat) || provisional.CanReplaceOverlay(updated, chat, parked) ||
        provisional.CanReplaceOverlay(std::nullopt, chat, chat) || provisional.AcceptLayout(updated, 40))
        return 37;
    if (!provisional.CanReplaceOverlay(updated, chat, chat))
        return 38;
    provisional.initialGameCaret.reset();
    if (!provisional.CanReplaceOverlay(updated, chat, chat))
        return 39;

    // CommitCandidateAndContinue starts a fresh composition for the remaining
    // keystrokes after deleting the old presenter. When the session was already
    // known to be UI-less, BeginUIElement does not re-request the page, so this
    // path must request it; otherwise ShouldRequestPageAfterBegin already does.
    if (!ShouldRequestPageAfterCommitContinue(true, false))
    {
        return 10;
    }
    if (ShouldRequestPageAfterCommitContinue(false, false))
    {
        return 11;
    }
    if (ShouldRequestPageAfterCommitContinue(true, true))
    {
        return 12;
    }
    if (ShouldRequestPageAfterCommitContinue(false, true))
    {
        return 13;
    }

    // Normal hosts always refresh the IME-owned candidate window from the worker,
    // regardless of whether a synchronous UI-less payload or worker push exists.
    if (ResolveWorkerCandidateAction(true, false, false) != WorkerCandidateAction::RefreshImeWindow)
    {
        return 14;
    }
    if (ResolveWorkerCandidateAction(true, false, true) != WorkerCandidateAction::RefreshImeWindow)
    {
        return 15;
    }
    if (ResolveWorkerCandidateAction(true, true, false) != WorkerCandidateAction::RefreshImeWindow)
    {
        return 16;
    }
    if (ResolveWorkerCandidateAction(true, true, true) != WorkerCandidateAction::RefreshImeWindow)
    {
        return 17;
    }

    // UI-less hosts apply a synchronous UiLessComposition payload when present.
    if (ResolveWorkerCandidateAction(false, true, false) != WorkerCandidateAction::ApplyUiLessPayload)
    {
        return 18;
    }
    if (ResolveWorkerCandidateAction(false, true, true) != WorkerCandidateAction::ApplyUiLessPayload)
    {
        return 19;
    }

    // UI-less hosts with no synchronous page defer only when a worker push is
    // expected (NeedToCreateWord, open-list CompositionRestored, remainder
    // rebuild, or first-key BeginUIElement discovery).
    if (ResolveWorkerCandidateAction(false, false, true) != WorkerCandidateAction::DeferToWorkerPush)
    {
        return 20;
    }

    // Without a synchronous page or an expected worker push (reply timeout,
    // non-UiLessComposition frame, or Zhuyin candidate list closed), clear the
    // presenter and notify the host so stale candidates do not linger on screen.
    if (ResolveWorkerCandidateAction(false, false, false) != WorkerCandidateAction::ClearUiLessHost)
    {
        return 21;
    }

    return 0;
}
