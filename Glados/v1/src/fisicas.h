#pragma once
// Físicas del personaje: gravedad, salto y colisiones AABB (porte nativo de fisicas.cpp).
#include <vector>

class Fisicas {
public:
    static constexpr float GRAVEDAD = -20.0f;
    static constexpr float SALTO = 7.0f;
    static constexpr float RADIO = 0.35f;
    static constexpr float ALTO = 2.0f;

    void limpiar();
    void agregarCaja(float x, float y, float z, float w, float h, float d);
    void reiniciarJugador(float x, float y, float z);
    // Se llama una vez por fotograma. Cada eje se resuelve por separado para
    // que el personaje se deslice por las paredes.
    void paso(float vx, float vz, bool saltar, float dt);

    float posX() const { return px_; }
    float posY() const { return py_; }
    float posZ() const { return pz_; }
    bool enSuelo() const { return suelo_; }

private:
    struct Caja { float minX, minY, minZ, maxX, maxY, maxZ; };

    bool toca(const Caja& c) const;

    std::vector<Caja> cajas_;
    float px_ = 0, py_ = 0, pz_ = 0; // posición de los pies
    float vy_ = 0;                   // velocidad vertical
    bool suelo_ = true;
};
