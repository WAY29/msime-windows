#include <atomic>
#include <cstdint>
#include <iostream>
#include <vector>

using BOOL = int;
using DWORD = unsigned long;
using ULONGLONG = unsigned long long;
constexpr BOOL FALSE = 0;
constexpr DWORD WAIT_FAILED = 0xffffffff;
#define SUCCEEDED(result) ((result) >= 0)

struct ITfThreadMgr
{
    bool focused = false;
    bool querySucceeds = true;
    int IsThreadFocus(BOOL *value)
    {
        *value = focused;
        return querySucceeds ? 0 : -1;
    }
};

namespace Global
{
bool GameCompatMode = false;
}

struct ITfContext
{
};

using WPARAM = unsigned;
constexpr int VK_BACK = 8, VK_TAB = 9, VK_RETURN = 13, VK_SHIFT = 16, VK_CONTROL = 17, VK_MENU = 18, VK_ESCAPE = 27,
              VK_PRIOR = 33, VK_DOWN = 40, VK_DELETE = 46, S_OK = 0;
int heldModifier = 0;
int GetKeyState(int key)
{
    return key == heldModifier ? 0x8000 : 0;
}
enum class DeferredKeyFailureKind
{
    Resync
};
template <typename... Args> void DebugTsfIssue47(Args...)
{
}

using HWND = unsigned;
HWND focusWindow = 1;
HWND GetFocus()
{
    return focusWindow;
}
namespace CandidateUiLessPolicy
{
bool overlayActive = false;
bool IsSteamOverlayTextWindow(HWND window)
{
    return overlayActive && window && window == focusWindow;
}
} // namespace CandidateUiLessPolicy

struct CMetasequoiaIME
{
    ITfThreadMgr threadMgr;
    ITfThreadMgr *_GetThreadMgr()
    {
        return &threadMgr;
    }
    ITfContext *top = nullptr;
    ITfContext *_pContext = nullptr;
    HWND _compositionFocusWindow = 0;
    bool _compositionSteamOverlay = false;
    bool _gameInputRange = false;
    struct
    {
        HWND window = 0;
        ITfContext *context = nullptr;
    } _pendingOverlayText;
    int flushed = 0;
    void _CancelOverlayText()
    {
        _pendingOverlayText = {};
    }
    void _DrainOverlayText(bool finish)
    {
        flushed += finish;
        _pendingOverlayText = {};
    }
    bool _hasDeferredKeyInFlight = true;
    uint64_t _deferredKeyReplayToken = 9;
    uint64_t _deferredKeyFocusGeneration = 1;
    struct
    {
        uint64_t focusGeneration = 1;
        ITfContext *context = nullptr;
        HWND focusWindow = 0;
        bool steamOverlay = false;
    } _deferredKeyInFlight;
    bool _IsFocusSessionCurrent(uint64_t token, ITfContext *context) const
    {
        return token == 44 && context == top;
    }
    bool _IsSameComObject(ITfContext *a, ITfContext *b) const
    {
        return a == b;
    }
    bool _IsDeferredKeyReplayCurrent(uint64_t, uint64_t, ITfContext *) const;
    bool _IsKeyEditTargetCurrent(uint64_t, ITfContext *, uint64_t) const;
    bool _PassThroughGameKey(WPARAM);
    bool _shiftHotkeyArmed = true, _backspaceHoldArmed = true;
    bool _pCandidateListUIPresenter = false;
    std::vector<int> _deferredKeyDowns;
    std::atomic<bool> _localSessionResetPending{false};
    int resets = 0;
    bool _IsComposing() const
    {
        return _pContext != nullptr;
    }
    uint64_t _CaptureCompositionEpoch() const
    {
        return 1;
    }
    void _ResetSessionAfterFailure(DeferredKeyFailureKind)
    {
        ++resets;
        _localSessionResetPending = true;
    }
};

CMetasequoiaIME *boundFocusStateOwner = nullptr;
bool activationRequired = true;
bool focusResetPending = false;
bool acknowledged = false;
bool loseFocusWhileConnecting = false;
bool resetPending = false;
bool transportReady = true;
bool *boundActivationRequired = &activationRequired;
bool *boundFocusResetPending = &focusResetPending;
std::atomic<uint64_t> expectedToken{42};
std::atomic<uint64_t> *boundExpectedWorkerFocusToken = &expectedToken;
std::atomic<bool> workerReady{false};
std::atomic<bool> *boundWorkerCommitReady = &workerReady;
int boundWorkerAckEvent = 1;
int activationWrites = 0;
int dirtyResets = 0;
int gateDiagnostics = 0;
uint64_t sentToken = 0;
bool win32Foreground = false;

bool IsCurrentThreadForegroundInput()
{
    return win32Foreground;
}

void QueueNamedpipeFocusGateDiagnostic(bool)
{
    ++gateDiagnostics;
}

bool IsLocalSessionResetPending()
{
    return resetPending;
}

bool ConnectToAllNamedpipe()
{
    if (loseFocusWhileConnecting && boundFocusStateOwner)
        boundFocusStateOwner->threadMgr.focused = false;
    return transportReady;
}

