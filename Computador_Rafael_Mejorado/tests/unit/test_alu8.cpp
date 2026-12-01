#include <systemc.h>
#include <cstdint>
#include <iostream>
#include "hardware/cpu/alu8.h"

namespace {

int fallos_globales = 0;
uint64_t vectores_globales = 0;
uint32_t casos_sc_globales = 0;

struct Esperado {
    uint8_t resultado;
    bool z;
    bool c;
    bool n;
};

// ----------------------------------------------------------------------------
// Modelo de referencia independiente (aritmetica entera, sin Adder8)
// ----------------------------------------------------------------------------
Esperado modelo_suma(uint8_t a, uint8_t b) {
    unsigned suma = (unsigned)a + (unsigned)b;
    uint8_t r = (uint8_t)(suma & 0xFFu);
    return Esperado{r, r == 0, suma > 0xFFu, ((r >> 7) & 1) != 0};
}

Esperado modelo_resta(uint8_t a, uint8_t b) {
    int diferencia = (int)a - (int)b;
    uint8_t r = (uint8_t)(diferencia & 0xFF);
    return Esperado{r, r == 0, diferencia < 0, ((r >> 7) & 1) != 0};
}

Esperado modelo_cmp(uint8_t a, uint8_t b) {
    return modelo_resta(a, b);
}

Esperado modelo_inc(uint8_t a) {
    unsigned suma = (unsigned)a + 1u;
    uint8_t r = (uint8_t)(suma & 0xFFu);
    return Esperado{r, r == 0, suma > 0xFFu, ((r >> 7) & 1) != 0};
}

Esperado modelo_dec(uint8_t a) {
    int diferencia = (int)a - 1;
    uint8_t r = (uint8_t)(diferencia & 0xFF);
    return Esperado{r, r == 0, diferencia < 0, ((r >> 7) & 1) != 0};
}

Esperado modelo_y(uint8_t a, uint8_t b) {
    uint8_t r = (uint8_t)(a & b);
    return Esperado{r, r == 0, false, ((r >> 7) & 1) != 0};
}

Esperado modelo_o(uint8_t a, uint8_t b) {
    uint8_t r = (uint8_t)(a | b);
    return Esperado{r, r == 0, false, ((r >> 7) & 1) != 0};
}

Esperado modelo_xor(uint8_t a, uint8_t b) {
    uint8_t r = (uint8_t)(a ^ b);
    return Esperado{r, r == 0, false, ((r >> 7) & 1) != 0};
}

Esperado modelo_no(uint8_t a) {
    uint8_t r = (uint8_t)(~a);
    return Esperado{r, r == 0, false, ((r >> 7) & 1) != 0};
}

// ----------------------------------------------------------------------------
// Comprobacion y reporte
// ----------------------------------------------------------------------------
void reportar_fallo(const char* nombre_operacion, uint8_t a, uint8_t b, bool usar_b,
                    const Esperado& esperado, uint8_t r_real,
                    bool z_real, bool c_real, bool n_real) {
    ++fallos_globales;
    if (fallos_globales > 20) {
        return; // Evita inundar la salida si falla un barrido completo.
    }

    std::cerr << "FALLO [" << nombre_operacion << "] A=0x" << std::hex << (int)a;
    if (usar_b) {
        std::cerr << " B=0x" << (int)b;
    }
    std::cerr << std::dec
              << " | esperado R=0x" << std::hex << (int)esperado.resultado
              << " Z=" << esperado.z << " C=" << esperado.c << " N=" << esperado.n
              << " | obtenido R=0x" << (int)r_real
              << " Z=" << z_real << " C=" << c_real << " N=" << n_real
              << std::dec << std::endl;
}

void comprobar_puro(const char* nombre_operacion, bc8::OperacionAlu op, uint8_t a, uint8_t b,
                bool usar_b, const Esperado& esperado) {
    bc8::dato_t resultado;
    bool z = false;
    bool c = false;
    bool n = false;

    bc8::Alu8::evaluar_logica(bc8::dato_t(a), bc8::dato_t(b),
                              bc8::op_alu_t(static_cast<unsigned>(op)),
                              resultado, z, c, n);

    ++vectores_globales;
    uint8_t r_real = (uint8_t)resultado;
    if (r_real != esperado.resultado || z != esperado.z || c != esperado.c || n != esperado.n) {
        reportar_fallo(nombre_operacion, a, b, usar_b, esperado, r_real, z, c, n);
    }
}

void exhaustivo_binario(const char* nombre_operacion, bc8::OperacionAlu op,
                       Esperado (*modelo)(uint8_t, uint8_t)) {
    for (unsigned a = 0; a < 256; ++a) {
        for (unsigned b = 0; b < 256; ++b) {
            Esperado esperado = modelo((uint8_t)a, (uint8_t)b);
            comprobar_puro(nombre_operacion, op, (uint8_t)a, (uint8_t)b, true, esperado);
        }
    }
}

void exhaustivo_unario(const char* nombre_operacion, bc8::OperacionAlu op,
                      Esperado (*modelo)(uint8_t)) {
    for (unsigned a = 0; a < 256; ++a) {
        Esperado esperado = modelo((uint8_t)a);
        comprobar_puro(nombre_operacion, op, (uint8_t)a, 0x00, false, esperado);
    }
}

} // namespace

