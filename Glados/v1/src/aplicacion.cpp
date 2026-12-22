#include "aplicacion.h"

#include "vista_gl.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace {

struct Muestra {
    float r, g, b;
};

void dibujarMuestra(GtkDrawingArea*, cairo_t* cr, int ancho, int alto, gpointer datos) {
    auto* m = static_cast<Muestra*>(datos);
    double w = std::max(1, ancho - 2);
    double h = std::max(1, alto - 2);
    cairo_set_source_rgb(cr, m->r, m->g, m->b);
    cairo_rectangle(cr, 1, 1, w, h);
    cairo_fill_preserve(cr);
    cairo_set_source_rgba(cr, 1, 1, 1, 0.35);
    cairo_set_line_width(cr, 1.0);
    cairo_stroke(cr);
}

std::string formatear(float v) {
    char buf[32];
    g_snprintf(buf, sizeof(buf), "%.1f", v);
    return buf;
}

std::string detalleEntidad(const Entidad& e) {
    return std::string(e.solido ? "sólida" : "decorativa") + " · " +
           formatear(e.ancho) + " × " + formatear(e.alto) + " × " + formatear(e.fondo);
}

void apilarEtiqueta(GtkWidget* contenedor, const char* texto, const char* css,
                    float xalign = 0.0f) {
    GtkWidget* etiqueta = gtk_label_new(texto);
    gtk_widget_set_halign(etiqueta, xalign < 0.5f ? GTK_ALIGN_START : GTK_ALIGN_CENTER);
    if (css) gtk_widget_add_css_class(etiqueta, css);
    gtk_box_append(GTK_BOX(contenedor), etiqueta);
}

GtkWidget* crearBotonIconoTexto(const char* icono, const char* texto, GtkWidget** iconoSalida,
                                GtkWidget** textoSalida) {
    GtkWidget* boton = gtk_button_new();
    GtkWidget* caja = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    GtkWidget* imagen = gtk_image_new_from_icon_name(icono);
    GtkWidget* etiqueta = gtk_label_new(texto);
    gtk_box_append(GTK_BOX(caja), imagen);
    gtk_box_append(GTK_BOX(caja), etiqueta);
    gtk_button_set_child(GTK_BUTTON(boton), caja);
    if (iconoSalida) *iconoSalida = imagen;
    if (textoSalida) *textoSalida = etiqueta;
    return boton;
}

} // namespace

Aplicacion::Aplicacion() {
    gchar* base = g_build_filename(g_get_home_dir(), "GladosProjects", nullptr);
    carpetaBase_ = base;
    g_free(base);
}

Aplicacion::~Aplicacion() {
    vista_.reset();
}

// ---------------------------------------------------------------------------
// Activación y estilos
// ---------------------------------------------------------------------------

void Aplicacion::cbActivar(GtkApplication* app, gpointer datos) {
    static_cast<Aplicacion*>(datos)->activar(app);
}

