#include <gtk/gtk.h>

#include "aplicacion.h"

namespace {

void alActivar(GtkApplication* app, gpointer datos) {
    static_cast<Aplicacion*>(datos)->activar(app);
}

} // namespace

int main(int argc, char** argv) {
    g_set_application_name("Glados Engine");
    g_set_prgname("glados-engine");

    GtkApplication* app = gtk_application_new("com.glados.Motor3D", G_APPLICATION_NON_UNIQUE);
    Aplicacion aplicacion;

    // Uso opcional: glados-engine [carpeta-del-proyecto | proyecto.glad]
    if (argc > 1 && argv[1] && argv[1][0] != '-') {
        gchar* canonica = g_canonicalize_filename(argv[1], nullptr);
        aplicacion.fijarRutaInicial(canonica);
        g_free(canonica);
    }

    g_signal_connect(app, "activate", G_CALLBACK(alActivar), &aplicacion);
    int estado = g_application_run(G_APPLICATION(app), 1, argv);
    g_object_unref(app);
    return estado;
}
