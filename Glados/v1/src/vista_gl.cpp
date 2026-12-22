#include "vista_gl.h"

#include "proyecto.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace {

const char* SHADER_SOLIDO_VERT = R"GLSL(
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNormal;
uniform mat4 uVP;
uniform mat4 uModelo;
out vec3 vNormal;
out vec3 vMundo;
void main() {
    vec4 mundo = uModelo * vec4(aPos, 1.0);
    vMundo = mundo.xyz;
    vNormal = mat3(uModelo) * aNormal;
    gl_Position = uVP * mundo;
}
)GLSL";

const char* SHADER_SOLIDO_FRAG = R"GLSL(
in vec3 vNormal;
in vec3 vMundo;
uniform vec3 uColor;
uniform vec3 uLuz;
out vec4 fragColor;
void main() {
    vec3 n = normalize(vNormal);
    float dif = max(dot(n, normalize(uLuz)), 0.0);
    float luz = 0.52 + 0.58 * dif;
    fragColor = vec4(uColor * luz, 1.0);
}
)GLSL";

const char* SHADER_LINEAS_VERT = R"GLSL(
layout(location = 0) in vec3 aPos;
uniform mat4 uVP;
uniform mat4 uModelo;
void main() {
    gl_Position = uVP * (uModelo * vec4(aPos, 1.0));
}
)GLSL";

const char* SHADER_LINEAS_FRAG = R"GLSL(
uniform vec4 uColor;
out vec4 fragColor;
void main() {
    fragColor = uColor;
}
)GLSL";

struct VerticeCubo {
    float px, py, pz;
    float nx, ny, nz;
};

const float RADIO_JUGADOR = Fisicas::RADIO;
const float ALTO_JUGADOR = Fisicas::ALTO;
const float FOV = 75.0f * 3.14159265358979323846f / 180.0f;
const Vec3 LUZ_DIR = {0.42f, 0.80f, 0.43f};

} // namespace

VistaGL::VistaGL(Proyecto* proyecto, int* seleccion)
    : proyecto_(proyecto), seleccion_(seleccion) {
    area_ = GTK_WIDGET(gtk_gl_area_new());
    g_object_set_data(G_OBJECT(area_), "vista-gl", this);

    gtk_widget_set_hexpand(area_, TRUE);
    gtk_widget_set_vexpand(area_, TRUE);
    gtk_widget_set_focusable(area_, TRUE);
    gtk_gl_area_set_has_depth_buffer(GTK_GL_AREA(area_), TRUE);
    gtk_gl_area_set_required_version(GTK_GL_AREA(area_), 3, 3);

    g_signal_connect(area_, "realize", G_CALLBACK(alRealizar), this);
    g_signal_connect(area_, "render", G_CALLBACK(alDibujar), this);
    g_signal_connect(area_, "destroy", G_CALLBACK(alDestruir), this);

    // Teclado
    GtkEventController* teclado = gtk_event_controller_key_new();
    g_signal_connect(teclado, "key-pressed", G_CALLBACK(alTeclaPresionada), this);
    g_signal_connect(teclado, "key-released", G_CALLBACK(alTeclaSoltada), this);
    gtk_widget_add_controller(area_, teclado);

    GtkEventController* foco = gtk_event_controller_focus_new();
    g_signal_connect(foco, "leave", G_CALLBACK(alSalirFoco), this);
    gtk_widget_add_controller(area_, foco);

    // Rueda del ratón: zoom
    GtkEventController* scroll =
        gtk_event_controller_scroll_new(GTK_EVENT_CONTROLLER_SCROLL_VERTICAL);
    g_signal_connect(scroll, "scroll", G_CALLBACK(alScroll), this);
    gtk_widget_add_controller(area_, scroll);

    // Arrastrar: orbitar cámara. Clic: seleccionar entidad.
    GtkGesture* arrastre = gtk_gesture_drag_new();
    gtk_gesture_single_set_button(GTK_GESTURE_SINGLE(arrastre), GDK_BUTTON_PRIMARY);
    g_signal_connect(arrastre, "drag-begin", G_CALLBACK(alArrastreInicio), this);
    g_signal_connect(arrastre, "drag-update", G_CALLBACK(alArrastreActualizar), this);
    g_signal_connect(arrastre, "drag-end", G_CALLBACK(alArrastreFin), this);
    gtk_widget_add_controller(area_, GTK_EVENT_CONTROLLER(arrastre));

    GtkGesture* clic = gtk_gesture_click_new();
    gtk_gesture_single_set_button(GTK_GESTURE_SINGLE(clic), GDK_BUTTON_PRIMARY);
    g_signal_connect(clic, "pressed", G_CALLBACK(alClickPresionado), this);
    g_signal_connect(clic, "released", G_CALLBACK(alClickSoltado), this);
    gtk_widget_add_controller(area_, GTK_EVENT_CONTROLLER(clic));

    // Compiten en el mismo grupo: si hay arrastre, el clic se cancela.
    gtk_gesture_group(arrastre, clic);

    gtk_widget_set_cursor_from_name(area_, "grab");

    tickId_ = gtk_widget_add_tick_callback(area_, alTick, this, nullptr);

    reiniciarJugador();
    actualizarFisicas();
}

