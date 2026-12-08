#ifndef BYTECOMPRESS8_ISA_H
#define BYTECOMPRESS8_ISA_H

#include <cstddef>
#include <cstdint>

namespace bc8 {

// Selector de operacion del bloque ALU de hardware (4 bits: hasta 16 codigos).
// Los codigos 0x9 a 0xF quedan reservados y se comportan como NOP determinista.
enum CodigoAlu : uint8_t {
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

namespace isa {

// ============================================================================
// ISA v2.1 de ByteCompress-8: definiciones de instrucciones y codificacion.
//
// Esta cabecera solo declara *que* instrucciones existen y como se codifican.
// La logica de decodificacion vive en `decodificador.h`; el ensamblado, en
// `ensamblador.h`.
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

// Operaciones aritmetico-logicas que puede pedir una instruccion ALU.
// El valor coincide con el subopcode de 3 bits almacenado en la instruccion.
enum class OperacionAlu : uint8_t {
    ADD = 0,
    SUB = 1,
    AND = 2,
    OR  = 3,
    XOR = 4,
    CMP = 5
};

// Traduce el subopcode de la ISA al selector del bloque ALU de hardware.
// Devuelve false para valores fuera del repertorio y no altera `salida`.
inline bool a_codigo_alu(OperacionAlu op, CodigoAlu& salida) {
    switch (op) {
        case OperacionAlu::ADD: salida = ALU_ADD; return true;
        case OperacionAlu::SUB: salida = ALU_SUB; return true;
        case OperacionAlu::AND: salida = ALU_AND; return true;
        case OperacionAlu::OR:  salida = ALU_OR;  return true;
        case OperacionAlu::XOR: salida = ALU_XOR; return true;
        case OperacionAlu::CMP: salida = ALU_CMP; return true;
        default: return false;
    }
}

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
        default:                    return "?";
    }
}

inline const char* nombre_operacion_alu(OperacionAlu op) {
    switch (op) {
        case OperacionAlu::ADD: return "ADD";
        case OperacionAlu::SUB: return "SUB";
        case OperacionAlu::AND: return "AND";
        case OperacionAlu::OR:  return "OR";
        case OperacionAlu::XOR: return "XOR";
        case OperacionAlu::CMP: return "CMP";
        default:                return "?";
    }
}

} // namespace isa
} // namespace bc8

#endif // BYTECOMPRESS8_ISA_H
