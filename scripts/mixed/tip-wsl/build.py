#!/usr/bin/env -S uv run --script
# /// script
# requires-python = ">=3.10"
# dependencies = ["cmake==3.31.10", "ninja==1.13.0"]
# ///
"""Build and test the Metasequoia IME plug-in under WSL. Never install or register it here."""

import argparse
import fcntl
import hashlib
import os
from pathlib import Path
import re
import shlex
import subprocess
import sys
import uuid


HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[2]
CACHE = Path(os.environ.get("XDG_CACHE_HOME") or Path.home() / ".cache") / "msime-mixed/tip-20261215"
WORK = CACHE / hashlib.sha256(os.fsencode(ROOT)).hexdigest()[:16]
SRC = WORK / "src"
BIN = CACHE / "llvm/bin"
SDK = CACHE / "sdk"
DLL = "MetasequoiaImeTsf.dll"
ARCHES = {"x64": "x86_64", "Win32": "i686"}


def run(*args):
    subprocess.run(args, check=True)


def output(*args):
    return subprocess.check_output(args, text=True).strip()


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def update(path, data):
    # Do not invalidate Ninja's dependency graph for unchanged inputs.
    if not path.exists() or path.read_bytes() != data:
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(data)


def tools():
    for line in (HERE / "downloads.txt").read_text().splitlines():
        digest, name, url = line.split()
        dest = CACHE / name
        if dest.exists() and sha(dest) == digest:
            continue
        print("Fetching", name, flush=True)
        tmp = CACHE / "download.part"
        if url.startswith("https:"):
            run("curl", "-fsSL", "--retry", "3", url, "-o", tmp)
        else:
            with tmp.open("wb") as stream:
                subprocess.run(["gh", "api", "-H", "Accept: application/vnd.github.raw+json", url],
                               stdout=stream, check=True)
        if sha(tmp) != digest:
            sys.exit(f"SHA256 mismatch: {name}")
        tmp.replace(dest)
    ready = CACHE / "ready"
    if not ready.exists() or ready.read_text() != sha(HERE / "downloads.txt"):
        (CACHE / "llvm").mkdir(exist_ok=True)
        run("tar", "-xf", CACHE / "llvm.tar.xz", "--strip-components=1", "-C", CACHE / "llvm")
        for name in ("fmt.deb", "utfcpp.deb"):
            run("dpkg-deb", "-x", CACHE / name, CACHE / "deps")
        for arch in ARCHES.values():
            lib = CACHE / f"llvm/{arch}-w64-mingw32/lib"
            for name in ("libShell32.a", "libOle32.a"):
                (lib / name).unlink(missing_ok=True)
                (lib / name).symlink_to(name.lower())
        for name in ("Windows.h", "InputScope.h", "Psapi.h"):
            (SDK / name).unlink(missing_ok=True)
            (SDK / name).symlink_to(CACHE / "llvm/generic-w64-mingw32/include" / name.lower())
        ready.write_text(sha(HERE / "downloads.txt"))


def sdk_ids():
    # MinGW's libuuid lacks these TSF IDs. Use pinned Microsoft metadata, not a previous installation.
    rs = (SDK / "text-services.rs").read_text()
    ids = dict(re.findall(r"pub const (\w+): windows_core::GUID = windows_core::GUID::from_u128\(0x([\da-fA-F_]+)", rs))
    ids.update(("IID_" + n, v) for n, v in re.findall(r"define_interface!\((\w+), \w+, 0x([\da-fA-F_]+)", rs))
    lines = ["#include <windows.h>", "#include <msctf.h>", "#include <ctffunc.h>"]
    for name in """GUID_COMPARTMENT_KEYBOARD_INPUTMODE_CONVERSION GUID_COMPARTMENT_KEYBOARD_INPUTMODE_SENTENCE
                  GUID_LBI_INPUTMODE GUID_PROP_COMPOSING GUID_PROP_LANGID GUID_TFCAT_TIPCAP_COMLESS
                  GUID_TFCAT_TIPCAP_IMMERSIVESUPPORT GUID_TFCAT_TIPCAP_INPUTMODECOMPARTMENT GUID_TFCAT_TIPCAP_SECUREMODE
                  GUID_TFCAT_TIPCAP_SYSTRAYSUPPORT GUID_TFCAT_TIPCAP_UIELEMENTENABLED IID_ITfCandidateList
                  IID_ITfCandidateListUIElement IID_ITfCandidateListUIElementBehavior IID_ITfCandidateString
                  IID_ITfDisplayAttributeProvider IID_ITfFnGetPreferredTouchKeyboardLayout IID_ITfLangBarItemButton
                  IID_ITfTextInputProcessorEx IID_ITfTextLayoutSink IID_IEnumTfCandidates IID_ITfFnSearchCandidateProvider
                  IID_ITfIntegratableCandidateListUIElement""".split():
        value = uuid.UUID(ids[name].replace("_", ""))
        fields = [*value.fields[:3], *value.bytes[8:]]
        lines.append('extern "C" const GUID ' + name + ' = {' + ','.join(map(hex, fields)) + '};')
    for t in ("IEnumTfCandidates", "ITfFnSearchCandidateProvider", "ITfIntegratableCandidateListUIElement"):
        lines.append(f"template<> constexpr const GUID &__mingw_uuidof<{t}>() {{ return IID_{t}; }}")
        lines.append(f"[[gnu::used]] auto const ptr_{t} = &__mingw_uuidof<{t}>;")
    update(SRC / "ids.cpp", ("\n".join(lines) + "\n").encode())