void Aplicacion::activar(GtkApplication* app) {
    app_ = app;
    if (ventana_) {
        gtk_window_present(GTK_WINDOW(ventana_));
        return;
    }

#if GTK_CHECK_VERSION(4, 20, 0)
    g_object_set(gtk_settings_get_default(), "gtk-interface-color-scheme",
                 GTK_INTERFACE_COLOR_SCHEME_DARK, nullptr);
#else
    g_object_set(gtk_settings_get_default(), "gtk-application-prefer-dark-theme", TRUE, nullptr);
#endif

    const char* css = R"CSS(
window.glados { background-color: #1b1b23; }
.bienvenida { padding: 28px 40px; }
.titulo-grande { font-size: 30px; font-weight: bold; }
.subtitulo { opacity: 0.72; font-size: 13px; }
.tarjeta { background-color: rgba(255, 255, 255, 0.06); border-radius: 12px; padding: 18px; }
.titulo-panel { font-weight: bold; font-size: 13px; opacity: 0.85; }
.pista { background-color: rgba(0, 0, 0, 0.62); color: white; padding: 8px 12px; border-radius: 8px; font-size: 12px; }
.panel-lateral { background-color: rgba(255, 255, 255, 0.045); padding: 12px; }
.negrita { font-weight: bold; }
.tenue { opacity: 0.65; font-size: 12px; }
.error { color: #ff6b6f; }
.fila { padding: 6px 8px; }
)CSS";
    GtkCssProvider* proveedor = gtk_css_provider_new();
    gtk_css_provider_load_from_string(proveedor, css);
    gtk_style_context_add_provider_for_display(gdk_display_get_default(),
                                               GTK_STYLE_PROVIDER(proveedor),
                                               GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
    g_object_unref(proveedor);

    ventana_ = gtk_application_window_new(app);
    gtk_widget_add_css_class(ventana_, "glados");
    gtk_window_set_title(GTK_WINDOW(ventana_), "Glados Engine");
    gtk_window_set_default_size(GTK_WINDOW(ventana_), 1280, 800);
    g_signal_connect(ventana_, "close-request", G_CALLBACK(cbCerrarVentana), this);

    pila_ = gtk_stack_new();
    gtk_stack_set_transition_type(GTK_STACK(pila_), GTK_STACK_TRANSITION_TYPE_CROSSFADE);
    gtk_stack_set_transition_duration(GTK_STACK(pila_), 150);

    paginaBienvenida_ = crearPaginaBienvenida();
    gtk_stack_add_named(GTK_STACK(pila_), paginaBienvenida_, "bienvenida");

    gtk_window_set_child(GTK_WINDOW(ventana_), pila_);
    gtk_window_set_titlebar(GTK_WINDOW(ventana_), crearBarraBienvenida());
    actualizarRecientes();

    // Si se pasó una ruta por línea de comandos, abrirla antes de mostrar la ventana.
    if (!rutaInicial_.empty()) {
        std::string ruta = rutaInicial_;
        rutaInicial_.clear();
        abrirProyecto(ruta);
    }

    gtk_window_present(GTK_WINDOW(ventana_));
}

GtkWidget* Aplicacion::crearBarraBienvenida() {
    GtkWidget* barra = gtk_header_bar_new();
    GtkWidget* titulo = gtk_label_new("Glados Engine");
    gtk_widget_add_css_class(titulo, "negrita");
    gtk_header_bar_set_title_widget(GTK_HEADER_BAR(barra), titulo);
    return barra;
}

GtkWidget* Aplicacion::crearBarraEditor() {
    GtkWidget* barra = gtk_header_bar_new();

    GtkWidget* atras = gtk_button_new_from_icon_name("go-previous-symbolic");
    gtk_widget_set_tooltip_text(atras, "Volver a proyectos (se guarda automáticamente)");
    g_signal_connect(atras, "clicked", G_CALLBACK(cbAtras), this);
    gtk_header_bar_pack_start(GTK_HEADER_BAR(barra), atras);

    etiquetaTitulo_ = gtk_label_new("Proyecto");
    gtk_widget_add_css_class(etiquetaTitulo_, "negrita");
    gtk_label_set_ellipsize(GTK_LABEL(etiquetaTitulo_), PANGO_ELLIPSIZE_END);
    gtk_label_set_max_width_chars(GTK_LABEL(etiquetaTitulo_), 36);
    gtk_header_bar_set_title_widget(GTK_HEADER_BAR(barra), etiquetaTitulo_);

    GtkWidget* guardar = gtk_button_new_with_label("Guardar");
    gtk_widget_set_tooltip_text(guardar, "Guardar el proyecto en proyecto.glad");
    g_signal_connect(guardar, "clicked", G_CALLBACK(cbGuardar), this);
    gtk_header_bar_pack_end(GTK_HEADER_BAR(barra), guardar);

    botonJugar_ = crearBotonIconoTexto("media-playback-start-symbolic", "Jugar", &iconoJugar_,
                                       &etiquetaJugar_);
    g_signal_connect(botonJugar_, "clicked", G_CALLBACK(cbJugar), this);
    gtk_header_bar_pack_end(GTK_HEADER_BAR(barra), botonJugar_);

    return barra;
}

// ---------------------------------------------------------------------------
// Página de bienvenida / gestor de proyectos
// ---------------------------------------------------------------------------

GtkWidget* Aplicacion::crearPaginaBienvenida() {
    GtkWidget* cont = gtk_box_new(GTK_ORIENTATION_VERTICAL, 14);
    gtk_widget_add_css_class(cont, "bienvenida");
    gtk_widget_set_hexpand(cont, TRUE);
    gtk_widget_set_vexpand(cont, TRUE);

    GtkWidget* titulo = gtk_label_new("Glados Engine");
    gtk_widget_add_css_class(titulo, "titulo-grande");
    gtk_widget_set_halign(titulo, GTK_ALIGN_START);
    gtk_box_append(GTK_BOX(cont), titulo);

    GtkWidget* subtitulo =
        gtk_label_new("Motor 3D nativo para crear videojuegos indie · Crea un proyecto y construye tu escena");
    gtk_widget_add_css_class(subtitulo, "subtitulo");
    gtk_widget_set_halign(subtitulo, GTK_ALIGN_START);
    gtk_box_append(GTK_BOX(cont), subtitulo);

    GtkWidget* columnas = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 24);
    gtk_box_set_homogeneous(GTK_BOX(columnas), TRUE);
    gtk_widget_set_vexpand(columnas, TRUE);
    gtk_box_append(GTK_BOX(cont), columnas);

    // --- tarjeta: nuevo proyecto ---
    GtkWidget* tarjetaNuevo = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
    gtk_widget_add_css_class(tarjetaNuevo, "tarjeta");
    gtk_widget_set_hexpand(tarjetaNuevo, TRUE);
    gtk_box_append(GTK_BOX(columnas), tarjetaNuevo);

    apilarEtiqueta(tarjetaNuevo, "NUEVO PROYECTO", "titulo-panel");

    apilarEtiqueta(tarjetaNuevo, "Nombre del proyecto", "tenue");
    entradaNombre_ = gtk_entry_new();
    gtk_entry_set_placeholder_text(GTK_ENTRY(entradaNombre_), "Mi primer juego");
    g_signal_connect(entradaNombre_, "activate", G_CALLBACK(cbCrearProyecto), this);
    gtk_box_append(GTK_BOX(tarjetaNuevo), entradaNombre_);

    apilarEtiqueta(tarjetaNuevo, "Plantilla", "tenue");
    std::vector<const char*> opciones;
    for (const Plantilla& p : plantillas()) opciones.push_back(p.nombre);
    opciones.push_back(nullptr);
    desplegablePlantilla_ = gtk_drop_down_new_from_strings(opciones.data());
    gtk_drop_down_set_selected(GTK_DROP_DOWN(desplegablePlantilla_), 0);
    gtk_box_append(GTK_BOX(tarjetaNuevo), desplegablePlantilla_);

    GtkWidget* descripcion = gtk_label_new(plantillas()[0].descripcion);
    gtk_widget_add_css_class(descripcion, "tenue");
    gtk_widget_set_halign(descripcion, GTK_ALIGN_START);
    gtk_label_set_wrap(GTK_LABEL(descripcion), TRUE);
    gtk_label_set_xalign(GTK_LABEL(descripcion), 0.0f);
    gtk_box_append(GTK_BOX(tarjetaNuevo), descripcion);
    g_signal_connect(desplegablePlantilla_, "notify::selected",
                     G_CALLBACK(+[](GObject* objeto, GParamSpec*, gpointer datos) {
                         (void)datos;
                         guint idx = gtk_drop_down_get_selected(GTK_DROP_DOWN(objeto));
                         const auto& lista = plantillas();
                         if (idx < lista.size()) {
                             GtkWidget* lbl = GTK_WIDGET(g_object_get_data(objeto, "lbl-desc"));
                             if (lbl) gtk_label_set_text(GTK_LABEL(lbl), lista[idx].descripcion);
                         }
                     }),
                     this);
    g_object_set_data(G_OBJECT(desplegablePlantilla_), "lbl-desc", descripcion);

    apilarEtiqueta(tarjetaNuevo, "Carpeta de proyectos", "tenue");
    GtkWidget* filaCarpeta = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    etiquetaCarpeta_ = gtk_label_new(carpetaBase_.c_str());
    gtk_label_set_ellipsize(GTK_LABEL(etiquetaCarpeta_), PANGO_ELLIPSIZE_MIDDLE);
    gtk_label_set_xalign(GTK_LABEL(etiquetaCarpeta_), 0.0f);
    gtk_widget_set_hexpand(etiquetaCarpeta_, TRUE);
    gtk_widget_set_tooltip_text(etiquetaCarpeta_, carpetaBase_.c_str());
    gtk_box_append(GTK_BOX(filaCarpeta), etiquetaCarpeta_);
    GtkWidget* botonCarpeta = gtk_button_new_with_label("Cambiar…");
    gtk_widget_set_tooltip_text(botonCarpeta, "Elegir otra carpeta para guardar los proyectos");
    g_signal_connect(botonCarpeta, "clicked", G_CALLBACK(cbElegirCarpeta), this);
    gtk_box_append(GTK_BOX(filaCarpeta), botonCarpeta);
    gtk_box_append(GTK_BOX(tarjetaNuevo), filaCarpeta);

    GtkWidget* botonCrear = gtk_button_new_with_label("Crear y abrir proyecto");
    gtk_widget_add_css_class(botonCrear, "suggested-action");
    gtk_widget_set_tooltip_text(botonCrear, "Crea la carpeta del proyecto, proyecto.glad y lo abre en el editor");
    g_signal_connect(botonCrear, "clicked", G_CALLBACK(cbCrearProyecto), this);
    gtk_box_append(GTK_BOX(tarjetaNuevo), botonCrear);

    etiquetaEstadoBienvenida_ = gtk_label_new("");
    gtk_widget_set_halign(etiquetaEstadoBienvenida_, GTK_ALIGN_START);
    gtk_label_set_wrap(GTK_LABEL(etiquetaEstadoBienvenida_), TRUE);
    gtk_label_set_xalign(GTK_LABEL(etiquetaEstadoBienvenida_), 0.0f);
    gtk_widget_set_visible(etiquetaEstadoBienvenida_, FALSE);
    gtk_box_append(GTK_BOX(tarjetaNuevo), etiquetaEstadoBienvenida_);

    // --- tarjeta: proyectos recientes ---
    GtkWidget* tarjetaRecientes = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
    gtk_widget_add_css_class(tarjetaRecientes, "tarjeta");
    gtk_widget_set_hexpand(tarjetaRecientes, TRUE);
    gtk_widget_set_vexpand(tarjetaRecientes, TRUE);
    gtk_box_append(GTK_BOX(columnas), tarjetaRecientes);

    apilarEtiqueta(tarjetaRecientes, "PROYECTOS RECIENTES", "titulo-panel");

    GtkWidget* scroll = gtk_scrolled_window_new();
    gtk_widget_set_vexpand(scroll, TRUE);
    gtk_widget_set_hexpand(scroll, TRUE);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scroll), GTK_POLICY_NEVER,
                                   GTK_POLICY_AUTOMATIC);
    gtk_widget_set_size_request(scroll, -1, 240);
    listaRecientes_ = gtk_list_box_new();
    gtk_list_box_set_selection_mode(GTK_LIST_BOX(listaRecientes_), GTK_SELECTION_SINGLE);
    g_signal_connect(listaRecientes_, "row-activated", G_CALLBACK(cbFilaRecienteActivada), this);
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scroll), listaRecientes_);
    gtk_box_append(GTK_BOX(tarjetaRecientes), scroll);

    apilarEtiqueta(tarjetaRecientes, "Haz clic en un proyecto de la lista para abrirlo.", "tenue");

    return cont;
}

