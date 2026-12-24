# Glados 16 · Linux nativo

Ejecuta `./Glados` o `./Glados /ruta/proyecto.json`. El editor y los juegos
usan C++ y Qt Quick 3D sobre Vulkan. QML está integrado en el ejecutable.
El intérprete de scripts es QJSEngine. No hace falta un navegador ni un servidor.

Esta compilación x86-64 se probó en CachyOS con Qt 6.12.1, SDL3 y el controlador
NVIDIA. Necesita las bibliotecas de Qt 6 (Base, Declarative, Quick Controls,
Quick 3D y sus módulos QML), SDL3, el cargador Vulkan y un controlador Vulkan.
Se incluye Assimp 6.0.6 de Arch Linux con su licencia. El juego exportado
requiere las mismas bibliotecas de sistema que el editor.

## Primer proyecto

1. **Archivo → Nuevo proyecto vacío**. Guarda en una carpeta nueva con Ctrl+S.
2. En **Crear**, añade Suelo, Jugador y Cámara. La posición de la cámara
   define su distancia y ángulo respecto al jugador. Una cámara sin jugador
   permite recorrer la simulación desde un punto fijo.
3. Selecciona en la vista o en la jerarquía. Doble clic en la lista encuadra
   el objeto. Usa el botón derecho para girar, el central para desplazar y
   la rueda para acercar. El inspector acepta metros y grados.
4. **Importar** copia GLB o convierte glTF, OBJ, FBX y STL a GLB con Assimp.
   Usa modelos autocontenidos y conserva los archivos auxiliares junto al
   original durante la conversión. Activa **Sólido** para colisiones de
   malla estática. Los cuerpos dinámicos emplean cajas alineadas con los ejes.
5. **F5** inicia o termina la prueba. WASD mueve, espacio salta, Mayús corre,
   E abre mensajes cercanos y Esc pausa. SDL3 usa el primer mando disponible.
   Cambia las acciones en **Controles** o **Acciones del objeto**.
6. **Archivo → Exportar juego Linux** crea `Juego-Glados/Juego` en el destino.
   Copia toda la carpeta para distribuirlo. No sobrescribe una carpeta existente.

## Renderizado

**Gráficos** ofrece MSAA, TAA con vectores de movimiento, sombras, oclusión
ambiental, resolución adaptable y FSR 1 (EASU y RCAS). Baja la resolución
interna del 100 % y activa FSR 1 para reconstruir la imagen. La interfaz
conserva su resolución. Los ajustes del juego exportado duran una sesión.

**Gráficos → Abrir vista RTX** requiere Vulkan KHR ray tracing. Usa cámara
en perspectiva, iluminación fija y colores base sin texturas ni animación.
El límite es un millón de triángulos. FSR 3.1 y DLSS SR solo están en esta
ventana estática. DLSS se muestra si está instalado el módulo local autorizado
en `~/.local/share/glados/dlss`; el paquete no lo redistribuye.
No incluye FSR 4, XeSS ni interpolación de fotogramas.

## Compatibilidad

Prueba los proyectos anteriores sobre copias. Se leen archivos `proyecto.json`
con `objetos` y rutas relativas. El motor conserva campos desconocidos al
guardar, pero aún faltan el Animator y los clips externos, el audio, las
piezas de mapas separadas, parte de los materiales y comportamientos, los
scripts globales y la API completa anterior. No se exportan todos los
recursos antiguos. Usa proyectos de confianza: Jugar ejecuta sus scripts.

En **Editar script**, el código de cada objeto se ejecuta por paso. Por ejemplo:

```js
if (api.accion("usar")) objeto.rot[1] += 2 * dt;
if (api.pulsada("saltar")) objeto.visible = !objeto.visible;
```

También se exponen `api.soltada`, `personaje.position`, `objeto.props` y
las coordenadas de posición. Las rotaciones del script están en radianes.
La colisión de una malla estática permanece en la posición inicial.
