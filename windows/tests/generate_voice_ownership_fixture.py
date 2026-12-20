"""Compile the production preview writes/cancel against text-store doubles; no TIP registration."""

from pathlib import Path
import sys

from generate_reconnect_fixture import extract_body


composition, keys, output = map(Path, sys.argv[1:])
generated = "// Generated from production voice ownership paths; do not edit.\n"
anchor = (composition.parent.parent / "UI/GameCandidateAnchor.h").read_text(encoding="utf-8")
generated += "namespace CandidateUiLessPolicy { bool IsSteamOverlayTextWindow(HWND window)\n"
generated += extract_body(anchor, "inline bool IsSteamOverlayTextWindow(") + "\n}\n"
start_session = composition.with_name("StartComposition.cpp").read_text(encoding="utf-8")
generated += "HRESULT CStartCompositionEditSession::DoEditSession(TfEditCookie ec)\n"
generated += extract_body(start_session, "STDAPI CStartCompositionEditSession::DoEditSession(") + "\n"
for path, names in (
    (composition, ("_CancelOverlayText", "_DrainOverlayText", "_PostOverlayText",
                   "_AddComposingAndChar", "_AddCharAndFinalize", "_InsertTextToComposition",
                   "_CommitGameCandidate", "_CommitCandidateText")),
    (keys, ("_HandleUpdateVoiceComposition", "_HandleCommitVoiceComposition", "_HandleCancelVoiceComposition")),
):
    source = path.read_text(encoding="utf-8")
    for name in names:
        marker = "CMetasequoiaIME::" + name + "("
        start = source.rindex("\n", 0, source.index(marker)) + 1
        signature = source[start:source.index("{", start)].strip().replace("_In_ ", "").replace("_Out_opt_ ", "")
        body = extract_body(source, marker)
        generated += signature + "\n" + body + "\n"
output.write_text(generated, encoding="utf-8")
