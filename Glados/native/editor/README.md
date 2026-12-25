# Editor y reproductor nativos

Para compilar en Linux instala CMake, GCC con C++20, Qt 6.11 o posterior
(Base, Network, Declarative, Quick 3D con Helpers y Particles3D, Multimedia
y Shader Tools), Vulkan, SDL3, Assimp 6 y un JDK completo 25 o posterior.
Configura `JAVA_HOME` antes de invocar CMake. En la instalación local:

```sh
export JAVA_HOME="${JAVA_HOME:-$HOME/.local/share/Glados/jdk-25}"
cmake -S native/editor -B build/editor -DCMAKE_BUILD_TYPE=Release
cmake --build build/editor -j4
install -m755 build/editor/Glados Glados-nativo/Glados
python3 tests/nativo.py
```

Si Assimp se instala en un prefijo privado, pasa `-DCMAKE_PREFIX_PATH=<prefijo>`
a CMake y copia `libassimp.so.6` y su licencia `ASSIMP-LICENSE` a `Glados-nativo/native`.
El ejecutable busca ahí las bibliotecas antes de las del sistema. El motor
de físicas se compila directamente desde `resources/app/fisicas.cpp`.
Los shaders FSR se compilan a SPIR-V con `qsb` y van dentro del ejecutable.
La vista RTX usa los binarios y shaders descritos en `../vulkan_rt/README.md`.
Las pruebas requieren pantalla y Vulkan KHR con el módulo FSR 3.1 instalado.