VistaGL::~VistaGL() {
    if (area_) {
        if (tickId_) {
            gtk_widget_remove_tick_callback(area_, tickId_);
            tickId_ = 0;
        }
        liberarGL();
        g_object_set_data(G_OBJECT(area_), "vista-gl", nullptr);
    }
}

void VistaGL::alDestruir(GtkWidget*, gpointer datos) {
    auto* v = static_cast<VistaGL*>(datos);
    v->area_ = nullptr;
    v->tickId_ = 0;
    v->listo_ = false;
}

void VistaGL::alRealizar(GtkGLArea* area, gpointer) {
    if (GError* error = gtk_gl_area_get_error(area)) {
        g_printerr("Glados Engine: error al crear el contexto OpenGL: %s\n", error->message);
    }
}

void VistaGL::solicitarDibujo() {
    dirty_ = true;
    if (area_) gtk_gl_area_queue_render(GTK_GL_AREA(area_));
}

void VistaGL::reiniciarCamara() {
    giro_ = 0.0f;
    inclinacion_ = 0.35f;
    distancia_ = 7.5f;
    solicitarDibujo();
}

void VistaGL::reiniciarJugador() {
    float sx = proyecto_ ? proyecto_->jugadorX : 0.0f;
    float sy = proyecto_ ? proyecto_->jugadorY : 0.0f;
    float sz = proyecto_ ? proyecto_->jugadorZ : 0.0f;
    jugX_ = sx; jugY_ = sy; jugZ_ = sz;
    jugYaw_ = 0;
    pasoAnim_ = 0;
    andando_ = false;
    fisicas_.reiniciarJugador(sx, sy, sz);
}

void VistaGL::actualizarFisicas() {
    fisicas_.limpiar();
    if (!proyecto_) return;
    for (const Entidad& e : proyecto_->entidades) {
        if (!e.solido) continue;
        fisicas_.agregarCaja(e.x, e.y, e.z, e.ancho, e.alto, e.fondo);
    }
}

void VistaGL::fijarJugando(bool jugar) {
    if (jugar == jugando_) return;
    teclas_.clear();
    ultimoTiempo_ = 0;
    if (jugar) {
        actualizarFisicas();
        reiniciarJugador();
        distanciaEdicion_ = distancia_;
        distancia_ = 6.0f;
        jugando_ = true;
    } else {
        jugando_ = false;
        distancia_ = distanciaEdicion_;
        reiniciarJugador();
    }
    solicitarDibujo();
}

void VistaGL::calcularCamara(Vec3& ojo, Vec3& objetivo) const {
    if (jugando_) {
        objetivo = {jugX_, jugY_ + 1.2f, jugZ_};
    } else {
        objetivo = {(proyecto_ ? proyecto_->jugadorX : 0.0f),
                    (proyecto_ ? proyecto_->jugadorY : 0.0f) + 1.2f,
                    (proyecto_ ? proyecto_->jugadorZ : 0.0f)};
    }
    float cp = std::cos(inclinacion_);
    float sp = std::sin(inclinacion_);
    ojo = {objetivo.x + std::sin(giro_) * cp * distancia_,
           objetivo.y + sp * distancia_,
           objetivo.z + std::cos(giro_) * cp * distancia_};
}