void Aplicacion::mostrarEstadoBienvenida(const std::string& texto, bool esError) {
    if (!etiquetaEstadoBienvenida_) return;
    gtk_label_set_text(GTK_LABEL(etiquetaEstadoBienvenida_), texto.c_str());
    if (esError) gtk_widget_add_css_class(etiquetaEstadoBienvenida_, "error");
    else gtk_widget_remove_css_class(etiquetaEstadoBienvenida_, "error");
    gtk_widget_set_visible(etiquetaEstadoBienvenida_, !texto.empty());
}

void Aplicacion::actualizarRecientes() {
    if (!listaRecientes_) return;
    GtkListBoxRow* fila = nullptr;
    while ((fila = gtk_list_box_get_row_at_index(GTK_LIST_BOX(listaRecientes_), 0))) {
        gtk_list_box_remove(GTK_LIST_BOX(listaRecientes_), GTK_WIDGET(fila));
    }

    std::vector<std::string> rutas = leerRecientes();
    if (rutas.empty()) {
        GtkWidget* vacia = gtk_list_box_row_new();
        gtk_list_box_row_set_activatable(GTK_LIST_BOX_ROW(vacia), FALSE);
        gtk_list_box_row_set_selectable(GTK_LIST_BOX_ROW(vacia), FALSE);
        GtkWidget* etiqueta =
            gtk_label_new("Aún no hay proyectos.\nCrea el primero con el formulario de la izquierda.");
        gtk_widget_add_css_class(etiqueta, "tenue");
        gtk_label_set_xalign(GTK_LABEL(etiqueta), 0.0f);
        gtk_widget_set_margin_top(etiqueta, 12);
        gtk_widget_set_margin_bottom(etiqueta, 12);
        gtk_widget_set_margin_start(etiqueta, 8);
        gtk_list_box_row_set_child(GTK_LIST_BOX_ROW(vacia), etiqueta);
        gtk_list_box_append(GTK_LIST_BOX(listaRecientes_), vacia);
        return;
    }

    for (const std::string& ruta : rutas) {
        Proyecto p;
        std::string error;
        bool ok = cargarProyecto(ruta, p, error);

        GtkWidget* filaWidget = gtk_list_box_row_new();
        GtkWidget* caja = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 12);
        gtk_widget_add_css_class(caja, "fila");

        GtkWidget* textos = gtk_box_new(GTK_ORIENTATION_VERTICAL, 2);
        gtk_widget_set_hexpand(textos, TRUE);
        GtkWidget* nombre = gtk_label_new(ok ? p.nombre.c_str() : "Proyecto no disponible");
        gtk_widget_add_css_class(nombre, "negrita");
        gtk_label_set_xalign(GTK_LABEL(nombre), 0.0f);
        gtk_label_set_ellipsize(GTK_LABEL(nombre), PANGO_ELLIPSIZE_END);
        GtkWidget* rutaLbl = gtk_label_new(ruta.c_str());
        gtk_widget_add_css_class(rutaLbl, "tenue");
        gtk_label_set_xalign(GTK_LABEL(rutaLbl), 0.0f);
        gtk_label_set_ellipsize(GTK_LABEL(rutaLbl), PANGO_ELLIPSIZE_MIDDLE);
        gtk_box_append(GTK_BOX(textos), nombre);
        gtk_box_append(GTK_BOX(textos), rutaLbl);
        gtk_box_append(GTK_BOX(caja), textos);

        GtkWidget* flecha = gtk_image_new_from_icon_name("go-next-symbolic");
        gtk_widget_set_valign(flecha, GTK_ALIGN_CENTER);
        gtk_widget_set_opacity(flecha, 0.6);
        gtk_box_append(GTK_BOX(caja), flecha);

        gtk_list_box_row_set_child(GTK_LIST_BOX_ROW(filaWidget), caja);
        g_object_set_data_full(G_OBJECT(filaWidget), "ruta", g_strdup(ruta.c_str()), g_free);
        gtk_list_box_append(GTK_LIST_BOX(listaRecientes_), filaWidget);
    }
}

void Aplicacion::cbCrearProyecto(GtkWidget*, gpointer datos) {
    auto* app = static_cast<Aplicacion*>(datos);
    std::string nombre = gtk_editable_get_text(GTK_EDITABLE(app->entradaNombre_));
    guint idx = gtk_drop_down_get_selected(GTK_DROP_DOWN(app->desplegablePlantilla_));
    const auto& lista = plantillas();
    std::string id = (idx < lista.size()) ? lista[idx].id : "vacio";

    Proyecto nuevo;
    std::string error;
    if (!crearProyectoEnDisco(app->carpetaBase_, nombre, id, nuevo, error)) {
        app->mostrarEstadoBienvenida(error, true);
        return;
    }
    app->mostrarEstadoBienvenida("", false);
    gtk_editable_set_text(GTK_EDITABLE(app->entradaNombre_), "");
    app->actualizarRecientes();
    app->abrirProyecto(nuevo.rutaArchivo);
}

