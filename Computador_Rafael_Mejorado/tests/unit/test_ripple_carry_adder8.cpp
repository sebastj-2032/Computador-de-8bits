#include <systemc.h>
#include <cassert>
#include <iostream>
#include "hardware/cpu/ripple_carry_adder8.h"

int sc_main(int argc, char* argv[]) {
    (void)argc;
    (void)argv;

    std::cout << "==========================================================" << std::endl;
    std::cout << "  ByteCompress-8: Test Unitario - RippleCarryAdder8 (8b)  " << std::endl;
    std::cout << "==========================================================" << std::endl;

    sc_signal<bc8::dato_t> sig_a("sig_a");
    sc_signal<bc8::dato_t> sig_b("sig_b");
    sc_signal<bool>        sig_cin("sig_cin");
    sc_signal<bc8::dato_t> sig_sum("sig_sum");
    sc_signal<bool>        sig_cout("sig_cout");

    bc8::SumadorAcarreoOndulado8 sumador_ondulado("rca_instance");
    sumador_ondulado.a(sig_a);
    sumador_ondulado.b(sig_b);
    sumador_ondulado.cin(sig_cin);
    sumador_ondulado.suma(sig_sum);
    sumador_ondulado.cout(sig_cout);

    auto caso_prueba = [&](uint8_t a, uint8_t b, bool cin, uint8_t suma_esperada, bool acarreo_esperado, const char* descripcion) {
        sig_a.write(a);
        sig_b.write(b);
        sig_cin.write(cin);

        // Avanzar el simulador el tiempo suficiente para propagar la cascada de 8 deltas
        sc_start(10, SC_NS);

        uint8_t suma_real = (uint8_t)sig_sum.read();
        bool acarreo_real = sig_cout.read();

        if (suma_real != suma_esperada || acarreo_real != acarreo_esperado) {
            std::cerr << "FALLO en: " << descripcion << std::endl;
            std::cerr << "  Esperado: sum=0x" << std::hex << (int)suma_esperada 
                      << ", cout=" << acarreo_esperado << std::endl;
            std::cerr << "  Obtenido: sum=0x" << (int)suma_real 
                      << ", cout=" << acarreo_real << std::dec << std::endl;
            assert(false);
        }
        std::cout << "  [PASS] " << descripcion << " (0x" << std::hex << (int)a << " + 0x" << (int)b 
                  << " + " << cin << " = 0x" << (int)suma_real << ", cout=" << acarreo_real 
                  << std::dec << ")" << std::endl;
    };

    // 1. Suma de cero mas cero
    caso_prueba(0, 0, false, 0, false, "Suma cero mas cero (0 + 0 = 0)");

    // 2. Suma con cin = 1
    caso_prueba(0, 0, true, 1, false, "Suma cero mas cero con Cin=1 (0 + 0 + 1 = 1)");

    // 3. Suma de valores pequenos
    caso_prueba(5, 7, false, 12, false, "Suma de valores pequenos (5 + 7 = 12)");
    caso_prueba(15, 27, false, 42, false, "Suma de valores pequenos (15 + 27 = 42)");

    // 4. Propagacion de acarreo nibble a nibble (0x0F + 0x01 = 0x10)
    caso_prueba(0x0F, 0x01, false, 0x10, false, "Propagacion nibble bajo a alto (0x0F + 0x01 = 0x10)");

    // 5. Propagacion completa de acarreo bit a bit (0xFF + 0x01 = 0x00 con Cout=1)
    caso_prueba(0xFF, 0x01, false, 0x00, true, "Propagacion de acarreo a traves de los 8 bits (0xFF + 0x01)");

    // 6. Patrones alternos (0x55 + 0xAA = 0xFF sin acarreo)
    caso_prueba(0x55, 0xAA, false, 0xFF, false, "Patron alterno (0x55 + 0xAA = 0xFF)");

    // 7. Patron alterno con Cin=1 (0x55 + 0xAA + 1 = 0x00 con Cout=1)
    caso_prueba(0x55, 0xAA, true, 0x00, true, "Patron alterno con Cin=1 (0x55 + 0xAA + 1 = 0x00, Cout=1)");

    // 8. Suma de valores maximos (0xFF + 0xFF = 0xFE con Cout=1)
    caso_prueba(0xFF, 0xFF, false, 0xFE, true, "Suma de valores maximos (255 + 255 = 254, Cout=1)");

    // 9. Suma de valores maximos con Cin=1 (0xFF + 0xFF + 1 = 0xFF con Cout=1)
    caso_prueba(0xFF, 0xFF, true, 0xFF, true, "Suma de valores maximos con Cin=1 (255 + 255 + 1 = 255, Cout=1)");

    std::cout << "==========================================================" << std::endl;
    std::cout << "  RippleCarryAdder8: Todas las pruebas estructurales OK!  " << std::endl;
    std::cout << "==========================================================" << std::endl;

    return 0;
}
