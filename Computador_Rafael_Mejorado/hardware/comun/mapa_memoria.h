#ifndef BYTECOMPRESS8_MAPA_MEMORIA_H
#define BYTECOMPRESS8_MAPA_MEMORIA_H

#include <cstddef>
#include <cstdint>
#include "hardware/comun/tipos.h"

namespace bc8 {

// ============================================================================
// Mapa de Memoria de Datos de referencia (1 KiB / 1024 bytes)
//
// Es un mapa descriptivo: no impone permisos ni proteccion (no es una MMU).
// ============================================================================
struct RegionMemoria {
    enum Tipo {
        BUFFER_ENTRADA,
        BUFFER_SALIDA,
        VARIABLES_METADATOS,
        PILA,
        ESPACIO_LIBRE,
        FUERA_DE_RANGO
    };
};

struct MapaMemoriaDatos {
    // 0x000-0x080: Buffer de entrada (129 bytes)
    static constexpr direccion_cruda_t INICIO_BUFFER_ENTRADA = 0x000;
    static constexpr direccion_cruda_t FIN_BUFFER_ENTRADA    = 0x080;
    static constexpr size_t            TAMANO_BUFFER_ENTRADA = 129;

    // 0x081-0x101: Buffer de salida (129 bytes)
    static constexpr direccion_cruda_t INICIO_BUFFER_SALIDA = 0x081;
    static constexpr direccion_cruda_t FIN_BUFFER_SALIDA    = 0x101;
    static constexpr size_t            TAMANO_BUFFER_SALIDA = 129;

    // 0x102-0x17F: Metadatos y variables (126 bytes)
    static constexpr direccion_cruda_t INICIO_METADATOS = 0x102;
    static constexpr direccion_cruda_t FIN_METADATOS    = 0x17F;
    static constexpr size_t            TAMANO_METADATOS = 126;

    // 0x180-0x1FF: Pila (128 bytes)
    static constexpr direccion_cruda_t INICIO_PILA       = 0x180;
    static constexpr direccion_cruda_t FIN_PILA          = 0x1FF;
    static constexpr size_t            TAMANO_PILA       = 128;
    static constexpr direccion_cruda_t SP_INICIAL_PILA   = 0x200; // Pila vacia

    // 0x200-0x3FF: Espacio libre (512 bytes)
    static constexpr direccion_cruda_t INICIO_ESPACIO_LIBRE = 0x200;
    static constexpr direccion_cruda_t FIN_ESPACIO_LIBRE    = 0x3FF;
    static constexpr size_t            TAMANO_ESPACIO_LIBRE = 512;

    static inline RegionMemoria::Tipo obtener_region(direccion_cruda_t direccion) {
        if (direccion >= TAMANO_MEM_DATOS_BYTES) return RegionMemoria::FUERA_DE_RANGO;
        if (direccion <= FIN_BUFFER_ENTRADA) return RegionMemoria::BUFFER_ENTRADA;
        if (direccion <= FIN_BUFFER_SALIDA) return RegionMemoria::BUFFER_SALIDA;
        if (direccion <= FIN_METADATOS) return RegionMemoria::VARIABLES_METADATOS;
        if (direccion <= FIN_PILA) return RegionMemoria::PILA;
        return RegionMemoria::ESPACIO_LIBRE;
    }
};

} // namespace bc8

#endif // BYTECOMPRESS8_MAPA_MEMORIA_H
