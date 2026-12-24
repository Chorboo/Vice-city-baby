# Glados 16 · Linux nativo

Ejecuta `./Glados` o `./Glados /ruta/proyecto.json`. El editor y los juegos
usan C++ y Qt Quick 3D sobre Vulkan. QML está integrado en el ejecutable.
El intérprete de scripts es QJSEngine. No hace falta un navegador ni un servidor.

Esta compilación x86-64 se probó en CachyOS con Qt 6.12.1, SDL3 y el controlador
NVIDIA. Necesita las bibliotecas de Qt 6 (Base, Declarative, Quick Controls,
Quick 3D, Helpers, Particles3D, Multimedia y sus módulos QML), SDL3,
el cargador Vulkan y un controlador Vulkan.
Se incluye Assimp 6.0.6 de Arch Linux con su licencia. El juego exportado
requiere las mismas bibliotecas de sistema que el editor.

## Primer proyecto

1. **Archivo → Nuevo proyecto**. Guarda en una carpeta nueva con Ctrl+S.
2. En **Crear**, añade Suelo, Jugador y Cámara. La posición de la cámara
   define su distancia y ángulo respecto al jugador. Una cámara sin jugador
   permite recorrer la simulación desde un punto fijo.
3. Selecciona en la vista o en la jerarquía. Doble clic en la lista encuadra
   el objeto. Usa el botón derecho para girar, el central para desplazar y
   la rueda para acercar. El inspector acepta metros y grados.
4. **Importar Blender** copia GLB o convierte glTF, OBJ, FBX y STL a GLB con
   Assimp y crea un grupo con las piezas del modelo.
   Usa modelos autocontenidos y conserva los archivos auxiliares junto al
   original durante la conversión. Activa **Sólido** para colisiones de
   malla estática. Los cuerpos dinámicos emplean cajas alineadas con los ejes.
5. **F5** inicia o termina la prueba. WASD mueve, espacio salta, Mayús corre,
   E abre mensajes cercanos y Esc pausa. SDL3 usa el primer mando disponible.
   Cambia las acciones en **Editar → Teclado y mando** o **Acciones del objeto**.
   En **Juego**, `Tab` cambia entre los personajes jugador, enemigo y NPC.
   La barra superior muestra quién tienes bajo control.
6. Se incluye **meshoptimizer** (licencia MIT en `native/MESHOPTIMIZER-LICENSE`).
7. **Archivo → Exportar juego Linux** crea `Juego-Glados/Juego` en el destino.
   Copia toda la carpeta para distribuirlo. No sobrescribe una carpeta existente.

## Personajes y modelos grandes

En **Crear** hay jugadores, enemigos y NPCs. Selecciona un objeto y usa
**Inspector → Personaje y acciones → Asignar modelo** para elegir un GLB u
otro formato compatible. El modelo se copia a `modelos/` dentro del proyecto.
Puedes cambiar el rol con **Jugador**, **Enemigo** o **NPC**, y activar
**Comportamiento → enemigo** para que persiga al personaje controlado.

Los GLB de personaje mayores de 96 MiB con esqueleto y sin animación facial
se reducen automáticamente: se genera una copia ligera en la caché del
sistema, sin tocar el archivo original. Se conservan los huesos, la animación
y las texturas hasta 1024 px. Si el personaje usa deformaciones faciales o
un formato no compatible, el editor mantiene el original y avisa en el
inspector. La primera preparación tarda unos segundos y se reutiliza al
reabrir el proyecto. Al exportar, la copia ligera se incluye en el juego.

## Espacio de trabajo

- **Proyectos** muestra las carpetas con `proyecto.json` en `~/Documentos/MiMotor`.
  Ctrl+O abre una escena de otra ruta. Ctrl+K busca comandos y objetos.
- En **Jerarquía**, usa `t:etiqueta` para filtrar o Ctrl+clic para seleccionar
  varios objetos. Ctrl+G agrupa; Ctrl+D duplica. **Herramientas** permite
  alinear o distribuir. Los botones superiores eligen desplazamiento de la
  vista, traslación, giro y escala. Arrastra los círculos de colores del eje.
  **Imán** ajusta los cambios en pasos de medio metro o 15 grados.
