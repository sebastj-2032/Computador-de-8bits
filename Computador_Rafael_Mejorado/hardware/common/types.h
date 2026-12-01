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
using data_t = sc_dt::sc_uint<8>;
using byte_t = uint8_t;
using sbyte_t = int8_t;

// Ancho de direccionamiento para memorias de 1 KiB: 10 bits (0x000 - 0x3FF)
using addr_t = sc_dt::sc_uint<10>;
using raw_addr_t = uint16_t;

// Identificadores de registros de propósito general (2 bits: R0 - R3)
using reg_id_t = sc_dt::sc_uint<2>;

enum RegisterIndex : uint8_t {
    REG_R0 = 0,
    REG_R1 = 1,
    REG_R2 = 2,
    REG_R3 = 3
};

// Identificadores de registros de dirección de 10 bits (AR0, AR1)
enum AddrRegisterIndex : uint8_t {
    REG_AR0 = 0,
    REG_AR1 = 1
};

// Dimensiones de memoria según la arquitectura Harvard
constexpr size_t INSTR_MEM_SIZE_BYTES = 1024; // 1 KiB Memoria de instrucciones
constexpr size_t DATA_MEM_SIZE_BYTES  = 1024; // 1 KiB Memoria de datos

// Máscaras y límites de direccionamiento (10 bits)
constexpr raw_addr_t ADDR_MASK = 0x03FF;      // 10 bits: 0 a 1023
constexpr raw_addr_t ADDR_MAX  = 0x03FF;

// Banderas de estado de la CPU
struct Flags {
    bool zero     = false; // Z: Resultado igual a cero
    bool carry    = false; // C: Acarreo o préstamo
    bool negative = false; // N: Signo (bit 7 activo)
    bool overflow = false; // V: Desbordamiento en complemento a dos
};

// Selector de operacion de la ALU (4 bits: hasta 16 codigos)
using alu_op_t = sc_dt::sc_uint<4>;

// Codigos de operacion de la ALU (Fase 4)
// Los codigos 0x9 a 0xF quedan reservados y se comportan como NOP determinista.
enum AluOp : uint8_t {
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
struct MemoryRegion {
    enum Type {
        INPUT_BUFFER,
        OUTPUT_BUFFER,
        METADATA_VARS,
        STACK,
        FREE_SPACE,
        OUT_OF_BOUNDS
    };
};

struct DataMemoryMap {
    // 0x000–0x080: Buffer de entrada (129 bytes)
    static constexpr raw_addr_t INPUT_BUFFER_START  = 0x000;
    static constexpr raw_addr_t INPUT_BUFFER_END    = 0x080;
    static constexpr size_t     INPUT_BUFFER_SIZE   = 129;

    // 0x081–0x101: Buffer de salida (129 bytes)
    static constexpr raw_addr_t OUTPUT_BUFFER_START = 0x081;
    static constexpr raw_addr_t OUTPUT_BUFFER_END   = 0x101;
    static constexpr size_t     OUTPUT_BUFFER_SIZE  = 129;

    // 0x102–0x17F: Metadatos y variables (126 bytes)
    static constexpr raw_addr_t METADATA_START      = 0x102;
    static constexpr raw_addr_t METADATA_END        = 0x17F;
    static constexpr size_t     METADATA_SIZE       = 126;

    // 0x180–0x1FF: Pila (128 bytes)
    static constexpr raw_addr_t STACK_START         = 0x180;
    static constexpr raw_addr_t STACK_END           = 0x1FF;
    static constexpr size_t     STACK_SIZE          = 128;
    static constexpr raw_addr_t STACK_INIT_SP       = 0x200; // Pila vacia (un byte sobre STACK_END)

    // 0x200–0x3FF: Espacio libre (512 bytes)
    static constexpr raw_addr_t FREE_SPACE_START    = 0x200;
    static constexpr raw_addr_t FREE_SPACE_END      = 0x3FF;
    static constexpr size_t     FREE_SPACE_SIZE     = 512;

    // Metodo helper para clasificar una direccion
    static inline MemoryRegion::Type get_region(raw_addr_t addr) {
        if (addr >= DATA_MEM_SIZE_BYTES) return MemoryRegion::OUT_OF_BOUNDS;
        if (addr <= INPUT_BUFFER_END) return MemoryRegion::INPUT_BUFFER;
        if (addr <= OUTPUT_BUFFER_END) return MemoryRegion::OUTPUT_BUFFER;
        if (addr <= METADATA_END) return MemoryRegion::METADATA_VARS;
        if (addr <= STACK_END) return MemoryRegion::STACK;
        return MemoryRegion::FREE_SPACE;
    }
};

// Parámetros temporales de simulación de referencia
constexpr double DEFAULT_CLOCK_PERIOD_NS = 10.0; // 100 MHz de referencia

} // namespace bc8

#endif // BYTECOMPRESS8_TYPES_H
