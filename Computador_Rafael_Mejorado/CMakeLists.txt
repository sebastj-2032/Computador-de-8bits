cmake_minimum_required(VERSION 3.20)
project(ByteCompress8 VERSION 0.1.0 LANGUAGES CXX)

# ==============================================================================
# Configuracion del estandar C++
# SystemC 3.0.2 en MSYS2 MinGW-w64 requiere C++20 (__cplusplus 202002L),
# mientras que en Linux/Ubuntu esta compilado con C++17 (__cplusplus 201703L).
# ==============================================================================
if (WIN32)
    set(CMAKE_CXX_STANDARD 20)
else()
    set(CMAKE_CXX_STANDARD 17)
endif()

set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Opciones recomendadas del compilador
if (CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    add_compile_options(-Wall -Wextra -pedantic -Wno-deprecated-declarations)
endif()

# ==============================================================================
# Localizacion y vinculacion de SystemC
# ==============================================================================
list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")
find_package(SystemC REQUIRED)

message(STATUS "SystemC Headers: ${SystemC_INCLUDE_DIRS}")
message(STATUS "SystemC Library: ${SystemC_LIBRARIES}")

# Inclusion global de la raiz del proyecto para referencias modulares relativas
include_directories(${CMAKE_CURRENT_SOURCE_DIR})

# ==============================================================================
# Punto de entrada de la simulacion de ByteCompress-8
# ==============================================================================
add_executable(bytecompress8_sim sim/sim_main.cpp)
target_link_libraries(bytecompress8_sim PRIVATE SystemC::systemc)

add_executable(bc8_validate tools/bc8_validate.cpp)

add_executable(bc8_run tools/bc8_run.cpp)
target_link_libraries(bc8_run PRIVATE SystemC::systemc)
target_compile_definitions(bc8_run PRIVATE BYTECOMPRESS8_VERSION="${PROJECT_VERSION}")
set_target_properties(bc8_run PROPERTIES OUTPUT_NAME bc8)

# ==============================================================================
# Habilitacion del framework de pruebas automatizadas (CTest)
# ==============================================================================
enable_testing()
add_subdirectory(tests)
