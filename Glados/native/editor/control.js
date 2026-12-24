// Glados · Se ejecuta antes de la física del personaje controlado.
// Cada acción: [tecla, botón del mando]. Usa -1 para desactivar el botón.
function actualizar(entrada, dt) {
    const teclas = {
        avanzar: ["KeyW", 12], retroceder: ["KeyS", 13],
        izquierda: ["KeyA", 14], derecha: ["KeyD", 15],
        saltar: ["Space", 0], correr: ["ShiftLeft", 1], usar: ["KeyE", 2]
    };
    // Los ajustes de Entrada y del objeto tienen prioridad sobre los valores anteriores.
    Object.assign(teclas, entrada.ajustes);
    // Ejemplo de cambio con prioridad absoluta: teclas.avanzar = ["ArrowUp", 12];
    const acciones = {};
    for (const nombre of Object.keys(teclas)) {
        const tecla = teclas[nombre][0], boton = teclas[nombre][1];
        acciones[nombre] = !!entrada.teclado[tecla] || (boton >= 0 && !!entrada.mando[boton + 4]);
    }
    const andar = entrada.andar; // Sustituye por un número en metros por segundo.
    const correr = entrada.correr;
    const x = Number(acciones.derecha) - Number(acciones.izquierda) + entrada.ejeX;
    const z = Number(acciones.retroceder) - Number(acciones.avanzar) + entrada.ejeZ;
    const velocidad = (acciones.correr ? correr : andar) / Math.max(1, Math.hypot(x, z));
    const salto = acciones.saltar && !entrada.anterior.saltar;
    // Movimiento relativo a la cámara. Las acciones también llegan al Animator.
    return { x: x * velocidad, z: z * velocidad, salto, acciones };
}
