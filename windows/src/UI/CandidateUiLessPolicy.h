#pragma once

#include <optional>

// The TSF host has two ways to tell the IME who draws the candidate UI:
// the activation flags, sampled once in ActivateEx, and the per-composition
// answer to ITfUIElementMgr::BeginUIElement. Games often activate the TIP
// without TF_TMF_UIELEMENTENABLEDONLY and still return pbShow=FALSE for every
// composition. The BeginUIElement answer is the one that describes the
// composition in front of the user, so it must win.
namespace CandidateUiLessPolicy
{
// A game can switch renderers within a UI-less activation, independent of its registered name.
// Exclusive fullscreen and unresolved positions have no anchor and stay host-drawn.
constexpr bool UseHostPage(bool activationRequiresHost, bool candidateRequiresHost, bool gameCompat, bool hasAnchor)
{
    return !hasAnchor && (gameCompat || activationRequiresHost || candidateRequiresHost);
}

constexpr bool ShouldUseIndependentCandidatePath(bool gameCompat, bool steamOverlay)
{
    return gameCompat || steamOverlay;
}

// Physical screen coordinates, including on monitors left of the primary display.
struct Point
{
    int x, y;
};

inline bool Near(Point a, Point b, int tolerance)
{
    return a.x >= b.x - tolerance && a.x <= b.x + tolerance && a.y >= b.y - tolerance && a.y <= b.y + tolerance;
}

struct Bounds
{
    int left, top, right, bottom;

    bool Contains(Point p) const
    {
        return p.x >= left && p.x < right && p.y >= top && p.y < bottom;
    }
};

struct GamePlacement
{
    Bounds client;
    Point point;
    bool awaitingLayout;
    std::optional<Point> overlayPointer{};
    std::optional<Point> initialGameCaret{};

    // SDL can catch up to the pointer one frame late. Its text position must also be fresh.
    bool CanReplaceOverlay(std::optional<Point> caret, std::optional<Point> game, std::optional<Point> mouse) const
    {
        return overlayPointer && caret && game && mouse && Near(*game, *overlayPointer, 1) &&
               Near(*mouse, *overlayPointer, 1) && (!initialGameCaret || !Near(*initialGameCaret, *caret, 1));
    }

