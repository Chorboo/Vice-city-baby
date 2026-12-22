#include "proyecto.h"

#include <glib.h>
#include <glib/gstdio.h>
#include <json-glib/json-glib.h>

#include <algorithm>
#include <cerrno>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace {

std::string dirDatos() {
    gchar* base = g_build_filename(g_get_user_data_dir(), "glados-engine", nullptr);
    std::string dir(base);
    g_free(base);
    g_mkdir_with_parents(dir.c_str(), 0755);
    return dir;
}

std::string archivoRecientes() {
    gchar* ruta = g_build_filename(dirDatos().c_str(), "recientes.txt", nullptr);
    std::string s(ruta);
    g_free(ruta);
    return s;
}

void escribirRecientes(const std::vector<std::string>& rutas) {
    GString* texto = g_string_new(nullptr);
    for (const std::string& r : rutas) {
        g_string_append(texto, r.c_str());
        g_string_append_c(texto, '\n');
    }
    g_file_set_contents(archivoRecientes().c_str(), texto->str, (gssize)texto->len, nullptr);
    g_string_free(texto, TRUE);
}

// ---- utilidades JSON ----

float leerDoble(JsonObject* obj, const char* clave, float porDefecto) {
    if (!json_object_has_member(obj, clave)) return porDefecto;
    JsonNode* n = json_object_get_member(obj, clave);
    if (!n || !JSON_NODE_HOLDS_VALUE(n)) return porDefecto;
    GType tipo = json_node_get_value_type(n);
    if (tipo == G_TYPE_INT64) return (float)json_node_get_int(n);
    return (float)json_node_get_double(n);
}

std::string leerCadena(JsonObject* obj, const char* clave, const char* porDefecto) {
    if (!json_object_has_member(obj, clave)) return porDefecto;
    JsonNode* n = json_object_get_member(obj, clave);
    if (!n || !JSON_NODE_HOLDS_VALUE(n) || json_node_get_value_type(n) != G_TYPE_STRING)
        return porDefecto;
    const gchar* s = json_node_get_string(n);
    return s ? s : porDefecto;
}

bool leerBooleano(JsonObject* obj, const char* clave, bool porDefecto) {
    if (!json_object_has_member(obj, clave)) return porDefecto;
    JsonNode* n = json_object_get_member(obj, clave);
    if (!n || !JSON_NODE_HOLDS_VALUE(n) || json_node_get_value_type(n) != G_TYPE_BOOLEAN)
        return porDefecto;
    return json_node_get_boolean(n);
}

Entidad entidadDesdeJson(JsonObject* obj, int indice) {
    Entidad e;
    e.nombre = leerCadena(obj, "nombre", ("Caja " + std::to_string(indice + 1)).c_str());
    e.x = leerDoble(obj, "x", 0);
    e.y = leerDoble(obj, "y", 0.5f);
    e.z = leerDoble(obj, "z", 0);
    e.ancho = std::max(0.05f, leerDoble(obj, "ancho", 1));
    e.alto = std::max(0.05f, leerDoble(obj, "alto", 1));
    e.fondo = std::max(0.05f, leerDoble(obj, "fondo", 1));
    std::string color = leerCadena(obj, "color", "#b5793a");
    float r = 0.71f, g = 0.47f, b = 0.23f;
    if (colorDeHex(color, r, g, b)) { e.r = r; e.g = g; e.b = b; }
    e.solido = leerBooleano(obj, "solido", true);
    return e;
}

} // namespace

// ---- colores ----

std::string colorAHex(float r, float g, float b) {
    auto aByte = [](float v) -> int {
        int n = (int)std::lround(v * 255.0f);
        return std::clamp(n, 0, 255);
    };
    char buf[16];
    std::snprintf(buf, sizeof(buf), "#%02x%02x%02x", aByte(r), aByte(g), aByte(b));
    return buf;
}

bool colorDeHex(const std::string& hex, float& r, float& g, float& b) {
    unsigned int rr = 0, gg = 0, bb = 0;
    if (std::sscanf(hex.c_str(), "#%2x%2x%2x", &rr, &gg, &bb) != 3) return false;
    r = (float)rr / 255.0f;
    g = (float)gg / 255.0f;
    b = (float)bb / 255.0f;
    return true;
}

