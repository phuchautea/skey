#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
mkdir -p build/demo
"${CLANG:-clang}" --target=wasm32 -std=c11 -ffreestanding -nostdlib -mbulk-memory -O3 \
    -Iinclude src/*.c demo/bridge.c -Wl,--no-entry,--strip-all \
    -Wl,--export=reset,--export=step,--export=len,--export=at,--export=erased,--export=added,--export=inserted \
    -o build/demo/skey.wasm
python3 - <<'PY'
from base64 import b64encode
from pathlib import Path
out = Path('build/demo')
wasm = b64encode((out / 'skey.wasm').read_bytes()).decode('ascii')
desktop = b64encode(Path('demo/desktop.svg').read_bytes()).decode('ascii')
editor = Path('demo/editor.js').read_text(encoding='utf-8')
for template, name in [('index', 'SKey-Lab'), ('settings', 'SKey')]:
    page = Path(f'demo/{template}.html.in').read_text(encoding='utf-8')
    if template == 'settings':
        page = page.replace('__SCRIPT__', Path('demo/settings.js').read_text(encoding='utf-8'))
        page = page.replace('__DESKTOP__', desktop)
    assert page.count('__EDITOR__') == 1 and page.count('__WASM__') == 1
    (out / f'{name}.html').write_text(page.replace('__EDITOR__', editor).replace('__WASM__', wasm), encoding='utf-8')
PY
