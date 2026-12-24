from pathlib import Path
from subprocess import run
from tempfile import TemporaryDirectory
from base64 import b64encode

root = Path(__file__).resolve().parents[1]
src = root / 'resources/app/fisicas.cpp'
with TemporaryDirectory() as tmp:
    wasm = Path(tmp) / 'motor.wasm'
    run(['clang++','--target=wasm32','-nostdlib','-O3','-fno-builtin','-Wl,--no-entry',
         '-Wl,--export-dynamic','-Wl,--strip-all',str(src),'-o',str(wasm)],check=True)
    js = "// Generado a partir de fisicas.cpp\nwindow.FISICAS_WASM = '" + b64encode(wasm.read_bytes()).decode() + "';\n"
for app in (src.parent, root / 'Glados-linux-x64/resources/app'):
    (app / 'wasm.js').write_text(js)
    if app != src.parent:
        (app / 'fisicas.cpp').write_bytes(src.read_bytes())
