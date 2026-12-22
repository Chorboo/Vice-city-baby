#pragma once
// Aplicación nativa de escritorio: gestor de proyectos + editor con visor 3D.
#include <gtk/gtk.h>

#include <memory>
#include <string>

#include "proyecto.h"

class VistaGL;

class Aplicacion {
public:
    Aplicacion();
    ~Aplicacion();

    void fijarRutaInicial(const std::string& ruta) { rutaInicial_ = ruta; }
    void activar(GtkApplication* app);

private:
    // --- construcción de interfaz ---
    GtkWidget* crearBarraBienvenida();
    GtkWidget* crearBarraEditor();
    GtkWidget* crearPaginaBienvenida();
    GtkWidget* crearPaginaEditor();

    // --- proyectos ---
    bool abrirProyecto(const std::string& ruta);
    void volverAProyectos();
    void actualizarRecientes();
    void mostrarEstadoBienvenida(const std::string& texto, bool esError);

    // --- editor ---
    void refrescarListaEscena();
    void refrescarInspector();
    void actualizarFilaEntidad(int indice);
    void seleccionarDesdeVisor();
    void agregarCaja();
    void duplicarSeleccionada();
    void eliminarSeleccionada();
    std::string nombreUnico(const std::string& base) const;

    void marcarModificado();
    void actualizarTitulo();
    void actualizarEstadoGuardado(const std::string& texto, bool esError);
    bool guardarActual(bool mostrarError);
    void alternarJuego();
    void actualizarBotonJugar();
    void mostrarAlerta(const std::string& titulo, const std::string& detalle);

    // --- callbacks estáticos ---
    static void cbActivar(GtkApplication* app, gpointer datos);
    static void cbCrearProyecto(GtkWidget* origen, gpointer datos);
    static void cbElegirCarpeta(GtkButton* boton, gpointer datos);
    static void cbCarpetaElegida(GObject* origen, GAsyncResult* resultado, gpointer datos);
    static void cbFilaRecienteActivada(GtkListBox* lista, GtkListBoxRow* fila, gpointer datos);
    static void cbAtras(GtkButton* boton, gpointer datos);
    static void cbGuardar(GtkButton* boton, gpointer datos);
    static void cbJugar(GtkButton* boton, gpointer datos);
    static void cbAgregarCaja(GtkButton* boton, gpointer datos);
    static void cbDuplicar(GtkButton* boton, gpointer datos);
    static void cbEliminar(GtkButton* boton, gpointer datos);
    static void cbFilaEscenaSeleccionada(GtkListBox* lista, GtkListBoxRow* fila, gpointer datos);
    static void cbNombreEntidadCambiado(GtkEditable* editable, gpointer datos);
    static void cbPropiedadCambiada(GtkSpinButton* boton, gpointer datos);
    static void cbColorCambiado(GObject* objeto, GParamSpec* pspec, gpointer datos);
    static void cbSolidoCambiado(GtkCheckButton* boton, gpointer datos);
    static gboolean cbCerrarVentana(GtkWindow* ventana, gpointer datos);

    // --- estado general ---
    GtkApplication* app_ = nullptr;
    GtkWidget* ventana_ = nullptr;
    GtkWidget* pila_ = nullptr;
    GtkWidget* paginaBienvenida_ = nullptr;
    GtkWidget* paginaEditor_ = nullptr;
    std::string rutaInicial_;

    // bienvenida
    std::string carpetaBase_;
    GtkWidget* entradaNombre_ = nullptr;
    GtkWidget* desplegablePlantilla_ = nullptr;
    GtkWidget* etiquetaCarpeta_ = nullptr;
    GtkWidget* listaRecientes_ = nullptr;
    GtkWidget* etiquetaEstadoBienvenida_ = nullptr;

    // editor
    std::unique_ptr<Proyecto> proyecto_;
    std::unique_ptr<VistaGL> vista_;
    int seleccion_ = -1;
    bool actualizando_ = false;

    GtkWidget* listaEscena_ = nullptr;
    GtkWidget* pilaInspector_ = nullptr;
    GtkWidget* entradaNombreEntidad_ = nullptr;
    GtkWidget* spinPos_[3] = {nullptr, nullptr, nullptr};
    GtkWidget* spinTam_[3] = {nullptr, nullptr, nullptr};
    GtkWidget* botonColor_ = nullptr;
    GtkWidget* casillaSolido_ = nullptr;
    GtkWidget* etiquetaTitulo_ = nullptr;
    GtkWidget* etiquetaGuardado_ = nullptr;
    GtkWidget* botonJugar_ = nullptr;
    GtkWidget* iconoJugar_ = nullptr;
    GtkWidget* etiquetaJugar_ = nullptr;
};
