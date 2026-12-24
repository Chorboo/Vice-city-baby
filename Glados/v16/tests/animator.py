"""Prueba con un personaje GLB animado y un segundo movimiento GLB o FBX.

Uso: python3 tests/animator.py character.glb Amber_Motion.Fbx
"""
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile


editor = Path(__file__).resolve().parents[1] / 'Glados-nativo/Glados'
model, motion = map(Path, sys.argv[1:])
with tempfile.TemporaryDirectory() as tmp:
    folder = Path(tmp)
    scene = folder / 'proyecto.json'
    env = dict(os.environ, QT_FORCE_STDERR_LOGGING='1', XDG_CACHE_HOME=tmp,
               GLADOS_CAPTURE=str(folder / 'animator.png'))
    actor = dict(tipo='jugador', nombre='Jugador', modelo='actor.glb', pieza=-1,
                 x=0, y=1, z=0, ancho=1, alto=1, fondo=1, rot=[0, 0, 0])
    camera = dict(tipo='camara', nombre='Cámara', x=0, y=2, z=4, rot=[0, 0, 0])
    project = dict(objetos=[actor, camera], mundo={}, jugador={}, efectos={})
    scene.write_text(json.dumps(project))
    shutil.copyfile(model, folder / actor['modelo'])

    def run(*args):
        settings = env.copy()
        if args[0] == '--ui-test':
            settings.pop('XDG_CACHE_HOME')
        result = subprocess.run([editor, *args], env=settings, text=True, timeout=120,
                                stderr=subprocess.PIPE)
        print(result.stderr)
        assert result.returncode == 0
        assert not any(e in result.stderr for e in ('TypeError', 'ReferenceError', 'Error GLB'))
        return result.stderr

    if model.stat().st_size >= 96 * 1024**2:
        run('--prepare-character', folder / actor['modelo'])
    run('--test-motion', scene, actor['modelo'], motion.resolve())
    combined, = (folder / 'modelos').glob('*.glb')
    actor['modelo'] = str(combined.relative_to(folder))
    scene.write_text(json.dumps(project))
    log = run('--ui-test', '--inspect', '--frame', '--animator', '--test-input', scene)
    assert int(log.split('Animator comprobado ')[1].split()[0]) >= 2
    assert 'Entrada Animator comprobada' in log
