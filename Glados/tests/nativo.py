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
    garage = folder / 'garaje'
    garage.mkdir()
    opts = dict(mode='--ui-test', GLADOS_TEST_DIR=str(garage), XDG_DATA_HOME=tmp)
    assert 'Garaje Java comprobado false' in run(editor, '--inspect', '--garage',
        root / 'ejemplos/Garaje/proyecto.json', **opts)
    assert (garage / 'Juego-Glados/native/classes/Garaje.class').is_file()
    assert 'Garaje Java comprobado true' in run(garage / 'Juego-Glados/Juego', '--inspect', '--garage',
        JAVA_HOME='/usr', HOME=tmp, **opts)
    run(editor, GLADOS_TEST_DIR=tmp)
    game = folder / 'Juego-Glados'
    scene = json.loads((game / 'proyecto.json').read_text())
    assert scene == json.loads((folder / 'escena.json').read_text())

    scripts = folder / 'componentes'
    scripts.mkdir()
    fixture = scripts / 'componentes.json'
    fixture.write_text(json.dumps(scene))
    log = run(editor, '--inspect', '--script-components', fixture, mode='--ui-test',
              GLADOS_CAPTURE=str(folder / 'componentes.png'), GLADOS_TEST_DIR=str(scripts))
    assert 'Componentes Java comprobados' in log
    modified = json.loads(fixture.read_text())['objetos']
    assert 'KeyI' in (scripts / modified[1]['controlJava']).read_text()
    for path in [modified[1]['controlJava'], modified[3]['comportamientoJava'], *modified[3]['scripts']]:
        assert (scripts / path).read_bytes() == (scripts / 'Juego-Glados' / path).read_bytes()
    assert len(scene['objetos']) == 4 and scene['fsrNativo']
    run(editor, '--panels', folder / 'escena.json', mode='--ui-test', GLADOS_CAPTURE=str(folder / 'editor.png'))
    assert scene == json.loads((folder / 'escena.json').read_text())

    def block(uid, x, z, width, depth):
        return dict(uid=uid, nombre=uid, padre='grupo', forma='caja', solido=True,
                    x=x, y=1, z=z, ancho=width, alto=2, fondo=depth, rot=[0, 0, 0])

    objects = [dict(block('grupo', 0, 0, 10, 10), forma='vacio', padre=''),
               block('izquierda', -2, 0, 2.8, 1), block('derecha', 2, 0, 2.8, 1),
               block('pared', 0, -4, 8, 1),
               dict(block('suelo', 0, 0, 20, 20), padre='', y=-1, colision='malla'),
               dict(block('jugador', 0, 2, 1, 1), padre='', tipo='jugador', solido=False),
               dict(block('camara', 0, 6, 1, 1), padre='', tipo='camara', solido=False)]
    door = folder / 'puerta.json'
    door.write_text(json.dumps(dict(scene, objetos=objects)))
    assert 'Encuadre y colisión de cámara comprobados' in run(
        editor, '--inspect', '--camera-test', door, mode='--ui-test',
        GLADOS_CAPTURE=str(folder / 'camara.png'))
    assert 'Puerta comprobada' in run(editor, '--inspect', '--door', door, mode='--ui-test',
                                     GLADOS_CAPTURE=str(folder / 'puerta.png'))
    assert 'Arrastre comprobado' in run(editor, '--inspect', '--colliders', '--index=1',
                                       '--drag-test', door, mode='--ui-test',
                                       GLADOS_CAPTURE=str(folder / 'caja.png'))
    assert 'Arrastre comprobado' in run(editor, '--inspect', '--colliders', '--index=5',
                                       '--drag-test', door, mode='--ui-test',
                                       GLADOS_CAPTURE=str(folder / 'jugador.png'))
    objects.extend([dict(block('enemigo', -2, 4, 1, 1), padre='', tipo='enemigo', solido=False),
                    dict(block('npc', 4, 4, 1, 1), padre='', tipo='npc', solido=False)])
    door.write_text(json.dumps(dict(scene, objetos=objects)))
    assert 'Cajas de personajes comprobadas' in run(editor, '--inspect', '--actor-box', door,
        mode='--ui-test', GLADOS_CAPTURE=str(folder / 'personajes.png'))

    # Roles de actores y cambio de personaje controlado.
    cast = json.loads((folder / 'escena.json').read_text())
    heavy = dict(cast['objetos'][-1], nombre='Camila', tipo='jugador',
                 solido=False, colision='auto')
    cast['objetos'] = [heavy,
                       dict(heavy, uid='enemy', nombre='Enemigo', tipo='enemigo', comportamiento='enemigo', x=2),
                       dict(heavy, uid='npc', nombre='NPC', tipo='npc', x=-2),
                       dict(heavy, uid='cam', nombre='Cámara', tipo='camara', x=0, y=2, z=8)]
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
