#!/bin/sh
set -e
cd "$(dirname "$0")"
glslangValidator -V --target-env vulkan1.2 rt.comp -o rt.spv
g++ -std=c++17 -O2 main.cpp -o glados-rtx -lglfw -lvulkan
echo "Listo: ./glados-rtx [ruta/proyecto.json]"
