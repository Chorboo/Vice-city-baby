"""Prueba de integración Linux con una pantalla y GPU Vulkan KHR."""
import json
import os
from pathlib import Path
import struct
import subprocess
import tempfile

root = Path(__file__).resolve().parents[1]
editor = root / 'Glados-nativo/Glados'


def run(exe, *args, mode='--test', **env):
    libs = subprocess.check_output(['ldd', exe], text=True)
    assert 'libvulkan.so' in libs and 'libassimp.so.6' in libs
    assert not any(s in libs.lower() for s in ('not found', 'webengine', 'chromium', 'electron'))
    result = subprocess.run([exe, mode, *args], env=dict(os.environ, QT_FORCE_STDERR_LOGGING='1', **env),
                            stderr=subprocess.PIPE, text=True, timeout=25)
    print(result.stderr)
    assert result.returncode == 0, result.returncode
    assert 'Failed to load' not in result.stderr
    assert 'Vulkan:' in result.stderr
    if mode == '--ui-test' and '--panels' in args:
        assert 'Paneles comprobados 4' in result.stderr
    for msg in ('Failed to load', 'ReferenceError', 'TypeError', 'Cannot assign', 'Shader baking failed'):
        assert msg not in result.stderr
    return result.stderr


with tempfile.TemporaryDirectory() as tmp:
    folder = Path(tmp)
    run(editor, GLADOS_TEST_DIR=tmp)
    game = folder / 'Juego-Glados'
    scene = json.loads((game / 'proyecto.json').read_text())
    assert scene == json.loads((folder / 'escena.json').read_text())
    assert len(scene['objetos']) == 4 and scene['fsrNativo']
    run(editor, '--panels', folder / 'escena.json', mode='--ui-test', GLADOS_CAPTURE=str(folder / 'editor.png'))
    assert scene == json.loads((folder / 'escena.json').read_text())

    # Roles de actores y cambio de personaje controlado.
    cast = json.loads((folder / 'escena.json').read_text())
    heavy = dict(cast['objetos'][-1], nombre='Camila', tipo='jugador', modelo='prueba.glb', pieza=-1, solido=False)
    cast['objetos'] = [heavy,
                       dict(heavy, uid='enemy', nombre='Enemigo', tipo='enemigo', comportamiento='enemigo', x=2, solido=False),
                       dict(heavy, uid='npc', nombre='NPC', tipo='npc', x=-2, solido=False),
                       dict(heavy, uid='cam', nombre='Cámara', tipo='camara', x=0, y=2, z=8, solido=False)]
    actors = folder / 'actores.json'
    actors.write_text(json.dumps(cast))
    log = run(editor, '--inspect', '--play', actors, mode='--ui-test',
              GLADOS_CAPTURE=str(folder / 'actores.png'))
    assert 'Cambio de personaje correcto: 3 actores' in log

    # Colisiones independientes: forma, dimensiones, capas y trigger.
    cast['mundo'] = dict(cast.get('mundo', {}), capa=1, mascara=0xffff)
    cast['objetos'][0]['colision'] = {
        'activa': True, 'forma': 'esfera', 'ancho': 2, 'alto': 2, 'fondo': 2,
        'dinamico': True, 'masa': 3, 'rebote': .5, 'capa': 2, 'mascara': 1, 'trigger': True
    }
    cast['objetos'][1]['colision'] = {'activa': False}
    (folder / 'colisiones.json').write_text(json.dumps(cast))
    run(game / 'Juego', '--test', folder / 'colisiones.json')
    assert set(p.name for p in game.iterdir()) == {'proyecto.json', 'Juego', 'native'}
    run(game / 'Juego')

    # Una malla GLB con un triángulo, sin texturas ni dependencias externas.
    vertices = struct.pack('<9f', -1, 0, 0, 1, 0, 0, 0, 2, 0)
    header = json.dumps({
        'asset': {'version': '2.0'}, 'scene': 0, 'scenes': [{'nodes': [0]}],
        'nodes': [{'mesh': 0}], 'meshes': [{'primitives': [{'attributes': {'POSITION': 0}}]}],
        'buffers': [{'byteLength': 36}], 'bufferViews': [{'buffer': 0, 'byteLength': 36}],
        'accessors': [{'bufferView': 0, 'componentType': 5126, 'count': 3, 'type': 'VEC3',
                       'min': [-1, 0, 0], 'max': [1, 2, 0]}]
    }).encode()
    header += b' ' * (-len(header) % 4)
    (game / 'prueba.glb').write_bytes(struct.pack('<4sIII4s', b'glTF', 2, 28+len(header)+len(vertices),
                                                 len(header), b'JSON') + header +
                                     struct.pack('<I4s', len(vertices), b'BIN\0') + vertices)
    scene['objetos'].append(dict(scene['objetos'][-1], uid='model', modelo='prueba.glb',
                                 solido=True, x=-3, forma='caja', codigoNativo=''))
    scene.update(calidadNativa=3, fsrNativo=False)
    (game / 'proyecto.json').write_text(json.dumps(scene))
    run(game / 'Juego')
