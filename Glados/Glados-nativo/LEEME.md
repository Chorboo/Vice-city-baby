# Glados 16 · Linux nativo

Ejecuta `./Glados` o `./Glados /ruta/proyecto.json`. El editor y los juegos
usan C++ y Qt Quick 3D sobre Vulkan. QML está integrado en el ejecutable.
Los componentes del juego se escriben exclusivamente en **Java 25 o posterior**.
Para Jugar y Exportar necesitas un JDK completo con `java`, `javac`, `jdeps` y
`jlink`. Configura `JAVA_HOME` o instala `jdk25-openjdk`. También se busca en
`~/.local/share/Glados/jdk-25`. La exportación incluye las clases y una JVM
reducida en `native/`; el jugador no necesita instalar Java.

Esta compilación x86-64 se probó en CachyOS con Qt 6.12.1, SDL3 y el controlador
NVIDIA. Necesita las bibliotecas de Qt 6 (Base, Declarative, Quick Controls,
Quick 3D, Helpers, Particles3D, Multimedia y sus módulos QML), SDL3,
el cargador Vulkan y un controlador Vulkan.
En distribuciones basadas en Arch, instala también el paquete `qt6-quick3d`:
el ejecutable depende de `libQt6Quick3D.so.6` y no arrancará si falta. Por
ejemplo, en CachyOS o Arch Linux:

```bash
sudo pacman -S qt6-quick3d
```

Si el paquete no aparece, actualiza primero el sistema y las bases de datos de
paquetes con `sudo pacman -Syu` y vuelve a instalarlo.
Se incluye Assimp 6.0.6 de Arch Linux con su licencia. El juego exportado
requiere las mismas bibliotecas de sistema que el editor.

## Primer proyecto

1. **Archivo → Nuevo proyecto**. Guarda en una carpeta nueva con Ctrl+S.
2. En **Crear**, añade Suelo, Jugador y Cámara. Ajusta **Posición** y **Giro**:
   la flecha de la cámara seleccionada indica su dirección (−Z local). Comprueba
   el encuadre en **Juego**. En **Encuadre de juego**, **Acompañar al personaje**
   sigue su desplazamiento sin cambiar la orientación. Desactívalo para dejar
   la cámara fija. **Apuntar al personaje** es opcional: sustituye el giro X/Y
   por una mira automática (90 % para la cabeza, 80 % para los hombros).
   Con la cámara seleccionada, **Componente → Box Collider** añade una caja
   editable que acerca la cámara al personaje ante obstáculos sólidos.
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

Los GLB de personaje con esqueleto de 96 MiB o más se preparan en segundo
plano en `~/.cache/glados/characters-v2/`. Se conserva el original. La copia
ligera reduce la geometría, limita las texturas a 1024 px y conserva hasta
ocho expresiones activas por malla. La cara puede perder detalles.
Para exportaciones de Blender con dos esqueletos coincidentes, una pose
`Default` y una segunda armadura `.001` de movimiento con mallas equivalentes,
el optimizador puede vincular el movimiento al personaje completo.
Selecciona el GLB desde **Asignar modelo**. Si ya está dentro del proyecto,
se reutiliza el archivo. Al exportar el juego se incluye la copia ligera.

### Animator del personaje

Selecciona un jugador, enemigo o NPC con modelo y abre **Animator** abajo.
En **Idle**, **Walk** o **Run**, elige una pista del desplegable para asignarla.
Si ya aparece la que quieres, pulsa **Asignar**. Usa **Probar**, la barra de
tiempo e **Inicio / Fin** (segundos) para recortar cada estado por separado.
**Completo** recupera toda la pista. Guarda el proyecto con Ctrl+S.

En **Acción** elige, por ejemplo, `usar` (E por defecto) o `saltar` (Espacio).
Con **Bucle** desactivado se reproduce una vez por pulsación; activado, mientras
mantienes la tecla o el botón. **Teclas** permite configurar más acciones.
En juego, Walk depende del desplazamiento y Run de correr mientras te mueves.

**Importar GLB / FBX** añade pistas corporales de otro archivo con los mismos
nombres de huesos, orientación y escala. Crea una copia en `modelos/` y conserva
el original. Selecciona después la pista nueva. No convierte entre esqueletos
distintos. **Transformación** abre el editor de claves de posición, giro y escala.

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
  piezas. Clic derecho sobre un `.java` asocia o retira un script.
- **Código** mantiene el script asociado al objeto original aunque cambie la
  selección. Usa **Aplicar código** o **Descartar** antes de abrir otro script.
  Guardar, jugar y exportar aplican el código pendiente.
  **Animator** crea animaciones de posición, giro y escala.
  Mueve el cursor de tiempo, cambia el objeto y pulsa **Guardar clave**. Las
  animaciones se pueden intercambiar desde **Archivo** en JSON.
