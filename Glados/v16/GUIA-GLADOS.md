# Glados v16 · Controles, animación y gráficos

**Versión nativa actual:** [manual de Glados Vulkan](Glados-nativo/LEEME.md).
El resto de esta guía describe la versión anterior de Electron.

## Acciones

En **Editar → Teclado y mando**, añade una acción, por ejemplo `abrir`.
Pulsa el botón de tecla y luego la tecla física. Supr quita el teclado.
El desplegable asigna el botón del mando; **Start** queda reservado para la pausa.
Pulsa **Aplicar** y guarda el proyecto.

En el inspector de cualquier objeto, **Acciones del objeto** permite sustituir
las asignaciones del proyecto. **Heredar** recupera la asignación global.
En un objeto con texto de interacción, cambia `usar` para modificar también el aviso.
En el jugador puedes cambiar `avanzar`, `retroceder`, `izquierda`, `derecha`,
`saltar`, `correr`, `usar`, `disparar` y `empujar`.
**Ventana → Entrada → Mando y ejes** controla el índice del dispositivo,
la zona muerta y el movimiento alternativo con flechas. El índice -1 elige
el primer mando conectado. Pulsa un botón con la ventana enfocada para que
el navegador detecte el mando.

Selecciona el objeto y usa **Componente → Script nuevo**. El script se
ejecuta en cada paso de simulación. Ejemplo para una puerta con un clip:

```js
if (api.pulsada('abrir', objeto) && api.distancia(objeto, personaje.position) < 3) {
  api.reproducir(objeto, 'Abrir', false, 1, 0.15);
  api.vibrar(120, 0.35);
}
```

`api.accion` consulta si se mantiene pulsada y `api.soltada` detecta la
liberación. Pasar `objeto` consulta primero los controles locales. Si se
omite se usan los del proyecto. `api.eje(0)` y `api.eje(1)` leen el stick
izquierdo; `api.boton(7)` devuelve la presión del gatillo derecho en un
mando estándar. La vibración depende del dispositivo y del controlador.

```js
// Asignación por código durante la partida: F o botón 2.
if (!objeto.acciones?.girar) api.asignar(objeto, 'girar', 'KeyF', 2);
if (api.accion('girar', objeto)) objeto.rot[1] += 2 * dt;
```

## Animación

Importa el personaje con **Archivo → Importar archivos** y añade el
GLB, glTF o FBX como modelo completo desde Proyecto. Separar un mapa en
piezas produce mallas independientes y pierde las relaciones del esqueleto.
Selecciona el modelo completo y pulsa **Animaciones del modelo → Importar clips**.
Admite FBX, GLB, glTF con datos integrados y BVH locales. Los nombres de los
nodos y huesos, las unidades y la pose de reposo deben ser compatibles.
No se convierten esqueletos automáticamente. Revisa la consola si se omiten pistas.
Los clips compatibles se guardan en la escena. Elige el clip inicial, la
velocidad y si se repite, o deja el inicial vacío para activarlo desde código.
`api.clips(objeto)` enumera los nombres. `api.detenerClip(objeto)` detiene la mezcla.
Para clips del Animator de Glados se conserva `api.animar(objeto, nombre)`.

## Gráficos

Gráficos y el menú de pausa permiten elegir entre resolución manual y
FSR 1 (EASU + RCAS). El escalado espacial usa factores 1,3×, 1,5×, 1,7× o
2× por eje. La resolución adaptativa puede reducir aún más la resolución interna.
El panel Rendimiento muestra la resolución interna y la de salida.
En **Iluminación → Ray tracing → Resolución y escalado**, elige Nativa,
75 %, 50 %, FSR 3.1 o DLSS SR para la instantánea Vulkan. Los dos últimos
ofrecen Calidad, Equilibrado y Rendimiento y sustituyen la acumulación
temporal básica. DLSS requiere el módulo instalado localmente en este equipo.
FSR 4, XeSS y generación de fotogramas no están integrados.

En Linux, configura Vulkan KHR en Iluminación y selecciona
**Herramientas → Vista RTX de la escena** desde una cámara en perspectiva.
Esc cierra la ventana. Vuelve a abrirla después de editar el mapa.
Esta vista estática usa hasta un millón de triángulos, iluminación direccional
fija, normales por cara y color base. Ajusta metalizado, barniz y rugosidad
para ver reflejos. No reproduce las texturas, transparencias, luces de la
escena ni animaciones en tiempo real. Las instancias cuentan individualmente
para el límite de triángulos. La ventana descansa después de acumular las
muestras y vuelve a dibujar al recibir eventos. El visor
interactivo y el juego exportado siguen usando WebGL con SSR opcional.
