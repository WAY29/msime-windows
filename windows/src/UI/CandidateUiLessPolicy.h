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
    return gameCompat ? !hasAnchor : (activationRequiresHost || candidateRequiresHost);
}

// Physical screen coordinates, including on monitors left of the primary display.
struct Point
{
    int x, y;
};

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
    if (line.left >= line.right || line.top >= line.bottom || line.left < client.left || line.right > client.right ||
        line.top < client.top || line.bottom >= client.bottom || cursor.y < line.top || cursor.y >= line.bottom ||
        cursor.x < line.left || cursor.x > line.right || cursor.x >= client.right ||
        (cursor.x == client.left && cursor.y == client.top))
        return std::nullopt;
    if (mouse && client.Contains(*mouse) && (mouse->x != client.left || mouse->y != client.top) &&
        !line.Contains(*mouse))
        return std::nullopt;
    return Point{cursor.x, line.bottom};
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
} // namespace CandidateUiLessPolicy
