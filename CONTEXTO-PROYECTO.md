# Contexto técnico del proyecto

## Qué es
Vice-city-baby contiene **Glados**, un editor y runtime 3D de escritorio/web. El repositorio incluye la aplicación Electron empaquetada (`Glados/Glados-linux-x64`), el código fuente del editor/runtime (`Glados/resources/app`), módulos nativos C++/Vulkan y el motor de físicas C++ compilado a WebAssembly.

## Editor nativo Qt/Vulkan: empezar aquí

En el nativo, el único lenguaje de componentes de juego es Java 25+.
`JavaSession.hpp` mantiene una JVM por Play y compila con `--release 25`.
`java/Wire.java` intercambia datos con Qt; la API está en `java/`.
`Gameplay.qml`, `Director.qml` y `Studio.qml` conectan juego, pistas y editor.
Exportar incluye clases y una imagen `jlink`. El JDK local de desarrollo está en
`~/.local/share/Glados/jdk-25` (usar `JAVA_HOME`). `tests/nativo.py` verifica
`ejemplos/Garaje` tanto en Play como en el exportado. Ver `Glados-nativo/LEEME.md`.

La aplicación de las capturas con la barra «Controlando: Jugador» es **`Glados/Glados-nativo/Glados`**. Sus fuentes están en `Glados/native/editor/`. El ejecutable integra QML, scripts y shaders como recursos: hay que recompilar, instalar y cerrar y volver a abrir la aplicación. Cambiar `resources/app/runtime.js` no cambia esta versión. Los juegos exportados llevan una copia del ejecutable; volver a exportarlos para actualizarlos.

- `main.cpp` arranca Qt Quick 3D con Vulkan. Expone `motor` a QML; gestiona proyectos, importación, scripts, mandos, exportación y físicas. `geometry.cpp` lee geometría con Assimp; `character.cpp` prepara personajes y animaciones. `native/vulkan_rt` es otra ruta para instantáneas RTX.
- `Editor.qml` mantiene `project.objetos`, selección, historial, modos de edición y partida. Las posiciones se guardan en metros, los giros en radianes. La vista usa centímetros y grados. `Toolbar.qml` despacha comandos, `Inspector.qml` modifica propiedades y `SettingsPanel.qml` agrupa ajustes.
- En Play, `run()` guarda la vista del editor, `switchActor()` selecciona el controlador y `updateGame()` sincroniza los nodos con `motor.tick()`. `focusPoint` sigue el origen físico para interacciones y reaparición. El nodo `rig` calcula aparte la mira visual para Juego y Play. No sustituir sus ángulos por los del actor al seleccionarlo.
- En Juego y Play se usa `camara.rot` como orientación absoluta inicial, incluso al acompañar al personaje. `seguir:false` deja la cámara fija. Solo `apuntarJugador:true` sustituye el giro X/Y por la dirección al personaje. `rig` aporta la órbita del usuario y `cam` aplica el vector de posición `arm` y la orientación por separado.
- `camara.alturaMira` es un porcentaje (90 por defecto). `actorBounds` obtiene mínimo y máximo Y locales de la geometría en reposo y los almacena por ruta y fecha; `aim()` interpola y aplica `alto`. Una primitiva tiene origen central. `arm` va de la mira inicial a la posición guardada de cámara.
- `targets` y `applyColliders` crean `colision` en el objeto. La cámara no es un cuerpo sólido del mundo. En seguimiento, `cameraDistance` proyecta la caja y `barrerCamara` en `resources/app/fisicas.cpp` limita la distancia contra sólidos y triángulos. La consulta nativa excluye triggers y al actor controlado. La distancia libre no se guarda en la escena.
- `escalaNativa` controla la resolución interna (0,5–1,5), `fsrNativo` permite FSR 1 por debajo del 100 %, `limiteFPS` limita fotogramas durante el juego (0 desactiva el límite). `fpsObjetivo` guía la adaptación de resolución. El antiguo nivel 3 se interpreta como Alto con MSAA.

Desde `Glados/`, con los requisitos de `native/editor/README.md`:

```sh
cmake -S native/editor -B build/editor -DCMAKE_BUILD_TYPE=Release
cmake --build build/editor -j4
install -m755 build/editor/Glados Glados-nativo/Glados
python3 tests/nativo.py
```

