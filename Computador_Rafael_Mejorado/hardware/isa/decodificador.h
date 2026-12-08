#ifndef BYTECOMPRESS8_DECODIFICADOR_H
#define BYTECOMPRESS8_DECODIFICADOR_H

#include <cstddef>
#include <cstdint>
#include "hardware/isa/isa.h"

namespace bc8 {
namespace isa {

// ============================================================================
// Decodificador de referencia para la ISA v2.1 de 1/2/3 bytes (ADR-013/014).
//
// Implementa EXCLUSIVAMENTE la decodificacion descrita en docs/ISA.md. No
// implementa la CPU; es un decodificador puro que sirve de base a la unidad de
// control. Las definiciones del repertorio estan en `isa.h`.
// ============================================================================

// ----------------------------------------------------------------------------
// Errores de decodificacion
//
// LONGITUD_INVALIDA, TRUNCADA, CODIGO_RESERVADO y NO_CANONICA corresponden a
// instruction_error. DESTINO_INVALIDO y FUERA_DE_RANGO corresponden a
// instruction_address_error. El error de pila depende del valor de SP y lo
// genera la unidad de control, no el decodificador.
// Ningun error consume la instruccion: la CPU debe tratarla como no ejecutable.
// ----------------------------------------------------------------------------
enum class ErrorDecodificacion : uint8_t {
    NINGUNO = 0,
    LONGITUD_INVALIDA,     // LL = 11: longitud no definida.
    TRUNCADA,              // Faltan bytes para la longitud declarada.
    CODIGO_RESERVADO,      // Opcode o subopcode no definido en su clase.
    NO_CANONICA,           // Bits reservados no nulos o wb incoherente.
    DESTINO_INVALIDO,      // Destino/retorno de control fuera de 0x000..0x3FE.
    FUERA_DE_RANGO        // La busqueda no cabe en 0x000..0x3FE.
};

// ----------------------------------------------------------------------------
// Instruccion decodificada
//
// Campos no usados por una operacion valen 0. El consumidor debe comprobar
// es_valida() antes de usar cualquier campo. `longitud` es la longitud
// declarada por el prefijo (1, 2 o 3); vale 0 si el prefijo es invalido.
// ----------------------------------------------------------------------------
struct InstruccionDecodificada {
    Operacion op = Operacion::INVALIDA;
    uint8_t longitud = 0;      // 1, 2, 3; 0 si LL=11 o no hay bytes.
    uint8_t rd = 0;            // Registro GPR destino (0..3).
    uint8_t rs = 0;            // Registro GPR fuente (0..3).
    uint8_t ar = 0;            // Registro de direccion (0 = AR0, 1 = AR1).
    uint16_t dir10 = 0;        // Direccion/inmediato de 10 bits (0..0x3FF).
    uint8_t inm8 = 0;          // Inmediato de 8 bits.
    uint8_t puerto8 = 0;       // Puerto de E/S aislada.
    OperacionAlu operacion_alu = OperacionAlu::ADD; // Operacion de la ALU.
    bool escritura_registro = false;  // true: escribe Rd; false: solo banderas (CMP).
    ErrorDecodificacion error = ErrorDecodificacion::NINGUNO;

    bool es_valida() const { return error == ErrorDecodificacion::NINGUNO; }
};

inline const char* nombre_error_decodificacion(ErrorDecodificacion e) {
    switch (e) {
        case ErrorDecodificacion::NINGUNO:            return "NONE";
        case ErrorDecodificacion::LONGITUD_INVALIDA:  return "INVALID_LENGTH";
        case ErrorDecodificacion::TRUNCADA:           return "TRUNCATED";
        case ErrorDecodificacion::CODIGO_RESERVADO:   return "RESERVED_OPCODE";
        case ErrorDecodificacion::NO_CANONICA:        return "NON_CANONICAL";
        case ErrorDecodificacion::DESTINO_INVALIDO:   return "INVALID_TARGET";
        case ErrorDecodificacion::FUERA_DE_RANGO:     return "OUT_OF_RANGE";
        default:                                      return "?";
    }
}

// ----------------------------------------------------------------------------
// Decodificacion
//
// bytes      : puntero al primer byte de la instruccion.
// disponibles: bytes disponibles desde `bytes` (puede ser mayor que length).
// pc         : direccion real del primer byte dentro de la memoria de
//              instrucciones. Se necesita para validar el fin de memoria y el
//              retorno de CALL. Para decodificar un buffer aislado se puede
//              usar el valor por defecto 0.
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
                d.operacion_alu = (OperacionAlu)codigo_alu;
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

#endif // BYTECOMPRESS8_DECODIFICADOR_H
