// Físicas: cuerpos AABB con gravedad, rebote, fricción y empuje
#define EXPORTAR extern "C" __attribute__((used, visibility("default")))

struct Cuerpo {
    float x, y, z, w, h, d;              // centro y tamaño
    float vx, vy, vz;
    float gravedad, rebote, friccion, masa;
    bool activo, dinamico, solido, trigger, visible;
    int capa, mascara;
    float vx0, vy0, vz0;                 // velocidad inicial conservada al reconfigurar
    float ox, oy, oz, rx, ry, rz;        // desplazamiento y giro de la colisión
    int forma;                           // 0 caja, 1 esfera, 2 cilindro, 3 cono, 4 malla
    int ini, n;                          // triángulos (colisión exacta)
};
const int MAXT = 4000000;
const int MAXC = 32768;
static int tope = 0;                    // huecos de cuerpo usados alguna vez
static float T[MAXT][9];
static float B[MAXT / 64 + 1][6];       // caja de cada bloque
static int usados = 0;
static float R = 0.35f, ALTO = 2.0f, ESCALON = 0.45f;
static float fondoR = 0.35f;
static bool conCaja = false;
static Cuerpo c[MAXC];
// Bloques conservadores: conservamos el orden de resolución de las colisiones.
// Los bloques con cuerpos móviles se comprueban siempre.
struct Sector {
    float x0,y0,z0,x1,y1,z1;
    bool sucio, movil, mallas, cajas;
};
static constexpr int L = 32;
static Sector sectores[MAXC/L];
static int libre = 0;
static void actualizar(int inicio) {
    Sector& s=sectores[inicio/L];
    s={1e30f,1e30f,1e30f,-1e30f,-1e30f,-1e30f,false,false,false,false};
    for (int j=inicio;j<inicio+L && j<tope;++j) {
        const auto& o=c[j];
        if (!o.activo || !o.visible) continue;
        s.movil |= o.dinamico;
        if (!o.solido || o.trigger) continue;
        s.mallas |= o.n!=0; s.cajas |= o.n==0;
        float diag = o.n ? 0 : __builtin_sqrtf(o.w*o.w + o.h*o.h + o.d*o.d) / 2;
        if (o.x-diag<s.x0) s.x0=o.x-diag;
        if (o.x+diag>s.x1) s.x1=o.x+diag;
        if (o.y-diag<s.y0) s.y0=o.y-diag;
        if (o.y+diag>s.y1) s.y1=o.y+diag;
        if (o.z-diag<s.z0) s.z0=o.z-diag;
        if (o.z+diag>s.z1) s.z1=o.z+diag;
        if (o.x-o.w/2<s.x0) s.x0=o.x-o.w/2;
        if (o.y-o.h/2<s.y0) s.y0=o.y-o.h/2;
        if (o.z-o.d/2<s.z0) s.z0=o.z-o.d/2;
        if (o.x+o.w/2>s.x1) s.x1=o.x+o.w/2;
        if (o.y+o.h/2>s.y1) s.y1=o.y+o.h/2;
        if (o.z+o.d/2>s.z1) s.z1=o.z+o.d/2;
    }
}
static bool descartar(int j,float x,float y,float z,float w,float h,float d) {
    const auto& s=sectores[j/L];
    return !s.cajas || (!s.movil && (x+w/2<s.x0 || x-w/2>s.x1 || z+d/2<s.z0 ||
        z-d/2>s.z1 || y+h/2<s.y0 || y-h/2>s.y1));
}
static float px, py, pz, pvy;            // personaje (pies)
static bool suelo = true;
static float G = -20, SALTO = 7;
static int capaPersonaje = 1, mascaraPersonaje = 0xffff;

static float mayor(float a, float b) { return a > b ? a : b; }
static void soltar(int i);