void Aplicacion::cbElegirCarpeta(GtkButton*, gpointer datos) {
    auto* app = static_cast<Aplicacion*>(datos);
    GtkFileDialog* dialogo = gtk_file_dialog_new();
    gtk_file_dialog_set_title(dialogo, "Elegir carpeta para los proyectos");
    GFile* inicial = g_file_new_for_path(app->carpetaBase_.c_str());
    gtk_file_dialog_set_initial_folder(dialogo, inicial);
    g_object_unref(inicial);
    gtk_file_dialog_select_folder(dialogo, GTK_WINDOW(app->ventana_), nullptr,
                                  cbCarpetaElegida, app);
}

void Aplicacion::cbCarpetaElegida(GObject* origen, GAsyncResult* resultado, gpointer datos) {
    auto* app = static_cast<Aplicacion*>(datos);
    GtkFileDialog* dialogo = GTK_FILE_DIALOG(origen);
    GError* error = nullptr;
    GFile* carpeta = gtk_file_dialog_select_folder_finish(dialogo, resultado, &error);
    if (carpeta) {
        gchar* ruta = g_file_get_path(carpeta);
        if (ruta) {
            app->carpetaBase_ = ruta;
            gtk_label_set_text(GTK_LABEL(app->etiquetaCarpeta_), ruta);
            gtk_widget_set_tooltip_text(app->etiquetaCarpeta_, ruta);
            g_free(ruta);
        }
        g_object_unref(carpeta);
    }
    if (error) g_error_free(error);
    g_object_unref(dialogo);
}

void Aplicacion::cbFilaRecienteActivada(GtkListBox*, GtkListBoxRow* fila, gpointer datos) {
    auto* app = static_cast<Aplicacion*>(datos);
    const char* ruta = static_cast<const char*>(g_object_get_data(G_OBJECT(fila), "ruta"));
    if (!ruta) return;
    if (!app->abrirProyecto(ruta)) app->actualizarRecientes();
}

// ---------------------------------------------------------------------------
// Abrir / cerrar proyectos
// ---------------------------------------------------------------------------

bool Aplicacion::abrirProyecto(const std::string& ruta) {
    Proyecto cargado;
    std::string error;
    if (!cargarProyecto(ruta, cargado, error)) {
        mostrarEstadoBienvenida(error, true);
        return false;
    }
    mostrarEstadoBienvenida("", false);

    proyecto_ = std::make_unique<Proyecto>(std::move(cargado));
    registrarReciente(proyecto_->rutaArchivo);
    seleccion_ = proyecto_->entidades.empty() ? -1 : 0;

    paginaEditor_ = crearPaginaEditor();
    gtk_stack_add_named(GTK_STACK(pila_), paginaEditor_, "editor");
    gtk_window_set_titlebar(GTK_WINDOW(ventana_), crearBarraEditor());
    actualizarBotonJugar();
    actualizarTitulo();
    actualizarEstadoGuardado("Guardado", false);
    gtk_stack_set_visible_child_name(GTK_STACK(pila_), "editor");
    return true;
}

void Aplicacion::volverAProyectos() {
    if (vista_) vista_.reset();
    if (paginaEditor_) {
        gtk_stack_remove(GTK_STACK(pila_), paginaEditor_);
        paginaEditor_ = nullptr;
    }
    listaEscena_ = nullptr;
    pilaInspector_ = nullptr;
    entradaNombreEntidad_ = nullptr;
    for (int i = 0; i < 3; i++) {
        spinPos_[i] = nullptr;
        spinTam_[i] = nullptr;
    }
    botonColor_ = nullptr;
    casillaSolido_ = nullptr;
    etiquetaTitulo_ = nullptr;
    etiquetaGuardado_ = nullptr;
    botonJugar_ = nullptr;
    iconoJugar_ = nullptr;
    etiquetaJugar_ = nullptr;

    proyecto_.reset();
    seleccion_ = -1;
    actualizando_ = false;

    gtk_window_set_titlebar(GTK_WINDOW(ventana_), crearBarraBienvenida());
    gtk_window_set_title(GTK_WINDOW(ventana_), "Glados Engine");
    gtk_stack_set_visible_child_name(GTK_STACK(pila_), "bienvenida");
    actualizarRecientes();
}

void Aplicacion::cbAtras(GtkButton*, gpointer datos) {
    auto* app = static_cast<Aplicacion*>(datos);
    if (app->proyecto_ && !app->guardarActual(true)) return;
    app->volverAProyectos();
}

void Aplicacion::cbGuardar(GtkButton*, gpointer datos) {
    static_cast<Aplicacion*>(datos)->guardarActual(true);
}

gboolean Aplicacion::cbCerrarVentana(GtkWindow*, gpointer datos) {
    auto* app = static_cast<Aplicacion*>(datos);
    if (app->proyecto_ && !app->guardarActual(true)) return TRUE;
    app->vista_.reset();
    return FALSE;
}

// ---------------------------------------------------------------------------
// Página del editor
// ---------------------------------------------------------------------------