    // A game can publish the text extent only after it sees the first preedit.
    // Accept its first real line, but never replace a pointer chosen for an overlay.
    bool AcceptLayout(Point anchor, int height)
    {
        if (!awaitingLayout || height <= 0 || !client.Contains(anchor) || anchor.y - client.top < height ||
            (anchor.x == client.left && anchor.y - client.top == height))
            return false;
        point = anchor;
        awaitingLayout = false;
        return true;
    }
};

// SDL reports the line to avoid, not the bottom of the caret. A visible pointer in
// another field can belong to an overlay. Hidden game pointers have no such meaning.
inline std::optional<Point> InputAreaAnchor(Bounds client, Bounds line, Point cursor, std::optional<Point> mouse)
{
    if (line.left > line.right || line.top >= line.bottom || line.left < client.left || line.right > client.right ||
        line.top < client.top || line.bottom >= client.bottom || cursor.y < line.top || cursor.y >= line.bottom ||
        cursor.x < line.left || cursor.x > line.right || cursor.x >= client.right ||
        (cursor.x == client.left && cursor.y == client.top))
        return std::nullopt;
    if (mouse && client.Contains(*mouse) && (mouse->x != client.left || mouse->y != client.top) &&
        !line.Contains(*mouse))
        return std::nullopt;
    return Point{cursor.x, line.bottom};
}

// SDL window units can differ from physical pixels, especially on a scaled monitor.
inline std::optional<Point> SdlScreenPoint(Bounds client, Point size, Point p)
{
    if (p.x < 0 || p.y < 0 || p.x >= size.x || p.y >= size.y)
        return std::nullopt;
    const auto scale = [](int value, int units, int pixels) {
        return static_cast<int>((static_cast<long long>(value) * pixels + units / 2) / units);
    };
    const Point screen{client.left + scale(p.x, size.x, client.right - client.left),
                       client.top + scale(p.y, size.y, client.bottom - client.top)};
    return client.Contains(screen) ? std::optional<Point>(screen) : std::nullopt;
}

inline std::optional<Point> SdlInputAnchor(Bounds client, Point size, Point start, Point extent, int offset)
{
    if (start.x < 0 || start.y < 0 || start.x >= size.x || start.y >= size.y || (start.x == 0 && start.y == 0) ||
        offset < 0 || offset > extent.x || extent.x > size.x - start.x || extent.y <= 0 || extent.y >= size.y - start.y)
        return std::nullopt;
    return SdlScreenPoint(client, size, {start.x + offset, start.y + extent.y});
}

// SDL caches motion delivered to the game. An overlay can consume that motion while
// Windows still reports the position of the pointer over the overlay's input box.
inline std::optional<Point> OverlayPointer(Bounds client, Point game, std::optional<Point> physical,
                                           std::optional<Point> message, int tolerance)
{
    const auto separate = [&](std::optional<Point> p) {
        return p && client.Contains(*p) && (p->x != client.left || p->y != client.top) && !Near(*p, game, tolerance);
    };
    if (separate(message))
        return message;
    return separate(physical) ? physical : std::nullopt;
}

inline std::optional<Point> GameAnchor(Bounds client, std::optional<Point> caret, std::optional<Point> mouse, int dpi,
                                       std::optional<Point> messagePoint = std::nullopt)
{
    if (caret && client.Contains(*caret))
        return caret;
    if (!mouse || !client.Contains(*mouse))
        return std::nullopt;

    // A captured pointer can be parked at the client origin. Keep the window above the game
    // even if the last message has the same placeholder or came from a different display.
    if (mouse->x == client.left && mouse->y == client.top)
    {
        if (!messagePoint || !client.Contains(*messagePoint) ||
            (messagePoint->x == client.left && messagePoint->y == client.top))
            return Point{client.left + (client.right - client.left) / 2,
                         client.top + (client.bottom - client.top) * 3 / 4};
        mouse = messagePoint;
    }

    // Clear the pointer by 12 DIPs. Keep the anchor on the same screen so Server can flip the card above it.
    mouse->y += (12 * dpi + 48) / 96;
    if (mouse->y >= client.bottom)
        mouse->y = client.bottom - 1;
    return mouse;
}

// Mirrors the _isShowMode decision in CCandidateListUIPresenter::BeginUIElement.
// true means the IME draws the candidate UI; false means the host does.
constexpr bool ImeDrawsElement(bool host_show, bool activate_ui_less, bool gameCompat = false, bool hasAnchor = false)
{
    return !UseHostPage(activate_ui_less, !host_show, gameCompat, hasAnchor);
}

// The first key of a composition is sent before that composition's
// BeginUIElement can run. When the host turns out to draw candidates itself,
// that key went to the Server without the UI-less flag and the Server skipped
// the candidate page. Ask for the page once the answer is known, so the first
// character is not left without a candidate list.
constexpr bool ShouldRequestPageAfterBegin(bool was_ui_less, bool ime_draws_element)
{
    return !was_ui_less && !ime_draws_element;
}

// CommitCandidateAndContinue ends the old composition (and deletes its
// presenter, which already consumed the 5th-key UiLessComposition reply)
// before starting a new composition for the remaining keystrokes.
// When BeginUIElement just discovered UI-less mode (was_ui_less == false),
// ShouldRequestPageAfterBegin already requests the page; when the session
// was already known to be UI-less (e.g. TF_TMF_UIELEMENTENABLEDONLY hosts
// like FF14), BeginUIElement skips that request and this path must ask
// the Server for the remainder's candidate page once the new composition
// is live.
constexpr bool ShouldRequestPageAfterCommitContinue(bool was_ui_less, bool ime_draws_element)
{
    return was_ui_less && !ime_draws_element;
}

// How _HandleCompositionInputWorker updates the candidate presenter after
// rewriting the composition text.
enum class WorkerCandidateAction
{
    // IME draws its own candidate window: replace local placeholder and notify
    // the Server candidate UI session.
    RefreshImeWindow,
    // Host draws candidates and this edit session received a synchronous
    // UiLessComposition page: apply it and notify the host when current.
    ApplyUiLessPayload,
    // Host draws candidates, no synchronous UI-less page arrived, and a worker
    // push is expected to supply the authoritative page (e.g. NeedToCreateWord,
    // CompositionRestored with open candidates, CommitCandidateAndContinue
    // remainder rebuild, or first-key BeginUIElement discovery): leave the
    // presenter alone so a page already pushed via UiLessCandidatesChanged is
    // not wiped out and no empty UpdateUIElement is sent.
    DeferToWorkerPush,
    // Host draws candidates, no synchronous UI-less page arrived, and no worker
    // push is expected (e.g. reply timeout, non-UiLessComposition frame, or
    // Zhuyin candidate list closed): clear the presenter and notify the host
    // with an empty list so stale candidates are not left on screen.
    ClearUiLessHost,
};

constexpr WorkerCandidateAction ResolveWorkerCandidateAction(bool ime_draws_element, bool got_ui_less_page,
                                                             bool expect_worker_push)
{
    if (ime_draws_element)
    {
        return WorkerCandidateAction::RefreshImeWindow;
    }
    if (got_ui_less_page)
    {
        return WorkerCandidateAction::ApplyUiLessPayload;
    }
    return expect_worker_push ? WorkerCandidateAction::DeferToWorkerPush : WorkerCandidateAction::ClearUiLessHost;
}
} // namespace CandidateUiLessPolicy
