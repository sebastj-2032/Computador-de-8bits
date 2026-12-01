#include <systemc.h>
#include <cassert>
#include <iostream>
#include <iomanip>
#include "hardware/cpu/adder8.h"

int sc_main(int argc, char* argv[]) {
    (void)argc;
    (void)argv;

    std::cout << "==========================================================" << std::endl;
    std::cout << "  ByteCompress-8: Test Unitario - Adder8 (ALU Core)       " << std::endl;
    std::cout << "==========================================================" << std::endl;

    // Conectar senales del modulo SystemC
    sc_signal<bc8::data_t> sig_a("sig_a");
    sc_signal<bc8::data_t> sig_b("sig_b");
    sc_signal<bool>        sig_cin("sig_cin");
    sc_signal<bool>        sig_sub("sig_sub");

    sc_signal<bc8::data_t> sig_sum("sig_sum");
    sc_signal<bool>        sig_cout("sig_cout");
    sc_signal<bool>        sig_zero("sig_zero");
    sc_signal<bool>        sig_negative("sig_negative");
    sc_signal<bool>        sig_overflow("sig_overflow");
    sc_signal<bc8::data_t> sig_carries("sig_carries");

    bc8::Adder8 adder("adder8_instance");
    adder.a(sig_a);
    adder.b(sig_b);
    adder.cin(sig_cin);
    adder.sub(sig_sub);

    adder.sum(sig_sum);
    adder.cout(sig_cout);
    adder.zero(sig_zero);
    adder.negative(sig_negative);
    adder.overflow(sig_overflow);
    adder.carries(sig_carries);

    auto run_systemc_case = [&](uint8_t a, uint8_t b, bool cin, bool sub,
                                uint8_t exp_s, bool exp_c, bool exp_z, bool exp_n, bool exp_v,
                                const char* desc) {
        sig_a.write(a);
        sig_b.write(b);
        sig_cin.write(cin);
        sig_sub.write(sub);

        sc_start(1, SC_NS);

        uint8_t act_s = (uint8_t)sig_sum.read();
        bool act_c = sig_cout.read();
        bool act_z = sig_zero.read();
        bool act_n = sig_negative.read();
        bool act_v = sig_overflow.read();

        if (act_s != exp_s || act_c != exp_c || act_z != exp_z || act_n != exp_n || act_v != exp_v) {
            std::cerr << "FALLO en: " << desc << std::endl;
            std::cerr << "  Esperado: S=0x" << std::hex << (int)exp_s 
                      << " C=" << exp_c << " Z=" << exp_z << " N=" << exp_n << " V=" << exp_v << std::endl;
            std::cerr << "  Obtenido: S=0x" << (int)act_s 
                      << " C=" << act_c << " Z=" << act_z << " N=" << act_n << " V=" << act_v << std::dec << std::endl;
            assert(false);
        }
        std::cout << "  [PASS] " << desc << " -> S=0x" << std::hex << (int)act_s 
                  << " [C=" << act_c << " Z=" << act_z << " N=" << act_n << " V=" << act_v << "]" 
                  << std::dec << std::endl;
    };

    // ------------------------------------------------------------------------
    // SECCION 1: Casos Especificos de la Arquitectura
    // ------------------------------------------------------------------------
    std::cout << "\n--- 1. Pruebas de Casos Limite y Normales ---" << std::endl;

    // 1.1 Suma de cero mas cero (0 + 0 = 0, Z=1)
    run_systemc_case(0x00, 0x00, false, false, 0x00, false, true, false, false, "Suma cero mas cero (0 + 0 = 0)");

    // 1.2 Suma de valores pequenos (5 + 7 = 12)
    run_systemc_case(0x05, 0x07, false, false, 0x0C, false, false, false, false, "Suma de valores pequenos (5 + 7 = 12)");

    // 1.3 Suma de valores maximos (255 + 255 = 254 con C=1)
    run_systemc_case(0xFF, 0xFF, false, false, 0xFE, true, false, true, false, "Suma de valores maximos (255 + 255 = 254, C=1)");

    // 1.4 Suma de 255 + 1 = 0 con C=1 y Z=1
    run_systemc_case(0xFF, 0x01, false, false, 0x00, true, true, false, false, "Suma 255 + 1 = 0 (C=1, Z=1)");

    // 1.5 Propagacion de acarreo nibble bajo a nibble alto (0x0F + 0x01 = 0x10)
    run_systemc_case(0x0F, 0x01, false, false, 0x10, false, false, false, false, "Propagacion nibble bajo a alto (0x0F + 0x01 = 0x10)");

    // 1.6 Propagacion de acarreo completa a traves de los 8 bits (0x01 + 0xFF)
    run_systemc_case(0x01, 0xFF, false, false, 0x00, true, true, false, false, "Propagacion de acarreo bit a bit completa (0x01 + 0xFF)");

    // 1.7 Patrones alternados (0x55 + 0xAA = 0xFF sin acarreo, N=1)
    run_systemc_case(0x55, 0xAA, false, false, 0xFF, false, false, true, false, "Patron alternado (0x55 + 0xAA = 0xFF, N=1)");

    // 1.8 Patrones alternados con Cin=1 (0x55 + 0xAA + 1 = 0x00, C=1, Z=1)
    run_systemc_case(0x55, 0xAA, true, false, 0x00, true, true, false, false, "Patron alternado con Cin=1 (0x55 + 0xAA + 1 = 0x00, C=1, Z=1)");

    // ------------------------------------------------------------------------
    // SECCION 2: Pruebas de Desbordamiento con Signo (Overflow Flag V)
    // ------------------------------------------------------------------------
    std::cout << "\n--- 2. Pruebas de Desbordamiento Aritmetico con Signo (V) ---" << std::endl;

    // 2.1 Desbordamiento positivo: (+127) + (+1) = (+128) -> -128 en complemento a 2 (V=1, N=1, C=0)
    run_systemc_case(0x7F, 0x01, false, false, 0x80, false, false, true, true, "Desbordamiento (+127) + (+1) = -128 (V=1, N=1)");

    // 2.2 Desbordamiento negativo: (-128) + (-1) = -129 -> +127 en complemento a 2 (V=1, N=0, C=1)
    run_systemc_case(0x80, 0xFF, false, false, 0x7F, true, false, false, true, "Desbordamiento (-128) + (-1) = +127 (V=1, C=1)");

    // 2.3 Desbordamiento extremo: (-128) + (-128) = -256 -> 0 en complemento a 2 (V=1, Z=1, C=1)
    run_systemc_case(0x80, 0x80, false, false, 0x00, true, true, false, true, "Desbordamiento (-128) + (-128) = 0 (V=1, Z=1, C=1)");

    // 2.4 Sin desbordamiento: (+50) + (+20) = +70 (V=0, N=0, C=0)
    run_systemc_case(50, 20, false, false, 70, false, false, false, false, "Sin desbordamiento (+50) + (+20) = +70 (V=0)");

    // 2.5 Sin desbordamiento: (-50) + (-20) = -70 (V=0, N=1, C=1)
    run_systemc_case((uint8_t)(-50), (uint8_t)(-20), false, false, (uint8_t)(-70), true, false, true, false, "Sin desbordamiento (-50) + (-20) = -70 (V=0, C=1)");

    // ------------------------------------------------------------------------
    // SECCION 3: Pruebas del Modo Resta (SUB)
    // ------------------------------------------------------------------------
    std::cout << "\n--- 3. Pruebas de Resta (A - B) ---" << std::endl;

    // 3.1 Resta simple: 10 - 4 = 6 (Borrow=0, Z=0)
    run_systemc_case(10, 4, false, true, 6, false, false, false, false, "Resta normal (10 - 4 = 6, Borrow=0)");

    // 3.2 Resta con resultado cero: 7 - 7 = 0 (Z=1, Borrow=0)
    run_systemc_case(7, 7, false, true, 0, false, true, false, false, "Resta idéntica (7 - 7 = 0, Z=1, Borrow=0)");

    // 3.3 Resta con prestamo (A < B): 4 - 10 = -6 = 250 (Borrow=1, N=1)
    run_systemc_case(4, 10, false, true, 250, true, false, true, false, "Resta con prestamo (4 - 10 = 250, Borrow=1, N=1)");

    // 3.4 Resta con prestamo previo (BorrowIn = 1): 10 - 4 - 1 = 5
    run_systemc_case(10, 4, true, true, 5, false, false, false, false, "Resta con BorrowIn previo (10 - 4 - 1 = 5)");

    // 3.5 Desbordamiento en resta con signo: (+127) - (-1) = +128 -> V=1, N=1
    run_systemc_case(0x7F, 0xFF, false, true, 0x80, true, false, true, true, "Desbordamiento en resta: (+127) - (-1) = -128 (V=1)");

    // ------------------------------------------------------------------------
    // SECCION 4: Verificacion Exhaustiva 256 x 256 (65,536 x 2 Vectores en Suma)
    // ------------------------------------------------------------------------
    std::cout << "\n--- 4. Verificacion Exhaustiva (131,072 vectores de Suma) ---" << std::endl;

    uint32_t verified_add = 0;
    for (int cin_val = 0; cin_val <= 1; ++cin_val) {
        for (int a_val = 0; a_val <= 255; ++a_val) {
            for (int b_val = 0; b_val <= 255; ++b_val) {
                // Calculo de referencia matemático
                uint32_t true_sum = a_val + b_val + cin_val;
                uint8_t exp_s = (uint8_t)(true_sum & 0xFF);
                bool exp_c = (true_sum >= 256);
                bool exp_z = (exp_s == 0);
                bool exp_n = ((exp_s >> 7) & 1);

                int8_t sa = (int8_t)a_val;
                int8_t sb = (int8_t)b_val;
                int32_t true_signed_sum = sa + sb + cin_val;
                bool exp_v = (true_signed_sum < -128 || true_signed_sum > 127);

                // Evaluacion por logica de Adder8
                bc8::data_t act_s;
                bool act_c, act_z, act_n, act_v;
                bc8::data_t act_carries;

                bc8::Adder8::evaluate_logic(a_val, b_val, cin_val, false,
                                           act_s, act_c, act_z, act_n, act_v, act_carries);

                assert((uint8_t)act_s == exp_s);
                assert(act_c == exp_c);
                assert(act_z == exp_z);
                assert(act_n == exp_n);
                assert(act_v == exp_v);

                verified_add++;
            }
        }
    }
    std::cout << "  [PASS] 131,072 vectores de SUMA (Cin=0 y Cin=1) verificados con 100% de coincidencia." << std::endl;

    // ------------------------------------------------------------------------
    // SECCION 5: Verificacion Exhaustiva 256 x 256 (131,072 Vectores de Resta)
    // ------------------------------------------------------------------------
    std::cout << "\n--- 5. Verificacion Exhaustiva (131,072 vectores de Resta) ---" << std::endl;

    uint32_t verified_sub = 0;
    for (int cin_val = 0; cin_val <= 1; ++cin_val) { // cin representa borrow_in en resta
        for (int a_val = 0; a_val <= 255; ++a_val) {
            for (int b_val = 0; b_val <= 255; ++b_val) {
                // Calculo de referencia matemático de resta
                int32_t true_diff = a_val - b_val - cin_val;
                uint8_t exp_s = (uint8_t)(true_diff & 0xFF);
                bool exp_borrow = (true_diff < 0);
                bool exp_z = (exp_s == 0);
                bool exp_n = ((exp_s >> 7) & 1);

                int8_t sa = (int8_t)a_val;
                int8_t sb = (int8_t)b_val;
                int32_t true_signed_diff = sa - sb - cin_val;
                bool exp_v = (true_signed_diff < -128 || true_signed_diff > 127);

                bc8::data_t act_s;
                bool act_borrow, act_z, act_n, act_v;
                bc8::data_t act_carries;

                bc8::Adder8::evaluate_logic(a_val, b_val, cin_val, true,
                                           act_s, act_borrow, act_z, act_n, act_v, act_carries);

                assert((uint8_t)act_s == exp_s);
                assert(act_borrow == exp_borrow);
                assert(act_z == exp_z);
                assert(act_n == exp_n);
                assert(act_v == exp_v);

                verified_sub++;
            }
        }
    }
    std::cout << "  [PASS] 131,072 vectores de RESTA (BorrowIn=0 y BorrowIn=1) verificados con 100% de coincidencia." << std::endl;

    std::cout << "\n==========================================================" << std::endl;
    std::cout << "  TOTAL VECTORES VERIFICADOS: " << (verified_add + verified_sub) << std::endl;
    std::cout << "  Adder8: Todas las pruebas combinacionales pasaron con EXITO!" << std::endl;
    std::cout << "==========================================================" << std::endl;

    return 0;
}
