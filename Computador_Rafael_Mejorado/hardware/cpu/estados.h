#ifndef BYTECOMPRESS8_ESTADOS_CPU_H
#define BYTECOMPRESS8_ESTADOS_CPU_H

#include <cstdint>

namespace bc8 {

// Estados de la etapa de ejecucion (unidad de control).
enum class EstadoCpu : uint8_t {
    INACTIVA = 0,
    EJECUTAR,
    LEER_MEMORIA,
    CONFIRMAR_MEMORIA,
    ESCRIBIR_MEMORIA,
    ESCRIBIR_PILA,
    LEER_PILA,
    CONFIRMAR_PILA,
    LLAMADA_ALTA,
    LLAMADA_BAJA,
    CONFIRMAR_LLAMADA,
    RETORNO_BAJO,
    RETORNO_ALTO,
    CONFIRMAR_RETORNO,
    LEER_IO,
    CONFIRMAR_LEER_IO,
    ESCRIBIR_IO,
    DETENIDA
};

// Estados de la etapa de busqueda (fetch) del pipeline.
enum class EstadoBusqueda : uint8_t {
    ESPERAR_RANURA = 0,
    BUSCAR_PRIMERO,
    BUSCAR_SEGUNDO,
    BUSCAR_TERCERO
};

} // namespace bc8

#endif // BYTECOMPRESS8_ESTADOS_CPU_H