- Arrastra los bordes interiores de Jerarquía e Inspector o el borde superior
  de Proyecto para redimensionar. **Disposición** restaura el diseño.
  **Disposición → Guardar al iniciar** recuerda tamaños, pestañas laterales
  e inferiores y si has plegado el panel inferior. Se guarda localmente,
  fuera del proyecto. **Olvidar disposición** elimina esa preferencia.
- En **Inspector**, pulsa el título de una sección para plegarla. Las filas
  de transformación muestran hasta cuatro decimales; al pasar el puntero
  aparece el valor completo. El menú **…** copia y pega la transformación.
  El botón circular restablece posición, giro y tamaño. Ctrl+Z deshace el cambio.
  Pulsa una muestra de color para abrir el selector.
- **Jerarquía → …** permite contraer y expandir grupos o localizar la selección.
  **Rendimiento** grafica los últimos 30 segundos de FPS con el panel abierto
  si hay espacio. En ventanas estrechas, **…** reúne los controles de la vista.
- **Proyecto → Importar** copia recursos al directorio del proyecto. Doble clic
  abre carpetas, añade un GLB entero, abre el código o aplica una imagen o
  sonido al objeto seleccionado. Clic derecho sobre GLB permite separarlo en
  piezas. Clic derecho sobre JS asocia o retira un script.
- **Código** mantiene el script asociado al objeto original aunque cambie la
  selección. Usa **Aplicar código** o **Descartar** antes de abrir otro script.
  Guardar, jugar y exportar aplican el código pendiente.
  **Animator** crea animaciones de posición, giro y escala.
  Mueve el cursor de tiempo, cambia el objeto y pulsa **Guardar clave**. Las
  animaciones se pueden intercambiar desde **Archivo** en JSON.
- **Inspector → Colisiones** permite activar o desactivar cada colisión,
  marcarla sólida, dinámica o **Trigger**, elegir forma (**caja**, **esfera**,
  **cilindro**, **cono** o **malla exacta**), cambiar sus tres dimensiones sin
  tocar el objeto visual e igualarlas al tamaño del objeto de un clic. En
  **Física del cuerpo** se ajustan gravedad, masa, rebote, fricción y
  velocidad inicial en XYZ. En **Capas y máscaras**, cada objeto pertenece a
  una capa del 1 al 16 y elige qué capas puede tocar mediante una máscara de
  bits (65535 = todas). **Ver colisiones** muestra cada volumen por separado
  como un armazón de líneas, sin teñir los modelos: las dinámicas salen en
  rosa, los triggers en ámbar y las estáticas en verde. **Modelar colisión**
  oculta los modelos y deja solo las cajas para trabajar cómodamente; la
  seleccionada se resalta en amarillo. Los botones X, Y y Z sobre el objeto
  permiten arrastrar el tamaño de la colisión, o su desplazamiento si mantienes
  **Mayús** mientras arrastras. Los cuadros de **Desplazamiento** y **Giro de
  la colisión °** ajustan su posición y orientación respecto al objeto.
  **Ventana → Mundo** define la capa y máscara del personaje jugador.
- **Ventana** abre ajustes a la derecha. **Render** incluye brillo, reflejos
  SSR, iluminación SSGI, FXAA, viñeta, contraste y profundidad de campo.
  **IA** requiere conexión, clave y modelo de Anthropic. Solo se envía la
  consulta escrita cuando se pulsa Enviar. La clave se queda en memoria.

## Renderizado

**Ventana → Gráficos** ofrece MSAA, TAA con vectores de movimiento, sombras, oclusión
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
guardar. Todavía faltan la importación de clips de esqueleto independientes,
algunos materiales y comportamientos, el generador de bolas, los scripts
globales y parte de la API anterior. Animator reproduce la primera pista
de transformación con inicio «jugar». Los sonidos se asignan desde archivos
locales. No se exportan todos los
recursos antiguos. Usa proyectos de confianza: Jugar ejecuta sus scripts.

En **Editar script**, el código de cada objeto se ejecuta por paso. Por ejemplo:

```js
if (api.accion("usar")) objeto.rot[1] += 2 * dt;
if (api.pulsada("saltar")) objeto.visible = !objeto.visible;
```

También se exponen `api.soltada`, `personaje.position`, `objeto.props` y
las coordenadas de posición. Las rotaciones del script están en radianes.
La colisión de una malla estática permanece en la posición inicial.
