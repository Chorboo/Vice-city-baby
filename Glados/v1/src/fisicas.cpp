#include "fisicas.h"

void Fisicas::limpiar() {
    cajas_.clear();
}

void Fisicas::agregarCaja(float x, float y, float z, float w, float h, float d) {
    if (cajas_.size() >= 256) return;
    cajas_.push_back({x - w / 2, y - h / 2, z - d / 2, x + w / 2, y + h / 2, z + d / 2});
}

void Fisicas::reiniciarJugador(float x, float y, float z) {
    px_ = x; py_ = y; pz_ = z;
    vy_ = 0;
    suelo_ = true;
}

bool Fisicas::toca(const Caja& c) const {
    return px_ + RADIO > c.minX && px_ - RADIO < c.maxX &&
           py_ + ALTO > c.minY && py_ < c.maxY &&
           pz_ + RADIO > c.minZ && pz_ - RADIO < c.maxZ;
}

void Fisicas::paso(float vx, float vz, bool saltar, float dt) {
    if (dt > 0.05f) dt = 0.05f; // evita atravesar cajas si hay un tirón

    px_ += vx * dt;
    for (const Caja& c : cajas_) {
        if (!toca(c)) continue;
        px_ = vx > 0 ? c.minX - RADIO : c.maxX + RADIO;
    }

    pz_ += vz * dt;
    for (const Caja& c : cajas_) {
        if (!toca(c)) continue;
        pz_ = vz > 0 ? c.minZ - RADIO : c.maxZ + RADIO;
    }

    if (saltar && suelo_) vy_ = SALTO;
    vy_ += GRAVEDAD * dt;
    py_ += vy_ * dt;
    suelo_ = false;

    for (const Caja& c : cajas_) {
        if (!toca(c)) continue;
        if (vy_ < 0) { py_ = c.maxY; suelo_ = true; }  // aterriza encima
        else py_ = c.minY - ALTO;                      // golpea por debajo
        vy_ = 0;
    }
    if (py_ <= 0) { py_ = 0; vy_ = 0; suelo_ = true; }
}
