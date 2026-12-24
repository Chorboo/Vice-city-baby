"""Comprueba la copia ligera de un GLB animado sin escribir en el proyecto."""
import json
import os
from pathlib import Path
import struct
import subprocess
import sys
import tempfile


def header(path):
    with path.open('rb') as f:
        magic, version, length, size, kind = struct.unpack('<4sIII4s', f.read(20))
        assert (magic, version, length, kind) == (b'glTF', 2, path.stat().st_size, b'JSON')
        return json.loads(f.read(size))


source = Path(sys.argv[1]).resolve()
editor = Path(__file__).resolve().parents[1] / 'Glados-nativo/Glados'
original = header(source)
with tempfile.TemporaryDirectory() as cache:
    subprocess.run([editor, '--prepare-character', source], check=True, timeout=120,
                   env=dict(os.environ, XDG_CACHE_HOME=cache, QT_FORCE_STDERR_LOGGING='1'))
    output, = Path(cache).rglob('*.glb')
    model = header(output)
    assert model['skins'] and model['animations']
    assert model['buffers'][0]['byteLength'] <= output.stat().st_size
    for node in model['nodes']:
        if 'mesh' in node:
            assert 0 <= node['mesh'] < len(model['meshes'])
    for mesh in model['meshes']:
        for primitive in mesh['primitives']:
            assert primitive.get('mode', 4) == 4
            count = model['accessors'][primitive['attributes']['POSITION']]['count']
            assert len(primitive.get('targets', [])) <= 8
            for target in primitive.get('targets', []):
                position = model['accessors'][target['POSITION']]
                assert position['count'] == count and 'sparse' not in position
    for clip in model['animations']:
        for channel in clip['channels']:
            target = channel['target']
            node = model['nodes'][target['node']]
            if target['path'] != 'weights':
                continue
            sampler = clip['samplers'][channel['sampler']]
            frames = model['accessors'][sampler['input']]['count']
            width = len(model['meshes'][node['mesh']]['primitives'][0]['targets'])
            factor = 3 if sampler.get('interpolation') == 'CUBICSPLINE' else 1
            assert width and model['accessors'][sampler['output']]['count'] == frames * width * factor
    if len(original['skins']) == 2 and len(model['skins']) == 1:
        assert len(model['skins'][0]['joints']) == len(original['skins'][0]['joints'])
        assert model['animations'][0]['name'] == original['animations'][1]['name']
        assert len(model['nodes']) < len(original['nodes'])
    print('GLB verificado:', len(model['meshes']), 'mallas,', len(model['skins']), 'esqueletos')
