// Production write/cancel bodies run with an in-memory text store. No windows or installed TIP.
#include "../src/Composition/InlinePreview.h"
#include "../src/Composition/MultilineCommit.h"
#include "../../engine/contracts/chinese_ascii_spacing.h"
#include "../../engine/contracts/character_width.h"
#include <windows.h>
#include <msctf.h>
#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <functional>
#include <iostream>
#include <optional>
#include <string>
#include <string_view>

struct TestRange
{
    std::wstring text;
    std::function<void()> duringWrite;
    int writes = 0;
    HRESULT writeResult = S_OK;
    void AddRef()
    {
    }
    HRESULT IsEmpty(TfEditCookie, BOOL *empty)
    {
        *empty = text.empty();
        return S_OK;
    }
    HRESULT Collapse(TfEditCookie, TfAnchor)
    {
        return S_OK;
    }
    HRESULT ShiftEndToRange(TfEditCookie, TestRange *, TfAnchor)
    {
        return S_OK;
    }
    void Release()
    {
    }
};

// The generated methods use only this small text-store surface.
#define ITfRange TestRange
struct TestSelection
{
    TestRange *range = nullptr;
    TF_SELECTIONSTYLE style{};
};
#define TF_SELECTION TestSelection
struct TestComposition
{
    TestRange *range;
    HRESULT GetRange(TestRange **out)
    {
        *out = range;
        return S_OK;
    }
};
#define ITfComposition TestComposition
struct TestContext
{
    TestRange range;
    TestComposition composition{&range};
    int starts = 0;
    TestRange *otherSelection = nullptr;
    int selections = 0;
    int references = 1;
    int insertions = 0;
    HRESULT queryResult = S_OK;
    HRESULT insertResult = S_OK;
    std::wstring inserted;
    std::function<void()> onQuery, onInsert;
    void AddRef()
    {
        ++references;
    }
    HRESULT StartComposition(TfEditCookie, TestRange *, void *, TestComposition **out)
    {
        ++starts;
        *out = &composition;
        return S_OK;
    }
    HRESULT QueryInterface(REFIID, void **out)
    {
        *out = nullptr;
        if (queryResult != S_OK)
            return queryResult;
        ++references;
        *out = this;
        if (onQuery)
            onQuery();
        return S_OK;
    }
    void Release()
    {
        --references;
    }
    HRESULT InsertTextAtSelection(TfEditCookie, DWORD flags, const wchar_t *text, LONG length, TestRange **out)
    {
        if (flags == TF_IAS_QUERYONLY && !text && length == 0 && out)
        {
            *out = &range;
            return S_OK;
        }
        if (flags || !out)
            std::abort();
        ++insertions;
        inserted.append(text, length);
        *out = &range;
        if (onInsert)
            onInsert();
        return insertResult;
    }
    HRESULT GetSelection(TfEditCookie, ULONG, ULONG, TestSelection *selection, ULONG *fetched)
    {
        selection->range = otherSelection ? otherSelection : &range;
        *fetched = 1;
        return S_OK;
    }
    HRESULT GetStart(TfEditCookie, TestRange **out)
    {
        *out = &range;
        return S_OK;
    }
    HRESULT SetSelection(TfEditCookie, ULONG, TestSelection *)
    {
        ++selections;
        return S_OK;
    }
};
#define ITfContext TestContext
#define ITfContextComposition TestContext
#define IID_ITfContextComposition IID_ITfInsertAtSelection
#define ITfInsertAtSelection TestContext
#define IID_ITfInsertAtSelection                                                                                       \
    GUID                                                                                                               \
    {                                                                                                                  \
    }
