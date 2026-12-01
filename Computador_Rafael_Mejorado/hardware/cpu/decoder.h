#ifndef BYTECOMPRESS8_DECODER_H
#define BYTECOMPRESS8_DECODER_H

#include <cstddef>
#include <cstdint>
#include "hardware/common/types.h"

namespace bc8 {
namespace isa {

// ============================================================================
// Decodificador de referencia para la ISA v2.1 de 1/2/3 bytes (ADR-013/014)
//
// Esta cabecera implementa EXCLUSIVAMENTE la decodificacion descrita en
// docs/ISA.md. No implementa la CPU; es un decodificador puro para validar la
// codificacion y servir de base a la futura unidad de control.
//
// Formato del primer byte:
//   b0[7:6] = LL   (00 = 1 byte, 01 = 2 bytes, 10 = 3 bytes, 11 = invalido)
//   b0[5:2] = opcode (se interpreta dentro de la clase de longitud)
//   b0[1:0] = P1 P0  (registro R en 1 byte; bits altos del payload en 2/3)
//
// Payload (big-endian dentro de la instruccion):
//   2 bytes: p[9:0]  = {b0[1:0], b1}
//   3 bytes: p[17:0] = {b0[1:0], b1, b2}
//
// No hay alineacion obligatoria. Toda instruccion debe caber integramente
// entre 0x000 y 0x3FE; 0x3FF es un byte centinela que nunca inicia ni forma
// parte de una instruccion.
// ============================================================================

// Ultima direccion que puede contener un byte de instruccion.
constexpr uint16_t ULTIMO_BYTE_INSTRUCCION = 0x3FE;
// Direccion reservada / centinela de fin de memoria de instrucciones.
constexpr uint16_t CENTINELA_INSTRUCCION = 0x3FF;
// Numero maximo de bytes de imagen ejecutable (0x000..0x3FE).
constexpr std::size_t MAX_BYTES_IMAGEN = (std::size_t)ULTIMO_BYTE_INSTRUCCION + 1u;

// ----------------------------------------------------------------------------
// Repertorio. Cada valor identifica una operacion ya decodificada.
// ----------------------------------------------------------------------------
enum class Operacion : uint8_t {
    INVALIDA = 0,

    // Instrucciones de 1 byte
    INC,
    DEC,
    NOT,
    PUSH,
    POP,
    RET,
    NOP,
    HALT,
    INC_AR,

    // Instrucciones de 2 bytes
    ALU,
    MOV,
    LDI,
    LDI10_AR0,
    LDI10_AR1,
    JMP,
    JZ,
    JNZ,
    JC,
    JNC,
    CALL,
    LOAD_IND,
    STORE_IND,
    IN_PORT,
    OUT_PORT,