int sc_main(int argc, char* argv[]) {
    (void)argc;
    (void)argv;

    std::cout << "==========================================================" << std::endl;
    std::cout << "  ByteCompress-8: Test Unitario - Alu8 (Fase 4)           " << std::endl;
    std::cout << "  Operaciones: ADD, SUB, INC, DEC, AND, OR, XOR, NOT, CMP " << std::endl;
    std::cout << "==========================================================" << std::endl;

    // ------------------------------------------------------------------
    // Conexion SystemC
    // ------------------------------------------------------------------
    sc_signal<bc8::dato_t>   sig_a("sig_a");
    sc_signal<bc8::dato_t>   sig_b("sig_b");
    sc_signal<bc8::op_alu_t> sig_op("sig_op");

    sc_signal<bc8::dato_t> sig_result("sig_result");
    sc_signal<bool>        sig_z("sig_z");
    sc_signal<bool>        sig_c("sig_c");
    sc_signal<bool>        sig_n("sig_n");

    bc8::Alu8 operacion_alu("alu8_instance");
    operacion_alu.operando_a(sig_a);
    operacion_alu.operando_b(sig_b);
    operacion_alu.op_alu(sig_op);
    operacion_alu.resultado(sig_result);
    operacion_alu.bandera_z(sig_z);
    operacion_alu.bandera_c(sig_c);
    operacion_alu.bandera_n(sig_n);

    auto ejecutar_caso_sc = [&](bc8::OperacionAlu op, uint8_t a, uint8_t b,
                           uint8_t r_esperado, bool z_esperado, bool c_esperado, bool n_esperado,
                           const char* descripcion) {
        sig_a.write(a);
        sig_b.write(b);
        sig_op.write(bc8::op_alu_t(static_cast<unsigned>(op)));
        sc_start(1, SC_NS);

        uint8_t r_real = (uint8_t)sig_result.read();
        bool z_real = sig_z.read();
        bool c_real = sig_c.read();
        bool n_real = sig_n.read();

        ++casos_sc_globales;
        if (r_real != r_esperado || z_real != z_esperado || c_real != c_esperado || n_real != n_esperado) {
            Esperado esperado{r_esperado, z_esperado, c_esperado, n_esperado};
            reportar_fallo(descripcion, a, b, true, esperado, r_real, z_real, c_real, n_real);
            return;
        }

        std::cout << "  [PASS] " << descripcion << " -> R=0x" << std::hex
                  << (int)r_real << std::dec << " [Z=" << z_real
                  << " C=" << c_real << " N=" << n_real << "]" << std::endl;
    };

    // ------------------------------------------------------------------
    // Casos dirigidos a traves de los puertos SystemC reales
    // ------------------------------------------------------------------
    std::cout << "\n--- 1. Aritmetica: ADD / SUB / INC / DEC ---" << std::endl;

    ejecutar_caso_sc(bc8::ALU_ADD, 0x00, 0x00, 0x00, true,  false, false, "ADD 0x00 + 0x00 = 0x00 (Z=1)");
    ejecutar_caso_sc(bc8::ALU_ADD, 0x05, 0x07, 0x0C, false, false, false, "ADD 0x05 + 0x07 = 0x0C");
    ejecutar_caso_sc(bc8::ALU_ADD, 0xFF, 0x01, 0x00, true,  true,  false, "ADD 0xFF + 0x01 = 0x00 (C=1, Z=1)");
    ejecutar_caso_sc(bc8::ALU_ADD, 0xFF, 0xFF, 0xFE, false, true,  true,  "ADD 0xFF + 0xFF = 0xFE (C=1, N=1)");
    ejecutar_caso_sc(bc8::ALU_ADD, 0x7F, 0x01, 0x80, false, false, true,  "ADD 0x7F + 0x01 = 0x80 (N=1, sin V)");

    ejecutar_caso_sc(bc8::ALU_SUB, 0x0A, 0x04, 0x06, false, false, false, "SUB 0x0A - 0x04 = 0x06 (sin prestamo)");
    ejecutar_caso_sc(bc8::ALU_SUB, 0x07, 0x07, 0x00, true,  false, false, "SUB 0x07 - 0x07 = 0x00 (Z=1)");
    ejecutar_caso_sc(bc8::ALU_SUB, 0x04, 0x0A, 0xFA, false, true,  true,  "SUB 0x04 - 0x0A = 0xFA (C=1 prestamo, N=1)");
    ejecutar_caso_sc(bc8::ALU_SUB, 0x00, 0x01, 0xFF, false, true,  true,  "SUB 0x00 - 0x01 = 0xFF (C=1 prestamo, N=1)");
    ejecutar_caso_sc(bc8::ALU_SUB, 0x00, 0xFF, 0x01, false, true,  false, "SUB 0x00 - 0xFF = 0x01 (C=1 prestamo, N=0)");

    ejecutar_caso_sc(bc8::ALU_INC, 0x41, 0xFF, 0x42, false, false, false, "INC 0x41 = 0x42 (ignora operand_b)");
    ejecutar_caso_sc(bc8::ALU_INC, 0x7F, 0x00, 0x80, false, false, true,  "INC 0x7F = 0x80 (N=1)");
    ejecutar_caso_sc(bc8::ALU_INC, 0xFF, 0x00, 0x00, true,  true,  false, "INC 0xFF = 0x00 (C=1, Z=1)");

    ejecutar_caso_sc(bc8::ALU_DEC, 0x01, 0xFF, 0x00, true,  false, false, "DEC 0x01 = 0x00 (ignora operand_b, Z=1)");
    ejecutar_caso_sc(bc8::ALU_DEC, 0x00, 0x00, 0xFF, false, true,  true,  "DEC 0x00 = 0xFF (C=1 prestamo, N=1)");
    ejecutar_caso_sc(bc8::ALU_DEC, 0x80, 0x00, 0x7F, false, false, false, "DEC 0x80 = 0x7F (sin prestamo)");

    std::cout << "\n--- 2. Logica: AND / OR / XOR / NOT ---" << std::endl;

    ejecutar_caso_sc(bc8::ALU_AND, 0xF0, 0x0F, 0x00, true,  false, false, "AND 0xF0 & 0x0F = 0x00 (Z=1, C=0)");
    ejecutar_caso_sc(bc8::ALU_AND, 0xFF, 0xAA, 0xAA, false, false, true,  "AND 0xFF & 0xAA = 0xAA (N=1, C=0)");
    ejecutar_caso_sc(bc8::ALU_OR,  0xF0, 0x0F, 0xFF, false, false, true,  "OR  0xF0 | 0x0F = 0xFF (N=1, C=0)");
    ejecutar_caso_sc(bc8::ALU_OR,  0x00, 0x00, 0x00, true,  false, false, "OR  0x00 | 0x00 = 0x00 (Z=1, C=0)");
    ejecutar_caso_sc(bc8::ALU_XOR, 0xFF, 0xFF, 0x00, true,  false, false, "XOR 0xFF ^ 0xFF = 0x00 (Z=1, C=0)");
    ejecutar_caso_sc(bc8::ALU_XOR, 0xAA, 0x55, 0xFF, false, false, true,  "XOR 0xAA ^ 0x55 = 0xFF (N=1, C=0)");
    ejecutar_caso_sc(bc8::ALU_NOT, 0x00, 0xFF, 0xFF, false, false, true,  "NOT 0x00 = 0xFF (ignora operand_b, N=1, C=0)");
    ejecutar_caso_sc(bc8::ALU_NOT, 0xFF, 0x00, 0x00, true,  false, false, "NOT 0xFF = 0x00 (Z=1, C=0)");
    ejecutar_caso_sc(bc8::ALU_NOT, 0x80, 0x00, 0x7F, false, false, false, "NOT 0x80 = 0x7F (N=0, C=0)");

    std::cout << "\n--- 3. Comparacion: CMP (interpretacion sin signo) ---" << std::endl;

    ejecutar_caso_sc(bc8::ALU_CMP, 0x2A, 0x2A, 0x00, true,  false, false, "CMP 0x2A == 0x2A (Z=1)");
    ejecutar_caso_sc(bc8::ALU_CMP, 0x2A, 0x10, 0x1A, false, false, false, "CMP 0x2A > 0x10 (C=0, Z=0)");
    ejecutar_caso_sc(bc8::ALU_CMP, 0x10, 0x2A, 0xE6, false, true,  true,  "CMP 0x10 < 0x2A (C=1 prestamo, N=1)");
    ejecutar_caso_sc(bc8::ALU_CMP, 0x80, 0x7F, 0x01, false, false, false, "CMP 0x80 > 0x7F como unsigned");
    ejecutar_caso_sc(bc8::ALU_CMP, 0x7F, 0x80, 0xFF, false, true,  true,  "CMP 0x7F < 0x80 como unsigned");

    std::cout << "\n--- 4. Codigos de operacion reservados (NOP determinista) ---" << std::endl;

    ejecutar_caso_sc(static_cast<bc8::OperacionAlu>(0x9), 0xAA, 0x55, 0x00, true, false, false, "OP 0x9 reservado -> 0x00, Z=1");
    ejecutar_caso_sc(static_cast<bc8::OperacionAlu>(0xF), 0xAA, 0x55, 0x00, true, false, false, "OP 0xF reservado -> 0x00, Z=1");

    // ------------------------------------------------------------------
    // Verificacion exhaustiva contra modelo de referencia independiente
    // ------------------------------------------------------------------
    std::cout << "\n--- 5. Verificacion exhaustiva contra modelo independiente ---" << std::endl;

    auto ejecutar_binario = [&](const char* nombre, bc8::OperacionAlu op,
                          Esperado (*modelo)(uint8_t, uint8_t)) {
        int antes = fallos_globales;
        exhaustivo_binario(nombre, op, modelo);
        if (fallos_globales == antes) {
            std::cout << "  [PASS] " << nombre << ": 65,536 vectores." << std::endl;
        } else {
            std::cout << "  [FAIL] " << nombre << ": " << (fallos_globales - antes)
                      << " vectores con discrepancia." << std::endl;
        }
    };

    auto ejecutar_unario = [&](const char* nombre, bc8::OperacionAlu op,
                         Esperado (*modelo)(uint8_t)) {
        int antes = fallos_globales;
        exhaustivo_unario(nombre, op, modelo);
        if (fallos_globales == antes) {
            std::cout << "  [PASS] " << nombre << ": 256 vectores." << std::endl;
        } else {
            std::cout << "  [FAIL] " << nombre << ": " << (fallos_globales - antes)
                      << " vectores con discrepancia." << std::endl;
        }
    };

    ejecutar_binario("ADD", bc8::ALU_ADD, modelo_suma);
    ejecutar_binario("SUB", bc8::ALU_SUB, modelo_resta);
    ejecutar_binario("CMP", bc8::ALU_CMP, modelo_cmp);
    ejecutar_binario("AND", bc8::ALU_AND, modelo_y);
    ejecutar_binario("OR",  bc8::ALU_OR,  modelo_o);
    ejecutar_binario("XOR", bc8::ALU_XOR, modelo_xor);
    ejecutar_unario("INC", bc8::ALU_INC, modelo_inc);
    ejecutar_unario("DEC", bc8::ALU_DEC, modelo_dec);
    ejecutar_unario("NOT", bc8::ALU_NOT, modelo_no);

    // Codigos no asignados: 7 codigos x 256 valores de A = 1,792 vectores.
    int antes_reservada = fallos_globales;
    Esperado reservada_esperada{0x00, true, false, false};
    for (unsigned codigo = 0x9; codigo <= 0xF; ++codigo) {
        for (unsigned a = 0; a < 256; ++a) {
            comprobar_puro("RESERVADO", static_cast<bc8::OperacionAlu>(codigo),
                       (uint8_t)a, 0x5A, true, reservada_esperada);
        }
    }
    if (fallos_globales == antes_reservada) {
        std::cout << "  [PASS] RESERVADOS (0x9-0xF): 1,792 vectores." << std::endl;
    } else {
        std::cout << "  [FAIL] RESERVADOS (0x9-0xF): " << (fallos_globales - antes_reservada)
                  << " vectores con discrepancia." << std::endl;
    }

    // ------------------------------------------------------------------
    // Resumen
    // ------------------------------------------------------------------
    std::cout << "\n==========================================================" << std::endl;
    std::cout << "  Vectores puros verificados : " << vectores_globales << std::endl;
    std::cout << "  Casos SystemC verificados  : " << casos_sc_globales << std::endl;
    std::cout << "  Fallos                     : " << fallos_globales << std::endl;
    if (fallos_globales == 0) {
        std::cout << "  Alu8: TODAS LAS PRUEBAS PASARON CON EXITO." << std::endl;
    } else {
        std::cout << "  Alu8: SE DETECTARON FALLOS." << std::endl;
    }
    std::cout << "==========================================================" << std::endl;

    return (fallos_globales == 0) ? 0 : 1;
}