static bool capasChoque(const Cuerpo& o) {
    return (capaPersonaje & o.mascara) && (o.capa & mascaraPersonaje);
}
static bool solapa(float x, float y, float z, float w, float h, float d, const Cuerpo& o) {
    const float e = 0.001f;   // tocarse no es chocar
    w -= e; h -= e; d -= e;
    if (!(o.activo && o.visible && o.solido && !o.trigger && !o.n && capasChoque(o))) return false;
    float dx = x - o.x, dy = y - o.y, dz = z - o.z, r = 0;
    if (o.forma == 1) { // esfera elipsoidal
        r = (dx*dx)/(o.w*o.w/4 + 1e-4f) + (dy*dy)/(o.h*o.h/4 + 1e-4f) + (dz*dz)/(o.d*o.d/4 + 1e-4f);
        return r < 1.0f;
    }
    if (o.forma == 2 || o.forma == 3) { // cilindro / cono vertical
        float cy = o.forma == 2 ? 1.0f : (dy > 0 ? (0.5f - dy/o.h) : 1.0f);
        if (cy < 0 || cy > 1 || __builtin_fabsf(dy) > o.h/2) return false;
        r = (dx*dx)/(o.w*o.w/4*cy*cy + 1e-4f) + (dz*dz)/(o.d*o.d/4*cy*cy + 1e-4f);
        return r < 1.0f;
    }
    // Box colliders are local to the object.  The old implementation treated
    // every rotated box as a world-aligned box, filling doors and corridors
    // with an oversized invisible wall.  Test the player's AABB in the
    // collider's local X/Z plane (the usual Unity BoxCollider case).
    float cs=__builtin_cosf(o.ry), sn=__builtin_sinf(o.ry);
    float lx=dx*cs+dz*sn, lz=-dx*sn+dz*cs;
    float ac=__builtin_fabsf(cs),as=__builtin_fabsf(sn);
    return __builtin_fabsf(lx) < (o.w+ac*w+as*d)/2 &&
        __builtin_fabsf(lz) < (o.d+as*w+ac*d)/2 &&
        __builtin_fabsf(dx) < (w+ac*o.w+as*o.d)/2 &&
        __builtin_fabsf(dz) < (d+as*o.w+ac*o.d)/2 &&
        y + h/2 > o.y - o.h/2 && y - h/2 < o.y + o.h/2;
}

EXPORTAR int crear() {
    while (libre<MAXC && c[libre].activo) ++libre;
    if (libre==MAXC) return -1;
    const int i=libre++;
    c[i]={};c[i].visible=true;c[i].capa=1;c[i].mascara=0xffff;
    c[i].activo=true;
    sectores[i/L].sucio=true;
    if (i>=tope) tope=i+1;
    return i;
}
static void soltar(int i) {
    int ini = c[i].ini, n = c[i].n;
    if (!n) return;
    for (int t = ini; t + n < usados; t++) for (int k = 0; k < 9; k++) T[t][k] = T[t + n][k];
    for (int b = ini / 64; b + n / 64 < usados / 64; b++) for (int k = 0; k < 6; k++) B[b][k] = B[b + n / 64][k];
    usados -= n; c[i].n = 0;
    if (ini<usados) for (int j = 0; j < tope; j++) if (c[j].n && c[j].ini > ini) c[j].ini -= n;
}
EXPORTAR void quitar(int i) {
    soltar(i); c[i].activo = false;
    if (i<libre) libre=i;
    sectores[i/L].sucio=true;
    while (tope && !c[tope-1].activo) --tope;
}
// Reserva n triángulos; JavaScript escribe los vértices y llama a mallaFin
EXPORTAR float* mallaIni(int i, int n) {
    sectores[i/L].sucio=true;
    soltar(i);
    if (usados + n > MAXT) return 0;
    c[i].ini = usados; c[i].n = n; usados += n;
    return T[c[i].ini];
}
EXPORTAR void mallaFin(int i) {
    sectores[i/L].sucio=true;
    Cuerpo& o = c[i];
    float mi[3] = { 1e9f, 1e9f, 1e9f }, ma[3] = { -1e9f, -1e9f, -1e9f };
    for (int t = o.ini; t < o.ini + o.n; t++) for (int k = 0; k < 9; k++) {
        if (T[t][k] < mi[k % 3]) mi[k % 3] = T[t][k];
        if (T[t][k] > ma[k % 3]) ma[k % 3] = T[t][k];
    }
    o.x = (mi[0] + ma[0]) / 2; o.y = (mi[1] + ma[1]) / 2; o.z = (mi[2] + ma[2]) / 2;
    o.w = ma[0] - mi[0]; o.h = ma[1] - mi[1]; o.d = ma[2] - mi[2];
    for (int b = o.ini / 64; b < (o.ini + o.n) / 64; b++) {
        for (int k = 0; k < 3; k++) { B[b][k] = 1e9f; B[b][k + 3] = -1e9f; }
        for (int t = b * 64; t < b * 64 + 64; t++) for (int k = 0; k < 9; k++) {
            if (T[t][k] < B[b][k % 3]) B[b][k % 3] = T[t][k];
            if (T[t][k] > B[b][k % 3 + 3]) B[b][k % 3 + 3] = T[t][k];
        }
    }
}
EXPORTAR void capsula(float radio, float alto, float escalon) {
    conCaja=false; R=fondoR=radio; ALTO=alto; ESCALON=escalon;
}
EXPORTAR void cajaPersonaje(float ancho,float alto,float fondo,float escalon) {
    conCaja=true; R=ancho/2; fondoR=fondo/2; ALTO=alto; ESCALON=escalon;
}
EXPORTAR void mostrarCuerpo(int id,int visible) {
    c[id].visible=visible!=0;
    sectores[id/L].sucio=true;
}