// ---- Entrada ----

gboolean VistaGL::alTick(GtkWidget*, GdkFrameClock*, gpointer datos) {
    auto* v = static_cast<VistaGL*>(datos);
    float ahora = (float)(g_get_monotonic_time() * 1e-6);
    float dt;
    if (v->ultimoTiempo_ <= 0.0f) dt = 1.0f / 60.0f;
    else dt = std::clamp(ahora - v->ultimoTiempo_, 0.0f, 0.05f);
    v->ultimoTiempo_ = ahora;

    if (v->jugando_) {
        v->actualizarJugador(dt);
        v->dirty_ = true;
    }
    if (v->dirty_ && v->area_) {
        v->dirty_ = false;
        gtk_gl_area_queue_render(GTK_GL_AREA(v->area_));
    }
    return G_SOURCE_CONTINUE;
}

void VistaGL::actualizarJugador(float dt) {
    auto pulsada = [this](guint k) { return teclas_.count(k) > 0; };
    float avance = ((pulsada(GDK_KEY_w) || pulsada(GDK_KEY_Up)) ? 1.0f : 0.0f) -
                   ((pulsada(GDK_KEY_s) || pulsada(GDK_KEY_Down)) ? 1.0f : 0.0f);
    float lado = ((pulsada(GDK_KEY_d) || pulsada(GDK_KEY_Right)) ? 1.0f : 0.0f) -
                 ((pulsada(GDK_KEY_a) || pulsada(GDK_KEY_Left)) ? 1.0f : 0.0f);

    // Dirección relativa a la cámara
    float dirX = -std::sin(giro_) * avance + std::cos(giro_) * lado;
    float dirZ = -std::cos(giro_) * avance - std::sin(giro_) * lado;
    float longitudDir = std::sqrt(dirX * dirX + dirZ * dirZ);
    andando_ = longitudDir > 0.0001f;
    float velocidad = 0.0f;

    if (andando_) {
        bool corriendo = pulsada(GDK_KEY_Shift_L) || pulsada(GDK_KEY_Shift_R);
        velocidad = corriendo ? 7.0f : 3.5f;
        dirX /= longitudDir;
        dirZ /= longitudDir;

        // Girar suavemente hacia donde camina, por el lado corto
        float objetivoYaw = std::atan2(dirX, dirZ);
        float dif = std::atan2(std::sin(objetivoYaw - jugYaw_), std::cos(objetivoYaw - jugYaw_));
        jugYaw_ += dif * std::min(1.0f, 12.0f * dt);
        pasoAnim_ += dt * velocidad * 2.5f;
    }

    bool saltar = pulsada(GDK_KEY_space);
    fisicas_.paso(dirX * velocidad, dirZ * velocidad, saltar, dt);
    jugX_ = fisicas_.posX();
    jugY_ = fisicas_.posY();
    jugZ_ = fisicas_.posZ();
}

gboolean VistaGL::alTeclaPresionada(GtkEventControllerKey*, guint keyval, guint,
                                    GdkModifierType, gpointer datos) {
    auto* v = static_cast<VistaGL*>(datos);
    guint k = gdk_keyval_to_lower(keyval);
    v->teclas_.insert(k);
    switch (k) {
        case GDK_KEY_w: case GDK_KEY_a: case GDK_KEY_s: case GDK_KEY_d:
        case GDK_KEY_Up: case GDK_KEY_Down: case GDK_KEY_Left: case GDK_KEY_Right:
        case GDK_KEY_space: case GDK_KEY_Shift_L: case GDK_KEY_Shift_R:
            return v->jugando_ ? TRUE : FALSE;
        default:
            return FALSE;
    }
}

void VistaGL::alTeclaSoltada(GtkEventControllerKey*, guint keyval, guint,
                             GdkModifierType, gpointer datos) {
    auto* v = static_cast<VistaGL*>(datos);
    v->teclas_.erase(gdk_keyval_to_lower(keyval));
}