def portable(path, text, version):
    def replace(before, after, count=1):
        nonlocal text
        if text.count(before) != count:
            sys.exit(f"Review WSL adaptation in {path}: expected {count} occurrence(s) of {before!r}")
        text = text.replace(before, after)

    def scope(method, declaration, label="Exit:"):
        # MSVC accepts these gotos past an initialized local; clang requires a nested block.
        nonlocal text
        first = text.index("\n    " + declaration, text.index("::" + method + "("))
        last = text.index("\n" + label, first)
        text = text[:first] + "\n    {" + text[first:last] + "    }" + text[last:]

    if path == "windows/CMakeLists.txt":
        replace("include(CTest)", 'include(CTest)\ninclude("${CMAKE_CURRENT_SOURCE_DIR}/../before.cmake")')
        for option in ("/Zc:__cplusplus", "/Zc:threadSafeInit-", "/W4"):
            replace(f"add_compile_options({option})", "")
        replace("find_package(fmt CONFIG REQUIRED)", "add_library(fmt::fmt-header-only INTERFACE IMPORTED)")
        text += '\ninclude("${CMAKE_CURRENT_SOURCE_DIR}/../after.cmake")\n'
    elif path == "windows/tests/CMakeLists.txt":
        replace("${CMAKE_CURRENT_SOURCE_DIR}/../../engine/contracts/tests/input_state_shortcuts.json",
                output("wslpath", "-m", SRC / "engine/contracts/tests/input_state_shortcuts.json"))
    elif path.endswith("MetasequoiaIME.rc"):
        import apply_version
        text, _ = apply_version.apply(text, *apply_version.render(apply_version.read_version(version)))
        text = text.replace("\\\\", "/")
    elif path.endswith("/Globals.cpp"):
        replace("##mod##)", "##mod)", 3)
    elif path.endswith("/Register.cpp"):
        replace("ITfCategoryMgr *pCategoryMgr = S_OK;", "ITfCategoryMgr *pCategoryMgr = nullptr;")
    elif path.endswith("/KeyEventSink.cpp"):
        replace("UNREFERENCED_PARAMETER(rguid);", "(void)rguid;")
    elif path.endswith("/KeyHandler.cpp"):
        scope("_HandleCompositionInput", "wch = pCompositionProcessorEngine->NormalizeMidSentenceHelpcodeTrigger")
        scope("_HandleCompositionBackspace", "CCompositionProcessorEngine *pCompositionProcessorEngine = nullptr;")
        scope("_InvokeKeyHandler", "HRESULT editSessionHr =")
    elif path.endswith("/MetasequoiaIME.cpp"):
        scope("ActivateEx", "ITfDocumentMgr *pDocMgrFocus =", "ExitError:")
    elif path.endswith("/CandidateListUIPresenter.cpp"):
        scope("_CandidateChangeNotification", "CKeyHandlerEditSession *pEditSession = new")
        for method in ("BeginUIElement", "EndUIElement"):
            scope(method, "ITfUIElementMgr *pUIElementMgr =")
    elif path.endswith(("/Composition.cpp", "/EndComposition.cpp")):
        # MinGW x86 can't emit native SEH. Compile only the guard as MSVC-target C.
        text, n = re.subn(r"__try\s*(\{[^{}]+\})\s*__except \(EXCEPTION_EXECUTE_HANDLER\)\s*(\{[^{}]+\})",
                          r"\n#ifdef _WIN64\n\g<0>\n#else\nreturn Guard([&]() -> HRESULT \1, [&]() -> HRESULT \2);\n#endif\n", text)
        if n != (4 if path.endswith("/Composition.cpp") else 1):
            sys.exit(f"Review x86 SEH guards in {path}")
    return text