struct V { float x, y, z; };
static V operator-(V a, V b) { return { a.x - b.x, a.y - b.y, a.z - b.z }; }
static V operator+(V a, V b) { return { a.x + b.x, a.y + b.y, a.z + b.z }; }
static V operator*(V a, float s) { return { a.x * s, a.y * s, a.z * s }; }
static float dot(V a, V b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static V cruz(V a, V b) { return { a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x }; }
static float menor(float a, float b) { return a < b ? a : b; }

// Punto del triángulo más cercano a p (Ericson)
static V cercano(V p, V a, V b, V c3) {
    V ab = b - a, ac = c3 - a, ap = p - a;
    float d1 = dot(ab, ap), d2 = dot(ac, ap);
    if (d1 <= 0 && d2 <= 0) return a;
    V bp = p - b; float d3 = dot(ab, bp), d4 = dot(ac, bp);
    if (d3 >= 0 && d4 <= d3) return b;
    float vc = d1 * d4 - d3 * d2;
    if (vc <= 0 && d1 >= 0 && d3 <= 0) return a + ab * (d1 / (d1 - d3));
    V cp = p - c3; float d5 = dot(ab, cp), d6 = dot(ac, cp);
    if (d6 >= 0 && d5 <= d6) return c3;
    float vb = d5 * d2 - d1 * d6;
    if (vb <= 0 && d2 >= 0 && d6 <= 0) return a + ac * (d2 / (d2 - d6));
    float va = d3 * d6 - d5 * d4;
    if (va <= 0 && d4 - d3 >= 0 && d5 - d6 >= 0) return b + (c3 - b) * ((d4 - d3) / ((d4 - d3) + (d5 - d6)));
    float s = 1 / (va + vb + vc);
    return a + ab * (vb * s) + ac * (vc * s);
}

// Recorre los triángulos sólidos de las mallas que tocan la caja dada
template <class F> static void cadaTri(V mi, V ma, F f) {
    for (int j = 0; j < tope; j++) {
        if (!(j%L)) {
            const auto& s=sectores[j/L];
            if (!s.mallas || (!s.movil && (mi.x>s.x1 || ma.x<s.x0 || mi.z>s.z1 || ma.z<s.z0 ||
                mi.y>s.y1 || ma.y<s.y0))) {j+=L-1;continue;}
        }
        const Cuerpo& o = c[j];
        if (!o.activo || !o.visible || !o.solido || o.trigger || !o.n || !capasChoque(o)) continue;
        if (mi.x > o.x + o.w/2 || ma.x < o.x - o.w/2 || mi.y > o.y + o.h/2 || ma.y < o.y - o.h/2 || mi.z > o.z + o.d/2 || ma.z < o.z - o.d/2) continue;
        for (int t = o.ini; t < o.ini + o.n; t++) {
            if (!(t & 63)) {
                const float* k = B[t / 64];
                if (k[0] > ma.x || k[3] < mi.x || k[1] > ma.y || k[4] < mi.y || k[2] > ma.z || k[5] < mi.z) { t += 63; continue; }
            }
            float* q = T[t];
            if (menor(q[0], menor(q[3], q[6])) > ma.x || mayor(q[0], mayor(q[3], q[6])) < mi.x ||
                menor(q[2], menor(q[5], q[8])) > ma.z || mayor(q[2], mayor(q[5], q[8])) < mi.z ||
                menor(q[1], menor(q[4], q[7])) > ma.y || mayor(q[1], mayor(q[4], q[7])) < mi.y) continue;
            V a = { q[0], q[1], q[2] }, b = { q[3], q[4], q[5] }, d = { q[6], q[7], q[8] };
            V n = cruz(b - a, d - a);
            float l = __builtin_sqrtf(dot(n, n));
            if (l > 1e-9f) f(a, b, d, n * (1 / l));
        }
    }
}

// Altura de la superficie pisable más alta bajo (x, z) entre y0 e y1
static float alturaEn(float x, float z, float y0, float y1) {
    float mejor = -1e9f;
    cadaTri({ x, y0, z }, { x, y1, z }, [&](V a, V b, V d, V n) {
        if (n.y < 0.6f && n.y > -0.6f) return;
        float den = (b.z - d.z) * (a.x - d.x) + (d.x - b.x) * (a.z - d.z);
        if (den > -1e-9f && den < 1e-9f) return;
        float u = ((b.z - d.z) * (x - d.x) + (d.x - b.x) * (z - d.z)) / den;
        float v = ((d.z - a.z) * (x - d.x) + (a.x - d.x) * (z - d.z)) / den;
        if (u < -1e-4f || v < -1e-4f || u + v > 1.0001f) return;
        float y = u * a.y + v * b.y + (1 - u - v) * d.y;
        if (y >= y0 && y <= y1 && y > mejor) mejor = y;
    });
    return mejor;
}

// Probar el triángulo contra los ejes de la caja, su normal y los
// productos cruzados de aristas. Resolver sólo en el plano horizontal.
static void paredesCaja() {
    float base=menor(ESCALON,ALTO*.45f), h=(ALTO-base)/2;
    V mitad={R,h,fondoR};
    for(int pass=0;pass<2;pass++){
        V centro={px,py+base+h,pz};
        cadaTri(centro-mitad,centro+mitad,[&](V a,V b,V d,V n){
            if(__builtin_fabsf(n.y)>=.6f)return;
            V p={px,centro.y,pz};
            a=a-p;b=b-p;d=d-p;
            float mejor=1e30f;
            V ajuste={};
            auto prueba=[&](V e){
                float len2=dot(e,e);
                if(len2<1e-12f)return true;
                float r=R*__builtin_fabsf(e.x)+h*__builtin_fabsf(e.y)+fondoR*__builtin_fabsf(e.z);
                float x=dot(a,e),y=dot(b,e),z=dot(d,e);
                float izq=menor(x,menor(y,z))-r,der=mayor(x,mayor(y,z))+r;
                if(izq>=0||der<=0)return false;
                float horiz=e.x*e.x+e.z*e.z;
                if(horiz>len2*1e-6f){
                    float paso=-izq<der?izq:der;
                    if(paso*paso<mejor*horiz){mejor=paso*paso/horiz;ajuste=e*(paso/horiz);}
                }
                return true;
            };
            if(!prueba(n))return;
            V ejes[]={{1,0,0},{0,1,0},{0,0,1}};
            for(V eje:ejes)if(!prueba(eje)||!prueba(cruz(eje,b-a))||
                !prueba(cruz(eje,d-b))||!prueba(cruz(eje,a-d)))return;
            px+=ajuste.x;pz+=ajuste.z;
        });
    }
}
// Saca la cápsula de las paredes (lo pisable se resuelve con alturaEn)
static void paredes() {
    if(conCaja){paredesCaja();return;}
    float bajo = ESCALON + R, alto = mayor(bajo, ALTO - R);
    for (int vuelta = 0; vuelta < 2; vuelta++)
        for (int e = 0; e < 4; e++) {
            float cy = bajo + (alto - bajo) * e / 3;
            cadaTri({ px - R, py + cy - R, pz - R }, { px + R, py + cy + R, pz + R }, [&](V a, V b, V d, V n) {
                if (n.y > 0.6f || n.y < -0.6f) return;
                V centro = { px, py + cy, pz }, v = centro - cercano(centro, a, b, d);
                float dist2 = dot(v, v), h = __builtin_sqrtf(v.x * v.x + v.z * v.z);
                if (dist2 >= R * R || h < 1e-5f) return;
                float falta = __builtin_sqrtf(R * R - v.y * v.y) - h;
                px += v.x / h * falta; pz += v.z / h * falta;
            });
        }
}

// Empuja una caja dinámica fuera de los triángulos
static void cajaContraMallas(Cuerpo& a, float dt) {
    V mitad = { a.w/2, a.h/2, a.d/2 };
    cadaTri(V{ a.x, a.y, a.z } - mitad, V{ a.x, a.y, a.z } + mitad, [&](V p, V q, V r, V n) {
        V centro = { a.x, a.y, a.z }, k = cercano(centro, p, q, r), v = k - centro;
        if (__builtin_fabsf(v.x) >= mitad.x || __builtin_fabsf(v.y) >= mitad.y || __builtin_fabsf(v.z) >= mitad.z) return;
        float dist = dot(centro - p, n);
        if (dist < 0) { n = n * -1; dist = -dist; }
        float radio = __builtin_fabsf(n.x) * mitad.x + __builtin_fabsf(n.y) * mitad.y + __builtin_fabsf(n.z) * mitad.z;
        if (dist >= radio) return;
        a.x += n.x * (radio - dist); a.y += n.y * (radio - dist); a.z += n.z * (radio - dist);
        float vn = a.vx * n.x + a.vy * n.y + a.vz * n.z;
        if (vn >= 0) return;
        float k2 = vn * (vn < -1 ? 1 + a.rebote : 1);
        a.vx -= n.x * k2; a.vy -= n.y * k2; a.vz -= n.z * k2;
        if (n.y > 0.7f) { float f = mayor(0, 1 - a.friccion * dt); a.vx *= f; a.vz *= f; }
    });
}
EXPORTAR void config(int i, float x, float y, float z, float w, float h, float d,
                     int dinamico, int solido, float gravedad, float rebote,
                     float friccion, float masa) {
    sectores[i/L].sucio=true;
    soltar(i);
    auto old = c[i];
    c[i] = { x + old.ox, y + old.oy, z + old.oz, w, h, d, old.vx0, old.vy0, old.vz0,
             gravedad, rebote, friccion, masa,
             true, dinamico != 0, solido != 0, old.trigger, old.visible, old.capa, old.mascara,
             old.vx0, old.vy0, old.vz0, old.ox, old.oy, old.oz, old.rx, old.ry, old.rz, old.forma };
}
EXPORTAR void mundo(float g, float salto) { G = g; SALTO = salto; }
EXPORTAR void cuerpoOpciones(int i, int capa, int mascara, int trigger, int visible,
                             float ox, float oy, float oz, float rx, float ry, float rz, int forma) {
    auto& o = c[i];
    o.x -= o.ox; o.y -= o.oy; o.z -= o.oz;
    o.ox = ox; o.oy = oy; o.oz = oz;
    o.rx = rx; o.ry = ry; o.rz = rz;
    o.forma = forma;
    o.x += ox; o.y += oy; o.z += oz;
    o.capa = capa ? capa : 1;
    o.mascara = mascara ? mascara : 0xffff;
    o.trigger = trigger != 0;
    o.visible = visible != 0;
    sectores[i/L].sucio = true;
}
EXPORTAR void personajeCapas(int capa, int mascara) {
    capaPersonaje = capa ? capa : 1;
    mascaraPersonaje = mascara ? mascara : 0xffff;
}
EXPORTAR void activarCuerpo(int i, int activo) {
    bool on = activo != 0;
    if (c[i].activo == on) return;
    if (on) c[i].activo = true;
    else { soltar(i); c[i].activo = false; if (i < libre) libre = i; }
    sectores[i/L].sucio = true;
}
EXPORTAR void lanzar(int i, float x, float y, float z);

// Mueve un cuerpo en un eje (0=x, 1=y, 2=z) y resuelve los choques
static void mover(int i, int eje, float dt) {
    Cuerpo& a = c[i];
    float* pos[] = { &a.x, &a.y, &a.z };
    float* vel[] = { &a.vx, &a.vy, &a.vz };
    float v = *vel[eje];
    if (v == 0) return;
    *pos[eje] += v * dt;
    bool choca = false;
    for (int j = 0; a.solido && j < tope; j++) {
        if (!(j%L) && descartar(j,a.x,a.y,a.z,a.w,a.h,a.d)) { j+=L-1; continue; }
        if (j == i || !a.visible || a.trigger || !(c[j].capa & a.mascara) || !(a.capa & c[j].mascara)
           || !solapa(a.x, a.y, a.z, a.w, a.h, a.d, c[j])) continue;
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
    for (int j = 0; j < tope; j++) {
        if (!(j%L) && descartar(j,px,py+ALTO/2,pz,2*R,ALTO,2*fondoR)) { j+=L-1; continue; }
        Cuerpo& o = c[j];
        if (!solapa(px, py + ALTO/2, pz, 2*R, ALTO, 2*fondoR, o) || o.trigger) continue;
        float cima = o.y + o.h/2;
        if (suelo && !o.dinamico && cima - py <= ESCALON) { py = cima; continue; }
        float sn=__builtin_sinf(o.ry), cs=__builtin_cosf(o.ry);
        if (__builtin_fabsf(sn)>0.001f) {
            // Separate against the nearest face in collider-local space,
            // instead of pushing to the world AABB (which sealed openings).
            float lx=(px-o.x)*cs+(pz-o.z)*sn;
            float lz=-(px-o.x)*sn+(pz-o.z)*cs;
            float limX=o.w/2+R*__builtin_fabsf(cs)+fondoR*__builtin_fabsf(sn);
            float limZ=o.d/2+R*__builtin_fabsf(sn)+fondoR*__builtin_fabsf(cs);
            if(limX-__builtin_fabsf(lx)<limZ-__builtin_fabsf(lz))lx=(lx>=0?1:-1)*limX;
            else lz=(lz>=0?1:-1)*limZ;
            px=o.x+lx*cs-lz*sn;
            pz=o.z+lx*sn+lz*cs;
        } else {
            float centro = eje == 0 ? o.x : o.z, tam = eje == 0 ? o.w : o.d;
            p = centro - (v > 0 ? 1 : -1) * (tam/2 + (eje==0?R:fondoR));
        }
        if (o.dinamico) (eje == 0 ? o.vx : o.vz) = v / o.masa;  // empujar
    }
}

EXPORTAR void paso(float vx, float vz, int saltar, float dt) {
    if (dt > 0.05f) dt = 0.05f;
    for (int i=0;i<tope;i+=L) if (sectores[i/L].sucio) actualizar(i);
    for (int i = 0; i < tope; i++) {
        if (!(i%L) && !sectores[i/L].movil) { i+=L-1; continue; }
        if (!c[i].activo || !c[i].dinamico || !c[i].visible) continue;
        c[i].vy += G * c[i].gravedad * dt;
        float v = __builtin_sqrtf(c[i].vx * c[i].vx + c[i].vy * c[i].vy + c[i].vz * c[i].vz);
        int n = 1 + (int)menor(v * dt / 0.1f, 15);       // subpasos para no atravesar
        for (int k = 0; k < n; k++) {
            mover(i, 0, dt / n); mover(i, 2, dt / n); mover(i, 1, dt / n);
            if(c[i].solido&&!c[i].trigger)cajaContraMallas(c[i], dt / n);
        }
    }
    bool pisaba = suelo;
    int n = 1 + (int)((__builtin_fabsf(vx) + __builtin_fabsf(vz)) * dt / 0.1f);
    for (int k = 0; k < n; k++) { moverPersonaje(0, vx, dt / n); moverPersonaje(2, vz, dt / n); paredes(); }
    if (saltar && suelo) { pvy = SALTO; pisaba = false; }
    pvy += G * dt;
    float antes = py;
    py += pvy * dt;
    suelo = false;
    for (int j = 0; j < tope; j++) {
        if (!(j%L) && descartar(j,px,py+ALTO/2,pz,2*R,ALTO,2*fondoR)) { j+=L-1; continue; }
        if (!solapa(px, py + ALTO/2, pz, 2*R, ALTO, 2*fondoR, c[j]) || c[j].trigger) continue;
        if (pvy < 0) { py = c[j].y + c[j].h/2; suelo = true; }
        else py = c[j].y - c[j].h/2 - ALTO;
        pvy = 0;
    }
    if (pvy <= 0) {                                    // pegarse a suelos, rampas y escalones
        bool anda = pisaba && pvy > G * 0.1f;
        float y0 = anda ? py - 0.3f : py - 0.02f, y1 = antes + (anda ? ESCALON : 0.05f), g = -1e9f;
        float dx[] = { 0, 0.6f, -0.6f, 0, 0 }, dz[] = { 0, 0, 0, 0.6f, -0.6f };
        if(conCaja){
            for(int x=-1;x<=1;x++)for(int z=-1;z<=1;z++)
                g=mayor(g,alturaEn(px+x*R*.999f,pz+z*fondoR*.999f,y0,y1));
        }else for (int k = 0; k < 5; k++) g = mayor(g, alturaEn(px + dx[k] * R, pz + dz[k] * R, y0, y1));
        if (g > -1e8f) { py = g; pvy = 0; suelo = true; }
    } else {                                           // techos
        float t = alturaEn(px, pz, antes + ALTO - 0.05f, py + ALTO);
        if (t > -1e8f) { py = t - ALTO; pvy = 0; }
    }
}
EXPORTAR float posX() { return px; }
EXPORTAR float posY() { return py; }
EXPORTAR float posZ() { return pz; }
EXPORTAR float cx(int i) { return c[i].x; }
EXPORTAR float cy(int i) { return c[i].y; }
EXPORTAR float cz(int i) { return c[i].z; }
#ifndef __wasm__
// Barrido continuo de la caja de cámara. Cada eje separador acota el
// intervalo de tiempo en que se solapan las dos proyecciones.
struct Barrido {
    V origen, delta, mitad;
    float limite=1;
    void probar(V a,V b,V d,bool triangulo) {
        float entrada=0,salida=limite;
        auto eje=[&](V n){
            float r=__builtin_fabsf(n.x)*mitad.x+__builtin_fabsf(n.y)*mitad.y+__builtin_fabsf(n.z)*mitad.z;
            float x=dot(a-origen,n),y=dot(b-origen,n),z=dot(d-origen,n);
            float lo=menor(x,menor(y,z))-r,hi=mayor(x,mayor(y,z))+r;
            float v=dot(delta,n);
            if(__builtin_fabsf(v)<1e-8f)return lo<=0&&hi>=0;
            entrada=mayor(entrada,menor(lo/v,hi/v));
            salida=menor(salida,mayor(lo/v,hi/v));
            return entrada<=salida;
        };
        V e[]={b-a,d-b,a-d};
        if(!eje({1,0,0})||!eje({0,1,0})||!eje({0,0,1}))return;
        if(triangulo){
            if(!eje(cruz(e[0],e[1])))return;
            for(V v:e)if(!eje({0,v.z,-v.y})||!eje({-v.z,0,v.x})||!eje({v.y,-v.x,0}))return;
        }
        limite=entrada;
    }
};
extern "C" float barrerCamara(float x,float y,float z,float dx,float dy,float dz,
                                float w,float h,float f,int capa,int mascara,int excluir){
    Barrido s{{x,y,z},{dx,dy,dz},{w,h,f}};
    V mi{x+menor(0,dx)-w,y+menor(0,dy)-h,z+menor(0,dz)-f};
    V ma{x+mayor(0,dx)+w,y+mayor(0,dy)+h,z+mayor(0,dz)+f};
    for(int i=0;i<tope;++i){
        if(i==excluir)continue;
        const auto &o=c[i];
        if(!o.activo||!o.visible||!o.solido||o.trigger||!(capa&o.mascara)||!(mascara&o.capa))continue;
        if(!o.n){
            // Proyección conservadora de primitivas giradas en los ejes mundiales.
            float cs=__builtin_fabsf(__builtin_cosf(o.ry)),sn=__builtin_fabsf(__builtin_sinf(o.ry));
            V r{(cs*o.w+sn*o.d)/2,o.h/2,(cs*o.d+sn*o.w)/2},p{o.x,o.y,o.z};
            s.probar(p-r,p+r,p,false);
            continue;
        }
        if(mi.x>o.x+o.w/2||ma.x<o.x-o.w/2||mi.y>o.y+o.h/2||ma.y<o.y-o.h/2||mi.z>o.z+o.d/2||ma.z<o.z-o.d/2)continue;
        for(int t=o.ini;t<o.ini+o.n;++t){
            if(!(t&63)){
                const float *k=B[t/64];
                if(k[0]>ma.x||k[3]<mi.x||k[1]>ma.y||k[4]<mi.y||k[2]>ma.z||k[5]<mi.z){t+=63;continue;}
            }
            const float *q=T[t];
            s.probar({q[0],q[1],q[2]},{q[3],q[4],q[5]},{q[6],q[7],q[8]},true);
        }
    }
    return s.limite;
}
EXPORTAR void moverCuerpo(int i,float x,float y,float z) {
    auto &o=c[i];
    if(o.n){
        const float delta[]={x-o.x,y-o.y,z-o.z};
        for(int t=o.ini;t<o.ini+o.n;++t){
            for(int k=0;k<9;++k)T[t][k]+=delta[k%3];
            if(!(t&63))for(int k=0;k<6;++k)B[t/64][k]+=delta[k%3];
        }
    }
    c[i].x=x; c[i].y=y; c[i].z=z;
    sectores[i/L].sucio=true;
}
#endif
EXPORTAR int numeroCuerpos() { return tope; }
EXPORTAR void reiniciar() { px = py = pz = pvy = 0; suelo = true; }
struct CuerpoVista { float x,y,z,w,h,d,ox,oy,oz,rx,ry,rz;
                     bool activo,dinamico,solido,trigger,visible; int capa,mascara,forma; };
EXPORTAR const CuerpoVista& cuerpoVista(int i) {
    static CuerpoVista v;
    static const CuerpoVista vacio{};
    if (i < 0 || i >= MAXC) return vacio;
    const auto& o = c[i];
    v = {o.x,o.y,o.z,o.w,o.h,o.d,o.ox,o.oy,o.oz,o.rx,o.ry,o.rz,
         o.activo,o.dinamico,o.solido,o.trigger,o.visible,o.capa,o.mascara,o.forma};
    return v;
}
EXPORTAR void lanzar(int i, float x, float y, float z) { c[i].vx = x; c[i].vy = y; c[i].vz = z; c[i].vx0 = x; c[i].vy0 = y; c[i].vz0 = z; }
EXPORTAR void impulso(float v) { pvy = v; suelo = false; }
EXPORTAR void colocar(float x, float y, float z) { px = x; py = y; pz = z; pvy = 0; }