void VistaGL::alSalirFoco(GtkEventControllerFocus*, gpointer datos) {
    static_cast<VistaGL*>(datos)->teclas_.clear();
}

gboolean VistaGL::alScroll(GtkEventControllerScroll*, double, double dy, gpointer datos) {
    auto* v = static_cast<VistaGL*>(datos);
    v->distancia_ = std::clamp(v->distancia_ * std::exp((float)dy * 0.12f), 2.5f, 35.0f);
    v->solicitarDibujo();
    return TRUE;
}

void VistaGL::alArrastreInicio(GtkGestureDrag*, double, double, gpointer datos) {
    auto* v = static_cast<VistaGL*>(datos);
    v->arrastreX_ = 0;
    v->arrastreY_ = 0;
    v->arrastrado_ = false;
    if (v->area_) gtk_widget_set_cursor_from_name(v->area_, "grabbing");
}

void VistaGL::alArrastreActualizar(GtkGestureDrag*, double ox, double oy, gpointer datos) {
    auto* v = static_cast<VistaGL*>(datos);
    double dx = ox - v->arrastreX_;
    double dy = oy - v->arrastreY_;
    v->arrastreX_ = ox;
    v->arrastreY_ = oy;
    if (std::fabs(ox) + std::fabs(oy) > 3.0) v->arrastrado_ = true;

    v->giro_ -= (float)dx * 0.005f;
    v->inclinacion_ = std::clamp(v->inclinacion_ + (float)dy * 0.005f, 0.05f, 1.2f);
    v->solicitarDibujo();
}

void VistaGL::alArrastreFin(GtkGestureDrag*, double, double, gpointer datos) {
    auto* v = static_cast<VistaGL*>(datos);
    if (v->area_) gtk_widget_set_cursor_from_name(v->area_, "grab");
}

void VistaGL::alClickPresionado(GtkGestureClick*, int, double, double, gpointer datos) {
    auto* v = static_cast<VistaGL*>(datos);
    if (v->area_) gtk_widget_grab_focus(v->area_);
    v->arrastrado_ = false;
}

void VistaGL::alClickSoltado(GtkGestureClick*, int n, double x, double y, gpointer datos) {
    auto* v = static_cast<VistaGL*>(datos);
    if (n != 1 || v->jugando_ || v->arrastrado_) return;
    v->seleccionarConRayo(x, y);
}

void VistaGL::seleccionarConRayo(double x, double y) {
    if (!proyecto_ || !seleccion_ || !area_) return;
    int ancho = gtk_widget_get_width(area_);
    int alto = gtk_widget_get_height(area_);
    if (ancho <= 0 || alto <= 0) return;

    Vec3 ojo, objetivo;
    calcularCamara(ojo, objetivo);
    Vec3 adelante = normalizar(objetivo - ojo);
    Vec3 derecha = normalizar(cross(adelante, Vec3{0, 1, 0}));
    Vec3 arriba = cross(derecha, adelante);

    float ndcX = (2.0f * (float)x / (float)ancho - 1.0f) * ((float)ancho / (float)alto) *
                 std::tan(FOV * 0.5f);
    float ndcY = (1.0f - 2.0f * (float)y / (float)alto) * std::tan(FOV * 0.5f);
    Vec3 dir = normalizar(adelante + derecha * ndcX + arriba * ndcY);

    int mejor = -1;
    float mejorT = 1e30f;
    for (size_t i = 0; i < proyecto_->entidades.size(); i++) {
        const Entidad& e = proyecto_->entidades[i];
        float minV[3] = {e.x - e.ancho * 0.5f, e.y - e.alto * 0.5f, e.z - e.fondo * 0.5f};
        float maxV[3] = {e.x + e.ancho * 0.5f, e.y + e.alto * 0.5f, e.z + e.fondo * 0.5f};
        float origen[3] = {ojo.x, ojo.y, ojo.z};
        float d[3] = {dir.x, dir.y, dir.z};
        float tmin = 0.0f, tmax = 1e30f;
        bool impacto = true;
        for (int a = 0; a < 3; a++) {
            if (std::fabs(d[a]) < 1e-7f) {
                if (origen[a] < minV[a] || origen[a] > maxV[a]) { impacto = false; break; }
            } else {
                float t1 = (minV[a] - origen[a]) / d[a];
                float t2 = (maxV[a] - origen[a]) / d[a];
                if (t1 > t2) std::swap(t1, t2);
                tmin = std::max(tmin, t1);
                tmax = std::min(tmax, t2);
                if (tmin > tmax) { impacto = false; break; }
            }
        }
        if (!impacto || tmax < 0.0f) continue;
        float t = tmin > 0.0f ? tmin : tmax;
        if (t < mejorT) { mejorT = t; mejor = (int)i; }
    }

    if (mejor != *seleccion_) {
        *seleccion_ = mejor;
        if (alCambiarSeleccion_) alCambiarSeleccion_();
    }
}

