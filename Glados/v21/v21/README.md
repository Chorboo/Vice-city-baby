# Glados Engine v21

v21 retoma el editor real de Glados v16 en una aplicación de escritorio Electron. No requiere abrir un navegador ni iniciar un servidor web. El código de la interfaz y del motor 3D se conserva como módulos locales de la aplicación.

## Qué incluye este hito
- Distribución de editor completa: menús y herramientas superiores, jerarquía a la izquierda, viewport 3D central, inspector a la derecha y panel inferior.
- Vista de escena Three.js con cámara, rejilla, selección y gizmos TransformControls.
- Paneles originales de jerarquía, inspector, proyecto, consola, rendimiento y animador.
- Runtime 3D de v16, importadores GLTF/GLB, OBJ, FBX y STL, materiales, efectos y componentes que ya estaban implementados en ese runtime.
- Física WASM compilada desde el trabajo de v16.
- Apertura y guardado de proyectos en Documentos/MiMotor.
- Tema oscuro seleccionado por defecto.
- Se conserva el backend Vulkan de v17 en la carpeta histórica v17. La integración de ese renderer en el viewport de Three.js todavía no está hecha.

## Instalar en CachyOS / Arch Linux
```bash
sudo pacman -S --needed nodejs npm
cd Glados/v21
bash iniciar.sh
```
La primera ejecución descarga Electron y Three.js con npm. Después se inicia con `npm start` o `bash iniciar.sh`.

## Estado y límites
Este hito recupera el editor de escritorio y el runtime de v16 en una nueva carpeta versionada. No significa que todo el código histórico se haya convertido en un único backend Vulkan. El viewport actual usa el renderer Three.js del editor original; el trazado de rayos de v17 sigue siendo un proceso/backend separado y aún debe integrarse. El sistema de físicas WASM está incluido en el runtime de v16, pero no se ha hecho una auditoría de compatibilidad completa entre cada función antigua y los cambios recientes. No se afirma que DLSS esté implementado.

## Próximas tareas de integración
1. Conectar el renderer Vulkan como backend de viewport o render-to-texture.
2. Unificar el formato de escena de v17 con el formato de proyecto/objetos de v16.
3. Ejecutar pruebas de regresión de físicas, animador, importadores y guardado.
4. Añadir empaquetado Linux AppImage/Flatpak y pruebas de instalación.