    // Instrucciones de 3 bytes
    LOAD_DIR,
    STORE_DIR
};

// Codigos de operacion de la ALU dentro del opcode ALU (3 bits).
// No se reutiliza bc8::AluOp (4 bits) porque la ISA candidata usa otra tabla.
enum class OperacionAlu8 : uint8_t {
    ADD = 0,
    SUB = 1,
    AND = 2,
    OR  = 3,
    XOR = 4,
    CMP = 5
};

// Traduce el subopcode de la ISA al selector de la ALU ya implementada.
// Devuelve false para valores fuera del repertorio y no altera `operacion_salida`.
inline bool a_operacion_alu_hardware(OperacionAlu8 op, bc8::OperacionAlu& operacion_salida) {
    switch (op) {
        case OperacionAlu8::ADD: operacion_salida = bc8::ALU_ADD; return true;
        case OperacionAlu8::SUB: operacion_salida = bc8::ALU_SUB; return true;
        case OperacionAlu8::AND: operacion_salida = bc8::ALU_AND; return true;
        case OperacionAlu8::OR:  operacion_salida = bc8::ALU_OR;  return true;
        case OperacionAlu8::XOR: operacion_salida = bc8::ALU_XOR; return true;
        case OperacionAlu8::CMP: operacion_salida = bc8::ALU_CMP; return true;
        default: return false;
    }
}

// ----------------------------------------------------------------------------
// Errores de decodificacion
//
// INVALID_LENGTH, TRUNCATED, RESERVED_OPCODE y NON_CANONICAL corresponden a
// instruction_error. INVALID_TARGET y OUT_OF_RANGE corresponden a
// instruction_address_error. stack_error es un error de ejecucion que depende
// del valor de SP y no puede detectarse al decodificar: lo genera la CU.
// Ningun error consume la instruccion: la CPU debe tratarla como no ejecutable.
// ----------------------------------------------------------------------------
enum class ErrorDecodificacion : uint8_t {
    NINGUNO = 0,
    LONGITUD_INVALIDA,     // LL = 11: longitud no definida.
    TRUNCADA,          // Faltan bytes para la longitud declarada.
    CODIGO_RESERVADO,    // Opcode o subopcode no definido en su clase.
    NO_CANONICA,      // Bits reservados no nulos o wb incoherente.
    DESTINO_INVALIDO,     // Destino/retorno de control fuera de 0x000..0x3FE.
    FUERA_DE_RANGO        // La busqueda no cabe en 0x000..0x3FE.
};

// ----------------------------------------------------------------------------
// Instruccion decodificada
//
// Campos no usados por una operacion valen 0. El consumidor debe comprobar
// ok() antes de usar cualquier campo. `length` es la longitud declarada por
// el prefijo (1, 2 o 3); vale 0 si el prefijo es invalido.
// ----------------------------------------------------------------------------
struct InstruccionDecodificada {
    Operacion op = Operacion::INVALIDA;
    uint8_t longitud = 0;      // 1, 2, 3; 0 si LL=11 o no hay bytes.
    uint8_t rd = 0;          // Registro GPR destino (0..3).
    uint8_t rs = 0;          // Registro GPR fuente (0..3).
    uint8_t ar = 0;          // Registro de direccion (0 = AR0, 1 = AR1).
    uint16_t dir10 = 0;     // Direccion/inmediato de 10 bits (0..0x3FF).
    uint8_t inm8 = 0;        // Inmediato de 8 bits.
    uint8_t puerto8 = 0;       // Puerto de E/S aislada.
    OperacionAlu8 operacion_alu = OperacionAlu8::ADD; // Operacion de la ALU.
    bool escritura_registro = false;  // true: escribe Rd; false: solo banderas (CMP).
    ErrorDecodificacion error = ErrorDecodificacion::NINGUNO;