// ---- OpenGL ----

bool VistaGL::crearPrograma(const char* cuerpoVert, const char* cuerpoFrag,
                            GLuint& programa, std::string& log) {
    auto compilar = [&log](GLenum tipo, const char* cuerpo, GLuint& shader) -> bool {
        std::string fuente;
        if (epoxy_is_desktop_gl()) {
            fuente = "#version 330 core\n";
        } else {
            fuente = "#version 300 es\nprecision highp float;\nprecision highp int;\n";
        }
        fuente += cuerpo;
        const char* ptr = fuente.c_str();
        shader = glCreateShader(tipo);
        glShaderSource(shader, 1, &ptr, nullptr);
        glCompileShader(shader);
        GLint ok = 0;
        glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
        if (!ok) {
            char buf[2048];
            glGetShaderInfoLog(shader, (GLsizei)sizeof(buf), nullptr, buf);
            log = std::string("error al compilar shader: ") + buf;
            glDeleteShader(shader);
            shader = 0;
            return false;
        }
        return true;
    };

    GLuint vs = 0, fs = 0;
    if (!compilar(GL_VERTEX_SHADER, cuerpoVert, vs)) return false;
    if (!compilar(GL_FRAGMENT_SHADER, cuerpoFrag, fs)) {
        glDeleteShader(vs);
        return false;
    }

    programa = glCreateProgram();
    glAttachShader(programa, vs);
    glAttachShader(programa, fs);
    glBindFragDataLocation(programa, 0, "fragColor");
    glLinkProgram(programa);
    glDeleteShader(vs);
    glDeleteShader(fs);

    GLint ok = 0;
    glGetProgramiv(programa, GL_LINK_STATUS, &ok);
    if (!ok) {
        char buf[2048];
        glGetProgramInfoLog(programa, (GLsizei)sizeof(buf), nullptr, buf);
        log = std::string("error al enlazar programa: ") + buf;
        glDeleteProgram(programa);
        programa = 0;
        return false;
    }
    return true;
}