struct CStringRange
{
    std::wstring text;
    void Set(const wchar_t *value, size_t length)
    {
        text.assign(value, length);
    }
    const wchar_t *Get() const
    {
        return text.c_str();
    }
    size_t GetLength() const
    {
        return text.size();
    }
};
struct TestEngine
{
    int purges = 0;
    void PurgeVirtualKey()
    {
        ++purges;
    }
};
namespace GlobalIme
{
std::wstring word_for_creating_word, pending_create_word_preedit;
}
namespace Global
{
std::optional<int> GameCandidateAnchor;
}
static HWND testFocus = reinterpret_cast<HWND>(1);
#define GetFocus() GetTestFocus()
HWND GetTestFocus()
{
    return testFocus;
}
static bool gameForeground = true, sdlWindow = true, overlayActive = false;
static bool rendererLoaded = false, keyboardExport = true;
static int rendererReferences = 0;
#define GetModuleHandleExW GetTestRenderer
#define GetProcAddress GetTestKeyboardQuery
#define FreeLibrary ReleaseTestRenderer
namespace CandidateUiLessPolicy
{
bool IsForegroundTextWindow(HWND window)
{
    return window && gameForeground && window == testFocus;
}
bool IsGameTextWindow(HWND window)
{
    return sdlWindow && IsForegroundTextWindow(window);
}
BOOL GetTestRenderer(DWORD flags, LPCWSTR name, HMODULE *module)
{
    if (flags ||
        std::wstring_view(name) != (sizeof(void *) == 8 ? L"GameOverlayRenderer64.dll" : L"GameOverlayRenderer.dll"))
        std::abort();
    if (!rendererLoaded)
        return FALSE;
    ++rendererReferences;
    *module = reinterpret_cast<HMODULE>(1);
    return TRUE;
}
FARPROC GetTestKeyboardQuery(HMODULE, LPCSTR name)
{
    if (std::string_view(name) != "SteamOverlayIsUsingKeyboard")
        std::abort();
    return keyboardExport ? reinterpret_cast<FARPROC>(+[]() -> BOOL { return overlayActive; }) : nullptr;
}
BOOL ReleaseTestRenderer(HMODULE)
{
    --rendererReferences;
    return TRUE;
}
} // namespace CandidateUiLessPolicy
#define SendMessageW(...) std::abort()
static ULONGLONG tick = 100;
static bool timerActive = false;
static std::wstring posted, batch;
static int rejectAt = -1;
constexpr UINT_PTR TIMER_OVERLAY_TEXT = 9;
#define GetTickCount64() tick
#define SetTimer(hwnd, id, delay, callback) (timerActive = true)
#define KillTimer(hwnd, id) (timerActive = false)
#define PostMessageW PostTestCharacter
BOOL PostTestCharacter(HWND window, UINT message, WPARAM unit, LPARAM repeat)
{
    if (!overlayActive || window != testFocus || message != WM_CHAR || repeat != 1)
        std::abort();
    if (static_cast<int>(posted.size()) == rejectAt)
        return FALSE;
    const auto ch = static_cast<wchar_t>(unit);
    if (batch.find(ch) != std::wstring::npos)
        std::abort(); // An overlay that coalesces same-tick characters would lose this one.
    batch += ch;
    posted += ch;
    return TRUE;
}
namespace MsimeStats
{
int ClassifyText(const wchar_t *, size_t)
{
    return 0;
}
void QueueStatisticsEvent(int)
{
}
} // namespace MsimeStats
HRESULT SafeRangeSetText(TestRange *range, TfEditCookie, DWORD, const wchar_t *text, LONG length)
{
    ++range->writes;
    range->text.assign(text, length);
    if (range->duringWrite)
        range->duringWrite();
    return range->writeResult;
}
HRESULT SafeRangeGetText(TestRange *range, TfEditCookie, DWORD, wchar_t *text, ULONG length, ULONG *fetched)
{
    *fetched = (std::min)(length, static_cast<ULONG>(range->text.size()));
    std::copy_n(range->text.data(), *fetched, text);
    return S_OK;
}

void DebugTsfIssue47(const wchar_t *, uint64_t, UINT, wchar_t, UINT, UINT, int, BOOL, size_t, HRESULT, uint64_t)
{
}

bool IsDeliveredServerRequestId(uint64_t requestId)
{
    return requestId != 0 && requestId != UINT64_MAX;
}