- **Inspector → Box Collider**. Pulsa **Añadir Box Collider** o **Editar caja**.
  Arrastra los puntos verdes sobre el modelo para mover una cara y dejar la
  opuesta fija. **Mayús + arrastrar** desplaza la caja por ese eje. También
  puedes escribir **Centro**, **Tamaño** y **Giro °**. La flecha circular
  vuelve a ajustar la caja al objeto. **Esc** sale; **Ctrl+Z** deshace un arrastre.
- **Jugador, enemigo y NPC**: selecciona el personaje y usa **Añadir componente
  → Box Collider**. Cada personaje conserva su centro y tamaño propios. Al
  cambiar con **Tab**, el controlador toma la caja del personaje elegido.
  Durante el control se usa la envolvente vertical alineada con los ejes del
  mundo; una caja girada puede ocupar más espacio. Sin caja propia se emplean
  las medidas de **Mundo**. Las operaciones sobre carpetas omiten los
  personajes salvo que también los selecciones explícitamente.
- Selecciona una carpeta o varias piezas con **Mayús + clic** o **Ctrl + clic**.
  Usa **Malla exacta por pieza** en edificios con puertas y pasillos. La opción
  **Box Collider por pieza** rellena los huecos de cada pieza. Las carpetas
  vacías no reciben caja. Las piezas dinámicas o sin modelo usan caja.
  **Ver todas las cajas** muestra los contornos sin ocultar los modelos.
  Las cajas dinámicas aparecen en rosa, los triggers en ámbar y las estáticas
  en verde. Las cajas dinámicas admiten giro horizontal; para inclinaciones
  usa una caja estática. **Física del cuerpo** y **Capas y máscaras** permiten
  ajustar la simulación y los contactos de cada pieza.
  **Ventana → Mundo** define la capa y máscara del personaje jugador.
- **Ventana** abre ajustes a la derecha. **Render** incluye brillo, reflejos
  SSR, iluminación SSGI, FXAA, viñeta, contraste y profundidad de campo.
  **IA** requiere conexión, clave y modelo de Anthropic. Solo se envía la
  consulta escrita cuando se pulsa Enviar. La clave se queda en memoria.

## Renderizado

**Vista** incluye perfiles de iluminación: Clásico, Estudio, Día, Atardecer y
Neón. Los perfiles usan un entorno HDR procedural (o un `.hdr` importado en
Cielo), exposición, dirección del sol y rebote ambiental. El modo Clásico
mantiene el aspecto anterior.

En **Iluminación** puedes ajustar sol, ambiente, emisión global, luces de
neón, alcance y suavidad de sombras, cascadas y oclusión ambiental. En Alto,
las sombras usan más resolución cerca de la cámara.

En **Render** hay bloom, umbral, tono ACES/Filmic/Hejl-Dawson/Lineal,
nitidez, SSR, SSGI, viñeta, contraste, saturación y profundidad de campo.
En **Rendimiento**, la resolución adaptable usa objetivo de FPS y escala mínima.

Los materiales de piezas GLB importadas conservan mapas de color, normales,
ORM, emisión, transparencia y factores PBR. En el Inspector puedes asignar
mapas propios, ajustar metal/rugosidad, barniz, transmisión y focos con sombra.

**Ventana → Gráficos** o **Esc → Gráficos** ofrece MSAA, límite de FPS,
resolución interna (50–150 %) y FSR 1 (EASU y RCAS). Los ajustes del juego
exportado duran una sesión.

**Gráficos → Abrir vista RTX** requiere Vulkan KHR ray tracing. Usa cámara
en perspectiva, iluminación fija y colores base sin texturas ni animación.
El límite es un millón de triángulos. FSR 3.1 y DLSS SR solo están en esta
ventana estática. DLSS se muestra si está instalado el módulo local autorizado
en `~/.local/share/glados/dlss`; el paquete no lo redistribuye.
No incluye FSR 4, XeSS ni interpolación de fotogramas.

## Compatibilidad

Prueba los proyectos anteriores sobre copias. Se leen archivos `proyecto.json`
con `objetos` y rutas relativas. El motor conserva campos desconocidos al
guardar. Todavía faltan algunos materiales y comportamientos, el generador de bolas, los scripts
globales y parte de la API anterior. Animator reproduce la primera pista
de transformación con inicio «jugar». Los sonidos se asignan desde archivos
locales. No se exportan todos los
recursos antiguos. Usa proyectos de confianza: Jugar ejecuta sus scripts.

## Scripts del Inspector