bool VistaGL::initGL() {
    std::string log;
    if (!crearPrograma(SHADER_SOLIDO_VERT, SHADER_SOLIDO_FRAG, progSolido_, log)) {
        g_printerr("Glados Engine: %s\n", log.c_str());
        return false;
    }
    if (!crearPrograma(SHADER_LINEAS_VERT, SHADER_LINEAS_FRAG, progLineas_, log)) {
        g_printerr("Glados Engine: %s\n", log.c_str());
        return false;
    }

    uSolVP_ = glGetUniformLocation(progSolido_, "uVP");
    uSolModelo_ = glGetUniformLocation(progSolido_, "uModelo");
    uSolColor_ = glGetUniformLocation(progSolido_, "uColor");
    uSolLuz_ = glGetUniformLocation(progSolido_, "uLuz");
    uLinVP_ = glGetUniformLocation(progLineas_, "uVP");
    uLinModelo_ = glGetUniformLocation(progLineas_, "uModelo");
    uLinColor_ = glGetUniformLocation(progLineas_, "uColor");

    // Cubo unidad con normales por cara (caras en sentido antihorario).
    std::vector<VerticeCubo> vertices;
    std::vector<GLuint> indices;
    auto anadirCara = [&](float nx, float ny, float nz,
                          float ax, float ay, float az,
                          float bx, float by, float bz,
                          float cx, float cy, float cz,
                          float dx, float dy, float dz) {
        GLuint base = (GLuint)vertices.size();
        vertices.push_back({ax, ay, az, nx, ny, nz});
        vertices.push_back({bx, by, bz, nx, ny, nz});
        vertices.push_back({cx, cy, cz, nx, ny, nz});
        vertices.push_back({dx, dy, dz, nx, ny, nz});
        indices.insert(indices.end(), {base, base + 1, base + 2, base, base + 2, base + 3});
    };
    const float s = 0.5f;
    // +X
    anadirCara(1, 0, 0, s, -s, s, s, -s, -s, s, s, -s, s, s, s);
    // -X
    anadirCara(-1, 0, 0, -s, -s, -s, -s, -s, s, -s, s, s, -s, s, -s);
    // +Y
    anadirCara(0, 1, 0, -s, s, s, s, s, s, s, s, -s, -s, s, -s);
    // -Y
    anadirCara(0, -1, 0, -s, -s, -s, s, -s, -s, s, -s, s, -s, -s, s);
    // +Z
    anadirCara(0, 0, 1, -s, -s, s, s, -s, s, s, s, s, -s, s, s);
    // -Z
    anadirCara(0, 0, -1, s, -s, -s, -s, -s, -s, -s, s, -s, s, s, -s);

    glGenVertexArrays(1, &vaoCubo_);
    glBindVertexArray(vaoCubo_);
    glGenBuffers(1, &vboCubo_);
    glBindBuffer(GL_ARRAY_BUFFER, vboCubo_);
    glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(vertices.size() * sizeof(VerticeCubo)),
                 vertices.data(), GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(VerticeCubo), (void*)0);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(VerticeCubo),
                          (void*)(3 * sizeof(float)));
    glGenBuffers(1, &eboCubo_);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, eboCubo_);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, (GLsizeiptr)(indices.size() * sizeof(GLuint)),
                 indices.data(), GL_STATIC_DRAW);

    // Aristas del cubo unidad (12 aristas = 24 vértices) para el contorno de selección.
    std::vector<float> aristas;
    for (int eje = 0; eje < 3; eje++) {
        int a1 = (eje + 1) % 3;
        int a2 = (eje + 2) % 3;
        for (float u : {-s, s}) {
            for (float v : {-s, s}) {
                float p1[3] = {0, 0, 0}, p2[3] = {0, 0, 0};
                p1[eje] = -s; p2[eje] = s;
                p1[a1] = p2[a1] = u;
                p1[a2] = p2[a2] = v;
                aristas.insert(aristas.end(), p1, p1 + 3);
                aristas.insert(aristas.end(), p2, p2 + 3);
            }
        }
    }
    glGenVertexArrays(1, &vaoAristas_);
    glBindVertexArray(vaoAristas_);
    glGenBuffers(1, &vboAristas_);
    glBindBuffer(GL_ARRAY_BUFFER, vboAristas_);
    glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(aristas.size() * sizeof(float)),
                 aristas.data(), GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), (void*)0);

    // Rejilla del suelo (60x60, una línea por unidad).
    std::vector<float> rejilla;
    const float limite = 30.0f;
    const float yRejilla = 0.004f;
    for (int i = -30; i <= 30; i++) {
        float f = (float)i;
        rejilla.insert(rejilla.end(), {f, yRejilla, -limite, f, yRejilla, limite});
        rejilla.insert(rejilla.end(), {-limite, yRejilla, f, limite, yRejilla, f});
    }
    numVerticesRejilla_ = (GLsizei)(rejilla.size() / 3);
    glGenVertexArrays(1, &vaoRejilla_);
    glBindVertexArray(vaoRejilla_);
    glGenBuffers(1, &vboRejilla_);
    glBindBuffer(GL_ARRAY_BUFFER, vboRejilla_);
    glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(rejilla.size() * sizeof(float)),
                 rejilla.data(), GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), (void*)0);

    glBindVertexArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);

    listo_ = true;
    return true;
}