class CMetasequoiaIME
{
  public:
    TestEngine engine;
    TestEngine *_pCompositionProcessorEngine = &engine;
    TestComposition composition{nullptr};
    TestComposition *_pComposition = nullptr;
    TestRange *_gameInputRange = nullptr;
    BOOL _IsComposing() const
    {
        return _pComposition || _gameInputRange;
    }
    InlinePreview _inlinePreview = InlinePreview::None;
    int _gaDisplayAttributeInput = 0;
    int cancels = 0;
    int commits = 0;
    int multilineCommits = 0;
    HRESULT endResult = S_OK;
    HWND _compositionFocusWindow = testFocus;
    bool _compositionSteamOverlay = false;
    HWND _msgWndHandle = testFocus;
    struct PendingOverlayText
    {
        HWND window = nullptr;
        TestContext *context = nullptr;
        uint64_t focusToken = 0;
        std::wstring text;
    } _pendingOverlayText;
    ULONGLONG _lastOverlayPostTick = 0;
    void _CancelOverlayText();
    void _DrainOverlayText(bool);
    bool _PostOverlayText(HWND, TestContext *, uint64_t, std::wstring_view, bool);
    bool _IsServerUnavailableFallbackActive() const
    {
        return false;
    }
    void _SaveCompositionContext(TestContext *)
    {
    }
    void _SetComposition(TestComposition *value, TestRange *range, bool overlay)
    {
        ++epoch;
        _pComposition = value;
        _gameInputRange = range;
        _compositionSteamOverlay = overlay;
        _compositionFocusWindow = testFocus;
    }
    uint64_t focusToken = 1;
    std::function<void()> onEnd;
    uint64_t _CaptureFocusSessionToken() const
    {
        return focusToken;
    }
    bool _IsKeyEditTargetCurrent(uint64_t token, TestContext *, uint64_t) const
    {
        return token == focusToken;
    }
    bool _IsRangeCovered(TfEditCookie, TestRange *selection, TestRange *target)
    {
        return selection == target;
    }
    uint64_t epoch = 1;
    uint64_t _CaptureCompositionEpoch() const
    {
        return epoch;
    }
    bool _IsCompositionEpochCurrent(uint64_t expected) const
    {
        return epoch == expected;
    }
    uint64_t _lastCandidateRequestId = 0;
    uint64_t _deferredKeyFocusGeneration = 1;
    HRESULT _CommitGameCandidate(TfEditCookie, TestContext *, const std::wstring &);
    HRESULT _CommitCandidateText(TfEditCookie, TestContext *, const std::wstring &, bool * = nullptr, uint64_t = 0);
    HRESULT _CommitMultilineCandidate(TfEditCookie, TestContext *, const std::wstring &)
    {
        ++multilineCommits;
        _pComposition = nullptr;
        return S_OK;
    }
    HRESULT _AddComposingAndChar(TfEditCookie, TestContext *, CStringRange *, InlinePreview = InlinePreview::None);
    HRESULT _AddCharAndFinalize(TfEditCookie, TestContext *, CStringRange *, bool = false);
    HRESULT _InsertTextToComposition(TfEditCookie, TestContext *, CStringRange *, bool = false,
                                     InlinePreview = InlinePreview::None);
    // Voice preview and commit must not call this at all. Returning the
    // converted text makes a regression show up in the value checks below.
    std::wstring _ApplyCharacterWidthForCommit(const std::wstring &text)
    {
        return FanyImeCharacterWidth::ToFullWidth(text);
    }
    HRESULT _HandleUpdateVoiceComposition(TfEditCookie, TestContext *, const std::wstring &);
    HRESULT _HandleCommitVoiceComposition(TfEditCookie, TestContext *, const std::wstring &);
    HRESULT _HandleCancelVoiceComposition(TfEditCookie, TestContext *);
    void _StartComposition(TestContext *context)
    {
        ++epoch;
        composition.range = &context->range;
        _pComposition = &composition;
    }
    void _DeleteCandidateList(BOOL, TestContext *)
    {
    }
    void _SetCompositionDisplayAttributesForRange(TfEditCookie, TestContext *, TestRange *, int)
    {
    }
    BOOL _FindComposingRange(TfEditCookie, TestContext *, TestRange *, TestRange **out)
    {
        *out = nullptr;
        return FALSE;
    }
    void _SetInputString(TfEditCookie ec, TestContext *context, TestRange *, CStringRange *text, BOOL)
    {
        SafeRangeSetText(&context->range, ec, 0, text->Get(), static_cast<LONG>(text->GetLength()));
    }
    HRESULT _HandleCancel(TfEditCookie, TestContext *context)
    {
        ++cancels;
        context->range.text.clear();
        _pComposition = nullptr;
        return S_OK;
    }
    HRESULT _HandleCompleteCommitFirst(TfEditCookie, TestContext *, bool = false)
    {
        if (endResult != S_OK)
            return endResult;
        ++commits;
        _pComposition = nullptr;
        _gameInputRange = nullptr;
        ++epoch;
        if (onEnd)
            onEnd();
        return S_OK;
    }
    // 中英文间加空格：直接写入（没有组合）时由 _AddCharAndFinalize 自己决定首尾补不补。
    bool spacingActive = false;
    FanyImeChineseAsciiSpacing::Padding spacingPadding;
    std::wstring remembered;
    bool _IsChineseAsciiSpacingActive() const
    {
        return spacingActive;
    }
    FanyImeChineseAsciiSpacing::Padding _DecideChineseAsciiSpacing(TfEditCookie, TestContext *, TestRange *,
                                                                   std::wstring_view)
    {
        return spacingPadding;
    }
    void _RememberChineseAsciiSpacingText(std::wstring_view written)
    {
        remembered.assign(written);
    }
    void _ForgetChineseAsciiSpacingMemory()
    {
        remembered.clear();
    }
};