GtkWidget* Aplicacion::crearPaginaEditor() {
    GtkWidget* editor = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    gtk_widget_set_hexpand(editor, TRUE);
    gtk_widget_set_hexpand_set(editor, TRUE);
    gtk_widget_set_vexpand(editor, TRUE);
    gtk_widget_set_vexpand_set(editor, TRUE);

    // ---------- panel izquierdo: escena ----------
    GtkWidget* panelIzq = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
    gtk_widget_add_css_class(panelIzq, "panel-lateral");
    gtk_widget_set_size_request(panelIzq, 250, -1);
    // Los paneles laterales no deben expandirse aunque sus hijos sí lo hagan.
    gtk_widget_set_hexpand(panelIzq, FALSE);
    gtk_widget_set_hexpand_set(panelIzq, TRUE);
    gtk_box_append(GTK_BOX(editor), panelIzq);

    apilarEtiqueta(panelIzq, "ESCENA", "titulo-panel");

    GtkWidget* botones = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    GtkWidget* botonAgregar = gtk_button_new_with_label("+ Caja");
    gtk_widget_set_hexpand(botonAgregar, TRUE);
    gtk_widget_set_tooltip_text(botonAgregar, "Añadir una caja nueva al escenario");
    g_signal_connect(botonAgregar, "clicked", G_CALLBACK(cbAgregarCaja), this);
    gtk_box_append(GTK_BOX(botones), botonAgregar);
    GtkWidget* botonDuplicar = gtk_button_new_with_label("Duplicar");
    gtk_widget_set_hexpand(botonDuplicar, TRUE);
    gtk_widget_set_tooltip_text(botonDuplicar, "Duplicar la entidad seleccionada");
    g_signal_connect(botonDuplicar, "clicked", G_CALLBACK(cbDuplicar), this);
    gtk_box_append(GTK_BOX(botones), botonDuplicar);
    gtk_box_append(GTK_BOX(panelIzq), botones);

    GtkWidget* scrollEscena = gtk_scrolled_window_new();
    gtk_widget_set_vexpand(scrollEscena, TRUE);
    gtk_widget_set_hexpand(scrollEscena, TRUE);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scrollEscena), GTK_POLICY_NEVER,
                                   GTK_POLICY_AUTOMATIC);
    listaEscena_ = gtk_list_box_new();
    gtk_list_box_set_selection_mode(GTK_LIST_BOX(listaEscena_), GTK_SELECTION_SINGLE);
    g_signal_connect(listaEscena_, "row-selected", G_CALLBACK(cbFilaEscenaSeleccionada), this);
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scrollEscena), listaEscena_);
    gtk_box_append(GTK_BOX(panelIzq), scrollEscena);

    etiquetaGuardado_ = gtk_label_new("");
    gtk_widget_add_css_class(etiquetaGuardado_, "tenue");
    gtk_label_set_xalign(GTK_LABEL(etiquetaGuardado_), 0.0f);
    gtk_label_set_wrap(GTK_LABEL(etiquetaGuardado_), TRUE);
    gtk_box_append(GTK_BOX(panelIzq), etiquetaGuardado_);

    // ---------- centro: visor 3D ----------
    GtkWidget* overlay = gtk_overlay_new();
    gtk_widget_set_hexpand(overlay, TRUE);
    gtk_widget_set_hexpand_set(overlay, TRUE);
    gtk_widget_set_vexpand(overlay, TRUE);
    gtk_widget_set_vexpand_set(overlay, TRUE);

    vista_ = std::make_unique<VistaGL>(proyecto_.get(), &seleccion_);
    vista_->establecerCallbackSeleccion([this]() { seleccionarDesdeVisor(); });
    gtk_overlay_set_child(GTK_OVERLAY(overlay), vista_->widget());

    GtkWidget* pista = gtk_label_new(
        "Arrastrar: orbitar · Rueda: zoom · Clic: seleccionar\n"
        "WASD: mover · Espacio: saltar · Shift: correr");
    gtk_label_set_justify(GTK_LABEL(pista), GTK_JUSTIFY_CENTER);
    gtk_widget_add_css_class(pista, "pista");
    gtk_widget_set_halign(pista, GTK_ALIGN_START);
    gtk_widget_set_valign(pista, GTK_ALIGN_END);
    gtk_widget_set_margin_start(pista, 12);
    gtk_widget_set_margin_bottom(pista, 12);
    gtk_widget_set_can_target(pista, FALSE);
    gtk_overlay_add_overlay(GTK_OVERLAY(overlay), pista);
    gtk_box_append(GTK_BOX(editor), overlay);

    // ---------- panel derecho: inspector ----------
    GtkWidget* panelDer = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
    gtk_widget_add_css_class(panelDer, "panel-lateral");
    gtk_widget_set_size_request(panelDer, 300, -1);
    gtk_widget_set_hexpand(panelDer, FALSE);
    gtk_widget_set_hexpand_set(panelDer, TRUE);
    gtk_box_append(GTK_BOX(editor), panelDer);

    apilarEtiqueta(panelDer, "PROPIEDADES", "titulo-panel");

    pilaInspector_ = gtk_stack_new();
    gtk_widget_set_vexpand(pilaInspector_, TRUE);
    gtk_widget_set_hexpand(pilaInspector_, TRUE);
    gtk_box_append(GTK_BOX(panelDer), pilaInspector_);

    // página vacía
    GtkWidget* vacio = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
    gtk_widget_set_valign(vacio, GTK_ALIGN_START);
    GtkWidget* vacioTitulo = gtk_label_new("Ninguna entidad seleccionada");
    gtk_widget_add_css_class(vacioTitulo, "negrita");
    gtk_label_set_xalign(GTK_LABEL(vacioTitulo), 0.0f);
    gtk_box_append(GTK_BOX(vacio), vacioTitulo);
    GtkWidget* vacioTexto = gtk_label_new(
        "Haz clic en una caja del visor o elige una entidad en la lista de la escena para "
        "editar su nombre, posición, tamaño y color.");
    gtk_widget_add_css_class(vacioTexto, "tenue");
    gtk_label_set_wrap(GTK_LABEL(vacioTexto), TRUE);
    gtk_label_set_xalign(GTK_LABEL(vacioTexto), 0.0f);
    gtk_label_set_max_width_chars(GTK_LABEL(vacioTexto), 30);
    gtk_box_append(GTK_BOX(vacio), vacioTexto);
    gtk_stack_add_named(GTK_STACK(pilaInspector_), vacio, "vacio");

    // página con formulario
    GtkWidget* form = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
    apilarEtiqueta(form, "Nombre", "tenue");
    entradaNombreEntidad_ = gtk_entry_new();
    g_signal_connect(entradaNombreEntidad_, "changed", G_CALLBACK(cbNombreEntidadCambiado), this);
    gtk_box_append(GTK_BOX(form), entradaNombreEntidad_);

    auto crearRejilla = [this, form](const char* etiqueta, GtkWidget* spins[3], double minimo,
                                     double maximo) {
        apilarEtiqueta(form, etiqueta, "tenue");
        GtkWidget* rejilla = gtk_grid_new();
        gtk_grid_set_column_spacing(GTK_GRID(rejilla), 6);
        gtk_grid_set_row_spacing(GTK_GRID(rejilla), 4);
        gtk_grid_set_column_homogeneous(GTK_GRID(rejilla), TRUE);
        const char* nombres[3] = {"X", "Y", "Z"};
        for (int i = 0; i < 3; i++) {
            GtkWidget* lbl = gtk_label_new(nombres[i]);
            gtk_widget_add_css_class(lbl, "tenue");
            gtk_widget_set_halign(lbl, GTK_ALIGN_START);
            gtk_grid_attach(GTK_GRID(rejilla), lbl, i, 0, 1, 1);

            GtkWidget* spin = gtk_spin_button_new_with_range(minimo, maximo, 0.1);
            gtk_spin_button_set_digits(GTK_SPIN_BUTTON(spin), 2);
            gtk_spin_button_set_numeric(GTK_SPIN_BUTTON(spin), TRUE);
            gtk_editable_set_width_chars(GTK_EDITABLE(spin), 4);
            gtk_widget_set_hexpand(spin, TRUE);
            g_signal_connect(spin, "value-changed", G_CALLBACK(cbPropiedadCambiada), this);
            gtk_grid_attach(GTK_GRID(rejilla), spin, i, 1, 1, 1);
            spins[i] = spin;
        }
        gtk_box_append(GTK_BOX(form), rejilla);
    };

    crearRejilla("Posición (centro)", spinPos_, -500.0, 500.0);
    crearRejilla("Tamaño (ancho · alto · fondo)", spinTam_, 0.05, 200.0);

    apilarEtiqueta(form, "Color", "tenue");
    GtkColorDialog* dialogoColor = gtk_color_dialog_new();
    gtk_color_dialog_set_with_alpha(dialogoColor, FALSE);
    gtk_color_dialog_set_title(dialogoColor, "Color de la entidad");
    botonColor_ = gtk_color_dialog_button_new(dialogoColor);
    gtk_widget_set_halign(botonColor_, GTK_ALIGN_START);
    gtk_widget_set_tooltip_text(botonColor_, "Haz clic para elegir el color de la caja");
    g_signal_connect(botonColor_, "notify::rgba", G_CALLBACK(cbColorCambiado), this);
    gtk_box_append(GTK_BOX(form), botonColor_);

    casillaSolido_ = gtk_check_button_new_with_label("Sólido (colisiona con el personaje)");
    gtk_widget_set_tooltip_text(casillaSolido_,
                                "Si está activo, el personaje no puede atravesar esta caja");
    g_signal_connect(casillaSolido_, "toggled", G_CALLBACK(cbSolidoCambiado), this);
    gtk_box_append(GTK_BOX(form), casillaSolido_);

    GtkWidget* separador = gtk_separator_new(GTK_ORIENTATION_HORIZONTAL);
    gtk_box_append(GTK_BOX(form), separador);

    GtkWidget* botonEliminar = gtk_button_new_with_label("Eliminar entidad");
    gtk_widget_add_css_class(botonEliminar, "destructive-action");
    gtk_widget_set_tooltip_text(botonEliminar, "Eliminar la entidad seleccionada del escenario");
    g_signal_connect(botonEliminar, "clicked", G_CALLBACK(cbEliminar), this);
    gtk_box_append(GTK_BOX(form), botonEliminar);

    gtk_stack_add_named(GTK_STACK(pilaInspector_), form, "form");

    refrescarListaEscena();
    refrescarInspector();
    return editor;
}

