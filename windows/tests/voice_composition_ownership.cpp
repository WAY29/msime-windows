// Production write/cancel bodies run with an in-memory text store. No windows or installed TIP.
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
struct TestContext
{
    int references = 1;
    void AddRef()
    {
        ++references;
    }
    void Release()
    {
        --references;
    }
    TestRange range;
    TestRange *otherSelection = nullptr;
    int selections = 0;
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
struct TestComposition
{
    TestRange *range;
    HRESULT GetRange(TestRange **out)
    {
        *out = range;
        return S_OK;
    }
};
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
static std::wstring gameCharacters;
static std::wstring queuedCharacters;
static std::wstring overlayBatch;
static std::wstring overlayText;
static ULONGLONG tick = 100;
static bool timerActive = false;
static bool timerAvailable = true;
constexpr UINT_PTR TIMER_GAME_TEXT = 9;
#define GetTickCount64() tick
#define SetTimer(hwnd, id, delay, callback) (timerActive = timerAvailable)
#define KillTimer(hwnd, id) (timerActive = false)
static int rejectAt = -1;
static std::function<void()> afterCharacter;
static bool gameForeground = true;
namespace CandidateUiLessPolicy
{
bool IsGameTextWindow(HWND window)
{
    return window && gameForeground && window == testFocus;
}
} // namespace CandidateUiLessPolicy
#define SendMessageW SendTestCharacter
void SendTestCharacter(HWND, UINT, uintptr_t unit, intptr_t)
{
    gameCharacters.push_back(static_cast<wchar_t>(unit));
}
#define PostMessageW PostTestCharacter
BOOL PostTestCharacter(HWND window, UINT message, uintptr_t unit, intptr_t repeat)
{
    if (window != testFocus || message != WM_CHAR || repeat != 1)
        std::abort();
    if (static_cast<int>(queuedCharacters.size()) == rejectAt)
        return FALSE;
    queuedCharacters.push_back(static_cast<wchar_t>(unit));
    if (overlayBatch.find(static_cast<wchar_t>(unit)) == std::wstring::npos)
        overlayText.push_back(static_cast<wchar_t>(unit));
    overlayBatch.push_back(static_cast<wchar_t>(unit));
    if (afterCharacter)
        afterCharacter();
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
    bool _voiceCompositionActive = false;
    int _gaDisplayAttributeInput = 0;
    int cancels = 0;
    int commits = 0;
    int multilineCommits = 0;
    HRESULT endResult = S_OK;
    HWND _compositionFocusWindow = testFocus;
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
    HWND _msgWndHandle = testFocus;
    uint64_t _deferredKeyFocusGeneration = 1;
    struct PendingGameText
    {
        HWND window = nullptr;
        TestContext *context = nullptr;
        uint64_t focusToken = 0;
        ULONGLONG postedAt = 0;
        std::wstring text;
    } _pendingGameText;
    void _CancelPendingGameText();
    void _RunPendingGameText(bool);
    bool _PostGameText(HWND, TestContext *, uint64_t, std::wstring_view, bool);
    HRESULT _CommitGameCandidate(TfEditCookie, TestContext *, const std::wstring &);
    HRESULT _CommitCandidateText(TfEditCookie, TestContext *, const std::wstring &, bool * = nullptr, uint64_t = 0);
    HRESULT _CommitMultilineCandidate(TfEditCookie, TestContext *, const std::wstring &)
    {
        ++multilineCommits;
        _pComposition = nullptr;
        return S_OK;
    }
    HRESULT _AddComposingAndChar(TfEditCookie, TestContext *, CStringRange *, bool = false);
    HRESULT _AddCharAndFinalize(TfEditCookie, TestContext *, CStringRange *, bool = false);
    HRESULT _InsertTextToComposition(TfEditCookie, TestContext *, CStringRange *, bool = false, bool = false);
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
    // A foreground overlay can consume queued characters before SDL dispatch. A direct
    // call to the game's window procedure would leak the whole message to the game.
    for (int scenario = 0; scenario < 12; ++scenario)
    {
        CMetasequoiaIME ime;
        TestContext target, other;
        ime._gameInputRange = &target.range;
        gameCharacters.clear();
        queuedCharacters.clear();
        rejectAt = scenario == 9 ? 0 : scenario == 10 ? 1 : -1;
        gameForeground = scenario != 1;
        if (scenario == 2)
            target.otherSelection = &other.range;
        if (scenario == 8)
            target.range.text = L"changed";
        afterCharacter = [&] {
            if (scenario == 3)
                testFocus = reinterpret_cast<HWND>(2);
            if (scenario == 4)
                ++ime.focusToken;
            if (scenario == 5)
                ime._CommitCandidateText(0, &target, L"你好", nullptr, 101);
        };
        const std::wstring text = scenario == 6 ? L"问\r题" : scenario == 7 ? L"😀你好" : L"你好";
        bool completed = false;
        ime._CommitCandidateText(0, &target, text, &completed, 101);
        ime._CommitCandidateText(0, &target, text, nullptr, 101);
        const bool delivered = scenario == 0 || scenario == 5 || scenario == 7 || scenario == 11;
        const std::wstring expected = delivered ? text : scenario == 3 || scenario == 4 || scenario == 10 ? L"你" : L"";
        const bool overlay = scenario != 11;
        std::wstring overlayCharacters;
        (overlay ? overlayCharacters : gameCharacters) += queuedCharacters;
        check(gameCharacters == (overlay ? L"" : expected) && overlayCharacters == (overlay ? expected : L"") &&
                  completed == delivered && !target.range.writes && !other.range.writes && target.selections == 0 &&
                  (!delivered || !ime._IsComposing()),
              "only the queue consumer receives the text, even on partial delivery or re-entry");
        testFocus = reinterpret_cast<HWND>(1);
        gameForeground = true;
        afterCharacter = {};
    }
    // Model an overlay coalescing matching WM_CHAR messages within a single clock tick.
    for (const auto *word : {L"额额额", L"你好你好", L"我爱我家", L"你你好好", L"😀😀", L"😀😁", L"你好吗"})
    {
        CMetasequoiaIME ime;
        TestContext target;
        ime._gameInputRange = &target.range;
        queuedCharacters.clear();
        overlayBatch.clear();
        overlayText.clear();
        bool completed = false;
        ime._CommitCandidateText(0, &target, word, &completed, 121);
        ime._CommitCandidateText(0, &target, word, nullptr, 121);
        for (int i = 0; i < 4 && timerActive; ++i)
        {
            overlayBatch.clear();
            tick += 16;
            ime._RunPendingGameText(false);
        }
        check(completed && queuedCharacters == word && overlayText == word && ime.commits == 1 && !timerActive &&
                  target.references == 1,
              "a single selection retains adjacent and nonadjacent repeated characters in the overlay");
    }
    {
        CMetasequoiaIME ime;
        TestContext target;
        queuedCharacters.clear();
        overlayText.clear();
        overlayBatch.clear();
        for (const auto id : {201u, 202u})
        {
            ime._gameInputRange = &target.range;
            ime._CommitCandidateText(0, &target, L"我爱我家", nullptr, id);
        }
        for (int i = 0; i < 8 && timerActive; ++i)
        {
            overlayBatch.clear();
            tick += 16;
            ime._RunPendingGameText(false);
        }
        check(overlayText == L"我爱我家我爱我家" && queuedCharacters == overlayText && target.references == 1 &&
                  ime.commits == 2,
              "two separate rapid selections stay in order without coalescing across words");
    }
    for (int scenario = 0; scenario < 9; ++scenario)
    {
        CMetasequoiaIME ime;
        TestContext target;
        queuedCharacters.clear();
        ime._gameInputRange = &target.range;
        timerAvailable = scenario != 6;
        ime._CommitCandidateText(0, &target, L"你好你好", nullptr, 131);
        ime._RunPendingGameText(false);
        check(queuedCharacters == (timerAvailable ? L"你好" : L"你好你好"),
              "a same-tick timer cannot release a duplicate and a failed timer cannot strand text");
        if (scenario == 0)
            ++ime.focusToken;
        if (scenario == 1)
            testFocus = reinterpret_cast<HWND>(2);
        if (scenario == 2)
            gameForeground = false;
        if (scenario == 3)
            ime._CancelPendingGameText();
        if (scenario == 4)
            rejectAt = 3;
        tick += scenario == 5 ? 1000 : 16;
        if (scenario == 7)
            ime._RunPendingGameText(true);
        if (scenario == 8)
        {
            ime._gameInputRange = &target.range;
            ime._CommitCandidateText(0, &target, L"呀", nullptr, 132);
        }
        ime._RunPendingGameText(false);
        ime._RunPendingGameText(false);
        const auto *expected = scenario == 4   ? L"你好你"
                               : scenario == 8 ? L"你好你好呀"
                               : scenario >= 6 ? L"你好你好"
                                               : L"你好";
        check(queuedCharacters == expected && !timerActive && target.references == 1,
              "pending text stays ordered and never retries or survives a changed target");
        testFocus = reinterpret_cast<HWND>(1);
        gameForeground = timerAvailable = true;
        rejectAt = -1;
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
        check(service._HandleUpdateVoiceComposition(0, &context, L"voice") == S_OK && service._voiceCompositionActive &&
                  context.range.text == L"voice",
              "voice update owns the preview");
        bool voiceMarkerDuringWrite = true;
        context.range.duringWrite = [&] { voiceMarkerDuringWrite = service._voiceCompositionActive; };
        CStringRange keyboard{L"keyboard"};
        HRESULT hr = entry == 0   ? service._AddComposingAndChar(0, &context, &keyboard)
                     : entry == 1 ? service._AddCharAndFinalize(0, &context, &keyboard)
                                  : service._InsertTextToComposition(0, &context, &keyboard);
        check(hr == S_OK && !voiceMarkerDuringWrite && !service._voiceCompositionActive,
              "ordinary write releases voice ownership before reentrant host callbacks");
        int purges = service.engine.purges;
        check(service._HandleCancelVoiceComposition(0, &context) == S_OK && service.cancels == 0 &&
                  service.engine.purges == purges && context.range.text == L"keyboard",
              "late voice cancel preserves keyboard text and engine state");
        GlobalIme::word_for_creating_word = L"keyboard word";
        GlobalIme::pending_create_word_preedit = L"keyboard pending";
        check(service._HandleUpdateVoiceComposition(0, &context, L"late preview") == S_OK &&
                  !service._voiceCompositionActive && context.range.text == L"keyboard" &&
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
    CMetasequoiaIME service;
    TestContext context;
    service._HandleUpdateVoiceComposition(0, &context, L"first");
    bool voiceMarkerDuringWrite = false;
    context.range.duringWrite = [&] { voiceMarkerDuringWrite = service._voiceCompositionActive; };
    service._HandleUpdateVoiceComposition(0, &context, L"second");
    check(voiceMarkerDuringWrite && context.range.text == L"second", "streaming update retains voice ownership");
    service._HandleCancelVoiceComposition(0, &context);
    check(service.cancels == 1 && context.range.text.empty() && !service._voiceCompositionActive,
          "voice cancellation still removes its own preview");
    service._HandleCancelVoiceComposition(0, &context);
    check(service.cancels == 1, "duplicate cancellation is harmless");
    service._HandleUpdateVoiceComposition(0, &context, L"new voice");
    service._HandleCommitVoiceComposition(0, &context, L"final voice");
    check(service.commits == 1 && !service._voiceCompositionActive && context.range.text == L"final voice",
          "a live voice composition still commits normally");
    return failures ? 1 : 0;
}