struct CStartCompositionEditSession
{
    CMetasequoiaIME *_pTextService;
    TestContext *_pContext;
    bool _keyboard = true;
    HRESULT DoEditSession(TfEditCookie);
};

#include "voice_ownership_source.h"

int main()
{
    int failures = 0;
    auto check = [&](bool ok, const char *label) {
        std::cout << (ok ? "PASS " : "FAIL ") << label << '\n';
        failures += !ok;
    };
    // An overlay can forward both the game's non-empty composition end and the
    // corresponding insertion. Check the two events independently of request ids.
    for (const bool independent : {false, true})
    {
        if (independent)
            Global::GameCandidateAnchor = 1;
        CMetasequoiaIME ime;
        TestContext target;
        int bodyWrites = 0, nonemptyEnds = 0;
        target.range.duringWrite = [&] { bodyWrites += !target.range.text.empty(); };
        ime.onEnd = [&] { nonemptyEnds += !target.range.text.empty(); };
        for (uint64_t request : {61u, 62u})
        {
            ime._StartComposition(&target);
            target.range.text = L"nihao";
            check(ime._CommitCandidateText(0, &target, L"你好", nullptr, request) == S_OK &&
                      target.range.text == L"你好" && !ime._pComposition,
                  "one selection produces one completed word");
        }
        check(bodyWrites == 2 && nonemptyEnds == (independent ? 0 : 2),
              "independent game UI never submits the body through composition end");
    }
    for (int change = 0; change < 4; ++change)
    {
        CMetasequoiaIME ime;
        TestContext target, next;
        ime._StartComposition(&target);
        target.range.text = L"nihao";
        next.range.text = L"untouched";
        ime.onEnd = [&] {
            if (change == 0)
                ++ime.focusToken;
            if (change == 1)
                testFocus = reinterpret_cast<HWND>(2);
            if (change == 2)
                target.otherSelection = &next.range;
            if (change == 3)
                ime._StartComposition(&next);
        };
        bool completed = true;
        const HRESULT hr = ime._CommitCandidateText(0, &target, L"你好", &completed, 71);
        check(!completed && target.range.text.empty() && next.range.text == L"untouched" && next.range.writes == 0,
              "a changed target between clearing and inserting receives no candidate");
        if (change == 3)
            check(hr == S_OK && ime._pComposition && ime._pComposition->range == &next.range,
                  "a replacement composition survives without scheduling a failure reset");
        testFocus = reinterpret_cast<HWND>(1);
    }
    for (int failure = 0; failure < 4; ++failure)
    {
        CMetasequoiaIME ime;
        TestContext target;
        ime._StartComposition(&target);
        target.range.text = L"nihao";
        int bodyWrites = 0;
        if (failure == 1)
            ime.endResult = E_FAIL;
        target.range.duringWrite = [&] {
            if (target.range.text.empty())
            {
                if (failure == 0)
                {
                    target.range.text = L"nihao";
                    target.range.writeResult = E_FAIL;
                }
                if (failure == 2)
                {
                    ime._pComposition = nullptr;
                    ++ime.epoch;
                }
                return;
            }
            ++bodyWrites;
            if (failure == 3)
                target.range.writeResult = E_FAIL;
        };
        bool completed = false;
        const HRESULT hr = ime._CommitCandidateText(0, &target, L"你好", &completed, 81);
        ime._CommitCandidateText(0, &target, L"你好", nullptr, 81);
        check(bodyWrites == (failure >= 2 ? 1 : 0) && completed == (failure == 2) && (hr == S_OK) == (failure == 2) &&
                  ime.commits == (failure == 3 ? 1 : 0),
              "failed clear/end abort, host termination is respected, and an ambiguous insert never retries");
    }
    Global::GameCandidateAnchor.reset();
    overlayActive = true;
    check(!CandidateUiLessPolicy::IsSteamOverlayTextWindow(testFocus), "desktop without the renderer stays on TSF");
    rendererLoaded = true;
    keyboardExport = false;
    check(!CandidateUiLessPolicy::IsSteamOverlayTextWindow(testFocus) && !rendererReferences,
          "a renderer without a keyboard query is not proof of an active overlay");
    keyboardExport = true;
    // A non-SDL game and an SDL game can both lend their keyboard to Steam. The former
    // has neither a game profile nor a usable anchor. Neither should open a TSF composition.
    for (bool sdl : {false, true})
    {
        sdlWindow = sdl;
        if (sdl)
            Global::GameCandidateAnchor = 1;
        overlayActive = true;
        for (const std::wstring word : {L"你好", L"你好，", L"额额额", L"我爱我家", L"你好你好", L"😀😁", L"😀😀"})
        {
            CMetasequoiaIME ime;
            TestContext target;
            CStartCompositionEditSession start{&ime, &target};
            posted.clear();
            batch.clear();
            for (uint64_t id : {301u, 302u})
            {
                start.DoEditSession(0);
                bool completed = false;
                ime._CommitCandidateText(0, &target, word, &completed, id);
                ime._CommitCandidateText(0, &target, word, nullptr, id);
                check(completed && !target.starts && !target.insertions && !target.range.writes && !target.selections,
                      "overlay selection uses no implicit or explicit TSF result");
            }
            for (int i = 0; timerActive && i < 10; ++i)
            {
                check(!batch.empty() && !IS_HIGH_SURROGATE(batch.back()), "overlay batch ends on a complete scalar");
                batch.clear();
                tick += 16;
                ime._DrainOverlayText(false);
            }
            check(!timerActive && target.references == 1 && posted == word + word && ime.commits == 2,
                  "two same-tick selections remain distinct and ordered");
        }
        overlayActive = false;
        CMetasequoiaIME ime;
        TestContext target;
        CStartCompositionEditSession start{&ime, &target};
        start.DoEditSession(0);
        ime._CommitCandidateText(0, &target, L"你好", nullptr, 303);
        check(sdl ? target.starts == 0 && target.insertions == 1 : target.starts == 1 && target.range.writes == 1,
              "overlay closed: preserve SDL whole-word delivery and ordinary TSF preedit");
    }
    Global::GameCandidateAnchor.reset();
    {
        CMetasequoiaIME ime;
        TestContext target;
        target.range.text = L"selected game text";
        overlayActive = true;
        batch.clear();
        posted.clear();
        CStartCompositionEditSession start{&ime, &target};
        start.DoEditSession(0);
        ime._CommitCandidateText(0, &target, L"你好", nullptr, 305);
        check(posted == L"你好" && !target.starts && !target.insertions && !target.range.writes &&
                  target.range.text == L"selected game text",
              "overlay text does not replace a selection in the game");
        ++tick;
        batch.clear();
        CStringRange punctuation{L"，"};
        check(ime._AddCharAndFinalize(0, &target, &punctuation) == S_OK && posted == L"你好，" &&
                  target.range.text == L"selected game text",
              "standalone punctuation follows the same single overlay channel");
        target.onQuery = [] { overlayActive = false; };
        start.DoEditSession(0);
        check(!ime._IsComposing() && !target.starts, "a keyboard handoff during the range query cancels the start");
    }
    for (int scenario = 0; scenario < 8; ++scenario)
    {
        CMetasequoiaIME ime;
        TestContext target, other;
        overlayActive = true;
        posted.clear();
        batch.clear();
        CStartCompositionEditSession start{&ime, &target};
        start.DoEditSession(0);
        if (scenario == 0)
            overlayActive = false; // Still the same foreground SDL HWND.
        if (scenario == 1)
            target.otherSelection = &other.range;
        if (scenario == 2)
            rejectAt = 1;
        ime._CommitCandidateText(0, &target, L"你好你好", nullptr, 304);
        ime._CommitCandidateText(0, &target, L"你好你好", nullptr, 304);
        ime._DrainOverlayText(false);
        if (scenario == 3)
            overlayActive = false;
        if (scenario == 4)
            ++ime.focusToken;
        if (scenario == 5)
            gameForeground = false;
        if (scenario == 6)
            ime._CancelOverlayText();
        tick += scenario == 7 ? 500 : 16;
        batch.clear();
        ime._DrainOverlayText(false);
        check(posted == (scenario < 2    ? L""
                         : scenario == 2 ? L"你"
                                         : L"你好") &&
                  !timerActive && target.references == 1 && !target.insertions && !target.range.writes,
              "an overlay transition, changed target or failed queue never falls back to game text");
        rejectAt = -1;
        gameForeground = true;
        overlayActive = false;
    }
    for (auto word :
         {L"你好", L"额额额", L"你好你好", L"我爱我家", L"你你好好", L"😀😀", L"😀😁", L"哈哈哈哈哈哈哈哈哈哈"})
    {
        CMetasequoiaIME ime;
        TestContext target;
        for (int i = 1; i <= 2; ++i)
        {
            ime._gameInputRange = &target.range;
            bool completed = false;
            ime._CommitCandidateText(0, &target, word, &completed, 110 + i);
            ime._CommitCandidateText(0, &target, word, nullptr, 110 + i);
            check(completed && target.insertions == i && ime.commits == i && target.references == 1 &&
                      target.inserted == (i == 1 ? std::wstring(word) : std::wstring(word) + word),
                  "one complete insertion per selection, including a repeated selection");
        }
    }
    for (int scenario = 0; scenario < 15; ++scenario)
    {
        CMetasequoiaIME ime;
        TestContext target, other;
        ime._gameInputRange = &target.range;
        gameForeground = scenario != 1;
        if (scenario == 2)
            target.otherSelection = &other.range;
        if (scenario == 8)
            target.range.text = L"changed";
        if (scenario == 9)
            target.queryResult = E_NOINTERFACE;
        if (scenario == 10)
            target.insertResult = E_FAIL;
        target.onQuery = [&] {
            if (scenario == 3)
                testFocus = reinterpret_cast<HWND>(2);
            if (scenario == 4)
                ++ime.focusToken;
            if (scenario == 11)
                target.otherSelection = &other.range;
            if (scenario == 12)
                ++ime._deferredKeyFocusGeneration;
        };
        target.onInsert = [&] {
            if (scenario == 5)
                ime._CommitCandidateText(0, &target, L"你好", nullptr, 101);
            if (scenario == 13)
                ++ime.focusToken;
            if (scenario == 14)
            {
                ++ime.epoch;
                ime._gameInputRange = &other.range;
            }
        };
        const std::wstring text = scenario == 6 ? L"问\r题" : scenario == 7 ? L"😀你好" : L"你好";
        bool completed = false;
        ime._CommitCandidateText(0, &target, text, &completed, 101);
        ime._CommitCandidateText(0, &target, text, nullptr, 101);
        const bool finished = scenario == 0 || scenario == 5 || scenario == 7;
        const bool written = finished || scenario == 10 || scenario == 13 || scenario == 14;
        check(target.inserted == (written ? text : L"") && target.insertions == written && completed == finished &&
                  !other.insertions && !target.range.writes && !other.range.writes && target.selections == finished &&
                  (scenario != 14 || ime._gameInputRange == &other.range) && target.references == 1,
              "stale targets are rejected and a late failure never resends or edits the replacement");
        testFocus = reinterpret_cast<HWND>(1);
        gameForeground = true;
    }
    for (const HRESULT result : {S_OK, E_FAIL})
    {
        for (const bool restart : {false, true})
        {
            CMetasequoiaIME ime;
            TestContext previous, next;
            ime._StartComposition(&previous);
            previous.range.writeResult = result;
            previous.range.duringWrite = [&] {
                ime._pComposition = nullptr;
                ++ime.epoch;
                if (restart)
                    ime._StartComposition(&next);
            };
            bool completed = true;
            check(ime._CommitCandidateText(0, &previous, L"test", &completed) == S_OK && !completed &&
                      previous.range.writes == 1 && previous.selections == 0 && next.range.writes == 0 &&
                      ime.commits == 0 &&
                      (restart ? ime._pComposition && ime._pComposition->range == &next.range : !ime._pComposition),
                  "host termination during commit never replays a candidate or finalizes a newer composition");
        }
    }
    {
        CMetasequoiaIME ime;
        TestContext target;
        bool completed = false;
        check(ime._CommitCandidateText(0, &target, L"test", &completed) == S_OK && completed &&
                  target.range.writes == 1 && target.range.text == L"test",
              "a candidate without a composition is inserted once at the selection");
        ime._StartComposition(&target);
        completed = false;
        check(ime._CommitCandidateText(0, &target, L"a\nb", &completed) == S_OK && completed &&
                  ime.multilineCommits == 1 && target.range.writes == 1,
              "multiline completion permits the caller to continue without inserting again");
        ime._StartComposition(&target);
        const std::wstring phrase(200, L'a');
        ime._CommitCandidateText(0, &target, phrase, &completed, 306);
        ime._CommitCandidateText(0, &target, phrase, nullptr, 306);
        check(completed && ime.multilineCommits == 2 && target.range.writes == 1,
              "a long single-line phrase bypasses the composition exactly once");
    }
    for (const bool accepted : {false, true})
    {
        CMetasequoiaIME ime;
        TestContext target;
        ime._StartComposition(&target);
        target.range.writeResult = E_FAIL;
        if (!accepted)
            target.range.duringWrite = [&] { target.range.text = L"test-more"; };
        bool completed = false;
        const HRESULT result = ime._CommitCandidateText(0, &target, L"test", &completed);
        check(target.range.writes == 1 && completed == accepted && ime.commits == (accepted ? 1 : 0) &&
                  result == (accepted ? S_OK : E_FAIL),
              "an ambiguous write is confirmed by the exact original range, never retried");
    }
    {
        CMetasequoiaIME ime;
        TestContext target;
        for (int i = 1; i <= 2; ++i)
        {
            ime._StartComposition(&target);
            check(ime._CommitCandidateText(0, &target, L"test") == S_OK && target.range.writes == i && ime.commits == i,
                  "separate selections of the same candidate must each commit once");
        }
    }
    {
        CMetasequoiaIME ime;
        TestContext target;
        ime._StartComposition(&target);
        target.range.duringWrite = [&] {
            if (target.range.writes == 1)
                ime._CommitCandidateText(0, &target, L"test", nullptr, 51);
        };
        ime._CommitCandidateText(0, &target, L"test", nullptr, 51);
        ime._CommitCandidateText(0, &target, L"test", nullptr, 51);
        check(target.range.writes == 1 && ime.commits == 1, "a reentrant or late reply cannot repeat a write");
        ime._StartComposition(&target);
        ime._CommitCandidateText(0, &target, L"test", nullptr, 52);
        check(target.range.writes == 2 && ime.commits == 2, "a new request may commit the same text");
    }
    for (const bool preedit : {false, true})
    {
        for (const bool replace : {false, true})
        {
            CMetasequoiaIME ime;
            TestContext target, next;
            ime._StartComposition(&target);
            target.range.writeResult = E_FAIL;
            if (replace)
                target.range.duringWrite = [&] { ime._StartComposition(&next); };
            CStringRange text{L"test"};
            const HRESULT result =
                preedit ? ime._AddComposingAndChar(0, &target, &text) : ime._AddCharAndFinalize(0, &target, &text);
            check(target.range.writes == 1 && next.range.writes == 0 &&
                      (replace ? target.selections == 0 && result != S_OK : result == S_OK),
                  "a failed composition write never falls through to the current selection");
        }
    }
    // Cover each ordinary write entry, including candidate/punctuation and explicit commits.
    for (int entry = 0; entry != 3; ++entry)
    {
        CMetasequoiaIME service;
        TestContext context;
        check(service._HandleUpdateVoiceComposition(0, &context, L"voice") == S_OK &&
                  service._inlinePreview == InlinePreview::Voice && context.range.text == L"voice",
              "voice update owns the preview");
        bool voiceMarkerDuringWrite = true;
        context.range.duringWrite = [&] { voiceMarkerDuringWrite = service._inlinePreview == InlinePreview::Voice; };
        CStringRange keyboard{L"keyboard"};
        HRESULT hr = entry == 0   ? service._AddComposingAndChar(0, &context, &keyboard)
                     : entry == 1 ? service._AddCharAndFinalize(0, &context, &keyboard)
                                  : service._InsertTextToComposition(0, &context, &keyboard);
        check(hr == S_OK && !voiceMarkerDuringWrite && service._inlinePreview != InlinePreview::Voice,
              "ordinary write releases voice ownership before reentrant host callbacks");
        int purges = service.engine.purges;
        check(service._HandleCancelVoiceComposition(0, &context) == S_OK && service.cancels == 0 &&
                  service.engine.purges == purges && context.range.text == L"keyboard",
              "late voice cancel preserves keyboard text and engine state");
        GlobalIme::word_for_creating_word = L"keyboard word";
        GlobalIme::pending_create_word_preedit = L"keyboard pending";
        check(service._HandleUpdateVoiceComposition(0, &context, L"late preview") == S_OK &&
                  service._inlinePreview != InlinePreview::Voice && context.range.text == L"keyboard" &&
                  service.engine.purges == purges,
              "late voice update cannot reclaim keyboard composition");
        for (const std::wstring text : {std::wstring(), std::wstring(L"late result")})
        {
            check(service._HandleCommitVoiceComposition(0, &context, text) == S_OK && service.commits == 0 &&
                      context.range.text == L"keyboard" && service.engine.purges == purges &&
                      GlobalIme::word_for_creating_word == L"keyboard word" &&
                      GlobalIme::pending_create_word_preedit == L"keyboard pending",
                  "late voice commit preserves keyboard text and pending word state");
        }
    }
    CMetasequoiaIME typing;
    TestContext editor;
    typing._StartComposition(&editor);
    CStringRange spelling;
    spelling.Set(L"dazi", 4);
    InlinePreview duringWrite = InlinePreview::None;
    editor.range.duringWrite = [&] { duringWrite = typing._inlinePreview; };
    typing._AddComposingAndChar(0, &editor, &spelling, InlinePreview::Spelling);
    check(duringWrite == InlinePreview::Spelling, "a host ending an unselected spelling sees a disposable preview");
    CStringRange candidate;
    candidate.Set(L"打字", 2);
    typing._InsertTextToComposition(0, &editor, &candidate);
    check(duringWrite == InlinePreview::None && editor.range.text == L"打字",
          "a host ending the candidate write sees committed text");

    CMetasequoiaIME service;
    TestContext context;
    service._HandleUpdateVoiceComposition(0, &context, L"first");
    bool voiceMarkerDuringWrite = false;
    context.range.duringWrite = [&] { voiceMarkerDuringWrite = service._inlinePreview == InlinePreview::Voice; };
    service._HandleUpdateVoiceComposition(0, &context, L"second");
    check(voiceMarkerDuringWrite && context.range.text == L"second", "streaming update retains voice ownership");
    service._HandleCancelVoiceComposition(0, &context);
    check(service.cancels == 1 && context.range.text.empty() && service._inlinePreview != InlinePreview::Voice,
          "voice cancellation still removes its own preview");
    service._HandleCancelVoiceComposition(0, &context);
    check(service.cancels == 1, "duplicate cancellation is harmless");
    service._HandleUpdateVoiceComposition(0, &context, L"new voice");
    service._HandleCommitVoiceComposition(0, &context, L"final voice");
    check(service.commits == 1 && service._inlinePreview != InlinePreview::Voice &&
              context.range.text == L"final voice",
          "a live voice composition still commits normally");

    // 直接写入时按两侧补空格，写进文档和记下来的都是补过的文字；开关关着原样写。
    CMetasequoiaIME spacing;
    TestContext document;
    CStringRange python;
    python.Set(L"Python", 6);
    spacing.spacingActive = true;
    spacing.spacingPadding.before = true;
    spacing.spacingPadding.after = true;
    check(spacing._AddCharAndFinalize(0, &document, &python) == S_OK && document.range.text == L" Python " &&
              spacing.remembered == L" Python ",
          "direct write pads both edges and remembers the written text");
    spacing.spacingActive = false;
    check(spacing._AddCharAndFinalize(0, &document, &python) == S_OK && document.range.text == L"Python" &&
              spacing.remembered.empty(),
          "spacing off writes the text unchanged and forgets the memory");
    check(!rendererReferences, "every renderer query releases its temporary reference");
    return failures ? 1 : 0;
}
