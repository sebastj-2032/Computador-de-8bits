#ifndef BYTECOMPRESS8_TIPOS_H
#define BYTECOMPRESS8_TIPOS_H

#include <systemc.h>
#include <cstddef>
#include <cstdint>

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

// Identificadores de registros de proposito general (2 bits: R0 - R3)
using id_reg_t = sc_dt::sc_uint<2>;

enum IndiceRegistro : uint8_t {
    REG_R0 = 0,
    REG_R1 = 1,
    REG_R2 = 2,
    REG_R3 = 3
};

// Identificadores de registros de direccion de 10 bits (AR0, AR1)
enum IndiceRegistroDireccion : uint8_t {
    REG_AR0 = 0,
    REG_AR1 = 1
};

// Dimensiones de memoria segun la arquitectura Harvard
constexpr size_t TAMANO_MEM_INSTRUCCIONES_BYTES = 1024; // 1 KiB Memoria de instrucciones
constexpr size_t TAMANO_MEM_DATOS_BYTES  = 1024; // 1 KiB Memoria de datos

// Mascaras y limites de direccionamiento (10 bits)
constexpr direccion_cruda_t MASCARA_DIRECCION = 0x03FF;      // 10 bits: 0 a 1023
constexpr direccion_cruda_t DIRECCION_MAXIMA  = 0x03FF;

// Banderas de estado de la CPU
struct Banderas {
    bool cero     = false; // Z: Resultado igual a cero
    bool acarreo    = false; // C: Acarreo o prestamo
    bool negativo = false; // N: Signo (bit 7 activo)
    bool desbordamiento = false; // V: Desbordamiento en complemento a dos
};

// Parametros temporales de simulacion de referencia
constexpr double PERIODO_RELOJ_PREDETERMINADO_NS = 10.0; // 100 MHz de referencia

} // namespace bc8

#endif // BYTECOMPRESS8_TIPOS_H