def prepare(version):
    sys.path.insert(0, str(ROOT / "scripts"))
    sdk_ids()
    for path in HERE.glob("*.cmake"):
        update(SRC / path.name, path.read_bytes())
    for subdir in ("windows/src", "windows/image", "windows/tests", "engine/contracts", "engine/japanese",
                   "engine/utfcpp/source"):
        for copy in (SRC / subdir).rglob("*"):
            if copy.is_file() and not (ROOT / copy.relative_to(SRC)).is_file():
                copy.unlink()
        for file in (ROOT / subdir).rglob("*"):
            if not file.is_file() or "__pycache__" in file.parts:
                continue
            name = file.relative_to(ROOT).as_posix()
            data = file.read_bytes()
            if file.suffix in (".cpp", ".rc") or file.name == "CMakeLists.txt":
                data = portable(name, data.decode(), version).encode()
            update(SRC / name, data)
    name = "windows/CMakeLists.txt"
    update(SRC / name, portable(name, (ROOT / name).read_text(), version).encode())
    update(SRC / "define.h", b'#include "windows/src/Header/Define.h"\n')


def build(arch, cpu):
    dest = WORK / arch
    prefix = str(BIN / f"{cpu}-w64-mingw32-")
    if not (dest / "build.ninja").exists():
        run("cmake", "-G", "Ninja", "-S", SRC / "windows", "-B", dest, "-DCMAKE_SYSTEM_NAME=Windows",
            "-DCMAKE_BUILD_TYPE=Release", f"-DCMAKE_C_COMPILER={prefix}clang", f"-DCMAKE_CXX_COMPILER={prefix}clang++",
            f"-DCMAKE_RC_COMPILER={prefix}windres", f"-DCACHE_ROOT={CACHE}", f"-DHELPERS={HERE}")
    run("cmake", "--build", dest, "--parallel", "8")
    run("ctest", "--test-dir", dest, "--no-tests=error", "--output-on-failure", "--timeout", "30")
    return dest / DLL


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("revision", type=int, help="fourth version component, e.g. 17")
    revision = parser.parse_args().revision
    base = output("git", "-C", ROOT, "describe", "--tags", "--match", "v[0-9]*", "--exclude", "*-*", "--abbrev=0", "HEAD")
    if not re.fullmatch(r"v\d+\.\d+\.\d+", base) or not 1 <= revision <= 65535:
        parser.error("expected a stable vX.Y.Z tag and revision 1..65535")
    version = f"{base[1:]}.{revision}"
    SDK.mkdir(parents=True, exist_ok=True)
    with (CACHE / "build.lock").open("w") as lock:
        fcntl.flock(lock, fcntl.LOCK_EX)
        tools()
        prepare(version)
        binaries = {arch: build(arch, cpu) for arch, cpu in ARCHES.items()}
        hashes = {arch: sha(file) for arch, file in binaries.items()}
        local = output("powershell.exe", "-NoProfile", "-NonInteractive", "-Command",
                       "[Console]::OutputEncoding=[Text.Encoding]::UTF8; [Environment]::GetFolderPath('LocalApplicationData')")
        if not re.match(r"^[A-Za-z]:\\", local):
            sys.exit("Windows did not return a local application data directory")
        package = Path(output("wslpath", "-u", local)) / "msime-mixed" / f"tip-{version}-{hashes['x64'][:8]}-{hashes['Win32'][:8]}"
        script = (HERE / "Switch-Tip.ps1.in").read_text().replace("__VERSION__", version)
        for arch, binary in binaries.items():
            update(package / arch / DLL, binary.read_bytes())
            script = script.replace(f"__{arch}__", hashes[arch])
        switch = package / "Switch-Tip.ps1"
        update(switch, script.encode())
        win = output("wslpath", "-w", switch)
        run("powershell.exe", "-NoProfile", "-NonInteractive", "-File", win)
        print(f"Staged only. Install from WSL: powershell.exe -NoProfile -File {shlex.quote(win)} -Apply")


if __name__ == "__main__":
    main()
