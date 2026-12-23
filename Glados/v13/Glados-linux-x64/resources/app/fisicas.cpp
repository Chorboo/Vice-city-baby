// Físicas: cuerpos AABB con gravedad, rebote, fricción y empuje
#define EXPORTAR __attribute__((used, visibility("default"))) extern "C"

struct Cuerpo {
    float x, y, z, w, h, d;              // centro y tamaño
    float vx, vy, vz;
    float gravedad, rebote, friccion, masa;
    bool activo, dinamico, solido;
};
static Cuerpo c[8192];
static float px, py, pz, pvy;            // personaje (pies)
static bool suelo = true;
static float G = -20, SALTO = 7;
const float R = 0.35f, ALTO = 2.0f;

static float mayor(float a, float b) { return a > b ? a : b; }

static bool solapa(float x, float y, float z, float w, float h, float d, const Cuerpo& o) {
    const float e = 0.001f;   // tocarse no es chocar
    w -= e; h -= e; d -= e;
    return o.activo && o.solido &&
        x + w/2 > o.x - o.w/2 && x - w/2 < o.x + o.w/2 &&
        y + h/2 > o.y - o.h/2 && y - h/2 < o.y + o.h/2 &&
        z + d/2 > o.z - o.d/2 && z - d/2 < o.z + o.d/2;
}

EXPORTAR int crear() {
    for (int i = 0; i < 8192; i++) if (!c[i].activo) { c[i].activo = true; return i; }
    return -1;
}
EXPORTAR void quitar(int i) { c[i].activo = false; }
EXPORTAR void config(int i, float x, float y, float z, float w, float h, float d,
                     int dinamico, int solido, float gravedad, float rebote,
                     float friccion, float masa) {
    c[i] = { x, y, z, w, h, d, 0, 0, 0, gravedad, rebote, friccion, masa,
             true, dinamico != 0, solido != 0 };
}
EXPORTAR void mundo(float g, float salto) { G = g; SALTO = salto; }

// Mueve un cuerpo en un eje (0=x, 1=y, 2=z) y resuelve los choques
static void mover(int i, int eje, float dt) {
    Cuerpo& a = c[i];
    float* pos[] = { &a.x, &a.y, &a.z };
    float* vel[] = { &a.vx, &a.vy, &a.vz };
    float v = *vel[eje];
    if (v == 0) return;
    *pos[eje] += v * dt;
    bool choca = false;
    for (int j = 0; a.solido && j < 8192; j++) {
        if (j == i || !solapa(a.x, a.y, a.z, a.w, a.h, a.d, c[j])) continue;
        float opos[] = { c[j].x, c[j].y, c[j].z }, otam[] = { c[j].w, c[j].h, c[j].d };
        float mio[] = { a.w, a.h, a.d };
        *pos[eje] = opos[eje] - (v > 0 ? 1 : -1) * (otam[eje] + mio[eje]) / 2;
        choca = true;
    }
        if (!choca) return;
    *vel[eje] = (v > 1 || v < -1) ? -v * a.rebote : 0;
    if (eje == 1 && v < 0) {             // fricción al tocar el suelo
        float f = mayor(0, 1 - a.friccion * dt);
        a.vx *= f; a.vz *= f;
    }
}

static void moverPersonaje(int eje, float v, float dt) {
    float& p = eje == 0 ? px : pz;
    if (v == 0) return;
    p += v * dt;
    for (int j = 0; j < 8192; j++) {
        Cuerpo& o = c[j];
        if (!solapa(px, py + ALTO/2, pz, 2*R, ALTO, 2*R, o)) continue;
        float cima = o.y + o.h/2;
        if (suelo && !o.dinamico && cima - py <= 0.4f) { py = cima; continue; }
        float centro = eje == 0 ? o.x : o.z, tam = eje == 0 ? o.w : o.d;
        p = centro - (v > 0 ? 1 : -1) * (tam/2 + R);
        if (o.dinamico) (eje == 0 ? o.vx : o.vz) = v / o.masa;  // empujar
    }
}

EXPORTAR void paso(float vx, float vz, int saltar, float dt) {
    if (dt > 0.05f) dt = 0.05f;
    for (int i = 0; i < 8192; i++) {
        if (!c[i].activo || !c[i].dinamico) continue;
        c[i].vy += G * c[i].gravedad * dt;
        mover(i, 0, dt); mover(i, 2, dt); mover(i, 1, dt);
    }
    moverPersonaje(0, vx, dt);
    moverPersonaje(2, vz, dt);
    if (saltar && suelo) pvy = SALTO;
    pvy += G * dt;
    py += pvy * dt;
    suelo = false;
    for (int j = 0; j < 8192; j++) {
        if (!solapa(px, py + ALTO/2, pz, 2*R, ALTO, 2*R, c[j])) continue;
        if (pvy < 0) { py = c[j].y + c[j].h/2; suelo = true; }
        else py = c[j].y - c[j].h/2 - ALTO;
        pvy = 0;
    }
}
EXPORTAR float posX() { return px; }
EXPORTAR float posY() { return py; }
EXPORTAR float posZ() { return pz; }
EXPORTAR float cx(int i) { return c[i].x; }
EXPORTAR float cy(int i) { return c[i].y; }
EXPORTAR float cz(int i) { return c[i].z; }
EXPORTAR void reiniciar() { px = py = pz = pvy = 0; suelo = true; }
EXPORTAR void lanzar(int i, float x, float y, float z) { c[i].vx = x; c[i].vy = y; c[i].vz = z; }
EXPORTAR void impulso(float v) { pvy = v; suelo = false; }
EXPORTAR void colocar(float x, float y, float z) { px = x; py = y; pz = z; pvy = 0; }