void VistaGL::liberarGL() {
    if (!listo_ || !area_) return;
    GdkGLContext* contexto = gtk_gl_area_get_context(GTK_GL_AREA(area_));
    if (contexto) {
        gtk_gl_area_make_current(GTK_GL_AREA(area_));
        if (progSolido_) glDeleteProgram(progSolido_);
        if (progLineas_) glDeleteProgram(progLineas_);
        if (vaoCubo_) glDeleteVertexArrays(1, &vaoCubo_);
        if (vboCubo_) glDeleteBuffers(1, &vboCubo_);
        if (eboCubo_) glDeleteBuffers(1, &eboCubo_);
        if (vaoAristas_) glDeleteVertexArrays(1, &vaoAristas_);
        if (vboAristas_) glDeleteBuffers(1, &vboAristas_);
        if (vaoRejilla_) glDeleteVertexArrays(1, &vaoRejilla_);
        if (vboRejilla_) glDeleteBuffers(1, &vboRejilla_);
    }
    progSolido_ = progLineas_ = 0;
    vaoCubo_ = vboCubo_ = eboCubo_ = 0;
    vaoAristas_ = vboAristas_ = 0;
    vaoRejilla_ = vboRejilla_ = 0;
    listo_ = false;
}

void VistaGL::dibujarCubo(const Mat4& vp, const Mat4& modelo, float r, float g, float b) {
    glUniformMatrix4fv(uSolModelo_, 1, GL_FALSE, modelo.m);
    glUniform3f(uSolColor_, r, g, b);
    glDrawElements(GL_TRIANGLES, 36, GL_UNSIGNED_INT, nullptr);
    (void)vp;
}

void VistaGL::dibujarLineas(const Mat4&, const Mat4& modelo, float r, float g, float b, float a,
                            GLuint vao, GLsizei vertices) {
    glUniformMatrix4fv(uLinModelo_, 1, GL_FALSE, modelo.m);
    glUniform4f(uLinColor_, r, g, b, a);
    glBindVertexArray(vao);
    glDrawArrays(GL_LINES, 0, vertices);
}