bool FlushNamedpipeFocusSessionReset()
{
    return true;
}

bool IsExpectedWorkerFocusAcknowledged()
{
    return acknowledged;
}

int SendClientActivatedEventToServerViaNamedPipe(uint64_t token)
{
    ++activationWrites;
    sentToken = token;
    acknowledged = true;
    return 0;
}

ULONGLONG GetTickCount64()
{
    static ULONGLONG ticks = 0;
    return ++ticks;
}

DWORD WaitForSingleObject(int, DWORD)
{
    return 0;
}

void Sleep(int)
{
}

void MarkNamedpipeSessionDirty()
{
    ++dirtyResets;
}

// FocusFieldState: an activation forgets what was published, and every
// successful return flushes (the real flush sends only when it is due).
uint64_t focusFieldPublishedToken = 0;
int focusFieldFlushes = 0;
void FlushNamedpipeFocusField()
{
    ++focusFieldFlushes;
}

#include "focus_activation_source.h"

#define CHECK(condition)                                                                                               \
    do                                                                                                                 \
    {                                                                                                                  \
        if (!(condition))                                                                                              \
        {                                                                                                              \
            std::cerr << "Failed at line " << __LINE__ << ": " << #condition << '\n';                                  \
            return 1;                                                                                                  \
        }                                                                                                              \
    } while (false)