// ---------------------------------------------------------------------------
// Lista de escena e inspector
// ---------------------------------------------------------------------------

void Aplicacion::refrescarListaEscena() {
    if (!listaEscena_ || !proyecto_) return;
    bool guardado = actualizando_;
    actualizando_ = true;

    GtkListBoxRow* fila = nullptr;
    while ((fila = gtk_list_box_get_row_at_index(GTK_LIST_BOX(listaEscena_), 0))) {
        gtk_list_box_remove(GTK_LIST_BOX(listaEscena_), GTK_WIDGET(fila));
    }

    for (size_t i = 0; i < proyecto_->entidades.size(); i++) {
        const Entidad& e = proyecto_->entidades[i];
        GtkWidget* filaWidget = gtk_list_box_row_new();
        gtk_list_box_row_set_activatable(GTK_LIST_BOX_ROW(filaWidget), FALSE);

        GtkWidget* caja = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
        gtk_widget_add_css_class(caja, "fila");

        GtkWidget* muestra = gtk_drawing_area_new();
        gtk_drawing_area_set_content_width(GTK_DRAWING_AREA(muestra), 16);
        gtk_drawing_area_set_content_height(GTK_DRAWING_AREA(muestra), 16);
        gtk_widget_set_halign(muestra, GTK_ALIGN_CENTER);
        gtk_widget_set_valign(muestra, GTK_ALIGN_CENTER);
        auto* m = g_new0(Muestra, 1);
        m->r = e.r; m->g = e.g; m->b = e.b;
        gtk_drawing_area_set_draw_func(GTK_DRAWING_AREA(muestra), dibujarMuestra, m, g_free);
        gtk_box_append(GTK_BOX(caja), muestra);

        GtkWidget* textos = gtk_box_new(GTK_ORIENTATION_VERTICAL, 1);
        gtk_widget_set_hexpand(textos, TRUE);
        GtkWidget* lblNombre = gtk_label_new(e.nombre.c_str());
        gtk_widget_add_css_class(lblNombre, "negrita");
        gtk_label_set_xalign(GTK_LABEL(lblNombre), 0.0f);
        gtk_label_set_ellipsize(GTK_LABEL(lblNombre), PANGO_ELLIPSIZE_END);
        GtkWidget* lblDetalle = gtk_label_new(detalleEntidad(e).c_str());
        gtk_widget_add_css_class(lblDetalle, "tenue");
        gtk_label_set_xalign(GTK_LABEL(lblDetalle), 0.0f);
        gtk_label_set_ellipsize(GTK_LABEL(lblDetalle), PANGO_ELLIPSIZE_END);
        gtk_box_append(GTK_BOX(textos), lblNombre);
        gtk_box_append(GTK_BOX(textos), lblDetalle);
        gtk_box_append(GTK_BOX(caja), textos);

        gtk_list_box_row_set_child(GTK_LIST_BOX_ROW(filaWidget), caja);
        g_object_set_data(G_OBJECT(filaWidget), "muestra", m);
        g_object_set_data(G_OBJECT(filaWidget), "muestra-area", muestra);
        g_object_set_data(G_OBJECT(filaWidget), "etiqueta-nombre", lblNombre);
        g_object_set_data(G_OBJECT(filaWidget), "etiqueta-detalle", lblDetalle);
        gtk_list_box_append(GTK_LIST_BOX(listaEscena_), filaWidget);
    }

    if (seleccion_ >= 0 && seleccion_ < (int)proyecto_->entidades.size()) {
        GtkListBoxRow* r = gtk_list_box_get_row_at_index(GTK_LIST_BOX(listaEscena_), seleccion_);
        if (r) gtk_list_box_select_row(GTK_LIST_BOX(listaEscena_), r);
    } else {
        gtk_list_box_unselect_all(GTK_LIST_BOX(listaEscena_));
    }
    actualizando_ = guardado;
}

void Aplicacion::actualizarFilaEntidad(int indice) {
    if (!listaEscena_ || !proyecto_) return;
    if (indice < 0 || indice >= (int)proyecto_->entidades.size()) return;
    GtkListBoxRow* fila = gtk_list_box_get_row_at_index(GTK_LIST_BOX(listaEscena_), indice);
    if (!fila) return;
    const Entidad& e = proyecto_->entidades[indice];

    auto* lblNombre = GTK_LABEL(g_object_get_data(G_OBJECT(fila), "etiqueta-nombre"));
    if (lblNombre) gtk_label_set_text(lblNombre, e.nombre.c_str());
    auto* lblDetalle = GTK_LABEL(g_object_get_data(G_OBJECT(fila), "etiqueta-detalle"));
    if (lblDetalle) gtk_label_set_text(lblDetalle, detalleEntidad(e).c_str());
    auto* m = static_cast<Muestra*>(g_object_get_data(G_OBJECT(fila), "muestra"));
    if (m) { m->r = e.r; m->g = e.g; m->b = e.b; }
    auto* area = GTK_WIDGET(g_object_get_data(G_OBJECT(fila), "muestra-area"));
    if (area) gtk_widget_queue_draw(area);
}

