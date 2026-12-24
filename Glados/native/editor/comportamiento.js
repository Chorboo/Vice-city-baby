// Glados · Posiciones en metros, giro en radianes y dt en segundos.
// objeto contiene los ajustes del Inspector; estado conserva la pose actual.
function actualizar(objeto, estado, dt) {
    const tipo = objeto.comportamiento;
    const velocidad = objeto.velocidad || 2;
    const dano = objeto.dano || 30;
    const t = estado.tiempo;
    if (tipo === "girar" || tipo === "moneda") estado.giro += dt * velocidad;
    if (tipo === "flotar") estado.y = objeto.y + 0.5 * Math.sin(t * velocidad);
    if (tipo === "puerta" && estado.puntos >= (objeto.requisito || 0))
        estado.y = Math.min(objeto.y + objeto.alto, estado.y + dt * velocidad);
    if (tipo === "enemigo" && objeto.tipo === "enemigo" && estado.hayRival) {
        const distancia = Math.hypot(estado.dx, estado.dz);
        if (distancia > 0.8 && distancia < (objeto.alcance || 12)) {
            estado.x += estado.dx / distancia * velocidad * dt;
            estado.z += estado.dz / distancia * velocidad * dt;
            if (objeto.modelo) estado.giro = Math.atan2(-estado.dx, -estado.dz);
        }
        if (estado.cerca && distancia < 1.1) estado.vida -= dt * dano;
    }
    if (estado.cerca) {
        if (tipo === "moneda") { estado.visible = false; estado.puntos += objeto.puntos || 1; }
        if (tipo === "curacion") {
            estado.visible = false;
            estado.vida = Math.min(estado.maxVida, estado.vida + dano);
        }
        if (tipo === "peligro" || (tipo === "enemigo" && objeto.tipo !== "enemigo"))
            estado.vida -= dt * dano;
    }
    if (estado.entrar) {
        if (tipo === "trampolin") estado.impulso = objeto.fuerza || 13;
        if (tipo === "acelerador") estado.acelerar = 1;
        if (tipo === "checkpoint") estado.guardarPosicion = true;
        if (tipo === "portal") estado.destino = {x: 0, y: 9, z: 0};
        if (tipo === "teletransporte") estado.buscarDestino = objeto.destino;
        if (tipo === "meta") estado.mensaje = "Meta alcanzada · " + estado.puntos + " puntos";
    }
    if (objeto.vaivenX || objeto.vaivenY || objeto.vaivenZ) {
        const fase = Math.sin(t * (objeto.ritmo || 1));
        estado.x = objeto.x + fase * (objeto.vaivenX || 0);
        estado.y = objeto.y + fase * (objeto.vaivenY || 0);
        estado.z = objeto.z + fase * (objeto.vaivenZ || 0);
    }
    return estado;
}
