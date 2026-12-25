cmake_minimum_required(VERSION 3.24)
project(Glados LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_AUTOMOC ON)
find_package(Qt6 6.11 REQUIRED COMPONENTS Widgets Quick QuickControls2 Quick3D ShaderTools Network)
find_package(SDL3 REQUIRED)
find_package(Vulkan REQUIRED)
find_package(assimp 6 REQUIRED)
qt_add_executable(Glados main.cpp geometry.cpp character.cpp meshoptimizer/simplifier.cpp ../../resources/app/fisicas.cpp)
find_package(Java 25 REQUIRED COMPONENTS Development)
file(GLOB sdk CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/java/*.java")
set(api "${CMAKE_CURRENT_BINARY_DIR}/glados-api.jar")
add_custom_command(OUTPUT "${api}"
    COMMAND ${CMAKE_COMMAND} -E rm -rf classes
    COMMAND ${CMAKE_COMMAND} -E make_directory classes
    COMMAND ${Java_JAVAC_EXECUTABLE} --release 25 -encoding UTF-8 -d classes ${sdk}
    COMMAND ${Java_JAR_EXECUTABLE} --create --file "${api}" -C classes .
    DEPENDS ${sdk} VERBATIM)
set_source_files_properties("${api}" PROPERTIES GENERATED TRUE QT_RESOURCE_ALIAS glados-api.jar)
qt_add_resources(Glados componentes PREFIX "/" FILES "${api}" java/Control.java java/Behavior.java Surface.qml Gameplay.qml Director.qml Studio.qml)
qt_add_shaders(Glados fsr PREFIX "/" NOGLSL NOHLSL NOMSL FILES easu.frag rcas.frag)
qt_add_resources(Glados editor PREFIX "/" FILES Editor.qml BarButton.qml Toolbar.qml Assets.qml MotionPanel.qml MotionPlayer.qml SettingsPanel.qml Tree.qml Gizmo.qml Glyph.qml Entry.qml Inspector.qml ColliderView.qml BoxHandles.qml templates.json forms.bin)
target_link_libraries(Glados PRIVATE Qt6::Widgets Qt6::Quick Qt6::QuickControls2 Qt6::Quick3D Qt6::Network SDL3::SDL3 Vulkan::Vulkan assimp::assimp)
set_target_properties(Glados PROPERTIES BUILD_WITH_INSTALL_RPATH TRUE INSTALL_RPATH "$ORIGIN/native")
