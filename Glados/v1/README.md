# Glados Engine

Aplicación nativa de escritorio para Linux que convierte el motor 3D de este directorio
(`index (2).html` + `fisicas.cpp`) en un pequeño estudio para crear videojuegos indie:
gestor de proyectos, editor con visor 3D interactivo y modo Jugar con físicas reales.

- **Lenguaje:** C++17
- **Interfaz:** GTK4 (ventana nativa, cabecera, paneles, diálogos)
- **Render 3D:** OpenGL 3.3 Core sobre `GtkGLArea` (con shaders GLSL propios; sin Three.js)
- **Persistencia:** JSON con `json-glib` (`proyecto.glad`)
- **Físicas:** porte nativo a C++ de `fisicas.cpp` (gravedad, salto y colisiones AABB)

Los archivos originales (`index (2).html` y `fisicas.cpp`) se conservan sin cambios.

## Funcionalidades

### Gestor de proyectos (ventana inicial)
- Crear un proyecto indicando **nombre**, **plantilla** y **carpeta de destino**.
- Plantillas incluidas:
  - **Mundo básico** — las 20 cajas en espiral del demo original.
  - **Parkour** — circuito de plataformas ascendentes para saltar.
  - **Vacío** — solo el suelo, para empezar desde cero.
- Crea la carpeta del proyecto con `proyecto.glad` y una subcarpeta `assets/`.
- Lista de **proyectos recientes**; haz clic en uno para abrirlo.
- Diálogo para cambiar la carpeta de proyectos (por defecto `~/GladosProjects`).

### Editor
- **Visor 3D** central:
  - Arrastrar con el botón izquierdo: orbitar la cámara.
  - Rueda del ratón: acercar / alejar.
  - Clic sobre una caja: seleccionarla (raycast). Clic en el vacío: deseleccionar.
  - Modo **Jugar**: `WASD` o flechas para moverte, `Espacio` para saltar,
    `Shift` para correr. El personaje gira, se anima y colisiona con las cajas sólidas.
- **Panel Escena** (izquierda): lista de entidades; `+ Caja` añade una caja nueva y
  `Duplicar` copia la seleccionada.
- **Panel Propiedades** (derecha): edita nombre, posición (X/Y/Z), tamaño
  (ancho/alto/fondo), color (selector con clic) y si la caja es sólida (colisiona).
  Botón `Eliminar entidad`.
- **Barra superior**: volver a proyectos, `Guardar`, `Jugar/Detener`.
- Guardado automático antes de jugar, al volver a proyectos y al cerrar la ventana.
- Un `*` junto al nombre indica cambios sin guardar.

### Proyecto en disco
Cada proyecto es una carpeta con:

```
~/GladosProjects/mi-juego/
├── proyecto.glad     # escena editable en JSON
└── assets/           # reservada para recursos del proyecto
```

La lista de recientes se guarda en `~/.local/share/glados-engine/recientes.txt`.

## Requisitos

Probado con GTK 4.24, libepoxy 1.5 y json-glib 1.10. Se necesita **GTK ≥ 4.12**.

- **Debian / Ubuntu**
  ```bash
  sudo apt install build-essential cmake pkg-config libgtk-4-dev libepoxy-dev libjson-glib-dev
  ```
- **Arch Linux**
  ```bash
  sudo pacman -S base-devel cmake pkgconf gtk4 libepoxy json-glib
  ```
- **Fedora**
  ```bash
  sudo dnf install gcc-c++ cmake pkgconf-pkg-config gtk4-devel libepoxy-devel json-glib-devel
  ```

## Compilar y ejecutar

La forma más fácil es el script incluido, que compila solo si hace falta y abre la aplicación:

```bash
./ejecutar.sh
# o abrir directamente un proyecto:
./ejecutar.sh ~/GladosProjects/mi-juego
```

También puedes hacerlo a mano:

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
./build/glados-engine
```

Y si quieres abrir un proyecto al arrancar pasando una ruta:

```bash
./build/glados-engine ~/GladosProjects/mi-juego
# o indicando el archivo
./build/glados-engine ~/GladosProjects/mi-juego/proyecto.glad
```

### Instalar en el menú de aplicaciones (opcional)

```bash
./instalar.sh              # instala en ~/.local
# ./instalar.sh /otra/ruta  # o en otro prefijo
```

Instala el binario en `~/.local/bin/glados-engine`, el lanzador
`com.glados.Motor3D.desktop` y el icono SVG. Asegúrate de que `~/.local/bin`
está en tu `PATH` (el propio script te avisa si no lo está).

## Estructura del código

```
src/
├── main.cpp         # arranque de GtkApplication y ruta inicial opcional
├── aplicacion.*     # ventana, gestor de proyectos, editor, inspector y callbacks
├── vista_gl.*       # GtkGLArea: shaders, render, cámara orbital, raycast y modo Jugar
├── fisicas.*        # físicas AABB portadas de fisicas.cpp
├── proyecto.*       # modelo, plantillas, JSON, recientes y creación de carpetas
└── matematicas.h    # Vec3 y Mat4 (column-major) para el render
data/
├── com.glados.Motor3D.desktop
└── com.glados.Motor3D.svg
```

## Notas

- **Físicas:** el personaje mide 0.35 de radio y 2.0 de alto, con gravedad −20 y salto 7,
  igual que el demo original. Las cajas no sólidas se dibujan pero no colisionan.
- **Suelo:** siempre existe un plano en `y = 0` (60×60) con rejilla; las físicas
  también consideran el suelo en `y ≤ 0`.
- **Hyprland:** muchas configuraciones aplican opacidad (`active_opacity`/`inactive_opacity`)
  a las ventanas. `./ejecutar.sh` lo detecta y añade automáticamente una regla en tiempo de
  ejecución (`opacity 1.0 override` para `com.glados.Motor3D`) para que el editor se vea opaco.
  Si lanzas `./build/glados-engine` directamente, añade la regla a tu configuración:
  - Hyprland con config en Lua:
    `hl.window_rule({ match = { class = "^com\\.glados\\.Motor3D$" }, opacity = "1.0 override" })`
  - Hyprland clásico: `windowrule = opacity 1.0 override, class:^(com\.glados\.Motor3D)$`
- **Limitaciones actuales:** las entidades son cajas AABB sin rotación; no hay
  deshacer/rehacer ni texturas. La base está preparada para añadir más tipos de
  entidad y propiedades en `Entidad`, `VistaGL` e inspector.