    bool es_valida() const { return error == ErrorDecodificacion::NINGUNO; }
};

// ----------------------------------------------------------------------------
// Longitud declarada por el primer byte. Devuelve 0 si LL = 11.
// ----------------------------------------------------------------------------
inline uint8_t longitud_instruccion(uint8_t b0) {
    switch ((b0 >> 6) & 0x03u) {
        case 0x0: return 1;
        case 0x1: return 2;
        case 0x2: return 3;
        default:  return 0; // 0x3: longitud reservada / invalida
    }
}

// ----------------------------------------------------------------------------
// Nombres para diagnostico (pruebas y trazas). No afectan a la semantica.
// ----------------------------------------------------------------------------
inline const char* nombre_operacion(Operacion op) {
    switch (op) {
        case Operacion::INVALIDA:    return "INVALID";
        case Operacion::INC:        return "INC";
        case Operacion::DEC:        return "DEC";
        case Operacion::NOT:        return "NOT";
        case Operacion::PUSH:       return "PUSH";
        case Operacion::POP:        return "POP";
        case Operacion::RET:        return "RET";
        case Operacion::NOP:        return "NOP";
        case Operacion::HALT:       return "HALT";
        case Operacion::INC_AR:     return "INC ARx";
        case Operacion::ALU:        return "ALU";
        case Operacion::MOV:        return "MOV";
        case Operacion::LDI:        return "LDI";
        case Operacion::LDI10_AR0:  return "LDI10 AR0";
        case Operacion::LDI10_AR1:  return "LDI10 AR1";
        case Operacion::JMP:        return "JMP";
        case Operacion::JZ:         return "JZ";
        case Operacion::JNZ:        return "JNZ";
        case Operacion::JC:         return "JC";
        case Operacion::JNC:        return "JNC";
        case Operacion::CALL:       return "CALL";
        case Operacion::LOAD_IND:   return "LOAD [ARx]";
        case Operacion::STORE_IND:  return "STORE [ARx]";
        case Operacion::IN_PORT:    return "IN";
        case Operacion::OUT_PORT:   return "OUT";
        case Operacion::LOAD_DIR:   return "LOAD [addr10]";
        case Operacion::STORE_DIR:  return "STORE [addr10]";
        default:             return "?";
    }
}

inline const char* nombre_operacion_alu8(OperacionAlu8 op) {
    switch (op) {
        case OperacionAlu8::ADD: return "ADD";
        case OperacionAlu8::SUB: return "SUB";
        case OperacionAlu8::AND: return "AND";
        case OperacionAlu8::OR:  return "OR";
        case OperacionAlu8::XOR: return "XOR";
        case OperacionAlu8::CMP: return "CMP";
        default:          return "?";
    }
}

inline const char* nombre_error_decodificacion(ErrorDecodificacion e) {
    switch (e) {
        case ErrorDecodificacion::NINGUNO:            return "NONE";
        case ErrorDecodificacion::LONGITUD_INVALIDA:  return "INVALID_LENGTH";
        case ErrorDecodificacion::TRUNCADA:       return "TRUNCATED";
        case ErrorDecodificacion::CODIGO_RESERVADO: return "RESERVED_OPCODE";
        case ErrorDecodificacion::NO_CANONICA:   return "NON_CANONICAL";
        case ErrorDecodificacion::DESTINO_INVALIDO:  return "INVALID_TARGET";
        case ErrorDecodificacion::FUERA_DE_RANGO:    return "OUT_OF_RANGE";
        default:                           return "?";
    }
}

// ----------------------------------------------------------------------------
// Decodificacion
//
// bytes     : puntero al primer byte de la instruccion.
// available : bytes disponibles desde `bytes` (puede ser mayor que length).
// pc        : direccion real del primer byte dentro de la memoria de
//             instrucciones. Se necesita para validar el fin de memoria y el
//             retorno de CALL. Para decodificar un buffer aislado se puede
//             usar el valor por defecto 0.
//
// El orden de validacion es:
//   1. Rango de la direccion inicial, antes de acceder al buffer.
//   2. Longitud declarada (LL).
//   3. Limites de la memoria de instrucciones (fetch completo).
//   4. Disponibilidad de bytes dentro del rango de memoria.
//   5. Canonicidad de campos.
//   6. Rango de destinos/retorno de control.
// ----------------------------------------------------------------------------
inline InstruccionDecodificada decodificar(const uint8_t* bytes, std::size_t disponibles,
                                 uint16_t pc = 0) {
    InstruccionDecodificada d;

    if (pc > ULTIMO_BYTE_INSTRUCCION) {
        d.error = ErrorDecodificacion::FUERA_DE_RANGO;
        return d;
    }
    if (bytes == nullptr || disponibles == 0) {
        d.error = ErrorDecodificacion::TRUNCADA;
        return d;
    }

    const uint8_t b0 = bytes[0];
    const uint8_t ll = (uint8_t)((b0 >> 6) & 0x03u);
    if (ll == 0x3) {
        d.error = ErrorDecodificacion::LONGITUD_INVALIDA;
        return d;
    }

    d.longitud = (ll == 0x0) ? 1 : ((ll == 0x1) ? 2 : 3);
    // Una instruccion debe ocupar bytes entre 0x000 y 0x3FE.
    const uint32_t ultimo_byte = (uint32_t)pc + (uint32_t)d.longitud - 1u;
    if (pc > ULTIMO_BYTE_INSTRUCCION || ultimo_byte > ULTIMO_BYTE_INSTRUCCION) {
        d.error = ErrorDecodificacion::FUERA_DE_RANGO;
        return d;
    }
    if (disponibles < d.longitud) {
        d.error = ErrorDecodificacion::TRUNCADA;
        return d;
    }

    const uint8_t opcode = (uint8_t)((b0 >> 2) & 0x0Fu);

    // ---------------------------------------------------------------- 1 byte
    if (ll == 0x0) {
        const uint8_t r = (uint8_t)(b0 & 0x03u);
        switch (opcode) {
            case 0x0: d.op = Operacion::INC;  d.rd = r; break;
            case 0x1: d.op = Operacion::DEC;  d.rd = r; break;
            case 0x2: d.op = Operacion::NOT;  d.rd = r; break;
            case 0x3: d.op = Operacion::PUSH; d.rs = r; break;
            case 0x4: d.op = Operacion::POP;  d.rd = r; break;
            case 0x5:
                if (r != 0) { d.error = ErrorDecodificacion::NO_CANONICA; return d; }
                d.op = Operacion::RET;
                break;
            case 0x6:
                if (r != 0) { d.error = ErrorDecodificacion::NO_CANONICA; return d; }
                d.op = Operacion::NOP;
                break;
            case 0x7:
                if (r != 0) { d.error = ErrorDecodificacion::NO_CANONICA; return d; }
                d.op = Operacion::HALT;
                break;
            case 0x8:
                if ((r & 0x02u) != 0) {
                    d.error = ErrorDecodificacion::NO_CANONICA;
                    return d;
                }
                d.op = Operacion::INC_AR;
                d.ar = (uint8_t)(r & 0x01u);
                break;
            default:
                d.error = ErrorDecodificacion::CODIGO_RESERVADO;
                return d;
        }
        return d;
    }

    // ---------------------------------------------------------------- 2 bytes
    if (ll == 0x1) {
        const uint16_t p = (uint16_t)(((uint16_t)(b0 & 0x03u) << 8) | bytes[1]);

        switch (opcode) {
            case 0x0: { // ALU
                const uint8_t codigo_alu = (uint8_t)((p >> 7) & 0x07u);
                d.rd = (uint8_t)((p >> 5) & 0x03u);
                d.rs = (uint8_t)((p >> 3) & 0x03u);
                d.escritura_registro = ((p >> 2) & 0x01u) != 0;
                if ((p & 0x0003u) != 0) {
                    d.error = ErrorDecodificacion::NO_CANONICA;
                    return d;
                }
                if (codigo_alu > 5) {
                    d.error = ErrorDecodificacion::CODIGO_RESERVADO;
                    return d;
                }
                d.operacion_alu = (OperacionAlu8)codigo_alu;
                const bool escritura_esperada = (codigo_alu != 5);
                if (d.escritura_registro != escritura_esperada) {
                    d.error = ErrorDecodificacion::NO_CANONICA;
                    return d;
                }
                d.op = Operacion::ALU;
                break;
            }
            case 0x1: // MOV Rd,Rs
                d.rd = (uint8_t)((p >> 8) & 0x03u);
                d.rs = (uint8_t)((p >> 6) & 0x03u);
                if ((p & 0x003Fu) != 0) {
                    d.error = ErrorDecodificacion::NO_CANONICA;
                    return d;
                }
                d.op = Operacion::MOV;
                break;
            case 0x2: // LDI Rd,imm8
                d.rd = (uint8_t)((p >> 8) & 0x03u);
                d.inm8 = (uint8_t)(p & 0x00FFu);
                d.op = Operacion::LDI;
                break;
            case 0x3: // LDI10 AR0,addr10
                d.dir10 = (uint16_t)(p & 0x03FFu);
                d.ar = 0;
                d.op = Operacion::LDI10_AR0;
                break;
            case 0x4: // LDI10 AR1,addr10
                d.dir10 = (uint16_t)(p & 0x03FFu);
                d.ar = 1;
                d.op = Operacion::LDI10_AR1;
                break;
            case 0x5: // JMP addr10
            case 0x6: // JZ
            case 0x7: // JNZ
            case 0x8: // JC
            case 0x9: // JNC
                d.dir10 = (uint16_t)(p & 0x03FFu);
                if (d.dir10 > ULTIMO_BYTE_INSTRUCCION) {
                    d.error = ErrorDecodificacion::DESTINO_INVALIDO;
                    return d;
                }
                d.op = (opcode == 0x5) ? Operacion::JMP :
                       (opcode == 0x6) ? Operacion::JZ  :
                       (opcode == 0x7) ? Operacion::JNZ :
                       (opcode == 0x8) ? Operacion::JC  : Operacion::JNC;
                break;
            case 0xA: { // CALL addr10
                d.dir10 = (uint16_t)(p & 0x03FFu);
                if (d.dir10 > ULTIMO_BYTE_INSTRUCCION) {
                    d.error = ErrorDecodificacion::DESTINO_INVALIDO;
                    return d;
                }
                // El retorno es la direccion siguiente al CALL de 2 bytes.
                const uint32_t retorno = (uint32_t)pc + 2u;
                if (retorno > (uint32_t)ULTIMO_BYTE_INSTRUCCION) {
                    d.error = ErrorDecodificacion::DESTINO_INVALIDO;
                    return d;
                }
                d.op = Operacion::CALL;
                break;
            }
            case 0xB: // LOAD Rd,[ARx]
                d.rd = (uint8_t)((p >> 8) & 0x03u);
                d.ar = (uint8_t)((p >> 7) & 0x01u);
                if ((p & 0x007Fu) != 0) {
                    d.error = ErrorDecodificacion::NO_CANONICA;
                    return d;
                }
                d.op = Operacion::LOAD_IND;
                break;
            case 0xC: // STORE [ARx],Rs
                d.rs = (uint8_t)((p >> 8) & 0x03u);
                d.ar = (uint8_t)((p >> 7) & 0x01u);
                if ((p & 0x007Fu) != 0) {
                    d.error = ErrorDecodificacion::NO_CANONICA;
                    return d;
                }
                d.op = Operacion::STORE_IND;
                break;
            case 0xD: // IN Rd,port8
                d.rd = (uint8_t)((p >> 8) & 0x03u);
                d.puerto8 = (uint8_t)(p & 0x00FFu);
                d.op = Operacion::IN_PORT;
                break;
            case 0xE: // OUT port8,Rs
                d.rs = (uint8_t)((p >> 8) & 0x03u);
                d.puerto8 = (uint8_t)(p & 0x00FFu);
                d.op = Operacion::OUT_PORT;
                break;
            default: // 0xF reservado
                d.error = ErrorDecodificacion::CODIGO_RESERVADO;
                return d;
        }
        return d;
    }

    // ---------------------------------------------------------------- 3 bytes
    const uint32_t p = ((uint32_t)(b0 & 0x03u) << 16) |
                       ((uint32_t)bytes[1] << 8) |
                        (uint32_t)bytes[2];

    switch (opcode) {
        case 0x0: // LOAD Rd,[addr10]
            d.rd = (uint8_t)((p >> 16) & 0x03u);
            d.dir10 = (uint16_t)((p >> 6) & 0x03FFu);
            if ((p & 0x003Fu) != 0) {
                d.error = ErrorDecodificacion::NO_CANONICA;
                return d;
            }
            d.op = Operacion::LOAD_DIR;
            break;
        case 0x1: // STORE [addr10],Rs
            d.rs = (uint8_t)((p >> 16) & 0x03u);
            d.dir10 = (uint16_t)((p >> 6) & 0x03FFu);
            if ((p & 0x003Fu) != 0) {
                d.error = ErrorDecodificacion::NO_CANONICA;
                return d;
            }
            d.op = Operacion::STORE_DIR;
            break;
        default: // 0x2-0xF reservados
            d.error = ErrorDecodificacion::CODIGO_RESERVADO;
            return d;
    }
    return d;
}

} // namespace isa
} // namespace bc8

#endif // BYTECOMPRESS8_DECODER_H