int main()
{
    // A pending activation is never authorized by an unbound/background owner,
    // or a failed TSF focus query outside the Win32 foreground. Deferral keeps
    // its token and transport.
    CHECK(!EnsureNamedpipeFocusSessionActivated());
    CMetasequoiaIME service;
    boundFocusStateOwner = &service;
    CHECK(!EnsureNamedpipeFocusSessionActivated());
    service.threadMgr.focused = true;
    service.threadMgr.querySucceeds = false;
    CHECK(!EnsureNamedpipeFocusSessionActivated());
    CHECK(activationWrites == 0 && activationRequired && expectedToken.load() == 42 && dirtyResets == 0);
    CHECK(focusFieldFlushes == 0);

    // Test actual focus at the write boundary, after a connection has waited.
    service.threadMgr.querySucceeds = true;
    loseFocusWhileConnecting = true;
    CHECK(!EnsureNamedpipeFocusSessionActivated());
    CHECK(activationWrites == 0 && activationRequired && dirtyResets == 0);
    loseFocusWhileConnecting = false;

    // Focus return completes the pending activation exactly once.
    service.threadMgr.focused = true;
    focusFieldPublishedToken = 41;
    CHECK(EnsureNamedpipeFocusSessionActivated());
    CHECK(activationWrites == 1 && sentToken == 42 && !activationRequired && acknowledged);
    // The new activation must report the focused field again.
    CHECK(focusFieldPublishedToken == 0 && focusFieldFlushes == 1);
    CHECK(EnsureNamedpipeFocusSessionActivated());
    CHECK(activationWrites == 1 && focusFieldFlushes == 2);

    // Losing focus alone does not turn cleanup of an acknowledged session into
    // transport failure. A new token, however, must wait for foreground focus.
    service.threadMgr.focused = false;
    CHECK(EnsureNamedpipeFocusSessionActivated());
    CHECK(activationWrites == 1);
    activationRequired = true;
    acknowledged = false;
    expectedToken.store(43);
    CHECK(!EnsureNamedpipeFocusSessionActivated());
    CHECK(activationWrites == 1 && activationRequired && dirtyResets == 0);

    service.threadMgr.focused = true;
    resetPending = true;
    CHECK(!EnsureNamedpipeFocusSessionActivated());
    resetPending = false;
    transportReady = false;
    CHECK(!EnsureNamedpipeFocusSessionActivated());
    CHECK(activationWrites == 1 && activationRequired);
    transportReady = true;
    CHECK(EnsureNamedpipeFocusSessionActivated());
    CHECK(activationWrites == 2 && sentToken == 43 && dirtyResets == 0);

    // When TSF answers, it is authoritative even if Win32 disagrees.
    activationRequired = true;
    acknowledged = false;
    expectedToken.store(44);
    service.threadMgr.focused = false;
    win32Foreground = true;
    CHECK(!EnsureNamedpipeFocusSessionActivated());
    CHECK(activationWrites == 2 && activationRequired);

    // A host that cannot answer IsThreadFocus falls back to Win32 foreground
    // ownership: a process started in the background stays deferred, the
    // window being typed into still connects. The out value is ignored.
    service.threadMgr.querySucceeds = false;
    service.threadMgr.focused = true;
    win32Foreground = false;
    CHECK(!EnsureNamedpipeFocusSessionActivated());
    CHECK(activationWrites == 2 && activationRequired && dirtyResets == 0);
    win32Foreground = true;
    CHECK(EnsureNamedpipeFocusSessionActivated());
    CHECK(activationWrites == 3 && sentToken == 44 && !activationRequired);
    CHECK(gateDiagnostics > 0);

    // A delayed reply can find a different top context under the same activation token.
    ITfContext a, b;
    service.threadMgr.querySucceeds = true;
    service.top = service._deferredKeyInFlight.context = &a;
    CHECK(service._IsKeyEditTargetCurrent(44, &a, 9));
    CHECK(!service._IsKeyEditTargetCurrent(43, &a, 9));
    CHECK(!service._IsKeyEditTargetCurrent(44, &a, 8));
    service.top = &b;
    CHECK(!service._IsKeyEditTargetCurrent(44, &a, 9));
    CHECK(!service._IsKeyEditTargetCurrent(44, &b, 9));
    service._pContext = &a;
    CHECK(!service._IsKeyEditTargetCurrent(44, &b, 0));
    service.top = &a;
    CHECK(service._IsKeyEditTargetCurrent(44, &a, 0));
    Global::GameCompatMode = true;
    win32Foreground = true;
    service.threadMgr.focused = false;
    CHECK(!service._IsKeyEditTargetCurrent(44, &a, 9));
    service.threadMgr.focused = true;
    CHECK(service._IsKeyEditTargetCurrent(44, &a, 9));
    win32Foreground = false;
    CHECK(!service._IsKeyEditTargetCurrent(44, &a, 9));
    CHECK(!service._IsKeyEditTargetCurrent(44, &a, 0));
    Global::GameCompatMode = false;
    CHECK(service._IsKeyEditTargetCurrent(44, &a, 9));
    Global::GameCompatMode = true;
    win32Foreground = true;
    // Win32 EDIT controls can share a single TSF top context. A focus change must still
    // reject the old key, and a pushed result has no deferred key to validate against.
    service._deferredKeyInFlight.focusWindow = 1;
    service._compositionFocusWindow = 1;
    CandidateUiLessPolicy::overlayActive = true;
    CHECK(!service._IsKeyEditTargetCurrent(44, &a, 0));
    service._compositionSteamOverlay = true;
    CHECK(service._IsKeyEditTargetCurrent(44, &a, 0));
    CHECK(!service._IsKeyEditTargetCurrent(44, &a, 9));
    service._deferredKeyInFlight.steamOverlay = true;
    CHECK(service._IsKeyEditTargetCurrent(44, &a, 9));
    CandidateUiLessPolicy::overlayActive = false;
    CHECK(!service._IsKeyEditTargetCurrent(44, &a, 0));
    service._compositionSteamOverlay = false;
    CHECK(!service._IsKeyEditTargetCurrent(44, &a, 9));
    service._deferredKeyInFlight.steamOverlay = false;
    focusWindow = 2;
    CHECK(!service._IsKeyEditTargetCurrent(44, &a, 9));
    CHECK(!service._IsKeyEditTargetCurrent(44, &a, 0));
    service._pContext = nullptr;
    CHECK(!service._IsKeyEditTargetCurrent(44, &a, 9));
    service._deferredKeyInFlight.focusWindow = 2;
    CHECK(service._IsKeyEditTargetCurrent(44, &a, 9));
    focusWindow = 0;
    CHECK(!service._IsKeyEditTargetCurrent(44, &a, 9));
    service._deferredKeyInFlight.focusWindow = 0;
    CHECK(service._IsKeyEditTargetCurrent(44, &a, 9));
    ++service._deferredKeyFocusGeneration;
    CHECK(!service._IsKeyEditTargetCurrent(44, &a, 9));

    // The overlay can switch logical fields without changing the HWND or top context.
    CHECK(!service._PassThroughGameKey(VK_TAB));
    heldModifier = VK_SHIFT;
    Global::GameCompatMode = false;
    CHECK(!service._PassThroughGameKey(VK_TAB));
    focusWindow = 1;
    CandidateUiLessPolicy::overlayActive = true;
    service._pendingOverlayText = {1, &a};
    CHECK(!service._PassThroughGameKey(VK_BACK) && service.flushed == 1);
    service._pendingOverlayText = {1, &a};
    CandidateUiLessPolicy::overlayActive = false;
    CHECK(!service._PassThroughGameKey(VK_RETURN) && !service._pendingOverlayText.context && service.flushed == 1);
    service._gameInputRange = true;
    CHECK(service._PassThroughGameKey(VK_TAB) && service.resets == 1);
    service._gameInputRange = false;
    service.resets = 0;
    service._localSessionResetPending = false;
    Global::GameCompatMode = true;
    CHECK(!service._PassThroughGameKey('A'));
    CHECK(service._PassThroughGameKey(VK_TAB) && service.resets == 1);
    CHECK(service._PassThroughGameKey(VK_TAB) && service.resets == 1);
    CHECK(!service._shiftHotkeyArmed && !service._backspaceHoldArmed);
    service._localSessionResetPending = false;
    service._hasDeferredKeyInFlight = false;
    CHECK(service._PassThroughGameKey(VK_TAB) && service.resets == 1);
    win32Foreground = false;
    service._deferredKeyDowns.push_back(1);
    CHECK(service._PassThroughGameKey('A') && service.resets == 2);

    std::cout << "Foreground activation, delayed focus and acknowledged cleanup guards passed\n";
    return 0;
}
