# Glados RTX (primera fase)
Visor nativo en C++/Vulkan. Sin WebGL, Three.js ni Electron. Usa los núcleos RT mediante VK_KHR_ray_query.

CachyOS / Arch:  sudo pacman -S --needed gcc glfw vulkan-headers vulkan-icd-loader glslang nlohmann-json
Compilar:        ./compilar.sh
Ejecutar:        ./glados-rtx ~/Documents/MiMotor/MiProyecto/proyecto.json   (sin ruta: escena de prueba)

WASD mover, espacio saltar, botón derecho girar cámara, Esc salir.

## Qué hace
Cajas, esferas, cilindros, conos y planos; color, metal, rugosidad y emisión; sombras suaves y reflejos trazados.

## Qué falta por portar
Editor e interfaz, modelos .glb/.fbx/.obj, texturas, transparencia, luces puntuales, scripts, animaciones, audio y las físicas de fisicas.cpp (ahora: colisión simple por cajas sin rotación).
Las demás formas se dibujan como cajas.
