#include <systemc.h>
#include <cassert>
#include <iostream>
#include "hardware/cpu/full_adder.h"

int sc_main(int argc, char* argv[]) {
    (void)argc;
    (void)argv;

    std::cout << "=====================================================" << std::endl;
    std::cout << "  ByteCompress-8: Test Unitario - FullAdder (1 bit)   " << std::endl;
    std::cout << "=====================================================" << std::endl;

    // 1. Verificacion de la logica pura de compuertas
    // Tabla de verdad completa de un sumador de 1 bit: 8 combinaciones
    // A  B  Cin | Sum Cout
    // 0  0   0  |  0    0
    // 0  0   1  |  1    0
    // 0  1   0  |  1    0
    // 0  1   1  |  0    1
    // 1  0   0  |  1    0
    // 1  0   1  |  0    1
    // 1  1   0  |  0    1
    // 1  1   1  |  1    1
    const bool expected_sum[8]  = {0, 1, 1, 0, 1, 0, 0, 1};
    const bool expected_cout[8] = {0, 0, 0, 1, 0, 1, 1, 1};

    int idx = 0;
    for (int a = 0; a <= 1; ++a) {
        for (int b = 0; b <= 1; ++b) {
            for (int cin = 0; cin <= 1; ++cin) {
                bool s, c;
                bc8::FullAdder::compute_logic(a, b, cin, s, c);
                assert(s == expected_sum[idx]);
                assert(c == expected_cout[idx]);
                idx++;
            }
        }
    }
    std::cout << "  [PASS] Tabla de verdad (8 casos) de logica pura verificada exitosamente." << std::endl;

    // 2. Verificacion del modulo SystemC con puertos y senales
    sc_signal<bool> sig_a("sig_a");
    sc_signal<bool> sig_b("sig_b");
    sc_signal<bool> sig_cin("sig_cin");
    sc_signal<bool> sig_sum("sig_sum");
    sc_signal<bool> sig_cout("sig_cout");

    bc8::FullAdder fa("fa_instance");
    fa.a(sig_a);
    fa.b(sig_b);
    fa.cin(sig_cin);
    fa.sum(sig_sum);
    fa.cout(sig_cout);

    idx = 0;
    for (int a = 0; a <= 1; ++a) {
        for (int b = 0; b <= 1; ++b) {
            for (int cin = 0; cin <= 1; ++cin) {
                sig_a.write(a);
                sig_b.write(b);
                sig_cin.write(cin);

                sc_start(1, SC_NS); // Avanzar tiempo para propagar eventos SystemC

                assert(sig_sum.read() == expected_sum[idx]);
                assert(sig_cout.read() == expected_cout[idx]);
                idx++;
            }
        }
    }
    std::cout << "  [PASS] Modulo SystemC FullAdder verificado mediante simulacion de eventos." << std::endl;

    std::cout << "=====================================================" << std::endl;
    std::cout << "  FullAdder: Todas las pruebas pasaron con exito!    " << std::endl;
    std::cout << "=====================================================" << std::endl;

    return 0;
}