std::string slugificar(const std::string& texto) {
    std::string salida;
    bool ultimoGuion = true; // evita guiones iniciales
    for (unsigned char c : texto) {
        if (g_ascii_isalnum(c)) {
            salida.push_back((char)g_ascii_tolower(c));
            ultimoGuion = false;
        } else if (!ultimoGuion) {
            salida.push_back('-');
            ultimoGuion = true;
        }
    }
    while (!salida.empty() && salida.back() == '-') salida.pop_back();
    if (salida.empty()) salida = "proyecto";
    return salida;
}

// ---- plantillas ----

const std::vector<Plantilla>& plantillas() {
    static const std::vector<Plantilla> lista = {
        {"mundo-basico", "Mundo básico — 20 cajas en espiral", "El escenario original del motor."},
        {"parkour", "Parkour — plataformas para saltar", "Circuito de plataformas ascendentes."},
        {"vacio", "Vacío — solo el suelo", "Empieza desde cero."},
    };
    return lista;
}

Entidad nuevaCaja(const std::string& nombre, float x, float y, float z,
                  float ancho, float alto, float fondo, const std::string& colorHex) {
    Entidad e;
    e.nombre = nombre;
    e.x = x; e.y = y; e.z = z;
    e.ancho = ancho; e.alto = alto; e.fondo = fondo;
    float r = 0.71f, g = 0.47f, b = 0.23f;
    if (colorDeHex(colorHex, r, g, b)) { e.r = r; e.g = g; e.b = b; }
    e.solido = true;
    return e;
}

Proyecto nuevoProyecto(const std::string& nombre, const std::string& plantillaId) {
    Proyecto p;
    p.nombre = nombre;
    p.plantilla = plantillaId;

    if (plantillaId == "mundo-basico") {
        for (int i = 0; i < 20; i++) {
            float ang = i * 2.4f;
            float rad = 5.0f + i;
            float x = std::cos(ang) * rad;
            float z = std::sin(ang) * rad;
            p.entidades.push_back(nuevaCaja("Caja " + std::to_string(i + 1),
                                            x, 0.5f, z, 1, 1, 1, "#b5793a"));
        }
    } else if (plantillaId == "parkour") {
        for (int i = 0; i < 10; i++) {
            float t = (float)i / 9.0f;
            float r = 0.20f + 0.70f * t;
            float g = 0.65f - 0.10f * t;
            float b = 0.72f - 0.47f * t;
            float x = (i % 2 == 0) ? -0.8f : 0.8f;
            float y = 0.30f + i * 0.28f;
            float z = -(3.0f + i * 1.7f);
            p.entidades.push_back(nuevaCaja("Plataforma " + std::to_string(i + 1),
                                            x, y, z, 1.5f, 0.5f, 1.5f, colorAHex(r, g, b)));
        }
        p.entidades.push_back(nuevaCaja("Meta", 0, 3.0f, -21.5f, 4.0f, 0.6f, 4.0f, "#d6a13a"));
        p.entidades.push_back(nuevaCaja("Pilar izquierdo", -2.6f, 1.5f, -21.5f, 0.6f, 3.0f, 0.6f, "#6b4a8a"));
        p.entidades.push_back(nuevaCaja("Pilar derecho", 2.6f, 1.5f, -21.5f, 0.6f, 3.0f, 0.6f, "#6b4a8a"));
    }
    // "vacio": sin entidades
    return p;
}

// ---- crear / cargar / guardar ----

