#pragma once
// Visor 3D nativo sobre GtkGLArea + OpenGL, con cámara orbital, selección por
// clic y modo Jugar usando las físicas portadas a C++.
#include <gtk/gtk.h>
#include <epoxy/gl.h>

#include <functional>
#include <set>
#include <string>
#include <vector>

#include "fisicas.h"
#include "matematicas.h"

struct Proyecto;
struct Entidad;

class VistaGL {
public:
    VistaGL(Proyecto* proyecto, int* seleccion);
    ~VistaGL();
    VistaGL(const VistaGL&) = delete;
    VistaGL& operator=(const VistaGL&) = delete;

    GtkWidget* widget() const { return GTK_WIDGET(area_); }

    void establecerCallbackSeleccion(std::function<void()> cb) {
        alCambiarSeleccion_ = std::move(cb);
    }

    void fijarJugando(bool jugar);
    bool jugando() const { return jugando_; }

    // Reconstruye las cajas de colisión a partir de las entidades sólidas.
    void actualizarFisicas();
    void solicitarDibujo();
    void reiniciarCamara();

private:
    // --- callbacks GTK ---
    static void alRealizar(GtkGLArea* area, gpointer datos);
    static gboolean alDibujar(GtkGLArea* area, GdkGLContext* contexto, gpointer datos);
    static gboolean alTick(GtkWidget* widget, GdkFrameClock* reloj, gpointer datos);
    static gboolean alTeclaPresionada(GtkEventControllerKey* ctrl, guint keyval,
                                      guint keycode, GdkModifierType estado, gpointer datos);
    static void alTeclaSoltada(GtkEventControllerKey* ctrl, guint keyval,
                               guint keycode, GdkModifierType estado, gpointer datos);
    static void alSalirFoco(GtkEventControllerFocus* ctrl, gpointer datos);
    static gboolean alScroll(GtkEventControllerScroll* ctrl, double dx, double dy, gpointer datos);
    static void alArrastreInicio(GtkGestureDrag* gesto, double x, double y, gpointer datos);
    static void alArrastreActualizar(GtkGestureDrag* gesto, double ox, double oy, gpointer datos);
    static void alArrastreFin(GtkGestureDrag* gesto, double ox, double oy, gpointer datos);
    static void alClickPresionado(GtkGestureClick* gesto, int n, double x, double y, gpointer datos);
    static void alClickSoltado(GtkGestureClick* gesto, int n, double x, double y, gpointer datos);
    static void alDestruir(GtkWidget* widget, gpointer datos);

    // --- OpenGL ---
    bool initGL();
    void liberarGL();
    bool crearPrograma(const char* cuerpoVert, const char* cuerpoFrag,
                       GLuint& programa, std::string& log);
    void dibujarCubo(const Mat4& vp, const Mat4& modelo, float r, float g, float b);
    void dibujarLineas(const Mat4& vp, const Mat4& modelo, float r, float g, float b, float a,
                       GLuint vao, GLsizei vertices);

    // --- lógica ---
    void actualizarJugador(float dt);
    void reiniciarJugador();
    void calcularCamara(Vec3& ojo, Vec3& objetivo) const;
    void seleccionarConRayo(double x, double y);

    GtkWidget* area_ = nullptr;
    guint tickId_ = 0;
    Proyecto* proyecto_ = nullptr;
    int* seleccion_ = nullptr;
    std::function<void()> alCambiarSeleccion_;

    bool jugando_ = false;
    bool andando_ = false;
    bool dirty_ = true;
    bool listo_ = false;
    float ultimoTiempo_ = 0;

    // cámara orbital
    float giro_ = 0.0f;
    float inclinacion_ = 0.35f;
    float distancia_ = 7.5f;
    float distanciaEdicion_ = 7.5f;

    // entrada
    std::set<guint> teclas_;
    double arrastreX_ = 0, arrastreY_ = 0;
    bool arrastrado_ = false;

    // jugador
    Fisicas fisicas_;
    float jugX_ = 0, jugY_ = 0, jugZ_ = 0;
    float jugYaw_ = 0;
    float pasoAnim_ = 0;

    // recursos GL
    GLuint progSolido_ = 0, progLineas_ = 0;
    GLuint vaoCubo_ = 0, vboCubo_ = 0, eboCubo_ = 0;
    GLuint vaoAristas_ = 0, vboAristas_ = 0;
    GLuint vaoRejilla_ = 0, vboRejilla_ = 0;
    GLsizei numVerticesRejilla_ = 0;
    GLint uSolVP_ = -1, uSolModelo_ = -1, uSolColor_ = -1, uSolLuz_ = -1;
    GLint uLinVP_ = -1, uLinModelo_ = -1, uLinColor_ = -1;
};
