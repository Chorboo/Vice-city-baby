"""Prueba del ejecutable empaquetado con ventana oculta; requiere Vulkan KHR y pantalla."""
import os
from pathlib import Path
import struct
import subprocess

native = Path(__file__).resolve().parents[1] / 'Glados-linux-x64/resources/app/native'
def probar(ruta, modo, samples=1, temporal=1):
    data = struct.pack('<29f', 2, samples, temporal, 1.7, 1, 2, 80,
                       -1, -1, 0, 1, -1, 0, 0, 1, 0, 0xaaddff, 0.5,
                       -2, -1, -1, 2, -1, -1, 0, -1, 2, 0xff8844, 0)
    exe='glados_fsr' if modo.startswith('--fsr') else 'glados_vkrt'
    test = subprocess.run([ruta/exe, '--mesh', '--test', modo],
                          env=dict(os.environ, GLADOS_SHADER_DIR=str(ruta/'shaders')),
                          input=data, check=True, timeout=45, stdout=subprocess.PIPE, stderr=subprocess.PIPE)
    assert b'READY' in test.stdout
    if modo.startswith('--dlss'):
        assert b'DLSS SR:' in test.stderr
    if modo.startswith('--fsr'):
        assert b'FSR 3:' in test.stderr
    print(f'OK: {modo}, {samples} muestras, temporal={temporal}', test.stderr.decode().strip())

probar(native,'--native')
probar(native,'--scale-75',3,0)
probar(native,'--scale-50')
for mode in ('quality','balanced','performance'):
    probar(native,'--fsr-'+mode)
local = Path.home()/'.local/share/glados/dlss'
if (local/'glados_vkrt').is_file():
    for mode in ('quality','balanced','performance'):
        probar(local, '--dlss-'+mode)