void Aplicacion::refrescarInspector() {
    if (!pilaInspector_) return;
    bool guardado = actualizando_;
    actualizando_ = true;

    if (!proyecto_ || seleccion_ < 0 || seleccion_ >= (int)proyecto_->entidades.size()) {
        gtk_stack_set_visible_child_name(GTK_STACK(pilaInspector_), "vacio");
    } else {
        const Entidad& e = proyecto_->entidades[seleccion_];
        gtk_editable_set_text(GTK_EDITABLE(entradaNombreEntidad_), e.nombre.c_str());
        gtk_spin_button_set_value(GTK_SPIN_BUTTON(spinPos_[0]), e.x);
        gtk_spin_button_set_value(GTK_SPIN_BUTTON(spinPos_[1]), e.y);
        gtk_spin_button_set_value(GTK_SPIN_BUTTON(spinPos_[2]), e.z);
        gtk_spin_button_set_value(GTK_SPIN_BUTTON(spinTam_[0]), e.ancho);
        gtk_spin_button_set_value(GTK_SPIN_BUTTON(spinTam_[1]), e.alto);
        gtk_spin_button_set_value(GTK_SPIN_BUTTON(spinTam_[2]), e.fondo);
        GdkRGBA color = {e.r, e.g, e.b, 1.0f};
        gtk_color_dialog_button_set_rgba(GTK_COLOR_DIALOG_BUTTON(botonColor_), &color);
        gtk_check_button_set_active(GTK_CHECK_BUTTON(casillaSolido_), e.solido);
        gtk_stack_set_visible_child_name(GTK_STACK(pilaInspector_), "form");
    }
    actualizando_ = guardado;
}

void Aplicacion::seleccionarDesdeVisor() {
    bool guardado = actualizando_;
    actualizando_ = true;
    if (listaEscena_) {
        if (seleccion_ >= 0) {
            GtkListBoxRow* r =
                gtk_list_box_get_row_at_index(GTK_LIST_BOX(listaEscena_), seleccion_);
            if (r) gtk_list_box_select_row(GTK_LIST_BOX(listaEscena_), r);
        } else {
            gtk_list_box_unselect_all(GTK_LIST_BOX(listaEscena_));
        }
    }
    actualizando_ = guardado;
    refrescarInspector();
    if (vista_) vista_->solicitarDibujo();
}

void Aplicacion::cbFilaEscenaSeleccionada(GtkListBox*, GtkListBoxRow* fila, gpointer datos) {
    auto* app = static_cast<Aplicacion*>(datos);
    if (app->actualizando_) return;
    int idx = fila ? gtk_list_box_row_get_index(fila) : -1;
    if (idx == app->seleccion_) return;
    app->seleccion_ = idx;
    app->refrescarInspector();
    if (app->vista_) app->vista_->solicitarDibujo();
}

// ---------------------------------------------------------------------------
// Edición de entidades
// ---------------------------------------------------------------------------

std::string Aplicacion::nombreUnico(const std::string& base) const {
    auto existe = [this](const std::string& n) {
        for (const Entidad& e : proyecto_->entidades) {
            if (e.nombre == n) return true;
        }
        return false;
    };
    if (!existe(base)) return base;
    for (int i = 2; i < 10000; i++) {
        std::string candidato = base + " " + std::to_string(i);
        if (!existe(candidato)) return candidato;
    }
    return base;
}

void Aplicacion::agregarCaja() {
    if (!proyecto_) return;
    int idx = (int)proyecto_->entidades.size();
    float x = (float)((idx % 5) - 2) * 1.4f;
    float z = 3.0f + (float)(idx / 5) * 1.4f;
    Entidad e = nuevaCaja(nombreUnico("Caja " + std::to_string(idx + 1)), x, 0.5f, z,
                          1.0f, 1.0f, 1.0f, "#b5793a");
    proyecto_->entidades.push_back(e);
    seleccion_ = (int)proyecto_->entidades.size() - 1;

    marcarModificado();
    refrescarListaEscena();
    refrescarInspector();
    if (vista_) {
        vista_->actualizarFisicas();
        vista_->solicitarDibujo();
    }
}

void Aplicacion::duplicarSeleccionada() {
    if (!proyecto_ || seleccion_ < 0 || seleccion_ >= (int)proyecto_->entidades.size()) return;
    Entidad copia = proyecto_->entidades[seleccion_];
    copia.nombre = nombreUnico(copia.nombre + " copia");
    copia.x += 1.2f;
    proyecto_->entidades.push_back(copia);
    seleccion_ = (int)proyecto_->entidades.size() - 1;

    marcarModificado();
    refrescarListaEscena();
    refrescarInspector();
    if (vista_) {
        vista_->actualizarFisicas();
        vista_->solicitarDibujo();
    }
}

void Aplicacion::eliminarSeleccionada() {
    if (!proyecto_ || seleccion_ < 0 || seleccion_ >= (int)proyecto_->entidades.size()) return;
    proyecto_->entidades.erase(proyecto_->entidades.begin() + seleccion_);
    if (proyecto_->entidades.empty()) seleccion_ = -1;
    else if (seleccion_ >= (int)proyecto_->entidades.size())
        seleccion_ = (int)proyecto_->entidades.size() - 1;

    marcarModificado();
    refrescarListaEscena();
    refrescarInspector();
    if (vista_) {
        vista_->actualizarFisicas();
        vista_->solicitarDibujo();
    }
}

void Aplicacion::cbAgregarCaja(GtkButton*, gpointer datos) {
    static_cast<Aplicacion*>(datos)->agregarCaja();
}

void Aplicacion::cbDuplicar(GtkButton*, gpointer datos) {
    static_cast<Aplicacion*>(datos)->duplicarSeleccionada();
}

void Aplicacion::cbEliminar(GtkButton*, gpointer datos) {
    static_cast<Aplicacion*>(datos)->eliminarSeleccionada();
}

void Aplicacion::cbNombreEntidadCambiado(GtkEditable* editable, gpointer datos) {
    auto* app = static_cast<Aplicacion*>(datos);
    if (app->actualizando_ || !app->proyecto_) return;
    if (app->seleccion_ < 0 || app->seleccion_ >= (int)app->proyecto_->entidades.size()) return;
    app->proyecto_->entidades[app->seleccion_].nombre = gtk_editable_get_text(editable);
    app->marcarModificado();
    app->actualizarFilaEntidad(app->seleccion_);
}

