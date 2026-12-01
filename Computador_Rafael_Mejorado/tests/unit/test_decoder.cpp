#include <systemc.h>
#include <cstdint>
#include <initializer_list>
#include <iostream>
#include <string>
#include <vector>
#include "hardware/cpu/decoder.h"
#include "hardware/cpu/assembler.h"

namespace {

int comprobaciones_globales = 0;
int fallos_globales = 0;

void esperar(bool condicion, const std::string& what) {
    ++comprobaciones_globales;
    if (!condicion) {
        ++fallos_globales;
        if (fallos_globales <= 50) {
            std::cout << "  [FAIL] " << what << std::endl;
        }
    }
}

#define CHECK(condicion) \
    esperar((condicion), std::string(__FILE__) + ":" + std::to_string(__LINE__) + \
                      ": " #condicion)

using bc8::isa::OperacionAlu8;
using bc8::isa::Ensamblador;
using bc8::isa::ErrorDecodificacion;
using bc8::isa::InstruccionDecodificada;
using bc8::isa::Operacion;

InstruccionDecodificada dec(std::initializer_list<uint8_t> bytes, uint16_t pc = 0) {
    std::vector<uint8_t> buf(bytes);
    return bc8::isa::decodificar(buf.data(), buf.size(), pc);
}

uint8_t codificar_1(uint8_t opcode, uint8_t r) {
    return (uint8_t)(((opcode & 0x0Fu) << 2) | (r & 0x03u));
}

void poner_2(std::vector<uint8_t>& buf, uint8_t opcode, uint16_t carga) {
    buf.push_back((uint8_t)(0x40u | ((opcode & 0x0Fu) << 2) |
                            ((carga >> 8) & 0x03u)));
    buf.push_back((uint8_t)(carga & 0x00FFu));
}

void poner_3(std::vector<uint8_t>& buf, uint8_t opcode, uint32_t carga) {
    buf.push_back((uint8_t)(0x80u | ((opcode & 0x0Fu) << 2) |
                            ((carga >> 16) & 0x03u)));
    buf.push_back((uint8_t)((carga >> 8) & 0x00FFu));
    buf.push_back((uint8_t)(carga & 0x00FFu));
}

// ============================================================================
// 1. Longitud declarada por el primer byte
// ============================================================================
void probar_longitud_instruccion() {
    std::cout << "[1] Longitud declarada por b0[7:6]" << std::endl;
    for (int b = 0; b < 256; ++b) {
        const uint8_t b0 = (uint8_t)b;
        const int clase = (b >> 6) & 3;
        const uint8_t esperado = (clase == 0) ? 1 : (clase == 1) ? 2 :
                                 (clase == 2) ? 3 : 0;
        CHECK(bc8::isa::longitud_instruccion(b0) == esperado);
    }
}

// ============================================================================
// 2. Vectores de 1 byte
// ============================================================================
void probar_vectores_un_byte() {
    std::cout << "[2] Vectores de 1 byte" << std::endl;

    {
        InstruccionDecodificada d = dec({0x00});
        CHECK(d.es_valida());
        CHECK(d.longitud == 1);
        CHECK(d.op == Operacion::INC);
        CHECK(d.rd == 0);
    }
    {
        InstruccionDecodificada d = dec({0x03});
        CHECK(d.es_valida());
        CHECK(d.op == Operacion::INC);
        CHECK(d.rd == 3);
    }
    {
        InstruccionDecodificada d = dec({0x06});
        CHECK(d.es_valida());
        CHECK(d.op == Operacion::DEC);
        CHECK(d.rd == 2);
    }
    {
        InstruccionDecodificada d = dec({0x09});
        CHECK(d.es_valida());
        CHECK(d.op == Operacion::NOT);
        CHECK(d.rd == 1);
    }
    {
        InstruccionDecodificada d = dec({0x0E});
        CHECK(d.es_valida());
        CHECK(d.op == Operacion::PUSH);
        CHECK(d.rs == 2);
    }
    {
        InstruccionDecodificada d = dec({0x13});
        CHECK(d.es_valida());
        CHECK(d.op == Operacion::POP);
        CHECK(d.rd == 3);
    }
    {
        InstruccionDecodificada d = dec({0x14});
        CHECK(d.es_valida());
        CHECK(d.op == Operacion::RET);
    }
    {
        InstruccionDecodificada d = dec({0x18});
        CHECK(d.es_valida());
        CHECK(d.op == Operacion::NOP);
    }
    {
        InstruccionDecodificada d = dec({0x1C});
        CHECK(d.es_valida());
        CHECK(d.op == Operacion::HALT);
    }
    {
        InstruccionDecodificada d = dec({0x20});
        CHECK(d.es_valida());
        CHECK(d.op == Operacion::INC_AR);
        CHECK(d.ar == 0);
    }
    {
        InstruccionDecodificada d = dec({0x21});
        CHECK(d.es_valida());
        CHECK(d.op == Operacion::INC_AR);
        CHECK(d.ar == 1);
    }
}

// ============================================================================
// 3. Vectores de 2 bytes
// ============================================================================
void probar_vectores_dos_bytes() {
    std::cout << "[3] Vectores de 2 bytes" << std::endl;

    {
        InstruccionDecodificada d = dec({0x45, 0x80});
        CHECK(d.es_valida());
        CHECK(d.longitud == 2);
        CHECK(d.op == Operacion::MOV);
        CHECK(d.rd == 1);
        CHECK(d.rs == 2);
    }
    {
        InstruccionDecodificada d = dec({0x48, 0x41});
        CHECK(d.es_valida());
        CHECK(d.op == Operacion::LDI);
        CHECK(d.rd == 0);
        CHECK(d.inm8 == 0x41);
    }
    {
        InstruccionDecodificada d = dec({0x49, 0x01});
        CHECK(d.es_valida());
        CHECK(d.op == Operacion::LDI);
        CHECK(d.rd == 1);
        CHECK(d.inm8 == 0x01);
    }
    {
        InstruccionDecodificada d = dec({0x4B, 0xFF});
        CHECK(d.es_valida());
        CHECK(d.op == Operacion::LDI);
        CHECK(d.rd == 3);
        CHECK(d.inm8 == 0xFF);
    }
    {
        InstruccionDecodificada d = dec({0x4D, 0x23});
        CHECK(d.es_valida());
        CHECK(d.op == Operacion::LDI10_AR0);
        CHECK(d.ar == 0);
        CHECK(d.dir10 == 0x123);
    }
    {
        InstruccionDecodificada d = dec({0x51, 0x23});
        CHECK(d.es_valida());
        CHECK(d.op == Operacion::LDI10_AR1);
        CHECK(d.ar == 1);
        CHECK(d.dir10 == 0x123);
    }
    {
        InstruccionDecodificada d = dec({0x4C, 0x00});
        CHECK(d.es_valida());
        CHECK(d.op == Operacion::LDI10_AR0);
        CHECK(d.dir10 == 0x000);
    }
    {
        InstruccionDecodificada d = dec({0x53, 0xFF});
        CHECK(d.es_valida());
        CHECK(d.op == Operacion::LDI10_AR1);
        CHECK(d.dir10 == 0x3FF); // Direccion de datos: 0x3FF es valida.
    }
    {
        InstruccionDecodificada d = dec({0x54, 0x20});
        CHECK(d.es_valida());
        CHECK(d.op == Operacion::JMP);
        CHECK(d.dir10 == 0x020);
    }
    {
        InstruccionDecodificada d = dec({0x58, 0x20});
        CHECK(d.es_valida());
        CHECK(d.op == Operacion::JZ);
        CHECK(d.dir10 == 0x020);
    }
    {
        InstruccionDecodificada d = dec({0x5C, 0x20});
        CHECK(d.es_valida());
        CHECK(d.op == Operacion::JNZ);
        CHECK(d.dir10 == 0x020);
    }
    {
        InstruccionDecodificada d = dec({0x60, 0x20});
        CHECK(d.es_valida());
        CHECK(d.op == Operacion::JC);
        CHECK(d.dir10 == 0x020);
    }
    {
        InstruccionDecodificada d = dec({0x64, 0x20});
        CHECK(d.es_valida());
        CHECK(d.op == Operacion::JNC);
        CHECK(d.dir10 == 0x020);
    }
    {
        InstruccionDecodificada d = dec({0x6A, 0x00});
        CHECK(d.es_valida());
        CHECK(d.op == Operacion::CALL);
        CHECK(d.dir10 == 0x200);
    }
    {
        InstruccionDecodificada d = dec({0x6F, 0x80});
        CHECK(d.es_valida());
        CHECK(d.op == Operacion::LOAD_IND);
        CHECK(d.rd == 3);
        CHECK(d.ar == 1);
    }
    {
        InstruccionDecodificada d = dec({0x6F, 0x00});
        CHECK(d.es_valida());
        CHECK(d.op == Operacion::LOAD_IND);
        CHECK(d.rd == 3);
        CHECK(d.ar == 0);
    }
    {
        InstruccionDecodificada d = dec({0x72, 0x00});
        CHECK(d.es_valida());
        CHECK(d.op == Operacion::STORE_IND);
        CHECK(d.rs == 2);
        CHECK(d.ar == 0);
    }
    {
        InstruccionDecodificada d = dec({0x73, 0x80});
        CHECK(d.es_valida());
        CHECK(d.op == Operacion::STORE_IND);
        CHECK(d.rs == 3);
        CHECK(d.ar == 1);
    }
    {
        InstruccionDecodificada d = dec({0x75, 0x05});
        CHECK(d.es_valida());
        CHECK(d.op == Operacion::IN_PORT);
        CHECK(d.rd == 1);
        CHECK(d.puerto8 == 0x05);
    }
    {
        InstruccionDecodificada d = dec({0x7A, 0x05});
        CHECK(d.es_valida());
        CHECK(d.op == Operacion::OUT_PORT);
        CHECK(d.rs == 2);
        CHECK(d.puerto8 == 0x05);
    }
    {
        InstruccionDecodificada d = dec({0x40, 0x34});
        CHECK(d.es_valida());
        CHECK(d.op == Operacion::ALU);
        CHECK(d.operacion_alu == OperacionAlu8::ADD);
        CHECK(d.rd == 1);
        CHECK(d.rs == 2);
        CHECK(d.escritura_registro == true);
    }
    {
        InstruccionDecodificada d = dec({0x40, 0xE4});
        CHECK(d.es_valida());
        CHECK(d.operacion_alu == OperacionAlu8::SUB);
        CHECK(d.rd == 3);
        CHECK(d.rs == 0);
        CHECK(d.escritura_registro == true);
    }
    {
        InstruccionDecodificada d = dec({0x41, 0x0C});
        CHECK(d.es_valida());
        CHECK(d.operacion_alu == OperacionAlu8::AND);
        CHECK(d.rd == 0);
        CHECK(d.rs == 1);
        CHECK(d.escritura_registro == true);
    }
    {
        InstruccionDecodificada d = dec({0x41, 0xDC});
        CHECK(d.es_valida());
        CHECK(d.operacion_alu == OperacionAlu8::OR);
        CHECK(d.rd == 2);
        CHECK(d.rs == 3);
        CHECK(d.escritura_registro == true);
    }
    {
        InstruccionDecodificada d = dec({0x42, 0x2C});
        CHECK(d.es_valida());
        CHECK(d.operacion_alu == OperacionAlu8::XOR);
        CHECK(d.rd == 1);
        CHECK(d.rs == 1);
        CHECK(d.escritura_registro == true);
    }
    {
        InstruccionDecodificada d = dec({0x42, 0xC8});
        CHECK(d.es_valida());
        CHECK(d.operacion_alu == OperacionAlu8::CMP);
        CHECK(d.rd == 2);
        CHECK(d.rs == 1);
        CHECK(d.escritura_registro == false); // CMP solo actualiza banderas.
    }
}

// ============================================================================
// 4. Vectores de 3 bytes
// ============================================================================
void probar_vectores_tres_bytes() {
    std::cout << "[4] Vectores de 3 bytes" << std::endl;

    {
        InstruccionDecodificada d = dec({0x83, 0x48, 0xC0});
        CHECK(d.es_valida());
        CHECK(d.longitud == 3);
        CHECK(d.op == Operacion::LOAD_DIR);
        CHECK(d.rd == 3);
        CHECK(d.dir10 == 0x123);
    }
    {
        InstruccionDecodificada d = dec({0x87, 0x48, 0xC0});
        CHECK(d.es_valida());
        CHECK(d.op == Operacion::STORE_DIR);
        CHECK(d.rs == 3);
        CHECK(d.dir10 == 0x123);
    }
    {
        InstruccionDecodificada d = dec({0x83, 0xFF, 0xC0});
        CHECK(d.es_valida());
        CHECK(d.op == Operacion::LOAD_DIR);
        CHECK(d.rd == 3);
        CHECK(d.dir10 == 0x3FF); // Ultima direccion de datos valida.
    }
    {
        InstruccionDecodificada d = dec({0x84, 0x00, 0x00});
        CHECK(d.es_valida());
        CHECK(d.op == Operacion::STORE_DIR);
        CHECK(d.rs == 0);
        CHECK(d.dir10 == 0x000);
    }
}

// ============================================================================
// 5. Codificaciones invalidas y no canonicas
// ============================================================================
void probar_codificaciones_invalidas() {
    std::cout << "[5] Codificaciones invalidas y no canonicas" << std::endl;

    // LL = 11 en cualquier combinacion de opcode y bits bajos.
    for (int opcode = 0; opcode < 16; ++opcode) {
        for (int r = 0; r < 4; ++r) {
            const uint8_t b0 = (uint8_t)(0xC0u | (opcode << 2) | r);
            InstruccionDecodificada d = dec({b0, 0x00, 0x00});
            CHECK(d.error == ErrorDecodificacion::LONGITUD_INVALIDA);
            CHECK(d.longitud == 0);
        }
    }

    // INC ARx usa opcode 0x8; el bit de registro 1 debe ser cero.
    for (int r = 2; r < 4; ++r) {
        InstruccionDecodificada d = dec({codificar_1(0x8, (uint8_t)r)});
        CHECK(d.error == ErrorDecodificacion::NO_CANONICA);
    }

    // Opcodes reservados de 1 byte (0x9-0xF).
    for (int opcode = 9; opcode < 16; ++opcode) {
        for (int r = 0; r < 4; ++r) {
            InstruccionDecodificada d = dec({codificar_1((uint8_t)opcode, (uint8_t)r)});
            CHECK(d.error == ErrorDecodificacion::CODIGO_RESERVADO);
        }
    }

    // RET, NOP y HALT exigen R = 00.
    for (int opcode = 5; opcode <= 7; ++opcode) {
        for (int r = 1; r < 4; ++r) {
            InstruccionDecodificada d = dec({codificar_1((uint8_t)opcode, (uint8_t)r)});
            CHECK(d.error == ErrorDecodificacion::NO_CANONICA);
        }
    }

    // MOV: p[5:0] debe ser cero.
    for (int bajo = 1; bajo < 64; ++bajo) {
        std::vector<uint8_t> buf;
        poner_2(buf, 0x1, (uint16_t)((1u << 8) | (2u << 6) | (uint16_t)bajo));
        InstruccionDecodificada d = bc8::isa::decodificar(buf.data(), buf.size());
        CHECK(d.error == ErrorDecodificacion::NO_CANONICA);
    }
    {
        std::vector<uint8_t> buf;
        poner_2(buf, 0x1, (uint16_t)((1u << 8) | (2u << 6)));
        InstruccionDecodificada d = bc8::isa::decodificar(buf.data(), buf.size());
        CHECK(d.es_valida());
    }

    // LOAD/STORE indirecto: p[6:0] debe ser cero.
    for (int bajo = 1; bajo < 128; ++bajo) {
        std::vector<uint8_t> buf_load;
        poner_2(buf_load, 0xB, (uint16_t)((3u << 8) | (1u << 7) | (uint16_t)bajo));
        InstruccionDecodificada dl = bc8::isa::decodificar(buf_load.data(), buf_load.size());
        CHECK(dl.error == ErrorDecodificacion::NO_CANONICA);

        std::vector<uint8_t> buf_store;
        poner_2(buf_store, 0xC, (uint16_t)((2u << 8) | (0u << 7) | (uint16_t)bajo));
        InstruccionDecodificada ds = bc8::isa::decodificar(buf_store.data(), buf_store.size());
        CHECK(ds.error == ErrorDecodificacion::NO_CANONICA);
    }

    // ALU: p[1:0] debe ser cero.
    for (int bajo = 1; bajo < 4; ++bajo) {
        std::vector<uint8_t> buf;
        poner_2(buf, 0x0, (uint16_t)(0x34u | (uint16_t)bajo));
        InstruccionDecodificada d = bc8::isa::decodificar(buf.data(), buf.size());
        CHECK(d.error == ErrorDecodificacion::NO_CANONICA);
    }

    // ALU: alu_op reservado 6 y 7.
    for (int codigo = 6; codigo <= 7; ++codigo) {
        std::vector<uint8_t> buf;
        const uint16_t p = (uint16_t)(((uint16_t)codigo << 7) | (1u << 5) |
                                      (2u << 3) | (1u << 2));
        poner_2(buf, 0x0, p);
        InstruccionDecodificada d = bc8::isa::decodificar(buf.data(), buf.size());
        CHECK(d.error == ErrorDecodificacion::CODIGO_RESERVADO);
    }

    // ALU: coherencia de wb (CMP=0, resto=1).
    {
        std::vector<uint8_t> buf;
        poner_2(buf, 0x0, (uint16_t)0x30); // ADD con wb=0
        InstruccionDecodificada d = bc8::isa::decodificar(buf.data(), buf.size());
        CHECK(d.error == ErrorDecodificacion::NO_CANONICA);
    }
    {
        std::vector<uint8_t> buf;
        poner_2(buf, 0x0, (uint16_t)0x2CC); // CMP con wb=1
        InstruccionDecodificada d = bc8::isa::decodificar(buf.data(), buf.size());
        CHECK(d.error == ErrorDecodificacion::NO_CANONICA);
    }

    // 2 bytes: opcode 0xF reservado (las 1024 payloads).
    for (int p = 0; p < 1024; ++p) {
        std::vector<uint8_t> buf;
        poner_2(buf, 0xF, (uint16_t)p);
        InstruccionDecodificada d = bc8::isa::decodificar(buf.data(), buf.size());
        CHECK(d.error == ErrorDecodificacion::CODIGO_RESERVADO);
    }

    // 3 bytes: opcodes 0x2-0xF reservados (muestra dirigida).
    for (int opcode = 2; opcode < 16; ++opcode) {
        std::vector<uint8_t> buf;
        poner_3(buf, (uint8_t)opcode, 0x00000u);
        InstruccionDecodificada d = bc8::isa::decodificar(buf.data(), buf.size());
        CHECK(d.error == ErrorDecodificacion::CODIGO_RESERVADO);
    }

    // 3 bytes: p[5:0] debe ser cero.
    for (int bajo = 1; bajo < 64; ++bajo) {
        std::vector<uint8_t> buf;
        poner_3(buf, 0x0, (uint32_t)((3u << 16) | (0x123u << 6) | (uint32_t)bajo));
        InstruccionDecodificada d = bc8::isa::decodificar(buf.data(), buf.size());
        CHECK(d.error == ErrorDecodificacion::NO_CANONICA);

        std::vector<uint8_t> buf_store;
        poner_3(buf_store, 0x1,
              (uint32_t)((2u << 16) | (0x055u << 6) | (uint32_t)bajo));
        InstruccionDecodificada ds = bc8::isa::decodificar(buf_store.data(), buf_store.size());
        CHECK(ds.error == ErrorDecodificacion::NO_CANONICA);
    }

    // Truncamiento.
    {
        InstruccionDecodificada d = dec({0x48});
        CHECK(d.error == ErrorDecodificacion::TRUNCADA);
        CHECK(d.longitud == 2);
    }
    {
        InstruccionDecodificada d = dec({0x80});
        CHECK(d.error == ErrorDecodificacion::TRUNCADA);
        CHECK(d.longitud == 3);
    }
    {
        InstruccionDecodificada d = dec({0x80, 0x00});
        CHECK(d.error == ErrorDecodificacion::TRUNCADA);
        CHECK(d.longitud == 3);
    }
    {
        InstruccionDecodificada d = bc8::isa::decodificar(nullptr, 4);
        CHECK(d.error == ErrorDecodificacion::TRUNCADA);
    }
    {
        const uint8_t b = 0x00;
        InstruccionDecodificada d = bc8::isa::decodificar(&b, 0);
        CHECK(d.error == ErrorDecodificacion::TRUNCADA);
    }
}

// ============================================================================
// 6. Limites de memoria y destinos de control
// ============================================================================
void probar_rango_y_limites() {
    std::cout << "[6] Limites de memoria y destinos de control" << std::endl;

    // Fin de memoria de instrucciones.
    {
        InstruccionDecodificada d = dec({0x1C}, 0x3FE);
        CHECK(d.es_valida()); // Un HALT de 1 byte cabe en 0x3FE.
    }
    {
        InstruccionDecodificada d = dec({0x1C}, 0x3FF);
        CHECK(d.error == ErrorDecodificacion::FUERA_DE_RANGO);
    }
    {
        InstruccionDecodificada d = dec({0x45, 0x80}, 0x3FD);
        CHECK(d.es_valida()); // Ultimo byte en 0x3FE.
    }
    {
        InstruccionDecodificada d = dec({0x45, 0x80}, 0x3FE);
        CHECK(d.error == ErrorDecodificacion::FUERA_DE_RANGO);
    }
    {
        InstruccionDecodificada d = dec({0x45}, 0x3FE);
        CHECK(d.error == ErrorDecodificacion::FUERA_DE_RANGO);
    }
    {
        InstruccionDecodificada d = dec({}, 0x3FF);
        CHECK(d.error == ErrorDecodificacion::FUERA_DE_RANGO);
    }
    {
        InstruccionDecodificada d = dec({0x83, 0x48, 0xC0}, 0x3FC);
        CHECK(d.es_valida()); // Ultimo byte en 0x3FE.
    }
    {
        InstruccionDecodificada d = dec({0x83, 0x48, 0xC0}, 0x3FD);
        CHECK(d.error == ErrorDecodificacion::FUERA_DE_RANGO);
    }

    // Destinos de salto: 0x3FE valido, 0x3FF invalido.
    {
        InstruccionDecodificada d = dec({0x57, 0xFE}); // JMP 0x3FE
        CHECK(d.es_valida());
        CHECK(d.op == Operacion::JMP);
        CHECK(d.dir10 == 0x3FE);
    }
    {
        InstruccionDecodificada d = dec({0x57, 0xFF}); // JMP 0x3FF
        CHECK(d.error == ErrorDecodificacion::DESTINO_INVALIDO);
    }
    {
        InstruccionDecodificada d = dec({0x6B, 0xFE}); // CALL 0x3FE
        CHECK(d.es_valida());
        CHECK(d.op == Operacion::CALL);
        CHECK(d.dir10 == 0x3FE);
    }
    {
        InstruccionDecodificada d = dec({0x6B, 0xFF}); // CALL 0x3FF
        CHECK(d.error == ErrorDecodificacion::DESTINO_INVALIDO);
    }
    for (int opcode = 6; opcode <= 9; ++opcode) {
        std::vector<uint8_t> buf;
        poner_2(buf, (uint8_t)opcode, 0x3FF);
        InstruccionDecodificada d = bc8::isa::decodificar(buf.data(), buf.size());
        CHECK(d.error == ErrorDecodificacion::DESTINO_INVALIDO);
    }

    // Retorno de CALL: la direccion siguiente debe ser <= 0x3FE.
    {
        InstruccionDecodificada d = dec({0x68, 0x00}, 0x3FC); // retorno 0x3FE
        CHECK(d.es_valida());
    }
    {
        InstruccionDecodificada d = dec({0x68, 0x00}, 0x3FD); // retorno 0x3FF
        CHECK(d.error == ErrorDecodificacion::DESTINO_INVALIDO);
    }
    {
        InstruccionDecodificada d = dec({0x68, 0x00}, 0x3FE); // fetch no cabe
        CHECK(d.error == ErrorDecodificacion::FUERA_DE_RANGO);
    }

    // Direcciones de datos de 10 bits en los extremos.
    {
        InstruccionDecodificada d = dec({0x84, 0x00, 0x00}); // STORE [0x000],R0
        CHECK(d.es_valida());
        CHECK(d.dir10 == 0x000);
    }
    {
        InstruccionDecodificada d = dec({0x87, 0xFF, 0xC0}); // STORE [0x3FF],R3
        CHECK(d.es_valida());
        CHECK(d.dir10 == 0x3FF);
    }
    {
        InstruccionDecodificada d = dec({0x83, 0x48, 0xC0}); // LOAD R3,[0x123]
        CHECK(d.es_valida());
        CHECK(d.dir10 == 0x123);
    }
}

// ============================================================================
// Extraccion exhaustiva de campos inmediatos, puertos y direcciones
// ============================================================================
void probar_exhaustividad_campos() {
    std::cout << "[7] Extraccion exhaustiva de campos" << std::endl;

    const bc8::OperacionAlu alu_esperada[] = {
        bc8::ALU_ADD, bc8::ALU_SUB, bc8::ALU_AND,
        bc8::ALU_OR, bc8::ALU_XOR, bc8::ALU_CMP
    };
    for (uint8_t codigo = 0; codigo < 6; ++codigo) {
        bc8::OperacionAlu mapeado = bc8::ALU_ADD;
        CHECK(bc8::isa::a_operacion_alu_hardware((OperacionAlu8)codigo, mapeado));
        CHECK(mapeado == alu_esperada[codigo]);
    }
    {
        bc8::OperacionAlu mapeado = bc8::ALU_CMP;
        CHECK(!bc8::isa::a_operacion_alu_hardware((OperacionAlu8)6, mapeado));
        CHECK(mapeado == bc8::ALU_CMP);
    }

    for (uint8_t registro = 0; registro < 4; ++registro) {
        for (uint16_t valor = 0; valor < 256; ++valor) {
            std::vector<uint8_t> buf;
            poner_2(buf, 0x2, (uint16_t)((registro << 8) | valor));
            InstruccionDecodificada ldi = bc8::isa::decodificar(buf.data(), buf.size());
            CHECK(ldi.es_valida());
            CHECK(ldi.op == Operacion::LDI);
            CHECK(ldi.rd == registro);
            CHECK(ldi.inm8 == valor);

            buf.clear();
            poner_2(buf, 0xD, (uint16_t)((registro << 8) | valor));
            InstruccionDecodificada instruccion_entrada = bc8::isa::decodificar(buf.data(), buf.size());
            CHECK(instruccion_entrada.es_valida());
            CHECK(instruccion_entrada.op == Operacion::IN_PORT);
            CHECK(instruccion_entrada.rd == registro);
            CHECK(instruccion_entrada.puerto8 == valor);

            buf.clear();
            poner_2(buf, 0xE, (uint16_t)((registro << 8) | valor));
            InstruccionDecodificada instruccion_salida = bc8::isa::decodificar(buf.data(), buf.size());
            CHECK(instruccion_salida.es_valida());
            CHECK(instruccion_salida.op == Operacion::OUT_PORT);
            CHECK(instruccion_salida.rs == registro);
            CHECK(instruccion_salida.puerto8 == valor);
        }
    }

    for (uint8_t ar = 0; ar < 2; ++ar) {
        for (uint16_t direccion = 0; direccion <= 0x03FF; ++direccion) {
            std::vector<uint8_t> buf;
            poner_2(buf, (uint8_t)(0x3 + ar), direccion);
            InstruccionDecodificada ldi10 = bc8::isa::decodificar(buf.data(), buf.size());
            CHECK(ldi10.es_valida());
            CHECK(ldi10.dir10 == direccion);
            CHECK(ldi10.ar == ar);

            buf.clear();
            poner_2(buf, 0x5, direccion);
            InstruccionDecodificada salto = bc8::isa::decodificar(buf.data(), buf.size());
            if (direccion <= bc8::isa::ULTIMO_BYTE_INSTRUCCION) {
                CHECK(salto.es_valida());
                CHECK(salto.dir10 == direccion);
            } else {
                CHECK(salto.error == ErrorDecodificacion::DESTINO_INVALIDO);
            }
        }
    }

    for (uint8_t registro = 0; registro < 4; ++registro) {
        for (uint16_t direccion = 0; direccion <= 0x03FF; ++direccion) {
            uint8_t buf[3];
            uint32_t carga_codificada =
                ((uint32_t)registro << 16) | ((uint32_t)direccion << 6);
            buf[0] = (uint8_t)(0x80u | ((carga_codificada >> 16) & 0x03u));
            buf[1] = (uint8_t)((carga_codificada >> 8) & 0xFFu);
            buf[2] = (uint8_t)(carga_codificada & 0xFFu);
            InstruccionDecodificada carga = bc8::isa::decodificar(buf, 3);
            CHECK(carga.es_valida());
            CHECK(carga.op == Operacion::LOAD_DIR);
            CHECK(carga.rd == registro);
            CHECK(carga.dir10 == direccion);

            buf[0] = (uint8_t)(0x84u | ((carga_codificada >> 16) & 0x03u));
            InstruccionDecodificada store = bc8::isa::decodificar(buf, 3);
            CHECK(store.es_valida());
            CHECK(store.op == Operacion::STORE_DIR);
            CHECK(store.rs == registro);
            CHECK(store.dir10 == direccion);
        }
    }
}

// ============================================================================
// 8. Barridos exhaustivos y recuento del espacio de codificacion
// ============================================================================
void probar_cuentas_exhaustivas() {
    std::cout << "[8] Barridos exhaustivos y recuento" << std::endl;

    // 1 byte: 64 combinaciones con prefijo 00.
    uint32_t valida1 = 0;
    for (int opcode = 0; opcode < 16; ++opcode) {
        for (int r = 0; r < 4; ++r) {
            InstruccionDecodificada d = dec({codificar_1((uint8_t)opcode, (uint8_t)r)});
            if (d.es_valida()) ++valida1;
        }
    }
    CHECK(valida1 == 25);

    // 2 bytes: 16.384 combinaciones con prefijo 01.
    uint32_t valida2 = 0;
    uint32_t total2 = 0;
    for (int opcode = 0; opcode < 16; ++opcode) {
        for (int carga = 0; carga < 1024; ++carga) {
            std::vector<uint8_t> buf;
            poner_2(buf, (uint8_t)opcode, (uint16_t)carga);
            InstruccionDecodificada d = bc8::isa::decodificar(buf.data(), buf.size());
            if (d.es_valida()) ++valida2;
            ++total2;
        }
    }
    CHECK(total2 == 16384);
    CHECK(valida2 == 11386);

    // 3 bytes: 4.194.304 combinaciones con prefijo 10.
    uint32_t valida3 = 0;
    uint32_t reservada3 = 0;
    uint32_t no_canonica3 = 0;
    uint32_t total3 = 0;
    uint8_t buf[3];
    for (int opcode = 0; opcode < 16; ++opcode) {
        for (uint32_t carga = 0; carga < 262144u; ++carga) {
            buf[0] = (uint8_t)(0x80u | ((uint8_t)opcode << 2) |
                               ((carga >> 16) & 0x03u));
            buf[1] = (uint8_t)((carga >> 8) & 0xFFu);
            buf[2] = (uint8_t)(carga & 0xFFu);
            InstruccionDecodificada d = bc8::isa::decodificar(buf, 3);
            if (d.es_valida()) {
                ++valida3;
            } else if (d.error == ErrorDecodificacion::CODIGO_RESERVADO) {
                ++reservada3;
            } else if (d.error == ErrorDecodificacion::NO_CANONICA) {
                ++no_canonica3;
            }
            ++total3;
        }
    }
    CHECK(total3 == 4194304u);
    CHECK(valida3 == 8192u);
    CHECK(reservada3 == 3670016u);
    CHECK(no_canonica3 == 516096u);
    CHECK(valida3 + reservada3 + no_canonica3 == total3);

    // Total de palabras validas del espacio de codificacion.
    CHECK(valida1 + valida2 + valida3 == 19603u);

    std::cout << "      1 byte : " << valida1 << " validas de 64" << std::endl;
    std::cout << "      2 bytes: " << valida2 << " validas de 16384" << std::endl;
    std::cout << "      3 bytes: " << valida3 << " validas de 4194304" << std::endl;
    std::cout << "      Total  : " << (valida1 + valida2 + valida3) << std::endl;
}

// ============================================================================
// 9. Ida y vuelta ensamblador -> decodificador
// ============================================================================
void probar_ida_y_vuelta_ensamblador() {
    std::cout << "[9] Ida y vuelta ensamblador -> decodificador" << std::endl;

    {
        Ensamblador ar;
        CHECK(ar.inc_ar(0));
        CHECK(ar.inc_ar(1));
        CHECK(ar.halt());
        CHECK(ar.finalizar());
        CHECK(ar.imagen().size() == 3);
        CHECK(ar.imagen()[0] == 0x20);
        CHECK(ar.imagen()[1] == 0x21);
        InstruccionDecodificada d0 = dec({ar.imagen()[0]});
        InstruccionDecodificada d1 = dec({ar.imagen()[1]});
        CHECK(d0.es_valida() && d0.op == Operacion::INC_AR && d0.ar == 0);
        CHECK(d1.es_valida() && d1.op == Operacion::INC_AR && d1.ar == 1);
    }

    Ensamblador ensamblador_aux;
    CHECK(ensamblador_aux.etiqueta("start"));
    CHECK(ensamblador_aux.ldi(0, 0x41));
    CHECK(ensamblador_aux.ldi10(0, 0x123));
    CHECK(ensamblador_aux.load_ind(3, 0));
    CHECK(ensamblador_aux.operacion_alu(OperacionAlu8::ADD, 3, 0));
    CHECK(ensamblador_aux.jz_etiqueta("done"));
    CHECK(ensamblador_aux.store_dir(3, 0x123));
    CHECK(ensamblador_aux.call_etiqueta("sub"));
    CHECK(ensamblador_aux.jmp_etiqueta("start"));
    CHECK(ensamblador_aux.etiqueta("done"));
    CHECK(ensamblador_aux.halt());
    CHECK(ensamblador_aux.etiqueta("sub"));
    CHECK(ensamblador_aux.push(3));
    CHECK(ensamblador_aux.pop(3));
    CHECK(ensamblador_aux.retorno());
    CHECK(ensamblador_aux.finalizar());
    CHECK(ensamblador_aux.es_valida());
    CHECK(ensamblador_aux.tamano() == 0x15u);

    const uint8_t esperado[0x15] = {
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

    const std::vector<uint8_t>& imagen = ensamblador_aux.imagen();
    CHECK(imagen.size() == sizeof(esperado));
    for (std::size_t i = 0; i < sizeof(esperado); ++i) {
        CHECK(imagen[i] == esperado[i]);
    }

    // Recorrido secuencial: cada instruccion decodifica sin error y las
    // longitudes suman exactamente el tamano de la imagen.
    uint16_t pc = 0;
    uint32_t instrucciones = 0;
    std::vector<Operacion> operaciones;
    while (pc < (uint16_t)imagen.size()) {
        InstruccionDecodificada d = bc8::isa::decodificar(imagen.data() + pc,
                                                imagen.size() - pc, pc);
        CHECK(d.es_valida());
        if (!d.es_valida()) break;
        CHECK(d.longitud >= 1 && d.longitud <= 3);
        operaciones.push_back(d.op);
        pc = (uint16_t)(pc + d.longitud);
        ++instrucciones;
    }
    CHECK(pc == (uint16_t)imagen.size());
    CHECK(instrucciones == 12);
    CHECK(operaciones.size() == 12);
    if (operaciones.size() == 12) {
        CHECK(operaciones[0] == Operacion::LDI);
        CHECK(operaciones[1] == Operacion::LDI10_AR0);
        CHECK(operaciones[2] == Operacion::LOAD_IND);
        CHECK(operaciones[3] == Operacion::ALU);
        CHECK(operaciones[4] == Operacion::JZ);
        CHECK(operaciones[5] == Operacion::STORE_DIR);
        CHECK(operaciones[6] == Operacion::CALL);
        CHECK(operaciones[7] == Operacion::JMP);
        CHECK(operaciones[8] == Operacion::HALT);
        CHECK(operaciones[9] == Operacion::PUSH);
        CHECK(operaciones[10] == Operacion::POP);
        CHECK(operaciones[11] == Operacion::RET);
    }

    // Etiquetas resueltas correctamente.
    {
        InstruccionDecodificada d = bc8::isa::decodificar(imagen.data() + 0x08,
                                                imagen.size() - 0x08, 0x08);
        CHECK(d.es_valida());
        CHECK(d.op == Operacion::JZ);
        CHECK(d.dir10 == 0x11);
    }
    {
        InstruccionDecodificada d = bc8::isa::decodificar(imagen.data() + 0x0D,
                                                imagen.size() - 0x0D, 0x0D);
        CHECK(d.es_valida());
        CHECK(d.op == Operacion::CALL);
        CHECK(d.dir10 == 0x12);
    }
    {
        InstruccionDecodificada d = bc8::isa::decodificar(imagen.data() + 0x0F,
                                                imagen.size() - 0x0F, 0x0F);
        CHECK(d.es_valida());
        CHECK(d.op == Operacion::JMP);
        CHECK(d.dir10 == 0x00);
    }
    {
        InstruccionDecodificada d = bc8::isa::decodificar(imagen.data() + 0x0A,
                                                imagen.size() - 0x0A, 0x0A);
        CHECK(d.es_valida());
        CHECK(d.op == Operacion::STORE_DIR);
        CHECK(d.rs == 3);
        CHECK(d.dir10 == 0x123);
    }
}

// ============================================================================
// 10. Validaciones del ensamblador
// ============================================================================
void probar_errores_ensamblador() {
    std::cout << "[10] Validaciones del ensamblador" << std::endl;

    // Etiqueta duplicada.
    {
        Ensamblador a;
        a.etiqueta("x");
        a.nop();
        a.etiqueta("x");
        CHECK(!a.es_valida());
        CHECK(!a.error().empty());
    }

    // Etiqueta vacia.
    {
        Ensamblador a;
        CHECK(!a.etiqueta(""));
        CHECK(!a.es_valida());
    }

    // Etiqueta no definida.
    {
        Ensamblador a;
        CHECK(a.jmp_etiqueta("nowhere"));
        CHECK(!a.finalizar());
        CHECK(!a.es_valida());
    }

    // Destino de salto fuera de rango.
    {
        Ensamblador a;
        CHECK(!a.jmp(0x3FF));
        CHECK(!a.es_valida());
    }

    // Destino que no es inicio de instruccion.
    {
        Ensamblador a;
        CHECK(a.ldi(0, 0x00)); // ocupa 0x00 y 0x01
        CHECK(a.jmp(0x01));    // apunta al byte intermedio
        CHECK(!a.finalizar());
        CHECK(!a.es_valida());
    }

    // Registro fuera de rango.
    {
        Ensamblador a;
        CHECK(!a.inc(4));
        CHECK(!a.es_valida());
    }
    {
        Ensamblador a;
        CHECK(!a.inc_ar(2));
        CHECK(!a.es_valida());
    }

    // Direccion de 10 bits fuera de rango.
    {
        Ensamblador a;
        CHECK(!a.ldi10(0, 0x400));
        CHECK(!a.es_valida());
    }
    {
        Ensamblador a;
        CHECK(!a.load_dir(0, 0x400));
        CHECK(!a.es_valida());
    }

    // CALL en 0x3FD: el retorno seria 0x3FF.
    {
        Ensamblador a;
        for (int i = 0; i < 0x3FD; ++i) {
            CHECK(a.nop());
        }
        CHECK(a.tamano() == 0x3FDu);
        CHECK(!a.call(0x000));
        CHECK(!a.es_valida());
        CHECK(a.tamano() == 0x3FDu); // No se emitio nada.
    }

    // Desbordamiento de la imagen: 0x3FE es el ultimo byte valido.
    {
        Ensamblador a;
        for (int i = 0; i < 0x3FE; ++i) {
            CHECK(a.nop());
        }
        CHECK(a.tamano() == 0x3FEu);
        CHECK(a.nop()); // ocupa 0x3FE
        CHECK(a.tamano() == 0x3FFu);
        CHECK(!a.nop()); // no cabe
        CHECK(!a.es_valida());
        CHECK(a.tamano() == 0x3FFu);
    }

    // Etiqueta en 0x3FF (fuera del rango ejecutable).
    {
        Ensamblador a;
        for (int i = 0; i < 0x3FF; ++i) {
            CHECK(a.nop());
        }
        CHECK(!a.etiqueta("end"));
        CHECK(!a.es_valida());
    }

    // Salto directo valido a un inicio de instruccion.
    {
        Ensamblador a;
        CHECK(a.nop());      // 0x00
        CHECK(a.jmp(0x000)); // 0x01, destino valido
        CHECK(a.finalizar());
        CHECK(a.es_valida());
        CHECK(a.tamano() == 3u);
        CHECK(a.imagen()[1] == 0x54);
        CHECK(a.imagen()[2] == 0x00);
    }

    // Reutilizacion de etiqueta tras un salto hacia adelante.
    {
        Ensamblador a;
        CHECK(a.jnz_etiqueta("target"));
        CHECK(a.nop());
        CHECK(a.etiqueta("target"));
        CHECK(a.halt());
        CHECK(a.finalizar());
        CHECK(a.es_valida());
        CHECK(a.tamano() == 4u);
        CHECK(a.imagen()[1] == 0x03); // etiqueta definida en 0x03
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

    probar_longitud_instruccion();
    probar_vectores_un_byte();
    probar_vectores_dos_bytes();
    probar_vectores_tres_bytes();
    probar_codificaciones_invalidas();
    probar_rango_y_limites();
    probar_exhaustividad_campos();
    probar_cuentas_exhaustivas();
    probar_ida_y_vuelta_ensamblador();
    probar_errores_ensamblador();

    std::cout << "\n==========================================================" << std::endl;
    std::cout << "  Comprobaciones ejecutadas : " << comprobaciones_globales << std::endl;
    std::cout << "  Fallos                    : " << fallos_globales << std::endl;
    if (fallos_globales == 0) {
        std::cout << "  Decoder: TODAS LAS PRUEBAS PASARON CON EXITO." << std::endl;
    } else {
        std::cout << "  Decoder: SE DETECTARON FALLOS." << std::endl;
    }
    std::cout << "==========================================================" << std::endl;

    return (fallos_globales == 0) ? 0 : 1;
}
