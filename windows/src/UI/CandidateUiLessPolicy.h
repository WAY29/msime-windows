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
// Only the opt-in game compatibility profile can switch renderers within a UI-less activation.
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
};

inline std::optional<Point> GameAnchor(Bounds client, std::optional<Point> caret, std::optional<Point> mouse, int dpi,
                                       std::optional<Point> messagePoint = std::nullopt)
{
    const auto inside = [client](Point p) {
        return p.x >= client.left && p.x < client.right && p.y >= client.top && p.y < client.bottom;
    };
    if (caret && inside(*caret))
        return caret;
    if (!mouse || !inside(*mouse))
        return std::nullopt;

    // A captured pointer can be parked at the client origin. Keep the window above the game
    // even if the last message has the same placeholder or came from a different display.
    if (mouse->x == client.left && mouse->y == client.top)
    {
        if (!messagePoint || !inside(*messagePoint) ||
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
constexpr bool ImeDrawsElement(bool host_show, bool ignore_host_ui_less, bool activate_ui_less, bool gameCompat = false,
                               bool hasAnchor = false)
{
    return ignore_host_ui_less || !UseHostPage(activate_ui_less, !host_show, gameCompat, hasAnchor);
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
