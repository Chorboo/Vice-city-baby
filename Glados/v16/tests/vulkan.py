"""Prueba del ejecutable empaquetado con ventana oculta; requiere Vulkan KHR y pantalla."""
import os
from pathlib import Path
import struct
import subprocess

native = Path(__file__).resolve().parents[1] / 'Glados-linux-x64/resources/app/native'
for samples, temporal in [(1, 1), (3, 0)]:
    data = struct.pack('<29f', 2, samples, temporal, 1.7, 1, 2, 80,
                       -1, -1, 0, 1, -1, 0, 0, 1, 0, 0xaaddff, 0.5,
                       -2, -1, -1, 2, -1, -1, 0, -1, 2, 0xff8844, 0)
    test = subprocess.run([native/'glados_vkrt', '--mesh', '--test'],
                          env=dict(os.environ, GLADOS_SHADER_DIR=str(native/'shaders')),
                          input=data, check=True, timeout=20, stdout=subprocess.PIPE)
    assert b'READY' in test.stdout
    print(f'OK: {samples} muestras, temporal={temporal}')
