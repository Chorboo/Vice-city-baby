// Físicas del motor: gravedad, salto y colisiones con cajas (AABB)
#define EXPORTAR(nombre) __attribute__((export_name(#nombre))) extern "C"

struct Caja { float minX, minY, minZ, maxX, maxY, maxZ; };

static Caja cajas[256];
static int total = 0;

static float px = 0, py = 0, pz = 0;  // posición de los pies
static float vy = 0;                  // velocidad vertical
static bool suelo = true;

const float GRAVEDAD = -20.0f, SALTO = 7.0f;
const float RADIO = 0.35f, ALTO = 2.0f;  // tamaño del personaje

EXPORTAR(agregarCaja) void agregarCaja(float x, float y, float z, float w, float h, float d) {
    if (total >= 256) return;
    cajas[total++] = { x - w/2, y - h/2, z - d/2, x + w/2, y + h/2, z + d/2 };
}

static bool toca(const Caja& c) {
    return px + RADIO > c.minX && px - RADIO < c.maxX &&
           py + ALTO  > c.minY && py         < c.maxY &&
           pz + RADIO > c.minZ && pz - RADIO < c.maxZ;
}

// Se llama una vez por fotograma. Cada eje se resuelve por separado
// para que el personaje se deslice por las paredes.
EXPORTAR(paso) void paso(float vx, float vz, int saltar, float dt) {
    if (dt > 0.05f) dt = 0.05f;  // evita atravesar cajas si hay un tirón

    px += vx * dt;
    for (int i = 0; i < total; i++)
        if (toca(cajas[i])) px = vx > 0 ? cajas[i].minX - RADIO : cajas[i].maxX + RADIO;

    pz += vz * dt;
    for (int i = 0; i < total; i++)
        if (toca(cajas[i])) pz = vz > 0 ? cajas[i].minZ - RADIO : cajas[i].maxZ + RADIO;

    if (saltar && suelo) vy = SALTO;
    vy += GRAVEDAD * dt;
    py += vy * dt;
    suelo = false;

    for (int i = 0; i < total; i++) {
        if (!toca(cajas[i])) continue;
        if (vy < 0) { py = cajas[i].maxY; suelo = true; }  // aterriza encima
        else py = cajas[i].minY - ALTO;                    // golpea por debajo
        vy = 0;
    }
    if (py <= 0) { py = 0; vy = 0; suelo = true; }
}

EXPORTAR(posX) float posX() { return px; }
EXPORTAR(posY) float posY() { return py; }
EXPORTAR(posZ) float posZ() { return pz; }
EXPORTAR(enSuelo) int enSuelo() { return suelo; }
