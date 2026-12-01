#include <systemc.h>
#include <cstdint>
#include <iostream>
#include "hardware/cpu/alu8.h"

namespace {

int g_failures = 0;
uint64_t g_vectors = 0;
uint32_t g_sc_cases = 0;

struct Expected {
    uint8_t result;
    bool z;
    bool c;
    bool n;
};

// ----------------------------------------------------------------------------
// Modelo de referencia independiente (aritmetica entera, sin Adder8)
// ----------------------------------------------------------------------------
Expected model_add(uint8_t a, uint8_t b) {
    unsigned sum = (unsigned)a + (unsigned)b;
    uint8_t r = (uint8_t)(sum & 0xFFu);
    return Expected{r, r == 0, sum > 0xFFu, ((r >> 7) & 1) != 0};
}

Expected model_sub(uint8_t a, uint8_t b) {
    int diff = (int)a - (int)b;
    uint8_t r = (uint8_t)(diff & 0xFF);
    return Expected{r, r == 0, diff < 0, ((r >> 7) & 1) != 0};
}

Expected model_cmp(uint8_t a, uint8_t b) {
    return model_sub(a, b);
}

Expected model_inc(uint8_t a) {
    unsigned sum = (unsigned)a + 1u;
    uint8_t r = (uint8_t)(sum & 0xFFu);
    return Expected{r, r == 0, sum > 0xFFu, ((r >> 7) & 1) != 0};
}

Expected model_dec(uint8_t a) {
    int diff = (int)a - 1;
    uint8_t r = (uint8_t)(diff & 0xFF);
    return Expected{r, r == 0, diff < 0, ((r >> 7) & 1) != 0};
}

Expected model_and(uint8_t a, uint8_t b) {
    uint8_t r = (uint8_t)(a & b);
    return Expected{r, r == 0, false, ((r >> 7) & 1) != 0};
}

Expected model_or(uint8_t a, uint8_t b) {
    uint8_t r = (uint8_t)(a | b);
    return Expected{r, r == 0, false, ((r >> 7) & 1) != 0};
}

Expected model_xor(uint8_t a, uint8_t b) {
    uint8_t r = (uint8_t)(a ^ b);
    return Expected{r, r == 0, false, ((r >> 7) & 1) != 0};
}

Expected model_not(uint8_t a) {
    uint8_t r = (uint8_t)(~a);
    return Expected{r, r == 0, false, ((r >> 7) & 1) != 0};
}

// ----------------------------------------------------------------------------
// Comprobacion y reporte
// ----------------------------------------------------------------------------
void report_failure(const char* op_name, uint8_t a, uint8_t b, bool use_b,
                    const Expected& exp, uint8_t act_r,
                    bool act_z, bool act_c, bool act_n) {
    ++g_failures;
    if (g_failures > 20) {
        return; // Evita inundar la salida si falla un barrido completo.
    }

    std::cerr << "FALLO [" << op_name << "] A=0x" << std::hex << (int)a;
    if (use_b) {
        std::cerr << " B=0x" << (int)b;
    }
    std::cerr << std::dec
              << " | esperado R=0x" << std::hex << (int)exp.result
              << " Z=" << exp.z << " C=" << exp.c << " N=" << exp.n
              << " | obtenido R=0x" << (int)act_r
              << " Z=" << act_z << " C=" << act_c << " N=" << act_n
              << std::dec << std::endl;
}

void check_pure(const char* op_name, bc8::AluOp op, uint8_t a, uint8_t b,
                bool use_b, const Expected& exp) {
    bc8::data_t res;
    bool z = false;
    bool c = false;
    bool n = false;

    bc8::Alu8::evaluate_logic(bc8::data_t(a), bc8::data_t(b),
                              bc8::alu_op_t(static_cast<unsigned>(op)),
                              res, z, c, n);

    ++g_vectors;
    uint8_t act_r = (uint8_t)res;
    if (act_r != exp.result || z != exp.z || c != exp.c || n != exp.n) {
        report_failure(op_name, a, b, use_b, exp, act_r, z, c, n);
    }
}

void exhaustive_binary(const char* op_name, bc8::AluOp op,
                       Expected (*model)(uint8_t, uint8_t)) {
    for (unsigned a = 0; a < 256; ++a) {
        for (unsigned b = 0; b < 256; ++b) {
            Expected exp = model((uint8_t)a, (uint8_t)b);
            check_pure(op_name, op, (uint8_t)a, (uint8_t)b, true, exp);
        }
    }
}

void exhaustive_unary(const char* op_name, bc8::AluOp op,
                      Expected (*model)(uint8_t)) {
    for (unsigned a = 0; a < 256; ++a) {
        Expected exp = model((uint8_t)a);
        check_pure(op_name, op, (uint8_t)a, 0x00, false, exp);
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
    sc_signal<bc8::data_t>   sig_a("sig_a");
    sc_signal<bc8::data_t>   sig_b("sig_b");
    sc_signal<bc8::alu_op_t> sig_op("sig_op");

    sc_signal<bc8::data_t> sig_result("sig_result");
    sc_signal<bool>        sig_z("sig_z");
    sc_signal<bool>        sig_c("sig_c");
    sc_signal<bool>        sig_n("sig_n");

    bc8::Alu8 alu("alu8_instance");
    alu.operand_a(sig_a);
    alu.operand_b(sig_b);
    alu.alu_op(sig_op);
    alu.result(sig_result);
    alu.flag_z(sig_z);
    alu.flag_c(sig_c);
    alu.flag_n(sig_n);

    auto run_sc_case = [&](bc8::AluOp op, uint8_t a, uint8_t b,
                           uint8_t exp_r, bool exp_z, bool exp_c, bool exp_n,
                           const char* desc) {
        sig_a.write(a);
        sig_b.write(b);
        sig_op.write(bc8::alu_op_t(static_cast<unsigned>(op)));
        sc_start(1, SC_NS);

        uint8_t act_r = (uint8_t)sig_result.read();
        bool act_z = sig_z.read();
        bool act_c = sig_c.read();
        bool act_n = sig_n.read();

        ++g_sc_cases;
        if (act_r != exp_r || act_z != exp_z || act_c != exp_c || act_n != exp_n) {
            Expected exp{exp_r, exp_z, exp_c, exp_n};
            report_failure(desc, a, b, true, exp, act_r, act_z, act_c, act_n);
            return;
        }

        std::cout << "  [PASS] " << desc << " -> R=0x" << std::hex
                  << (int)act_r << std::dec << " [Z=" << act_z
                  << " C=" << act_c << " N=" << act_n << "]" << std::endl;
    };

    // ------------------------------------------------------------------
    // Casos dirigidos a traves de los puertos SystemC reales
    // ------------------------------------------------------------------
    std::cout << "\n--- 1. Aritmetica: ADD / SUB / INC / DEC ---" << std::endl;

    run_sc_case(bc8::ALU_ADD, 0x00, 0x00, 0x00, true,  false, false, "ADD 0x00 + 0x00 = 0x00 (Z=1)");
    run_sc_case(bc8::ALU_ADD, 0x05, 0x07, 0x0C, false, false, false, "ADD 0x05 + 0x07 = 0x0C");
    run_sc_case(bc8::ALU_ADD, 0xFF, 0x01, 0x00, true,  true,  false, "ADD 0xFF + 0x01 = 0x00 (C=1, Z=1)");
    run_sc_case(bc8::ALU_ADD, 0xFF, 0xFF, 0xFE, false, true,  true,  "ADD 0xFF + 0xFF = 0xFE (C=1, N=1)");
    run_sc_case(bc8::ALU_ADD, 0x7F, 0x01, 0x80, false, false, true,  "ADD 0x7F + 0x01 = 0x80 (N=1, sin V)");

    run_sc_case(bc8::ALU_SUB, 0x0A, 0x04, 0x06, false, false, false, "SUB 0x0A - 0x04 = 0x06 (sin prestamo)");
    run_sc_case(bc8::ALU_SUB, 0x07, 0x07, 0x00, true,  false, false, "SUB 0x07 - 0x07 = 0x00 (Z=1)");
    run_sc_case(bc8::ALU_SUB, 0x04, 0x0A, 0xFA, false, true,  true,  "SUB 0x04 - 0x0A = 0xFA (C=1 prestamo, N=1)");
    run_sc_case(bc8::ALU_SUB, 0x00, 0x01, 0xFF, false, true,  true,  "SUB 0x00 - 0x01 = 0xFF (C=1 prestamo, N=1)");
    run_sc_case(bc8::ALU_SUB, 0x00, 0xFF, 0x01, false, true,  false, "SUB 0x00 - 0xFF = 0x01 (C=1 prestamo, N=0)");

    run_sc_case(bc8::ALU_INC, 0x41, 0xFF, 0x42, false, false, false, "INC 0x41 = 0x42 (ignora operand_b)");
    run_sc_case(bc8::ALU_INC, 0x7F, 0x00, 0x80, false, false, true,  "INC 0x7F = 0x80 (N=1)");
    run_sc_case(bc8::ALU_INC, 0xFF, 0x00, 0x00, true,  true,  false, "INC 0xFF = 0x00 (C=1, Z=1)");

    run_sc_case(bc8::ALU_DEC, 0x01, 0xFF, 0x00, true,  false, false, "DEC 0x01 = 0x00 (ignora operand_b, Z=1)");
    run_sc_case(bc8::ALU_DEC, 0x00, 0x00, 0xFF, false, true,  true,  "DEC 0x00 = 0xFF (C=1 prestamo, N=1)");
    run_sc_case(bc8::ALU_DEC, 0x80, 0x00, 0x7F, false, false, false, "DEC 0x80 = 0x7F (sin prestamo)");

    std::cout << "\n--- 2. Logica: AND / OR / XOR / NOT ---" << std::endl;

    run_sc_case(bc8::ALU_AND, 0xF0, 0x0F, 0x00, true,  false, false, "AND 0xF0 & 0x0F = 0x00 (Z=1, C=0)");
    run_sc_case(bc8::ALU_AND, 0xFF, 0xAA, 0xAA, false, false, true,  "AND 0xFF & 0xAA = 0xAA (N=1, C=0)");
    run_sc_case(bc8::ALU_OR,  0xF0, 0x0F, 0xFF, false, false, true,  "OR  0xF0 | 0x0F = 0xFF (N=1, C=0)");
    run_sc_case(bc8::ALU_OR,  0x00, 0x00, 0x00, true,  false, false, "OR  0x00 | 0x00 = 0x00 (Z=1, C=0)");
    run_sc_case(bc8::ALU_XOR, 0xFF, 0xFF, 0x00, true,  false, false, "XOR 0xFF ^ 0xFF = 0x00 (Z=1, C=0)");
    run_sc_case(bc8::ALU_XOR, 0xAA, 0x55, 0xFF, false, false, true,  "XOR 0xAA ^ 0x55 = 0xFF (N=1, C=0)");
    run_sc_case(bc8::ALU_NOT, 0x00, 0xFF, 0xFF, false, false, true,  "NOT 0x00 = 0xFF (ignora operand_b, N=1, C=0)");
    run_sc_case(bc8::ALU_NOT, 0xFF, 0x00, 0x00, true,  false, false, "NOT 0xFF = 0x00 (Z=1, C=0)");
    run_sc_case(bc8::ALU_NOT, 0x80, 0x00, 0x7F, false, false, false, "NOT 0x80 = 0x7F (N=0, C=0)");

    std::cout << "\n--- 3. Comparacion: CMP (interpretacion sin signo) ---" << std::endl;

    run_sc_case(bc8::ALU_CMP, 0x2A, 0x2A, 0x00, true,  false, false, "CMP 0x2A == 0x2A (Z=1)");
    run_sc_case(bc8::ALU_CMP, 0x2A, 0x10, 0x1A, false, false, false, "CMP 0x2A > 0x10 (C=0, Z=0)");
    run_sc_case(bc8::ALU_CMP, 0x10, 0x2A, 0xE6, false, true,  true,  "CMP 0x10 < 0x2A (C=1 prestamo, N=1)");
    run_sc_case(bc8::ALU_CMP, 0x80, 0x7F, 0x01, false, false, false, "CMP 0x80 > 0x7F como unsigned");
    run_sc_case(bc8::ALU_CMP, 0x7F, 0x80, 0xFF, false, true,  true,  "CMP 0x7F < 0x80 como unsigned");

    std::cout << "\n--- 4. Codigos de operacion reservados (NOP determinista) ---" << std::endl;

    run_sc_case(static_cast<bc8::AluOp>(0x9), 0xAA, 0x55, 0x00, true, false, false, "OP 0x9 reservado -> 0x00, Z=1");
    run_sc_case(static_cast<bc8::AluOp>(0xF), 0xAA, 0x55, 0x00, true, false, false, "OP 0xF reservado -> 0x00, Z=1");

    // ------------------------------------------------------------------
    // Verificacion exhaustiva contra modelo de referencia independiente
    // ------------------------------------------------------------------
    std::cout << "\n--- 5. Verificacion exhaustiva contra modelo independiente ---" << std::endl;

    auto run_binary = [&](const char* name, bc8::AluOp op,
                          Expected (*model)(uint8_t, uint8_t)) {
        int before = g_failures;
        exhaustive_binary(name, op, model);
        if (g_failures == before) {
            std::cout << "  [PASS] " << name << ": 65,536 vectores." << std::endl;
        } else {
            std::cout << "  [FAIL] " << name << ": " << (g_failures - before)
                      << " vectores con discrepancia." << std::endl;
        }
    };

    auto run_unary = [&](const char* name, bc8::AluOp op,
                         Expected (*model)(uint8_t)) {
        int before = g_failures;
        exhaustive_unary(name, op, model);
        if (g_failures == before) {
            std::cout << "  [PASS] " << name << ": 256 vectores." << std::endl;
        } else {
            std::cout << "  [FAIL] " << name << ": " << (g_failures - before)
                      << " vectores con discrepancia." << std::endl;
        }
    };

    run_binary("ADD", bc8::ALU_ADD, model_add);
    run_binary("SUB", bc8::ALU_SUB, model_sub);
    run_binary("CMP", bc8::ALU_CMP, model_cmp);
    run_binary("AND", bc8::ALU_AND, model_and);
    run_binary("OR",  bc8::ALU_OR,  model_or);
    run_binary("XOR", bc8::ALU_XOR, model_xor);
    run_unary("INC", bc8::ALU_INC, model_inc);
    run_unary("DEC", bc8::ALU_DEC, model_dec);
    run_unary("NOT", bc8::ALU_NOT, model_not);

    // Codigos no asignados: 7 codigos x 256 valores de A = 1,792 vectores.
    int before_reserved = g_failures;
    Expected exp_reserved{0x00, true, false, false};
    for (unsigned code = 0x9; code <= 0xF; ++code) {
        for (unsigned a = 0; a < 256; ++a) {
            check_pure("RESERVADO", static_cast<bc8::AluOp>(code),
                       (uint8_t)a, 0x5A, true, exp_reserved);
        }
    }
    if (g_failures == before_reserved) {
        std::cout << "  [PASS] RESERVADOS (0x9-0xF): 1,792 vectores." << std::endl;
    } else {
        std::cout << "  [FAIL] RESERVADOS (0x9-0xF): " << (g_failures - before_reserved)
                  << " vectores con discrepancia." << std::endl;
    }

    // ------------------------------------------------------------------
    // Resumen
    // ------------------------------------------------------------------
    std::cout << "\n==========================================================" << std::endl;
    std::cout << "  Vectores puros verificados : " << g_vectors << std::endl;
    std::cout << "  Casos SystemC verificados  : " << g_sc_cases << std::endl;
    std::cout << "  Fallos                     : " << g_failures << std::endl;
    if (g_failures == 0) {
        std::cout << "  Alu8: TODAS LAS PRUEBAS PASARON CON EXITO." << std::endl;
    } else {
        std::cout << "  Alu8: SE DETECTARON FALLOS." << std::endl;
    }
    std::cout << "==========================================================" << std::endl;

    return (g_failures == 0) ? 0 : 1;
}