bool crearProyectoEnDisco(const std::string& carpetaBase, const std::string& nombre,
                          const std::string& plantillaId, Proyecto& salida, std::string& error) {
    std::string nombreLimpio = nombre;
    // Recortamos espacios al principio y al final.
    auto noEspacio = [](unsigned char c) { return !g_ascii_isspace(c); };
    auto ini = std::find_if(nombreLimpio.begin(), nombreLimpio.end(), noEspacio);
    auto fin = std::find_if(nombreLimpio.rbegin(), nombreLimpio.rend(), noEspacio).base();
    if (ini >= fin) {
        error = "Escribe un nombre para el proyecto.";
        return false;
    }
    nombreLimpio = std::string(ini, fin);

    std::string base = carpetaBase;
    if (base.empty()) {
        gchar* def = g_build_filename(g_get_home_dir(), "GladosProjects", nullptr);
        base = def;
        g_free(def);
    }
    if (g_mkdir_with_parents(base.c_str(), 0755) != 0) {
        error = std::string("No se pudo crear la carpeta «") + base + "»: " + g_strerror(errno);
        return false;
    }

    std::string slug = slugificar(nombreLimpio);
    std::string carpeta;
    bool libre = false;
    for (int n = 1; n <= 500 && !libre; n++) {
        std::string candidato = base + "/" + slug + (n == 1 ? "" : "-" + std::to_string(n));
        if (!g_file_test(candidato.c_str(), G_FILE_TEST_EXISTS)) {
            carpeta = candidato;
            libre = true;
        }
    }
    if (!libre) {
        error = "No se encontró un nombre de carpeta libre en «" + base + "».";
        return false;
    }
    if (g_mkdir_with_parents(carpeta.c_str(), 0755) != 0) {
        error = std::string("No se pudo crear la carpeta del proyecto: ") + g_strerror(errno);
        return false;
    }
    std::string assets = carpeta + "/assets";
    g_mkdir_with_parents(assets.c_str(), 0755);

    Proyecto p = nuevoProyecto(nombreLimpio, plantillaId);
    p.rutaArchivo = carpeta + "/proyecto.glad";
    if (!guardarProyecto(p, error)) return false;

    registrarReciente(p.rutaArchivo);
    p.modificado = false;
    salida = p;
    return true;
}

static std::string rutaArchivoDeProyecto(const std::string& ruta) {
    if (g_file_test(ruta.c_str(), G_FILE_TEST_IS_DIR)) {
        return ruta + "/proyecto.glad";
    }
    return ruta;
}

bool cargarProyecto(const std::string& ruta, Proyecto& salida, std::string& error) {
    std::string archivo = rutaArchivoDeProyecto(ruta);
    gchar* contenido = nullptr;
    gsize longitud = 0;
    GError* gerr = nullptr;
    if (!g_file_get_contents(archivo.c_str(), &contenido, &longitud, &gerr)) {
        error = std::string("No se pudo leer «") + archivo + "»: " + (gerr ? gerr->message : "error");
        if (gerr) g_error_free(gerr);
        return false;
    }

    JsonParser* parser = json_parser_new();
    gboolean ok = json_parser_load_from_data(parser, contenido, (gssize)longitud, &gerr);
    g_free(contenido);
    if (!ok) {
        error = std::string("El archivo del proyecto no es JSON válido: ") + (gerr ? gerr->message : "");
        if (gerr) g_error_free(gerr);
        g_object_unref(parser);
        return false;
    }

    JsonNode* raiz = json_parser_get_root(parser);
    if (!raiz || !JSON_NODE_HOLDS_OBJECT(raiz)) {
        error = "El archivo del proyecto no tiene el formato esperado.";
        g_object_unref(parser);
        return false;
    }
    JsonObject* obj = json_node_get_object(raiz);

    Proyecto p;
    p.rutaArchivo = archivo;
    p.nombre = leerCadena(obj, "nombre", "Proyecto sin nombre");
    p.plantilla = leerCadena(obj, "plantilla", "vacio");
    if (json_object_has_member(obj, "jugador")) {
        JsonNode* jn = json_object_get_member(obj, "jugador");
        if (jn && JSON_NODE_HOLDS_OBJECT(jn)) {
            JsonObject* jo = json_node_get_object(jn);
            p.jugadorX = leerDoble(jo, "x", 0);
            p.jugadorY = leerDoble(jo, "y", 0);
            p.jugadorZ = leerDoble(jo, "z", 0);
        }
    }
    if (json_object_has_member(obj, "entidades")) {
        JsonNode* en = json_object_get_member(obj, "entidades");
        if (en && JSON_NODE_HOLDS_ARRAY(en)) {
            JsonArray* arr = json_node_get_array(en);
            guint n = json_array_get_length(arr);
            p.entidades.reserve(n);
            for (guint i = 0; i < n; i++) {
                JsonNode* elem = json_array_get_element(arr, i);
                if (elem && JSON_NODE_HOLDS_OBJECT(elem)) {
                    p.entidades.push_back(entidadDesdeJson(json_node_get_object(elem), (int)i));
                }
            }
        }
    }
    g_object_unref(parser);
    p.modificado = false;
    salida = p;
    return true;
}

static double redondear(float v) {
    return (double)std::round((double)v * 10000.0) / 10000.0;
}

