cmake_minimum_required(VERSION 3.24)
project(glados_vkrt LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

find_package(Vulkan REQUIRED)
find_package(glfw3 REQUIRED)

find_program(GLSLANG_VALIDATOR glslangValidator REQUIRED)

set(SHADER_DIR ${CMAKE_CURRENT_SOURCE_DIR}/shaders)
set(SHADERS
  raygen.rgen
  miss.rmiss
  closesthit.rchit
  anyhit.rahit
  temporal.comp
)

set(SPIRV_OUTPUTS)
foreach(SHADER ${SHADERS})
  get_filename_component(NAME ${SHADER} NAME)
  set(OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/shaders/${NAME}.spv)
  add_custom_command(
    OUTPUT ${OUTPUT}
    COMMAND ${CMAKE_COMMAND} -E make_directory ${CMAKE_CURRENT_BINARY_DIR}/shaders
    COMMAND ${GLSLANG_VALIDATOR} -V --target-env vulkan1.2
            -o ${OUTPUT} ${SHADER_DIR}/${SHADER}
    DEPENDS ${SHADER_DIR}/${SHADER}
    VERBATIM
  )
  list(APPEND SPIRV_OUTPUTS ${OUTPUT})
endforeach()

add_custom_target(glados_shaders DEPENDS ${SPIRV_OUTPUTS})

add_executable(glados_vkrt
  main.cpp
  RtRenderer.cpp
  RtRenderer.hpp
  ${SPIRV_OUTPUTS}
)
add_dependencies(glados_vkrt glados_shaders)
target_link_libraries(glados_vkrt PRIVATE Vulkan::Vulkan glfw)
set(GLADOS_FFX_SDK "" CACHE PATH "FidelityFX Linux sdk directory")
set(GLADOS_FFX_LIB "" CACHE FILEPATH "Built FidelityFX Vulkan backend")
if(GLADOS_FFX_SDK)
  target_include_directories(glados_vkrt SYSTEM PRIVATE "${GLADOS_FFX_SDK}/include")
  target_compile_options(glados_vkrt PRIVATE -include "${GLADOS_FFX_SDK}/src/backends/vk/ffx_posix_compat.h")
  target_compile_definitions(glados_vkrt PRIVATE GLADOS_FSR3)
  target_link_libraries(glados_vkrt PRIVATE "${GLADOS_FFX_LIB}")
  set_target_properties(glados_vkrt PROPERTIES BUILD_WITH_INSTALL_RPATH TRUE INSTALL_RPATH "$ORIGIN")
endif()
set(GLADOS_DLSS_SDK "" CACHE PATH "Local NVIDIA DLSS SDK root (Linux x86_64)")
if(GLADOS_DLSS_SDK)
  target_include_directories(glados_vkrt SYSTEM PRIVATE "${GLADOS_DLSS_SDK}/include")
  target_link_libraries(glados_vkrt PRIVATE "${GLADOS_DLSS_SDK}/lib/Linux_x86_64/libnvsdk_ngx.a" ${CMAKE_DL_LIBS})
  target_compile_definitions(glados_vkrt PRIVATE GLADOS_DLSS="${GLADOS_DLSS_SDK}")
endif()
target_compile_definitions(glados_vkrt PRIVATE
  GLADOS_SHADER_DIR="${CMAKE_CURRENT_BINARY_DIR}/shaders"
)

if (MSVC)
  target_compile_options(glados_vkrt PRIVATE /W4 /permissive-)
else()
  target_compile_options(glados_vkrt PRIVATE -Wall -Wextra -Wpedantic)
endif()
