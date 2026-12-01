#include <systemc.h>
#include <cstdint>
#include <initializer_list>
#include <iostream>
#include <string>
#include <vector>
#include "hardware/cpu/decoder.h"
#include "hardware/cpu/assembler.h"

namespace {

int g_checks = 0;
int g_failures = 0;

void expect(bool cond, const std::string& what) {
    ++g_checks;
    if (!cond) {
        ++g_failures;
        if (g_failures <= 50) {
            std::cout << "  [FAIL] " << what << std::endl;
        }
    }
}

#define CHECK(cond) \
    expect((cond), std::string(__FILE__) + ":" + std::to_string(__LINE__) + \
                      ": " #cond)

using bc8::isa::AluOp8;
using bc8::isa::Assembler;
using bc8::isa::DecodeError;
using bc8::isa::DecodedInstruction;
using bc8::isa::Op;

DecodedInstruction dec(std::initializer_list<uint8_t> bytes, uint16_t pc = 0) {
    std::vector<uint8_t> buf(bytes);
    return bc8::isa::decode(buf.data(), buf.size(), pc);
}

uint8_t encode_1(uint8_t opcode, uint8_t r) {
    return (uint8_t)(((opcode & 0x0Fu) << 2) | (r & 0x03u));
}

void put_2(std::vector<uint8_t>& buf, uint8_t opcode, uint16_t payload) {
    buf.push_back((uint8_t)(0x40u | ((opcode & 0x0Fu) << 2) |
                            ((payload >> 8) & 0x03u)));
    buf.push_back((uint8_t)(payload & 0x00FFu));
}

void put_3(std::vector<uint8_t>& buf, uint8_t opcode, uint32_t payload) {
    buf.push_back((uint8_t)(0x80u | ((opcode & 0x0Fu) << 2) |
                            ((payload >> 16) & 0x03u)));
    buf.push_back((uint8_t)((payload >> 8) & 0x00FFu));
    buf.push_back((uint8_t)(payload & 0x00FFu));
}

// ============================================================================
// 1. Longitud declarada por el primer byte
// ============================================================================
void test_instruction_length() {
    std::cout << "[1] Longitud declarada por b0[7:6]" << std::endl;
    for (int b = 0; b < 256; ++b) {
        const uint8_t b0 = (uint8_t)b;
        const int cls = (b >> 6) & 3;
        const uint8_t expected = (cls == 0) ? 1 : (cls == 1) ? 2 :
                                 (cls == 2) ? 3 : 0;
        CHECK(bc8::isa::instruction_length(b0) == expected);
    }
}

// ============================================================================
// 2. Vectores de 1 byte
// ============================================================================
void test_one_byte_vectors() {
    std::cout << "[2] Vectores de 1 byte" << std::endl;

    {
        DecodedInstruction d = dec({0x00});
        CHECK(d.ok());
        CHECK(d.length == 1);
        CHECK(d.op == Op::INC);
        CHECK(d.rd == 0);
    }
    {
        DecodedInstruction d = dec({0x03});
        CHECK(d.ok());
        CHECK(d.op == Op::INC);
        CHECK(d.rd == 3);
    }
    {
        DecodedInstruction d = dec({0x06});
        CHECK(d.ok());
        CHECK(d.op == Op::DEC);
        CHECK(d.rd == 2);
    }
    {
        DecodedInstruction d = dec({0x09});
        CHECK(d.ok());
        CHECK(d.op == Op::NOT);
        CHECK(d.rd == 1);
    }
    {
        DecodedInstruction d = dec({0x0E});
        CHECK(d.ok());
        CHECK(d.op == Op::PUSH);
        CHECK(d.rs == 2);
    }
    {
        DecodedInstruction d = dec({0x13});
        CHECK(d.ok());
        CHECK(d.op == Op::POP);
        CHECK(d.rd == 3);
    }
    {
        DecodedInstruction d = dec({0x14});
        CHECK(d.ok());
        CHECK(d.op == Op::RET);
    }
    {
        DecodedInstruction d = dec({0x18});
        CHECK(d.ok());
        CHECK(d.op == Op::NOP);
    }
    {
        DecodedInstruction d = dec({0x1C});
        CHECK(d.ok());
        CHECK(d.op == Op::HALT);
    }
    {
        DecodedInstruction d = dec({0x20});
        CHECK(d.ok());
        CHECK(d.op == Op::INC_AR);
        CHECK(d.ar == 0);
    }
    {
        DecodedInstruction d = dec({0x21});
        CHECK(d.ok());
        CHECK(d.op == Op::INC_AR);
        CHECK(d.ar == 1);
    }
}

// ============================================================================
// 3. Vectores de 2 bytes
// ============================================================================
void test_two_byte_vectors() {
    std::cout << "[3] Vectores de 2 bytes" << std::endl;

    {
        DecodedInstruction d = dec({0x45, 0x80});
        CHECK(d.ok());
        CHECK(d.length == 2);
        CHECK(d.op == Op::MOV);
        CHECK(d.rd == 1);
        CHECK(d.rs == 2);
    }
    {
        DecodedInstruction d = dec({0x48, 0x41});
        CHECK(d.ok());
        CHECK(d.op == Op::LDI);
        CHECK(d.rd == 0);
        CHECK(d.imm8 == 0x41);
    }
    {
        DecodedInstruction d = dec({0x49, 0x01});
        CHECK(d.ok());
        CHECK(d.op == Op::LDI);
        CHECK(d.rd == 1);
        CHECK(d.imm8 == 0x01);
    }
    {
        DecodedInstruction d = dec({0x4B, 0xFF});
        CHECK(d.ok());
        CHECK(d.op == Op::LDI);
        CHECK(d.rd == 3);
        CHECK(d.imm8 == 0xFF);
    }
    {
        DecodedInstruction d = dec({0x4D, 0x23});
        CHECK(d.ok());
        CHECK(d.op == Op::LDI10_AR0);
        CHECK(d.ar == 0);
        CHECK(d.addr10 == 0x123);
    }
    {
        DecodedInstruction d = dec({0x51, 0x23});
        CHECK(d.ok());
        CHECK(d.op == Op::LDI10_AR1);
        CHECK(d.ar == 1);
        CHECK(d.addr10 == 0x123);
    }
    {
        DecodedInstruction d = dec({0x4C, 0x00});
        CHECK(d.ok());
        CHECK(d.op == Op::LDI10_AR0);
        CHECK(d.addr10 == 0x000);
    }
    {
        DecodedInstruction d = dec({0x53, 0xFF});
        CHECK(d.ok());
        CHECK(d.op == Op::LDI10_AR1);
        CHECK(d.addr10 == 0x3FF); // Direccion de datos: 0x3FF es valida.
    }
    {
        DecodedInstruction d = dec({0x54, 0x20});
        CHECK(d.ok());
        CHECK(d.op == Op::JMP);
        CHECK(d.addr10 == 0x020);
    }
    {
        DecodedInstruction d = dec({0x58, 0x20});
        CHECK(d.ok());
        CHECK(d.op == Op::JZ);
        CHECK(d.addr10 == 0x020);
    }
    {
        DecodedInstruction d = dec({0x5C, 0x20});
        CHECK(d.ok());
        CHECK(d.op == Op::JNZ);
        CHECK(d.addr10 == 0x020);
    }
    {
        DecodedInstruction d = dec({0x60, 0x20});
        CHECK(d.ok());
        CHECK(d.op == Op::JC);
        CHECK(d.addr10 == 0x020);
    }
    {
        DecodedInstruction d = dec({0x64, 0x20});
        CHECK(d.ok());
        CHECK(d.op == Op::JNC);
        CHECK(d.addr10 == 0x020);
    }
    {
        DecodedInstruction d = dec({0x6A, 0x00});
        CHECK(d.ok());
        CHECK(d.op == Op::CALL);
        CHECK(d.addr10 == 0x200);
    }
    {
        DecodedInstruction d = dec({0x6F, 0x80});
        CHECK(d.ok());
        CHECK(d.op == Op::LOAD_IND);
        CHECK(d.rd == 3);
        CHECK(d.ar == 1);
    }
    {
        DecodedInstruction d = dec({0x6F, 0x00});
        CHECK(d.ok());
        CHECK(d.op == Op::LOAD_IND);
        CHECK(d.rd == 3);
        CHECK(d.ar == 0);
    }
    {
        DecodedInstruction d = dec({0x72, 0x00});
        CHECK(d.ok());
        CHECK(d.op == Op::STORE_IND);
        CHECK(d.rs == 2);
        CHECK(d.ar == 0);
    }
    {
        DecodedInstruction d = dec({0x73, 0x80});
        CHECK(d.ok());
        CHECK(d.op == Op::STORE_IND);
        CHECK(d.rs == 3);
        CHECK(d.ar == 1);
    }
    {
        DecodedInstruction d = dec({0x75, 0x05});
        CHECK(d.ok());
        CHECK(d.op == Op::IN_PORT);
        CHECK(d.rd == 1);
        CHECK(d.port8 == 0x05);
    }
    {
        DecodedInstruction d = dec({0x7A, 0x05});
        CHECK(d.ok());
        CHECK(d.op == Op::OUT_PORT);
        CHECK(d.rs == 2);
        CHECK(d.port8 == 0x05);
    }
    {
        DecodedInstruction d = dec({0x40, 0x34});
        CHECK(d.ok());
        CHECK(d.op == Op::ALU);
        CHECK(d.alu == AluOp8::ADD);
        CHECK(d.rd == 1);
        CHECK(d.rs == 2);
        CHECK(d.writeback == true);
    }
    {
        DecodedInstruction d = dec({0x40, 0xE4});
        CHECK(d.ok());
        CHECK(d.alu == AluOp8::SUB);
        CHECK(d.rd == 3);
        CHECK(d.rs == 0);
        CHECK(d.writeback == true);
    }
    {
        DecodedInstruction d = dec({0x41, 0x0C});
        CHECK(d.ok());
        CHECK(d.alu == AluOp8::AND);
        CHECK(d.rd == 0);
        CHECK(d.rs == 1);
        CHECK(d.writeback == true);
    }
    {
        DecodedInstruction d = dec({0x41, 0xDC});
        CHECK(d.ok());
        CHECK(d.alu == AluOp8::OR);
        CHECK(d.rd == 2);
        CHECK(d.rs == 3);
        CHECK(d.writeback == true);
    }
    {
        DecodedInstruction d = dec({0x42, 0x2C});
        CHECK(d.ok());
        CHECK(d.alu == AluOp8::XOR);
        CHECK(d.rd == 1);
        CHECK(d.rs == 1);
        CHECK(d.writeback == true);
    }
    {
        DecodedInstruction d = dec({0x42, 0xC8});
        CHECK(d.ok());
        CHECK(d.alu == AluOp8::CMP);
        CHECK(d.rd == 2);
        CHECK(d.rs == 1);
        CHECK(d.writeback == false); // CMP solo actualiza banderas.
    }
}

// ============================================================================
// 4. Vectores de 3 bytes
// ============================================================================
void test_three_byte_vectors() {
    std::cout << "[4] Vectores de 3 bytes" << std::endl;

    {
        DecodedInstruction d = dec({0x83, 0x48, 0xC0});
        CHECK(d.ok());
        CHECK(d.length == 3);
        CHECK(d.op == Op::LOAD_DIR);
        CHECK(d.rd == 3);
        CHECK(d.addr10 == 0x123);
    }
    {
        DecodedInstruction d = dec({0x87, 0x48, 0xC0});
        CHECK(d.ok());
        CHECK(d.op == Op::STORE_DIR);
        CHECK(d.rs == 3);
        CHECK(d.addr10 == 0x123);
    }
    {
        DecodedInstruction d = dec({0x83, 0xFF, 0xC0});
        CHECK(d.ok());
        CHECK(d.op == Op::LOAD_DIR);
        CHECK(d.rd == 3);
        CHECK(d.addr10 == 0x3FF); // Ultima direccion de datos valida.
    }
    {
        DecodedInstruction d = dec({0x84, 0x00, 0x00});
        CHECK(d.ok());
        CHECK(d.op == Op::STORE_DIR);
        CHECK(d.rs == 0);
        CHECK(d.addr10 == 0x000);
    }
}

// ============================================================================
// 5. Codificaciones invalidas y no canonicas
// ============================================================================
void test_invalid_encodings() {
    std::cout << "[5] Codificaciones invalidas y no canonicas" << std::endl;

    // LL = 11 en cualquier combinacion de opcode y bits bajos.
    for (int opcode = 0; opcode < 16; ++opcode) {
        for (int r = 0; r < 4; ++r) {
            const uint8_t b0 = (uint8_t)(0xC0u | (opcode << 2) | r);
            DecodedInstruction d = dec({b0, 0x00, 0x00});
            CHECK(d.error == DecodeError::INVALID_LENGTH);
            CHECK(d.length == 0);
        }
    }

    // INC ARx usa opcode 0x8; el bit de registro 1 debe ser cero.
    for (int r = 2; r < 4; ++r) {
        DecodedInstruction d = dec({encode_1(0x8, (uint8_t)r)});
        CHECK(d.error == DecodeError::NON_CANONICAL);
    }

    // Opcodes reservados de 1 byte (0x9-0xF).
    for (int opcode = 9; opcode < 16; ++opcode) {
        for (int r = 0; r < 4; ++r) {
            DecodedInstruction d = dec({encode_1((uint8_t)opcode, (uint8_t)r)});
            CHECK(d.error == DecodeError::RESERVED_OPCODE);
        }
    }

    // RET, NOP y HALT exigen R = 00.
    for (int opcode = 5; opcode <= 7; ++opcode) {
        for (int r = 1; r < 4; ++r) {
            DecodedInstruction d = dec({encode_1((uint8_t)opcode, (uint8_t)r)});
            CHECK(d.error == DecodeError::NON_CANONICAL);
        }
    }

    // MOV: p[5:0] debe ser cero.
    for (int low = 1; low < 64; ++low) {
        std::vector<uint8_t> buf;
        put_2(buf, 0x1, (uint16_t)((1u << 8) | (2u << 6) | (uint16_t)low));
        DecodedInstruction d = bc8::isa::decode(buf.data(), buf.size());
        CHECK(d.error == DecodeError::NON_CANONICAL);
    }
    {
        std::vector<uint8_t> buf;
        put_2(buf, 0x1, (uint16_t)((1u << 8) | (2u << 6)));
        DecodedInstruction d = bc8::isa::decode(buf.data(), buf.size());
        CHECK(d.ok());
    }

    // LOAD/STORE indirecto: p[6:0] debe ser cero.
    for (int low = 1; low < 128; ++low) {
        std::vector<uint8_t> buf_load;
        put_2(buf_load, 0xB, (uint16_t)((3u << 8) | (1u << 7) | (uint16_t)low));
        DecodedInstruction dl = bc8::isa::decode(buf_load.data(), buf_load.size());
        CHECK(dl.error == DecodeError::NON_CANONICAL);

        std::vector<uint8_t> buf_store;
        put_2(buf_store, 0xC, (uint16_t)((2u << 8) | (0u << 7) | (uint16_t)low));
        DecodedInstruction ds = bc8::isa::decode(buf_store.data(), buf_store.size());
        CHECK(ds.error == DecodeError::NON_CANONICAL);
    }

    // ALU: p[1:0] debe ser cero.
    for (int low = 1; low < 4; ++low) {
        std::vector<uint8_t> buf;
        put_2(buf, 0x0, (uint16_t)(0x34u | (uint16_t)low));
        DecodedInstruction d = bc8::isa::decode(buf.data(), buf.size());
        CHECK(d.error == DecodeError::NON_CANONICAL);
    }

    // ALU: alu_op reservado 6 y 7.
    for (int code = 6; code <= 7; ++code) {
        std::vector<uint8_t> buf;
        const uint16_t p = (uint16_t)(((uint16_t)code << 7) | (1u << 5) |
                                      (2u << 3) | (1u << 2));
        put_2(buf, 0x0, p);
        DecodedInstruction d = bc8::isa::decode(buf.data(), buf.size());
        CHECK(d.error == DecodeError::RESERVED_OPCODE);
    }

    // ALU: coherencia de wb (CMP=0, resto=1).
    {
        std::vector<uint8_t> buf;
        put_2(buf, 0x0, (uint16_t)0x30); // ADD con wb=0
        DecodedInstruction d = bc8::isa::decode(buf.data(), buf.size());
        CHECK(d.error == DecodeError::NON_CANONICAL);
    }
    {
        std::vector<uint8_t> buf;
        put_2(buf, 0x0, (uint16_t)0x2CC); // CMP con wb=1
        DecodedInstruction d = bc8::isa::decode(buf.data(), buf.size());
        CHECK(d.error == DecodeError::NON_CANONICAL);
    }

    // 2 bytes: opcode 0xF reservado (las 1024 payloads).
    for (int p = 0; p < 1024; ++p) {
        std::vector<uint8_t> buf;
        put_2(buf, 0xF, (uint16_t)p);
        DecodedInstruction d = bc8::isa::decode(buf.data(), buf.size());
        CHECK(d.error == DecodeError::RESERVED_OPCODE);
    }

    // 3 bytes: opcodes 0x2-0xF reservados (muestra dirigida).
    for (int opcode = 2; opcode < 16; ++opcode) {
        std::vector<uint8_t> buf;
        put_3(buf, (uint8_t)opcode, 0x00000u);
        DecodedInstruction d = bc8::isa::decode(buf.data(), buf.size());
        CHECK(d.error == DecodeError::RESERVED_OPCODE);
    }

    // 3 bytes: p[5:0] debe ser cero.
    for (int low = 1; low < 64; ++low) {
        std::vector<uint8_t> buf;
        put_3(buf, 0x0, (uint32_t)((3u << 16) | (0x123u << 6) | (uint32_t)low));
        DecodedInstruction d = bc8::isa::decode(buf.data(), buf.size());
        CHECK(d.error == DecodeError::NON_CANONICAL);

        std::vector<uint8_t> buf_store;
        put_3(buf_store, 0x1,
              (uint32_t)((2u << 16) | (0x055u << 6) | (uint32_t)low));
        DecodedInstruction ds = bc8::isa::decode(buf_store.data(), buf_store.size());
        CHECK(ds.error == DecodeError::NON_CANONICAL);
    }

    // Truncamiento.
    {
        DecodedInstruction d = dec({0x48});
        CHECK(d.error == DecodeError::TRUNCATED);
        CHECK(d.length == 2);
    }
    {
        DecodedInstruction d = dec({0x80});
        CHECK(d.error == DecodeError::TRUNCATED);
        CHECK(d.length == 3);
    }
    {
        DecodedInstruction d = dec({0x80, 0x00});
        CHECK(d.error == DecodeError::TRUNCATED);
        CHECK(d.length == 3);
    }
    {
        DecodedInstruction d = bc8::isa::decode(nullptr, 4);
        CHECK(d.error == DecodeError::TRUNCATED);
    }
    {
        const uint8_t b = 0x00;
        DecodedInstruction d = bc8::isa::decode(&b, 0);
        CHECK(d.error == DecodeError::TRUNCATED);
    }
}

// ============================================================================
// 6. Limites de memoria y destinos de control
// ============================================================================
void test_range_and_limits() {
    std::cout << "[6] Limites de memoria y destinos de control" << std::endl;

    // Fin de memoria de instrucciones.
    {
        DecodedInstruction d = dec({0x1C}, 0x3FE);
        CHECK(d.ok()); // Un HALT de 1 byte cabe en 0x3FE.
    }
    {
        DecodedInstruction d = dec({0x1C}, 0x3FF);
        CHECK(d.error == DecodeError::OUT_OF_RANGE);
    }
    {
        DecodedInstruction d = dec({0x45, 0x80}, 0x3FD);
        CHECK(d.ok()); // Ultimo byte en 0x3FE.
    }
    {
        DecodedInstruction d = dec({0x45, 0x80}, 0x3FE);
        CHECK(d.error == DecodeError::OUT_OF_RANGE);
    }
    {
        DecodedInstruction d = dec({0x45}, 0x3FE);
        CHECK(d.error == DecodeError::OUT_OF_RANGE);
    }
    {
        DecodedInstruction d = dec({}, 0x3FF);
        CHECK(d.error == DecodeError::OUT_OF_RANGE);
    }
    {
        DecodedInstruction d = dec({0x83, 0x48, 0xC0}, 0x3FC);
        CHECK(d.ok()); // Ultimo byte en 0x3FE.
    }
    {
        DecodedInstruction d = dec({0x83, 0x48, 0xC0}, 0x3FD);
        CHECK(d.error == DecodeError::OUT_OF_RANGE);
    }

    // Destinos de salto: 0x3FE valido, 0x3FF invalido.
    {
        DecodedInstruction d = dec({0x57, 0xFE}); // JMP 0x3FE
        CHECK(d.ok());
        CHECK(d.op == Op::JMP);
        CHECK(d.addr10 == 0x3FE);
    }
    {
        DecodedInstruction d = dec({0x57, 0xFF}); // JMP 0x3FF
        CHECK(d.error == DecodeError::INVALID_TARGET);
    }
    {
        DecodedInstruction d = dec({0x6B, 0xFE}); // CALL 0x3FE
        CHECK(d.ok());
        CHECK(d.op == Op::CALL);
        CHECK(d.addr10 == 0x3FE);
    }
    {
        DecodedInstruction d = dec({0x6B, 0xFF}); // CALL 0x3FF
        CHECK(d.error == DecodeError::INVALID_TARGET);
    }
    for (int opcode = 6; opcode <= 9; ++opcode) {
        std::vector<uint8_t> buf;
        put_2(buf, (uint8_t)opcode, 0x3FF);
        DecodedInstruction d = bc8::isa::decode(buf.data(), buf.size());
        CHECK(d.error == DecodeError::INVALID_TARGET);
    }

    // Retorno de CALL: la direccion siguiente debe ser <= 0x3FE.
    {
        DecodedInstruction d = dec({0x68, 0x00}, 0x3FC); // retorno 0x3FE
        CHECK(d.ok());
    }
    {
        DecodedInstruction d = dec({0x68, 0x00}, 0x3FD); // retorno 0x3FF
        CHECK(d.error == DecodeError::INVALID_TARGET);
    }
    {
        DecodedInstruction d = dec({0x68, 0x00}, 0x3FE); // fetch no cabe
        CHECK(d.error == DecodeError::OUT_OF_RANGE);
    }

    // Direcciones de datos de 10 bits en los extremos.
    {
        DecodedInstruction d = dec({0x84, 0x00, 0x00}); // STORE [0x000],R0
        CHECK(d.ok());
        CHECK(d.addr10 == 0x000);
    }
    {
        DecodedInstruction d = dec({0x87, 0xFF, 0xC0}); // STORE [0x3FF],R3
        CHECK(d.ok());
        CHECK(d.addr10 == 0x3FF);
    }
    {
        DecodedInstruction d = dec({0x83, 0x48, 0xC0}); // LOAD R3,[0x123]
        CHECK(d.ok());
        CHECK(d.addr10 == 0x123);
    }
}

// ============================================================================
// Extraccion exhaustiva de campos inmediatos, puertos y direcciones
// ============================================================================
void test_field_exhaustiveness() {
    std::cout << "[7] Extraccion exhaustiva de campos" << std::endl;

    const bc8::AluOp expected_alu[] = {
        bc8::ALU_ADD, bc8::ALU_SUB, bc8::ALU_AND,
        bc8::ALU_OR, bc8::ALU_XOR, bc8::ALU_CMP
    };
    for (uint8_t code = 0; code < 6; ++code) {
        bc8::AluOp mapped = bc8::ALU_ADD;
        CHECK(bc8::isa::to_hardware_alu_op((AluOp8)code, mapped));
        CHECK(mapped == expected_alu[code]);
    }
    {
        bc8::AluOp mapped = bc8::ALU_CMP;
        CHECK(!bc8::isa::to_hardware_alu_op((AluOp8)6, mapped));
        CHECK(mapped == bc8::ALU_CMP);
    }

    for (uint8_t reg = 0; reg < 4; ++reg) {
        for (uint16_t value = 0; value < 256; ++value) {
            std::vector<uint8_t> buf;
            put_2(buf, 0x2, (uint16_t)((reg << 8) | value));
            DecodedInstruction ldi = bc8::isa::decode(buf.data(), buf.size());
            CHECK(ldi.ok());
            CHECK(ldi.op == Op::LDI);
            CHECK(ldi.rd == reg);
            CHECK(ldi.imm8 == value);

            buf.clear();
            put_2(buf, 0xD, (uint16_t)((reg << 8) | value));
            DecodedInstruction in = bc8::isa::decode(buf.data(), buf.size());
            CHECK(in.ok());
            CHECK(in.op == Op::IN_PORT);
            CHECK(in.rd == reg);
            CHECK(in.port8 == value);

            buf.clear();
            put_2(buf, 0xE, (uint16_t)((reg << 8) | value));
            DecodedInstruction out = bc8::isa::decode(buf.data(), buf.size());
            CHECK(out.ok());
            CHECK(out.op == Op::OUT_PORT);
            CHECK(out.rs == reg);
            CHECK(out.port8 == value);
        }
    }

    for (uint8_t ar = 0; ar < 2; ++ar) {
        for (uint16_t addr = 0; addr <= 0x03FF; ++addr) {
            std::vector<uint8_t> buf;
            put_2(buf, (uint8_t)(0x3 + ar), addr);
            DecodedInstruction ldi10 = bc8::isa::decode(buf.data(), buf.size());
            CHECK(ldi10.ok());
            CHECK(ldi10.addr10 == addr);
            CHECK(ldi10.ar == ar);

            buf.clear();
            put_2(buf, 0x5, addr);
            DecodedInstruction jump = bc8::isa::decode(buf.data(), buf.size());
            if (addr <= bc8::isa::INSTR_LAST_BYTE) {
                CHECK(jump.ok());
                CHECK(jump.addr10 == addr);
            } else {
                CHECK(jump.error == DecodeError::INVALID_TARGET);
            }
        }
    }

    for (uint8_t reg = 0; reg < 4; ++reg) {
        for (uint16_t addr = 0; addr <= 0x03FF; ++addr) {
            uint8_t buf[3];
            uint32_t payload = ((uint32_t)reg << 16) | ((uint32_t)addr << 6);
            buf[0] = (uint8_t)(0x80u | ((payload >> 16) & 0x03u));
            buf[1] = (uint8_t)((payload >> 8) & 0xFFu);
            buf[2] = (uint8_t)(payload & 0xFFu);
            DecodedInstruction load = bc8::isa::decode(buf, 3);
            CHECK(load.ok());
            CHECK(load.op == Op::LOAD_DIR);
            CHECK(load.rd == reg);
            CHECK(load.addr10 == addr);

            buf[0] = (uint8_t)(0x84u | ((payload >> 16) & 0x03u));
            DecodedInstruction store = bc8::isa::decode(buf, 3);
            CHECK(store.ok());
            CHECK(store.op == Op::STORE_DIR);
            CHECK(store.rs == reg);
            CHECK(store.addr10 == addr);
        }
    }
}

// ============================================================================
// 8. Barridos exhaustivos y recuento del espacio de codificacion
// ============================================================================
void test_exhaustive_counts() {
    std::cout << "[8] Barridos exhaustivos y recuento" << std::endl;

    // 1 byte: 64 combinaciones con prefijo 00.
    uint32_t valid1 = 0;
    for (int opcode = 0; opcode < 16; ++opcode) {
        for (int r = 0; r < 4; ++r) {
            DecodedInstruction d = dec({encode_1((uint8_t)opcode, (uint8_t)r)});
            if (d.ok()) ++valid1;
        }
    }
    CHECK(valid1 == 25);

    // 2 bytes: 16.384 combinaciones con prefijo 01.
    uint32_t valid2 = 0;
    uint32_t total2 = 0;
    for (int opcode = 0; opcode < 16; ++opcode) {
        for (int payload = 0; payload < 1024; ++payload) {
            std::vector<uint8_t> buf;
            put_2(buf, (uint8_t)opcode, (uint16_t)payload);
            DecodedInstruction d = bc8::isa::decode(buf.data(), buf.size());
            if (d.ok()) ++valid2;
            ++total2;
        }
    }
    CHECK(total2 == 16384);
    CHECK(valid2 == 11386);

    // 3 bytes: 4.194.304 combinaciones con prefijo 10.
    uint32_t valid3 = 0;
    uint32_t reserved3 = 0;
    uint32_t noncanonical3 = 0;
    uint32_t total3 = 0;
    uint8_t buf[3];
    for (int opcode = 0; opcode < 16; ++opcode) {
        for (uint32_t payload = 0; payload < 262144u; ++payload) {
            buf[0] = (uint8_t)(0x80u | ((uint8_t)opcode << 2) |
                               ((payload >> 16) & 0x03u));
            buf[1] = (uint8_t)((payload >> 8) & 0xFFu);
            buf[2] = (uint8_t)(payload & 0xFFu);
            DecodedInstruction d = bc8::isa::decode(buf, 3);
            if (d.ok()) {
                ++valid3;
            } else if (d.error == DecodeError::RESERVED_OPCODE) {
                ++reserved3;
            } else if (d.error == DecodeError::NON_CANONICAL) {
                ++noncanonical3;
            }
            ++total3;
        }
    }
    CHECK(total3 == 4194304u);
    CHECK(valid3 == 8192u);
    CHECK(reserved3 == 3670016u);
    CHECK(noncanonical3 == 516096u);
    CHECK(valid3 + reserved3 + noncanonical3 == total3);

    // Total de palabras validas del espacio de codificacion.
    CHECK(valid1 + valid2 + valid3 == 19603u);

    std::cout << "      1 byte : " << valid1 << " validas de 64" << std::endl;
    std::cout << "      2 bytes: " << valid2 << " validas de 16384" << std::endl;
    std::cout << "      3 bytes: " << valid3 << " validas de 4194304" << std::endl;
    std::cout << "      Total  : " << (valid1 + valid2 + valid3) << std::endl;
}

// ============================================================================
// 9. Ida y vuelta ensamblador -> decodificador
// ============================================================================
void test_assembler_roundtrip() {
    std::cout << "[9] Ida y vuelta ensamblador -> decodificador" << std::endl;

    {
        Assembler ar;
        CHECK(ar.inc_ar(0));
        CHECK(ar.inc_ar(1));
        CHECK(ar.halt());
        CHECK(ar.finalize());
        CHECK(ar.image().size() == 3);
        CHECK(ar.image()[0] == 0x20);
        CHECK(ar.image()[1] == 0x21);
        DecodedInstruction d0 = dec({ar.image()[0]});
        DecodedInstruction d1 = dec({ar.image()[1]});
        CHECK(d0.ok() && d0.op == Op::INC_AR && d0.ar == 0);
        CHECK(d1.ok() && d1.op == Op::INC_AR && d1.ar == 1);
    }

    Assembler as;
    CHECK(as.label("start"));
    CHECK(as.ldi(0, 0x41));
    CHECK(as.ldi10(0, 0x123));
    CHECK(as.load_ind(3, 0));
    CHECK(as.alu(AluOp8::ADD, 3, 0));
    CHECK(as.jz_label("done"));
    CHECK(as.store_dir(3, 0x123));
    CHECK(as.call_label("sub"));
    CHECK(as.jmp_label("start"));
    CHECK(as.label("done"));
    CHECK(as.halt());
    CHECK(as.label("sub"));
    CHECK(as.push(3));
    CHECK(as.pop(3));
    CHECK(as.ret());
    CHECK(as.finalize());
    CHECK(as.ok());
    CHECK(as.size() == 0x15u);

    const uint8_t expected[0x15] = {
        0x48, 0x41,             // LDI R0,0x41
        0x4D, 0x23,             // LDI10 AR0,0x123
        0x6F, 0x00,             // LOAD R3,[AR0]
        0x40, 0x64,             // ADD R3,R0
        0x58, 0x11,             // JZ done (0x11)
        0x87, 0x48, 0xC0,       // STORE [0x123],R3
        0x68, 0x12,             // CALL sub (0x12)
        0x54, 0x00,             // JMP start (0x00)
        0x1C,                   // HALT
        0x0F,                   // PUSH R3
        0x13,                   // POP R3
        0x14                    // RET
    };

    const std::vector<uint8_t>& img = as.image();
    CHECK(img.size() == sizeof(expected));
    for (std::size_t i = 0; i < sizeof(expected); ++i) {
        CHECK(img[i] == expected[i]);
    }

    // Recorrido secuencial: cada instruccion decodifica sin error y las
    // longitudes suman exactamente el tamano de la imagen.
    uint16_t pc = 0;
    uint32_t instructions = 0;
    std::vector<Op> ops;
    while (pc < (uint16_t)img.size()) {
        DecodedInstruction d = bc8::isa::decode(img.data() + pc,
                                                img.size() - pc, pc);
        CHECK(d.ok());
        if (!d.ok()) break;
        CHECK(d.length >= 1 && d.length <= 3);
        ops.push_back(d.op);
        pc = (uint16_t)(pc + d.length);
        ++instructions;
    }
    CHECK(pc == (uint16_t)img.size());
    CHECK(instructions == 12);
    CHECK(ops.size() == 12);
    if (ops.size() == 12) {
        CHECK(ops[0] == Op::LDI);
        CHECK(ops[1] == Op::LDI10_AR0);
        CHECK(ops[2] == Op::LOAD_IND);
        CHECK(ops[3] == Op::ALU);
        CHECK(ops[4] == Op::JZ);
        CHECK(ops[5] == Op::STORE_DIR);
        CHECK(ops[6] == Op::CALL);
        CHECK(ops[7] == Op::JMP);
        CHECK(ops[8] == Op::HALT);
        CHECK(ops[9] == Op::PUSH);
        CHECK(ops[10] == Op::POP);
        CHECK(ops[11] == Op::RET);
    }

    // Etiquetas resueltas correctamente.
    {
        DecodedInstruction d = bc8::isa::decode(img.data() + 0x08,
                                                img.size() - 0x08, 0x08);
        CHECK(d.ok());
        CHECK(d.op == Op::JZ);
        CHECK(d.addr10 == 0x11);
    }
    {
        DecodedInstruction d = bc8::isa::decode(img.data() + 0x0D,
                                                img.size() - 0x0D, 0x0D);
        CHECK(d.ok());
        CHECK(d.op == Op::CALL);
        CHECK(d.addr10 == 0x12);
    }
    {
        DecodedInstruction d = bc8::isa::decode(img.data() + 0x0F,
                                                img.size() - 0x0F, 0x0F);
        CHECK(d.ok());
        CHECK(d.op == Op::JMP);
        CHECK(d.addr10 == 0x00);
    }
    {
        DecodedInstruction d = bc8::isa::decode(img.data() + 0x0A,
                                                img.size() - 0x0A, 0x0A);
        CHECK(d.ok());
        CHECK(d.op == Op::STORE_DIR);
        CHECK(d.rs == 3);
        CHECK(d.addr10 == 0x123);
    }
}

// ============================================================================
// 10. Validaciones del ensamblador
// ============================================================================
void test_assembler_errors() {
    std::cout << "[10] Validaciones del ensamblador" << std::endl;

    // Etiqueta duplicada.
    {
        Assembler a;
        a.label("x");
        a.nop();
        a.label("x");
        CHECK(!a.ok());
        CHECK(!a.error().empty());
    }

    // Etiqueta vacia.
    {
        Assembler a;
        CHECK(!a.label(""));
        CHECK(!a.ok());
    }

    // Etiqueta no definida.
    {
        Assembler a;
        CHECK(a.jmp_label("nowhere"));
        CHECK(!a.finalize());
        CHECK(!a.ok());
    }

    // Destino de salto fuera de rango.
    {
        Assembler a;
        CHECK(!a.jmp(0x3FF));
        CHECK(!a.ok());
    }

    // Destino que no es inicio de instruccion.
    {
        Assembler a;
        CHECK(a.ldi(0, 0x00)); // ocupa 0x00 y 0x01
        CHECK(a.jmp(0x01));    // apunta al byte intermedio
        CHECK(!a.finalize());
        CHECK(!a.ok());
    }

    // Registro fuera de rango.
    {
        Assembler a;
        CHECK(!a.inc(4));
        CHECK(!a.ok());
    }
    {
        Assembler a;
        CHECK(!a.inc_ar(2));
        CHECK(!a.ok());
    }

    // Direccion de 10 bits fuera de rango.
    {
        Assembler a;
        CHECK(!a.ldi10(0, 0x400));
        CHECK(!a.ok());
    }
    {
        Assembler a;
        CHECK(!a.load_dir(0, 0x400));
        CHECK(!a.ok());
    }

    // CALL en 0x3FD: el retorno seria 0x3FF.
    {
        Assembler a;
        for (int i = 0; i < 0x3FD; ++i) {
            CHECK(a.nop());
        }
        CHECK(a.size() == 0x3FDu);
        CHECK(!a.call(0x000));
        CHECK(!a.ok());
        CHECK(a.size() == 0x3FDu); // No se emitio nada.
    }

    // Desbordamiento de la imagen: 0x3FE es el ultimo byte valido.
    {
        Assembler a;
        for (int i = 0; i < 0x3FE; ++i) {
            CHECK(a.nop());
        }
        CHECK(a.size() == 0x3FEu);
        CHECK(a.nop()); // ocupa 0x3FE
        CHECK(a.size() == 0x3FFu);
        CHECK(!a.nop()); // no cabe
        CHECK(!a.ok());
        CHECK(a.size() == 0x3FFu);
    }

    // Etiqueta en 0x3FF (fuera del rango ejecutable).
    {
        Assembler a;
        for (int i = 0; i < 0x3FF; ++i) {
            CHECK(a.nop());
        }
        CHECK(!a.label("end"));
        CHECK(!a.ok());
    }

    // Salto directo valido a un inicio de instruccion.
    {
        Assembler a;
        CHECK(a.nop());      // 0x00
        CHECK(a.jmp(0x000)); // 0x01, destino valido
        CHECK(a.finalize());
        CHECK(a.ok());
        CHECK(a.size() == 3u);
        CHECK(a.image()[1] == 0x54);
        CHECK(a.image()[2] == 0x00);
    }

    // Reutilizacion de etiqueta tras un salto hacia adelante.
    {
        Assembler a;
        CHECK(a.jnz_label("target"));
        CHECK(a.nop());
        CHECK(a.label("target"));
        CHECK(a.halt());
        CHECK(a.finalize());
        CHECK(a.ok());
        CHECK(a.size() == 4u);
        CHECK(a.image()[1] == 0x03); // etiqueta definida en 0x03
    }
}

} // namespace

// ============================================================================
// Punto de entrada SystemC
// ============================================================================
int sc_main(int argc, char* argv[]) {
    (void)argc;
    (void)argv;

    std::cout << "==========================================================" << std::endl;
    std::cout << "  ByteCompress-8: Test Unitario - Decodificador ISA 1/2/3" << std::endl;
    std::cout << "==========================================================" << std::endl;

    test_instruction_length();
    test_one_byte_vectors();
    test_two_byte_vectors();
    test_three_byte_vectors();
    test_invalid_encodings();
    test_range_and_limits();
    test_field_exhaustiveness();
    test_exhaustive_counts();
    test_assembler_roundtrip();
    test_assembler_errors();

    std::cout << "\n==========================================================" << std::endl;
    std::cout << "  Comprobaciones ejecutadas : " << g_checks << std::endl;
    std::cout << "  Fallos                    : " << g_failures << std::endl;
    if (g_failures == 0) {
        std::cout << "  Decoder: TODAS LAS PRUEBAS PASARON CON EXITO." << std::endl;
    } else {
        std::cout << "  Decoder: SE DETECTARON FALLOS." << std::endl;
    }
    std::cout << "==========================================================" << std::endl;

    return (g_failures == 0) ? 0 : 1;
}