La prueba `--camera-test` recorre el menú real de componentes, comprueba posición y orientación en Play, mueve la cámara detrás de un muro y quita el componente. Las pruebas gráficas requieren pantalla y Vulkan.

## Variante web/Electron
- `Glados/resources/app/runtime.js`: modelo de objetos, ajustes, renderizado Three.js, juego, cámara, físicas, entrada y menú de pausa.
- `Glados/resources/app/editor/`: interfaz del editor. `escena.js` controla vistas y bucle de dibujo; `inspector.js` expone propiedades y ajustes; `plantillas.js` crea objetos iniciales.
- `Glados/resources/app/fisicas.cpp` y `wasm.js`: motor de físicas y su interfaz WebAssembly.
- `Glados/native/`: fuentes del editor y módulos Vulkan/ray tracing.
- `Glados/tests/`: pruebas/manuales de integración y física.
- `Glados/Glados-linux-x64/resources/app`: copia empaquetada. El código canónico para cambios es `Glados/resources/app`; sincronizar/reconstruir el empaquetado mediante el flujo de release antes de distribuir.

## Modelo de escena y ejecución
Los objetos de escena se normalizan con `porDefecto()` en `runtime.js`. Incluyen transformaciones, forma/dimensiones, estado, materiales, scripts y opción de colisión (`auto`, `malla`, `caja`). Los tipos especiales `jugador` y `camara` son marcadores únicos; `asegurarBase()` los añade cuando se solicita la plantilla jugable. La física administra al jugador y objetos sólidos; la escena Three.js dibuja sus mallas y el postprocesado.

El editor llama `camaraDeJuego()` antes de dibujar la vista de juego (`editor/escena.js`). Los ajustes se agrupan en `vista`, `graficos`, `efectos`, `rendimiento`, `jugador` y otros. El menú de pausa se construye en `interfazJuego()`; los controles del editor se declaran en `editor/inspector.js`.

## Cámara
La cámara de juego es una `THREE.PerspectiveCamera` del runtime. El ajuste `jugador.primera` elige primera persona; en tercera se usan distancia, giro, inclinación, altura y desplazamiento de hombro. El objetivo se calcula desde `jugador.alto * jugador.escala * jugador.alturaMira` (0.9 por defecto), por lo que acompaña cambios de proporción del jugador. `alturaMira` se ajusta desde el inspector. El objeto de tipo `camara` conserva la configuración de distancia/altura/desplazamiento.

Para evitar atravesar paredes, el componente `Box Collider` del objeto de cámara habilita una prueba de segmento desde el punto de mira hasta la posición deseada contra objetos sólidos, con un pequeño margen de separación. No convertir la cámara en un cuerpo físico que altere la simulación del jugador. En otros objetos el componente selecciona colisión de caja y habilita su solidez.

## Gráficos y rendimiento
El runtime usa Three.js con `EffectComposer`, FXAA/SSAO/SSR/DOF/Bloom opcionales, resolución manual (`vista.resolucion`), escaladores FSR (`graficos.escalador`) y límite de FPS (`rendimiento.limitarFps`/`fpsObjetivo`). En la pausa hay controles gráficos; la configuración ampliada del editor está en `inspector.js`. Mantener resolución de salida, escala interna y límite de frecuencia como opciones distintas. TAA/TAAA no debe estar expuesto ni habilitado como ajuste estándar.

## Guía para futuras revisiones de IA
1. Leer primero este documento, `README.md` y los archivos relevantes antes de modificar.
2. Confirmar qué ejecutable se usa. Para Qt editar `native/editor` y recompilar; para Electron revisar qué copia de `resources/app` carga el paquete.
3. Preservar el formato de proyectos existentes: completar campos nuevos con defaults y tolerar campos ausentes.
4. No confundir la cámara de previsualización del editor con la cámara usada en juego.
5. Verificar cambios con las pruebas disponibles y revisar consola/runtime; el proyecto combina JS, WebAssembly y C++ nativo.
6. Evitar regenerar o reemplazar binarios y dependencias versionadas sin comprobar el flujo de compilación correspondiente.

## Áreas conocidas de atención
- Cámara de juego: respetar configuración del objeto de cámara, apuntar a hombros/cabeza y evitar clipping con geometría sólida.
- Gráficos de pausa: ofrecer resolución/reescalado y límite de refresco/FPS de forma clara.
- El renderizado nativo y el empaquetado pueden estar desfasados respecto al código fuente; confirmar qué artefacto se ejecuta al probar.