Selecciona el objeto y despliega **Scripts**. Al pulsar **Editar** o **VS Code**
en un control o comportamiento integrado, Glados crea un archivo editable en
`scripts/` del proyecto. Guarda la asociación con Ctrl+S en Glados. Guarda
también el archivo en VS Code y vuelve a iniciar Jugar para cargar los cambios.
El botón de restablecer vuelve al script integrado y conserva la copia en disco.

- **Control del personaje** define teclas, botones, movimiento y salto. Cambia
  `KeyW` por `KeyI` para avanzar con I. Si Entrada tiene una asignación explícita,
  cámbiala allí. Tab cambia al control del actor elegido.
- **Comportamiento** aparece cuando eliges una función como puerta, moneda,
  enemigo o flotar. Edita `update(Map<String,Object> state, double dt)` y devuelve `state`.
- **Nuevo script** crea un archivo adicional. **Vincular .java** permite reutilizarlo
  en otros objetos; los cambios en el mismo archivo afectan a todos sus usuarios.
  Puedes pausar o desvincular un script sin borrar el archivo.

Cada archivo declara una clase pública sin paquete, con el mismo nombre que el
archivo y constructor público sin argumentos. Usa nombres únicos en el proyecto.
Glados compila con `--release 25` al iniciar Play. Los proyectos anteriores
conservan sus referencias y código JS pero **no se ejecutan**: hay que migrarlos.
QML sigue siendo la interfaz interna. Los scripts Java se ejecutan como tu usuario.

```java
import glados.*;

// @props {"destino":"porton","altura":3.5}
public class Abrir extends Script {
    public void onInteract(Entity actor) {
        Entity puerta = reference("destino");
        if (puerta == null || game.count("llave") == 0) return;
        puerta.move(puerta.x(), number("altura", 3.5), puerta.z());
        after(0.5, () -> game.emit("abierta", puerta.uid));
    }
}
```

Guarda como `Abrir.java`, vincúlalo al objeto y añade una **Interacción**.
`// @props` declara valores de inspector en una línea JSON. Las coordenadas
están en metros, los giros en radianes y los tiempos en segundos.
`game.find` busca por UID o nombre y `game.group` por etiqueta o grupo.
Consulta `../native/editor/java/Script.java`, `Entity.java`, `Game.java` y
`Physics.java` para las firmas. `onPhysics` usa 60 Hz. `listen`, `after` y
`every` devuelven un `Runnable` para cancelar. Las consultas `ray`, `overlap`
y `sweep` aproximan los cuerpos mediante cajas alineadas con los ejes. Los
eventos de contacto se calculan respecto al personaje controlado.

## Probar el garaje

Abre `../ejemplos/Garaje/proyecto.json` y pulsa F5. Pulsa E para hablar,
acepta con el ratón, mantén E para recoger la llave, avanza con W y pulsa E
ante el portón. Espacio omite la secuencia. Esc abre la pausa y permite
guardar o cargar. La partida se guarda aparte por ruta de proyecto, en
`$XDG_DATA_HOME/Glados/saves` (por defecto `~/.local/share/Glados/saves`).
`game.state` y `persistent` admiten datos JSON. El guardado no captura la
pila de Java, temporizadores, velocidades ni la posición de reproducción.

## Director y Animator

- **Ventana → Director**: crea una secuencia, selecciona un objeto y añade
  pistas. Arrastra los bloques para cambiar su inicio. El panel de propiedades
  usa JSON; pulsa Aplicar. En transformación, mueve el cursor y añade claves
  con curvas lineal, paso, suave, entrada o salida. Los eventos marcados
  `permanente:true` también se aplican al omitir. `conservar` deja la pose final.
- En **Diálogos**, añade frases y opciones. `siguiente` es el índice de la
  frase o −1 para finalizar. `voz` puede ser una ruta o un mapa por idioma.
  Importa CSV (`id,es,en`) en Traducciones y SRT/WebVTT en Pistas usando la
  ruta relativa del recurso importado. Las pistas y voces admiten reproducción
  simultánea, atenuación por distancia, fundidos y mezcla por canal.
- En Animator, **+ Marca** llama a `onAnimationEvent`. **Pose** edita el
  estado: `mezcla` en segundos, `raiz` por nombre, `capa` como
  `{"clip":1,"peso":0.6,"huesos":["Spine"]}` e `ik` como
  `[{"hueso":"Hand","destino":"uid","longitud":2,"peso":1}]`.
  Requiere que el importador exponga los nodos por nombre.
- **Herramientas → Guardar prefab** crea una plantilla de objeto. Inserta
  el recurso, cambia propiedades y usa **Guardar variante**. Las variantes
  resuelven su base en cada nueva inserción; las instancias son copias.
