#ifndef BYTECOMPRESS8_TYPES_H
#define BYTECOMPRESS8_TYPES_H

#include <systemc.h>
#include <cstdint>
#include <string>

namespace bc8 {

// ============================================================================
// Tipos fundamentales de la arquitectura ByteCompress-8
// ============================================================================

// Ancho de datos general y ALU: 8 bits
using dato_t = sc_dt::sc_uint<8>;
using byte_t = uint8_t;
using sbyte_t = int8_t;

// Ancho de direccionamiento para memorias de 1 KiB: 10 bits (0x000 - 0x3FF)
using direccion_t = sc_dt::sc_uint<10>;
using direccion_cruda_t = uint16_t;

// Identificadores de registros de propósito general (2 bits: R0 - R3)
using id_reg_t = sc_dt::sc_uint<2>;

enum IndiceRegistro : uint8_t {
    REG_R0 = 0,
    REG_R1 = 1,
    REG_R2 = 2,
    REG_R3 = 3
};

// Identificadores de registros de dirección de 10 bits (AR0, AR1)
enum IndiceRegistroDireccion : uint8_t {
    REG_AR0 = 0,
    REG_AR1 = 1
};

// Dimensiones de memoria según la arquitectura Harvard
constexpr size_t TAMANO_MEM_INSTRUCCIONES_BYTES = 1024; // 1 KiB Memoria de instrucciones
constexpr size_t TAMANO_MEM_DATOS_BYTES  = 1024; // 1 KiB Memoria de datos

// Máscaras y límites de direccionamiento (10 bits)
constexpr direccion_cruda_t MASCARA_DIRECCION = 0x03FF;      // 10 bits: 0 a 1023
constexpr direccion_cruda_t DIRECCION_MAXIMA  = 0x03FF;

// Banderas de estado de la CPU
struct Banderas {
    bool cero     = false; // Z: Resultado igual a cero
    bool acarreo    = false; // C: Acarreo o préstamo
    bool negativo = false; // N: Signo (bit 7 activo)
    bool desbordamiento = false; // V: Desbordamiento en complemento a dos
};

// Selector de operacion de la ALU (4 bits: hasta 16 codigos)
using op_alu_t = sc_dt::sc_uint<4>;

// Codigos de operacion de la ALU (Fase 4)
// Los codigos 0x9 a 0xF quedan reservados y se comportan como NOP determinista.
enum OperacionAlu : uint8_t {
    ALU_ADD = 0x0, // A + B
    ALU_SUB = 0x1, // A - B
    ALU_INC = 0x2, // A + 1
    ALU_DEC = 0x3, // A - 1
    ALU_AND = 0x4, // A & B
    ALU_OR  = 0x5, // A | B
    ALU_XOR = 0x6, // A ^ B
    ALU_NOT = 0x7, // ~A
    ALU_CMP = 0x8  // A - B, solo banderas (resultado descartable por la CPU)
};

// ============================================================================
// Mapa de Memoria de Datos de Referencia (1 KiB / 1024 bytes)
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
    // 0x000–0x080: Buffer de entrada (129 bytes)
    static constexpr direccion_cruda_t INICIO_BUFFER_ENTRADA  = 0x000;
    static constexpr direccion_cruda_t FIN_BUFFER_ENTRADA    = 0x080;
    static constexpr size_t     TAMANO_BUFFER_ENTRADA   = 129;

    // 0x081–0x101: Buffer de salida (129 bytes)
    static constexpr direccion_cruda_t INICIO_BUFFER_SALIDA = 0x081;
    static constexpr direccion_cruda_t FIN_BUFFER_SALIDA   = 0x101;
    static constexpr size_t     TAMANO_BUFFER_SALIDA  = 129;

    // 0x102–0x17F: Metadatos y variables (126 bytes)
    static constexpr direccion_cruda_t INICIO_METADATOS      = 0x102;
    static constexpr direccion_cruda_t FIN_METADATOS        = 0x17F;
    static constexpr size_t     TAMANO_METADATOS       = 126;

    // 0x180–0x1FF: Pila (128 bytes)
    static constexpr direccion_cruda_t INICIO_PILA         = 0x180;
    static constexpr direccion_cruda_t FIN_PILA           = 0x1FF;
    static constexpr size_t     TAMANO_PILA          = 128;
    static constexpr direccion_cruda_t SP_INICIAL_PILA       = 0x200; // Pila vacia (un byte sobre STACK_END)

    // 0x200–0x3FF: Espacio libre (512 bytes)
    static constexpr direccion_cruda_t INICIO_ESPACIO_LIBRE    = 0x200;
    static constexpr direccion_cruda_t FIN_ESPACIO_LIBRE      = 0x3FF;
    static constexpr size_t     TAMANO_ESPACIO_LIBRE     = 512;

    // Metodo helper para clasificar una direccion
    static inline RegionMemoria::Tipo obtener_region(direccion_cruda_t direccion) {
        if (direccion >= TAMANO_MEM_DATOS_BYTES) return RegionMemoria::FUERA_DE_RANGO;
        if (direccion <= FIN_BUFFER_ENTRADA) return RegionMemoria::BUFFER_ENTRADA;
        if (direccion <= FIN_BUFFER_SALIDA) return RegionMemoria::BUFFER_SALIDA;
        if (direccion <= FIN_METADATOS) return RegionMemoria::VARIABLES_METADATOS;
        if (direccion <= FIN_PILA) return RegionMemoria::PILA;
        return RegionMemoria::ESPACIO_LIBRE;
    }
};

// Parámetros temporales de simulación de referencia
constexpr double PERIODO_RELOJ_PREDETERMINADO_NS = 10.0; // 100 MHz de referencia

} // namespace bc8

#endif // BYTECOMPRESS8_TYPES_H
