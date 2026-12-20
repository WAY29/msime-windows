#include "Private.h"
#include "Globals.h"
#include "EditSession.h"
#include "MetasequoiaIME.h"
#include "Ipc.h"
#include "GameCandidateAnchor.h"

//+---------------------------------------------------------------------------
//
// CStartCompositinoEditSession
//
//----------------------------------------------------------------------------

class CStartCompositionEditSession : public CEditSessionBase
{
  public:
    CStartCompositionEditSession(_In_ CMetasequoiaIME *pTextService, _In_ ITfContext *pContext, bool keyboard)
        : CEditSessionBase(pTextService, pContext), _keyboard(keyboard)
    {
    }

    // ITfEditSession
    STDMETHODIMP DoEditSession(TfEditCookie ec);

  private:
    bool _keyboard;
};

//+---------------------------------------------------------------------------
//
// ITfEditSession::DoEditSession
//
//----------------------------------------------------------------------------

STDAPI CStartCompositionEditSession::DoEditSession(TfEditCookie ec)
{
    ITfInsertAtSelection *pInsertAtSelection = nullptr;
    ITfRange *pRangeInsert = nullptr;
    ITfContextComposition *pContextComposition = nullptr;
    ITfComposition *pComposition = nullptr;
    const HWND window = GetFocus();
    const bool overlay = CandidateUiLessPolicy::IsSteamOverlayTextWindow(window);

    if (FAILED(_pContext->QueryInterface(IID_ITfInsertAtSelection, (void **)&pInsertAtSelection)))
    {
        goto Exit;
    }

    if (pInsertAtSelection->InsertTextAtSelection(ec, TF_IAS_QUERYONLY, NULL, 0, &pRangeInsert) != S_OK ||
        !pRangeInsert)
    {
        goto Exit;
    }

    // A missing position must not turn an overlay commit back into a TSF result.
    // Only the candidate UI depends on placement; the keyboard owner determines delivery.
    if (_keyboard && !_pTextService->_IsServerUnavailableFallbackActive())
    {
        // A selection behind the overlay belongs to the game. Never replace it with a TSF preedit.
        BOOL empty = FALSE;
        const bool sdl = Global::GameCandidateAnchor && CandidateUiLessPolicy::IsGameTextWindow(window) &&
                         pRangeInsert->IsEmpty(ec, &empty) == S_OK && empty;
        if (CandidateUiLessPolicy::IsSteamOverlayTextWindow(window) != overlay)
            goto Exit;
        if (overlay || sdl)
        {
            if (GetFocus() != window)
                goto Exit;
            _pTextService->_SetComposition(nullptr, pRangeInsert, overlay);
            pRangeInsert = nullptr; // ownership transferred
            _pTextService->_SaveCompositionContext(_pContext);
            goto Exit;
        }
    }

    if (FAILED(_pContext->QueryInterface(IID_ITfContextComposition, (void **)&pContextComposition)))
    {
        goto Exit;
    }

    if (SUCCEEDED(pContextComposition->StartComposition(ec, pRangeInsert, _pTextService, &pComposition)) &&
        (nullptr != pComposition))
    {
        _pTextService->_SetComposition(pComposition, nullptr, overlay);

        // set selection to the adjusted range
        TF_SELECTION tfSelection;
        tfSelection.range = pRangeInsert;
        tfSelection.style.ase = TF_AE_NONE;
        tfSelection.style.fInterimChar = FALSE;

        _pContext->SetSelection(ec, 1, &tfSelection);
        _pTextService->_SaveCompositionContext(_pContext);
    }

Exit:
    if (nullptr != pContextComposition)
    {
        pContextComposition->Release();
    }

    if (nullptr != pRangeInsert)
    {
        pRangeInsert->Release();
    }

    if (nullptr != pInsertAtSelection)
    {
        pInsertAtSelection->Release();
    }

    return S_OK;
}

//////////////////////////////////////////////////////////////////////
//
// CMetasequoiaIME class
//
//////////////////////////////////////////////////////////////////////

//+---------------------------------------------------------------------------
//
// _StartComposition
//
// this starts the new (std::nothrow) composition at the selection of the current
// focus context.
//----------------------------------------------------------------------------

void CMetasequoiaIME::_StartComposition(_In_ ITfContext *pContext)
{
    CStartCompositionEditSession *pStartCompositionEditSession =
        new (std::nothrow) CStartCompositionEditSession(this, pContext, _inlinePreview != InlinePreview::Voice);

    if (nullptr != pStartCompositionEditSession)
    {
        HRESULT hr = S_OK;
        pContext->RequestEditSession(_tfClientId, pStartCompositionEditSession, TF_ES_SYNC | TF_ES_READWRITE, &hr);

        pStartCompositionEditSession->Release();
    }
}

//+---------------------------------------------------------------------------
//
// _SaveCompositionContext
//
// this saves the context _pComposition belongs to; we need this to clear
// text attribute in case composition has not been terminated on
// deactivation
//----------------------------------------------------------------------------

void CMetasequoiaIME::_SaveCompositionContext(_In_ ITfContext *pContext)
{
    assert(_pContext == nullptr);

    pContext->AddRef();
    _pContext = pContext;
}