gboolean VistaGL::alDibujar(GtkGLArea* area, GdkGLContext*, gpointer datos) {
    auto* v = static_cast<VistaGL*>(datos);

    gtk_gl_area_make_current(area);
    if (GError* error = gtk_gl_area_get_error(area)) {
        g_printerr("Glados Engine: %s\n", error->message);
        return FALSE;
    }
    if (!v->listo_ && !v->initGL()) return FALSE;

    int ancho = gtk_widget_get_width(GTK_WIDGET(area));
    int alto = gtk_widget_get_height(GTK_WIDGET(area));
    if (ancho <= 0 || alto <= 0) return TRUE;
    int factorEscala = gtk_widget_get_scale_factor(GTK_WIDGET(area));
    glViewport(0, 0, ancho * factorEscala, alto * factorEscala);

    glClearColor(0.125f, 0.125f, 0.188f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LESS);
    glEnable(GL_CULL_FACE);
    glCullFace(GL_BACK);
    glFrontFace(GL_CCW);
    glDisable(GL_BLEND);

    Vec3 ojo, objetivo;
    v->calcularCamara(ojo, objetivo);
    Mat4 proyeccion = perspectiva(FOV, (float)ancho / (float)alto, 0.1f, 250.0f);
    Mat4 vista = mirarA(ojo, objetivo, Vec3{0, 1, 0});
    Mat4 vp = multiplicar(proyeccion, vista);

    // --- geometría sólida ---
    glUseProgram(v->progSolido_);
    glUniformMatrix4fv(v->uSolVP_, 1, GL_FALSE, vp.m);
    glUniform3f(v->uSolLuz_, LUZ_DIR.x, LUZ_DIR.y, LUZ_DIR.z);
    glBindVertexArray(v->vaoCubo_);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, v->eboCubo_);

    // Suelo (la colisión con y <= 0 es implícita en las físicas)
    v->dibujarCubo(vp, multiplicar(traslacion(0, -0.05f, 0), escala(60, 0.1f, 60)),
                   0.227f, 0.420f, 0.271f);

    // Entidades
    if (v->proyecto_) {
        for (const Entidad& e : v->proyecto_->entidades) {
            Mat4 modelo = multiplicar(traslacion(e.x, e.y, e.z), escala(e.ancho, e.alto, e.fondo));
            v->dibujarCubo(vp, modelo, e.r, e.g, e.b);
        }
    }

    // Personaje (mismas proporciones que el demo original)
    float jx, jy, jz, yaw, balanceo = 0.0f;
    if (v->jugando_) {
        jx = v->jugX_; jy = v->jugY_; jz = v->jugZ_; yaw = v->jugYaw_;
        balanceo = v->andando_ ? std::sin(v->pasoAnim_) * 0.7f : 0.0f;
    } else {
        jx = v->proyecto_ ? v->proyecto_->jugadorX : 0.0f;
        jy = v->proyecto_ ? v->proyecto_->jugadorY : 0.0f;
        jz = v->proyecto_ ? v->proyecto_->jugadorZ : 0.0f;
        yaw = 0.0f;
    }
    Mat4 base = multiplicar(traslacion(jx, jy, jz), rotacionY(yaw));
    auto pieza = [&](float lx, float ly, float lz, float w, float h, float d,
                     float r, float g, float b) {
        Mat4 m = multiplicar(base, multiplicar(traslacion(lx, ly, lz), escala(w, h, d)));
        v->dibujarCubo(vp, m, r, g, b);
    };
    auto extremidad = [&](float pivX, float pivY, float angulo, float r, float g, float b) {
        Mat4 m = multiplicar(base, traslacion(pivX, pivY, 0));
        m = multiplicar(m, rotacionX(angulo));
        m = multiplicar(m, traslacion(0, -0.375f, 0));
        m = multiplicar(m, escala(0.22f, 0.75f, 0.25f));
        v->dibujarCubo(vp, m, r, g, b);
    };
    pieza(0, 1.15f, 0, 0.70f, 0.80f, 0.40f, 0.200f, 0.400f, 0.867f);   // torso
    pieza(0, 1.80f, 0, 0.45f, 0.45f, 0.45f, 0.945f, 0.761f, 0.490f);   // cabeza
    pieza(0, 1.78f, 0.27f, 0.10f, 0.10f, 0.10f, 0.788f, 0.549f, 0.353f); // nariz
    extremidad(-0.18f, 0.75f, balanceo, 0.133f, 0.133f, 0.200f);        // pierna izq
    extremidad(0.18f, 0.75f, -balanceo, 0.133f, 0.133f, 0.200f);        // pierna der
    extremidad(-0.47f, 1.50f, -balanceo, 0.945f, 0.761f, 0.490f);       // brazo izq
    extremidad(0.47f, 1.50f, balanceo, 0.945f, 0.761f, 0.490f);         // brazo der

    // --- líneas: rejilla, contorno de selección ---
    glUseProgram(v->progLineas_);
    glUniformMatrix4fv(v->uLinVP_, 1, GL_FALSE, vp.m);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    Mat4 identidad;
    v->dibujarLineas(vp, identidad, 0.42f, 0.42f, 0.48f, 0.55f, v->vaoRejilla_,
                     v->numVerticesRejilla_);

    if (v->proyecto_ && v->seleccion_ && *v->seleccion_ >= 0 &&
        *v->seleccion_ < (int)v->proyecto_->entidades.size()) {
        const Entidad& e = v->proyecto_->entidades[*v->seleccion_];
        glDisable(GL_DEPTH_TEST);
        Mat4 modelo = multiplicar(
            traslacion(e.x, e.y, e.z),
            escala(e.ancho * 1.012f + 0.008f, e.alto * 1.012f + 0.008f, e.fondo * 1.012f + 0.008f));
        v->dibujarLineas(vp, modelo, 1.0f, 0.82f, 0.20f, 0.95f, v->vaoAristas_, 24);
        glEnable(GL_DEPTH_TEST);
    }

    glDisable(GL_BLEND);
    glBindVertexArray(0);
    return TRUE;
}
