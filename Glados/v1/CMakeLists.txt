cmake_minimum_required(VERSION 3.16)
project(glados-engine VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

find_package(PkgConfig REQUIRED)
pkg_check_modules(GTK4 REQUIRED IMPORTED_TARGET gtk4)
pkg_check_modules(EPOXY REQUIRED IMPORTED_TARGET epoxy)
pkg_check_modules(JSON_GLIB REQUIRED IMPORTED_TARGET json-glib-1.0)

add_executable(glados-engine
    src/main.cpp
    src/aplicacion.cpp
    src/vista_gl.cpp
    src/proyecto.cpp
    src/fisicas.cpp
)

target_compile_options(glados-engine PRIVATE -Wall -Wextra -Wpedantic)
target_link_libraries(glados-engine PRIVATE
    PkgConfig::GTK4
    PkgConfig::EPOXY
    PkgConfig::JSON_GLIB
)

include(GNUInstallDirs)
install(TARGETS glados-engine RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES data/com.glados.Motor3D.desktop
        DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(FILES data/com.glados.Motor3D.svg
        DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps)
