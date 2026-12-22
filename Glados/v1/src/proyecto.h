#pragma once
// Modelo de proyecto, plantillas, persistencia JSON y lista de recientes.
#include <string>
#include <vector>

struct Entidad {
    std::string nombre = "Caja";
    float x = 0, y = 0.5f, z = 0;
    float ancho = 1, alto = 1, fondo = 1;
    float r = 0.71f, g = 0.47f, b = 0.23f;
    bool solido = true;
};

struct Proyecto {
    std::string nombre;
    std::string rutaArchivo; // ruta completa a proyecto.glad
    std::string plantilla = "vacio";
    float jugadorX = 0, jugadorY = 0, jugadorZ = 0;
    std::vector<Entidad> entidades;
    bool modificado = false;
};

struct Plantilla {
    const char* id;
    const char* nombre; // texto visible en el desplegable
    const char* descripcion;
};

const std::vector<Plantilla>& plantillas();

Proyecto nuevoProyecto(const std::string& nombre, const std::string& plantillaId);
Entidad nuevaCaja(const std::string& nombre, float x, float y, float z,
                  float ancho, float alto, float fondo, const std::string& colorHex);

// Crea la carpeta del proyecto (con subcarpeta assets), escribe proyecto.glad y
// registra el proyecto en la lista de recientes.
bool crearProyectoEnDisco(const std::string& carpetaBase, const std::string& nombre,
                          const std::string& plantillaId, Proyecto& salida, std::string& error);

bool cargarProyecto(const std::string& ruta, Proyecto& salida, std::string& error);
bool guardarProyecto(const Proyecto& proyecto, std::string& error);

// Lista de proyectos recientes (rutas existentes, más reciente primero).
std::vector<std::string> leerRecientes();
void registrarReciente(const std::string& rutaArchivo);
void quitarReciente(const std::string& rutaArchivo);

std::string colorAHex(float r, float g, float b);
bool colorDeHex(const std::string& hex, float& r, float& g, float& b);
std::string slugificar(const std::string& texto);