void Aplicacion::cbPropiedadCambiada(GtkSpinButton*, gpointer datos) {
    auto* app = static_cast<Aplicacion*>(datos);
    if (app->actualizando_ || !app->proyecto_) return;
    if (app->seleccion_ < 0 || app->seleccion_ >= (int)app->proyecto_->entidades.size()) return;
    Entidad& e = app->proyecto_->entidades[app->seleccion_];
    e.x = (float)gtk_spin_button_get_value(GTK_SPIN_BUTTON(app->spinPos_[0]));
    e.y = (float)gtk_spin_button_get_value(GTK_SPIN_BUTTON(app->spinPos_[1]));
    e.z = (float)gtk_spin_button_get_value(GTK_SPIN_BUTTON(app->spinPos_[2]));
    e.ancho = std::max(0.05f, (float)gtk_spin_button_get_value(GTK_SPIN_BUTTON(app->spinTam_[0])));
    e.alto = std::max(0.05f, (float)gtk_spin_button_get_value(GTK_SPIN_BUTTON(app->spinTam_[1])));
    e.fondo = std::max(0.05f, (float)gtk_spin_button_get_value(GTK_SPIN_BUTTON(app->spinTam_[2])));
    app->marcarModificado();
    app->actualizarFilaEntidad(app->seleccion_);
    if (app->vista_) {
        app->vista_->actualizarFisicas();
        app->vista_->solicitarDibujo();
    }
}

void Aplicacion::cbColorCambiado(GObject*, GParamSpec*, gpointer datos) {
    auto* app = static_cast<Aplicacion*>(datos);
    if (app->actualizando_ || !app->proyecto_) return;
    if (app->seleccion_ < 0 || app->seleccion_ >= (int)app->proyecto_->entidades.size()) return;
    const GdkRGBA* c = gtk_color_dialog_button_get_rgba(GTK_COLOR_DIALOG_BUTTON(app->botonColor_));
    if (!c) return;
    Entidad& e = app->proyecto_->entidades[app->seleccion_];
    e.r = std::clamp((float)c->red, 0.0f, 1.0f);
    e.g = std::clamp((float)c->green, 0.0f, 1.0f);
    e.b = std::clamp((float)c->blue, 0.0f, 1.0f);
    app->marcarModificado();
    app->actualizarFilaEntidad(app->seleccion_);
    if (app->vista_) app->vista_->solicitarDibujo();
}

void Aplicacion::cbSolidoCambiado(GtkCheckButton* boton, gpointer datos) {
    auto* app = static_cast<Aplicacion*>(datos);
    if (app->actualizando_ || !app->proyecto_) return;
    if (app->seleccion_ < 0 || app->seleccion_ >= (int)app->proyecto_->entidades.size()) return;
    app->proyecto_->entidades[app->seleccion_].solido = gtk_check_button_get_active(boton);
    app->marcarModificado();
    app->actualizarFilaEntidad(app->seleccion_);
    if (app->vista_) {
        app->vista_->actualizarFisicas();
        app->vista_->solicitarDibujo();
    }
}

// ---------------------------------------------------------------------------
// Guardado, título, modo Jugar
// ---------------------------------------------------------------------------

void Aplicacion::marcarModificado() {
    if (!proyecto_) return;
    proyecto_->modificado = true;
    actualizarTitulo();
    actualizarEstadoGuardado("Cambios sin guardar", false);
}

void Aplicacion::actualizarTitulo() {
    if (!proyecto_) return;
    std::string titulo = proyecto_->nombre + (proyecto_->modificado ? " *" : "");
    if (etiquetaTitulo_) gtk_label_set_text(GTK_LABEL(etiquetaTitulo_), titulo.c_str());
    if (ventana_) gtk_window_set_title(GTK_WINDOW(ventana_), (titulo + " — Glados Engine").c_str());
}

void Aplicacion::actualizarEstadoGuardado(const std::string& texto, bool esError) {
    if (!etiquetaGuardado_) return;
    gtk_label_set_text(GTK_LABEL(etiquetaGuardado_), texto.c_str());
    if (esError) gtk_widget_add_css_class(etiquetaGuardado_, "error");
    else gtk_widget_remove_css_class(etiquetaGuardado_, "error");
}

bool Aplicacion::guardarActual(bool mostrarError) {
    if (!proyecto_) return true;
    std::string error;
    if (!guardarProyecto(*proyecto_, error)) {
        if (mostrarError) {
            mostrarAlerta("No se pudo guardar el proyecto", error);
            actualizarEstadoGuardado(error, true);
        }
        return false;
    }
    proyecto_->modificado = false;
    actualizarTitulo();
    actualizarEstadoGuardado("Guardado", false);
    return true;
}

void Aplicacion::mostrarAlerta(const std::string& titulo, const std::string& detalle) {
    GtkAlertDialog* dialogo = gtk_alert_dialog_new("%s", titulo.c_str());
    gtk_alert_dialog_set_detail(dialogo, detalle.c_str());
    gtk_alert_dialog_show(dialogo, GTK_WINDOW(ventana_));
    g_object_unref(dialogo);
}

void Aplicacion::alternarJuego() {
    if (!vista_ || !proyecto_) return;
    bool nuevo = !vista_->jugando();
    if (nuevo && !guardarActual(true)) return;
    vista_->fijarJugando(nuevo);
    actualizarBotonJugar();
    gtk_widget_grab_focus(vista_->widget());
}

void Aplicacion::actualizarBotonJugar() {
    if (!botonJugar_ || !vista_) return;
    bool jugando = vista_->jugando();
    if (iconoJugar_) {
        gtk_image_set_from_icon_name(GTK_IMAGE(iconoJugar_),
                                     jugando ? "media-playback-stop-symbolic"
                                             : "media-playback-start-symbolic");
    }
    if (etiquetaJugar_) gtk_label_set_text(GTK_LABEL(etiquetaJugar_), jugando ? "Detener" : "Jugar");
    if (jugando) {
        gtk_widget_remove_css_class(botonJugar_, "suggested-action");
        gtk_widget_add_css_class(botonJugar_, "destructive-action");
        gtk_widget_set_tooltip_text(
            botonJugar_, "Detener el modo Jugar y volver a la edición (el personaje vuelve al inicio)");
    } else {
        gtk_widget_remove_css_class(botonJugar_, "destructive-action");
        gtk_widget_add_css_class(botonJugar_, "suggested-action");
        gtk_widget_set_tooltip_text(
            botonJugar_,
            "Iniciar el modo Jugar: WASD o flechas para moverte, Espacio para saltar, "
            "Shift para correr y arrastrar para girar la cámara");
    }
}

void Aplicacion::cbJugar(GtkButton*, gpointer datos) {
    static_cast<Aplicacion*>(datos)->alternarJuego();
}
