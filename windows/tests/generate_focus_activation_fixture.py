"""Compile the production IPC focus gate and activation handshake in isolation."""
from pathlib import Path
import sys

from generate_reconnect_fixture import extract_body


def generate(ipc_path, ime_path, keys_path, sink_path, output_path):
    source = Path(ipc_path).read_text(encoding='utf-8')
    generated = '// Generated from the production IPC functions; do not edit.\n'
    for signature in ('bool IsNamedpipeThreadFocused()', 'bool EnsureNamedpipeFocusSessionActivated()'):
        generated += signature + ' ' + extract_body(source, signature) + '\n'
    for path, method in ((keys_path, '_IsDeferredKeyReplayCurrent'), (ime_path, '_IsKeyEditTargetCurrent'),
                         (sink_path, '_PassThroughGameKey')):
        body = Path(path).read_text(encoding='utf-8')
        start = body.index('bool CMetasequoiaIME::' + method + '(')
        signature = body[start:body.index('{', start)].strip().replace('_In_opt_ ', '').replace('_In_ ', '')
        generated += signature + ' ' + extract_body(body, 'bool CMetasequoiaIME::' + method + '(') + '\n'
    Path(output_path).write_text(generated, encoding='utf-8')


if __name__ == '__main__':
    generate(*sys.argv[1:])