bool guardarProyecto(const Proyecto& p, std::string& error) {
    if (p.rutaArchivo.empty()) {
        error = "El proyecto no tiene una ruta de archivo.";
        return false;
    }
    JsonBuilder* b = json_builder_new();
    json_builder_begin_object(b);
    json_builder_set_member_name(b, "version");
    json_builder_add_int_value(b, 1);
    json_builder_set_member_name(b, "nombre");
    json_builder_add_string_value(b, p.nombre.c_str());
    json_builder_set_member_name(b, "plantilla");
    json_builder_add_string_value(b, p.plantilla.c_str());

    json_builder_set_member_name(b, "jugador");
    json_builder_begin_object(b);
    json_builder_set_member_name(b, "x");
    json_builder_add_double_value(b, redondear(p.jugadorX));
    json_builder_set_member_name(b, "y");
    json_builder_add_double_value(b, redondear(p.jugadorY));
    json_builder_set_member_name(b, "z");
    json_builder_add_double_value(b, redondear(p.jugadorZ));
    json_builder_end_object(b);

    json_builder_set_member_name(b, "entidades");
    json_builder_begin_array(b);
    for (const Entidad& e : p.entidades) {
        json_builder_begin_object(b);
        json_builder_set_member_name(b, "nombre");
        json_builder_add_string_value(b, e.nombre.c_str());
        json_builder_set_member_name(b, "x");
        json_builder_add_double_value(b, redondear(e.x));
        json_builder_set_member_name(b, "y");
        json_builder_add_double_value(b, redondear(e.y));
        json_builder_set_member_name(b, "z");
        json_builder_add_double_value(b, redondear(e.z));
        json_builder_set_member_name(b, "ancho");
        json_builder_add_double_value(b, redondear(e.ancho));
        json_builder_set_member_name(b, "alto");
        json_builder_add_double_value(b, redondear(e.alto));
        json_builder_set_member_name(b, "fondo");
        json_builder_add_double_value(b, redondear(e.fondo));
        json_builder_set_member_name(b, "color");
        json_builder_add_string_value(b, colorAHex(e.r, e.g, e.b).c_str());
        json_builder_set_member_name(b, "solido");
        json_builder_add_boolean_value(b, e.solido);
        json_builder_end_object(b);
    }
    json_builder_end_array(b);
    json_builder_end_object(b);

    JsonNode* raiz = json_builder_get_root(b);
    JsonGenerator* gen = json_generator_new();
    json_generator_set_root(gen, raiz);
    json_generator_set_pretty(gen, TRUE);
    gchar* datos = json_generator_to_data(gen, nullptr);

    GError* gerr = nullptr;
    gboolean ok = g_file_set_contents(p.rutaArchivo.c_str(), datos, -1, &gerr);
    if (!ok) {
        error = std::string("No se pudo guardar «") + p.rutaArchivo + "»: " +
                (gerr ? gerr->message : "error desconocido");
        if (gerr) g_error_free(gerr);
    }

    g_free(datos);
    g_object_unref(gen);
    json_node_unref(raiz);
    g_object_unref(b);
    return ok != FALSE;
}

// ---- recientes ----

std::vector<std::string> leerRecientes() {
    std::vector<std::string> res;
    gchar* contenido = nullptr;
    if (!g_file_get_contents(archivoRecientes().c_str(), &contenido, nullptr, nullptr)) return res;
    gchar** lineas = g_strsplit(contenido, "\n", -1);
    g_free(contenido);
    for (int i = 0; lineas[i] && res.size() < 12; i++) {
        std::string ruta = lineas[i];
        if (ruta.empty()) continue;
        if (!g_file_test(rutaArchivoDeProyecto(ruta).c_str(), G_FILE_TEST_EXISTS)) continue;
        if (std::find(res.begin(), res.end(), ruta) == res.end()) res.push_back(ruta);
    }
    g_strfreev(lineas);
    return res;
}

void registrarReciente(const std::string& rutaArchivo) {
    std::vector<std::string> res = leerRecientes();
    res.erase(std::remove(res.begin(), res.end(), rutaArchivo), res.end());
    res.insert(res.begin(), rutaArchivo);
    if (res.size() > 12) res.resize(12);
    escribirRecientes(res);
}

void quitarReciente(const std::string& rutaArchivo) {
    std::vector<std::string> res = leerRecientes();
    res.erase(std::remove(res.begin(), res.end(), rutaArchivo), res.end());
    escribirRecientes(res);
}
