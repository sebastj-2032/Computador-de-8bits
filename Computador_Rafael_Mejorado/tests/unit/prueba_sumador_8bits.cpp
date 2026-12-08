#include <systemc.h>
#include <cassert>
#include <iostream>
#include <iomanip>
#include "hardware/alu/sumador_8bits.h"

int sc_main(int argc, char* argv[]) {
    (void)argc;
    (void)argv;

    std::cout << "==========================================================" << std::endl;
    std::cout << "  ByteCompress-8: Test Unitario - Adder8 (ALU Core)       " << std::endl;
    std::cout << "==========================================================" << std::endl;

    // Conectar senales del modulo SystemC
    sc_signal<bc8::dato_t> sig_a("sig_a");
    sc_signal<bc8::dato_t> sig_b("sig_b");
    sc_signal<bool>        sig_cin("sig_cin");
    sc_signal<bool>        sig_sub("sig_sub");

    sc_signal<bc8::dato_t> sig_sum("sig_sum");
    sc_signal<bool>        sig_cout("sig_cout");
    sc_signal<bool>        sig_zero("sig_zero");
    sc_signal<bool>        sig_negative("sig_negative");
    sc_signal<bool>        sig_overflow("sig_overflow");
    sc_signal<bc8::dato_t> sig_carries("sig_carries");

    bc8::Sumador8 sumador("adder8_instance");
    sumador.a(sig_a);
    sumador.b(sig_b);
    sumador.cin(sig_cin);
    sumador.sub(sig_sub);

    sumador.suma(sig_sum);
    sumador.cout(sig_cout);
    sumador.cero(sig_zero);
    sumador.negativo(sig_negative);
    sumador.desbordamiento(sig_overflow);
    sumador.acarreos(sig_carries);

    auto ejecutar_caso_systemc = [&](uint8_t a, uint8_t b, bool cin, bool sub,
                                uint8_t s_esperado, bool c_esperado, bool z_esperado, bool n_esperado, bool v_esperado,
                                const char* descripcion) {
        sig_a.write(a);
        sig_b.write(b);
        sig_cin.write(cin);
        sig_sub.write(sub);

        sc_start(1, SC_NS);

        uint8_t s_real = (uint8_t)sig_sum.read();
        bool c_real = sig_cout.read();
        bool z_real = sig_zero.read();
        bool n_real = sig_negative.read();
        bool v_real = sig_overflow.read();

        if (s_real != s_esperado || c_real != c_esperado || z_real != z_esperado || n_real != n_esperado || v_real != v_esperado) {
            std::cerr << "FALLO en: " << descripcion << std::endl;
            std::cerr << "  Esperado: S=0x" << std::hex << (int)s_esperado 
                      << " C=" << c_esperado << " Z=" << z_esperado << " N=" << n_esperado << " V=" << v_esperado << std::endl;
            std::cerr << "  Obtenido: S=0x" << (int)s_real 
                      << " C=" << c_real << " Z=" << z_real << " N=" << n_real << " V=" << v_real << std::dec << std::endl;
            assert(false);
        }
        std::cout << "  [PASS] " << descripcion << " -> S=0x" << std::hex << (int)s_real 
                  << " [C=" << c_real << " Z=" << z_real << " N=" << n_real << " V=" << v_real << "]" 
                  << std::dec << std::endl;
    };

    // ------------------------------------------------------------------------
    // SECCION 1: Casos Especificos de la Arquitectura
    // ------------------------------------------------------------------------
    std::cout << "\n--- 1. Pruebas de Casos Limite y Normales ---" << std::endl;

    // 1.1 Suma de cero mas cero (0 + 0 = 0, Z=1)
    ejecutar_caso_systemc(0x00, 0x00, false, false, 0x00, false, true, false, false, "Suma cero mas cero (0 + 0 = 0)");

    // 1.2 Suma de valores pequenos (5 + 7 = 12)
    ejecutar_caso_systemc(0x05, 0x07, false, false, 0x0C, false, false, false, false, "Suma de valores pequenos (5 + 7 = 12)");

    // 1.3 Suma de valores maximos (255 + 255 = 254 con C=1)
    ejecutar_caso_systemc(0xFF, 0xFF, false, false, 0xFE, true, false, true, false, "Suma de valores maximos (255 + 255 = 254, C=1)");

    // 1.4 Suma de 255 + 1 = 0 con C=1 y Z=1
    ejecutar_caso_systemc(0xFF, 0x01, false, false, 0x00, true, true, false, false, "Suma 255 + 1 = 0 (C=1, Z=1)");

    // 1.5 Propagacion de acarreo nibble bajo a nibble alto (0x0F + 0x01 = 0x10)
    ejecutar_caso_systemc(0x0F, 0x01, false, false, 0x10, false, false, false, false, "Propagacion nibble bajo a alto (0x0F + 0x01 = 0x10)");

    // 1.6 Propagacion de acarreo completa a traves de los 8 bits (0x01 + 0xFF)
    ejecutar_caso_systemc(0x01, 0xFF, false, false, 0x00, true, true, false, false, "Propagacion de acarreo bit a bit completa (0x01 + 0xFF)");

    // 1.7 Patrones alternados (0x55 + 0xAA = 0xFF sin acarreo, N=1)
    ejecutar_caso_systemc(0x55, 0xAA, false, false, 0xFF, false, false, true, false, "Patron alternado (0x55 + 0xAA = 0xFF, N=1)");

    // 1.8 Patrones alternados con Cin=1 (0x55 + 0xAA + 1 = 0x00, C=1, Z=1)
    ejecutar_caso_systemc(0x55, 0xAA, true, false, 0x00, true, true, false, false, "Patron alternado con Cin=1 (0x55 + 0xAA + 1 = 0x00, C=1, Z=1)");

    // ------------------------------------------------------------------------
    // SECCION 2: Pruebas de Desbordamiento con Signo (Overflow Flag V)
    // ------------------------------------------------------------------------
    std::cout << "\n--- 2. Pruebas de Desbordamiento Aritmetico con Signo (V) ---" << std::endl;

    // 2.1 Desbordamiento positivo: (+127) + (+1) = (+128) -> -128 en complemento a 2 (V=1, N=1, C=0)
    ejecutar_caso_systemc(0x7F, 0x01, false, false, 0x80, false, false, true, true, "Desbordamiento (+127) + (+1) = -128 (V=1, N=1)");

    // 2.2 Desbordamiento negativo: (-128) + (-1) = -129 -> +127 en complemento a 2 (V=1, N=0, C=1)
    ejecutar_caso_systemc(0x80, 0xFF, false, false, 0x7F, true, false, false, true, "Desbordamiento (-128) + (-1) = +127 (V=1, C=1)");

    // 2.3 Desbordamiento extremo: (-128) + (-128) = -256 -> 0 en complemento a 2 (V=1, Z=1, C=1)
    ejecutar_caso_systemc(0x80, 0x80, false, false, 0x00, true, true, false, true, "Desbordamiento (-128) + (-128) = 0 (V=1, Z=1, C=1)");

    // 2.4 Sin desbordamiento: (+50) + (+20) = +70 (V=0, N=0, C=0)
    ejecutar_caso_systemc(50, 20, false, false, 70, false, false, false, false, "Sin desbordamiento (+50) + (+20) = +70 (V=0)");

    // 2.5 Sin desbordamiento: (-50) + (-20) = -70 (V=0, N=1, C=1)
    ejecutar_caso_systemc((uint8_t)(-50), (uint8_t)(-20), false, false, (uint8_t)(-70), true, false, true, false, "Sin desbordamiento (-50) + (-20) = -70 (V=0, C=1)");

    // ------------------------------------------------------------------------
    // SECCION 3: Pruebas del Modo Resta (SUB)
    // ------------------------------------------------------------------------
    std::cout << "\n--- 3. Pruebas de Resta (A - B) ---" << std::endl;

    // 3.1 Resta simple: 10 - 4 = 6 (Borrow=0, Z=0)
    ejecutar_caso_systemc(10, 4, false, true, 6, false, false, false, false, "Resta normal (10 - 4 = 6, Borrow=0)");

    // 3.2 Resta con resultado cero: 7 - 7 = 0 (Z=1, Borrow=0)
    ejecutar_caso_systemc(7, 7, false, true, 0, false, true, false, false, "Resta idéntica (7 - 7 = 0, Z=1, Borrow=0)");

    // 3.3 Resta con prestamo (A < B): 4 - 10 = -6 = 250 (Borrow=1, N=1)
    ejecutar_caso_systemc(4, 10, false, true, 250, true, false, true, false, "Resta con prestamo (4 - 10 = 250, Borrow=1, N=1)");

    // 3.4 Resta con prestamo previo (BorrowIn = 1): 10 - 4 - 1 = 5
    ejecutar_caso_systemc(10, 4, true, true, 5, false, false, false, false, "Resta con BorrowIn previo (10 - 4 - 1 = 5)");

    // 3.5 Desbordamiento en resta con signo: (+127) - (-1) = +128 -> V=1, N=1
    ejecutar_caso_systemc(0x7F, 0xFF, false, true, 0x80, true, false, true, true, "Desbordamiento en resta: (+127) - (-1) = -128 (V=1)");

    // ------------------------------------------------------------------------
    // SECCION 4: Verificacion Exhaustiva 256 x 256 (65,536 x 2 Vectores en Suma)
    // ------------------------------------------------------------------------
    std::cout << "\n--- 4. Verificacion Exhaustiva (131,072 vectores de Suma) ---" << std::endl;

    uint32_t suma_verificada = 0;
    for (int valor_acarreo = 0; valor_acarreo <= 1; ++valor_acarreo) {
        for (int valor_a = 0; valor_a <= 255; ++valor_a) {
            for (int valor_b = 0; valor_b <= 255; ++valor_b) {
                // Calculo de referencia matemático
                uint32_t suma_correcta = valor_a + valor_b + valor_acarreo;
                uint8_t s_esperado = (uint8_t)(suma_correcta & 0xFF);
                bool c_esperado = (suma_correcta >= 256);
                bool z_esperado = (s_esperado == 0);
                bool n_esperado = ((s_esperado >> 7) & 1);

                int8_t sa = (int8_t)valor_a;
                int8_t sb = (int8_t)valor_b;
                int32_t suma_con_signo_correcta = sa + sb + valor_acarreo;
                bool v_esperado = (suma_con_signo_correcta < -128 || suma_con_signo_correcta > 127);

                // Evaluacion por logica de Adder8
                bc8::dato_t s_real;
                bool c_real, z_real, n_real, v_real;
                bc8::dato_t acarreos_reales;

                bc8::Sumador8::evaluar_logica(valor_a, valor_b, valor_acarreo, false,
                                           s_real, c_real, z_real, n_real, v_real, acarreos_reales);

                assert((uint8_t)s_real == s_esperado);
                assert(c_real == c_esperado);
                assert(z_real == z_esperado);
                assert(n_real == n_esperado);
                assert(v_real == v_esperado);

                suma_verificada++;
            }
        }
    }
    std::cout << "  [PASS] 131,072 vectores de SUMA (Cin=0 y Cin=1) verificados con 100% de coincidencia." << std::endl;

    // ------------------------------------------------------------------------
    // SECCION 5: Verificacion Exhaustiva 256 x 256 (131,072 Vectores de Resta)
    // ------------------------------------------------------------------------
    std::cout << "\n--- 5. Verificacion Exhaustiva (131,072 vectores de Resta) ---" << std::endl;

    uint32_t resta_verificada = 0;
    for (int valor_acarreo = 0; valor_acarreo <= 1; ++valor_acarreo) { // cin representa borrow_in en resta
        for (int valor_a = 0; valor_a <= 255; ++valor_a) {
            for (int valor_b = 0; valor_b <= 255; ++valor_b) {
                // Calculo de referencia matemático de resta
                int32_t diferencia_correcta = valor_a - valor_b - valor_acarreo;
                uint8_t s_esperado = (uint8_t)(diferencia_correcta & 0xFF);
                bool prestamo_esperado = (diferencia_correcta < 0);
                bool z_esperado = (s_esperado == 0);
                bool n_esperado = ((s_esperado >> 7) & 1);

                int8_t sa = (int8_t)valor_a;
                int8_t sb = (int8_t)valor_b;
                int32_t diferencia_con_signo_correcta = sa - sb - valor_acarreo;
                bool v_esperado = (diferencia_con_signo_correcta < -128 || diferencia_con_signo_correcta > 127);

                bc8::dato_t s_real;
                bool prestamo_real, z_real, n_real, v_real;
                bc8::dato_t acarreos_reales;

                bc8::Sumador8::evaluar_logica(valor_a, valor_b, valor_acarreo, true,
                                           s_real, prestamo_real, z_real, n_real, v_real, acarreos_reales);

                assert((uint8_t)s_real == s_esperado);
                assert(prestamo_real == prestamo_esperado);
                assert(z_real == z_esperado);
                assert(n_real == n_esperado);
                assert(v_real == v_esperado);

                resta_verificada++;
            }
        }
    }
    std::cout << "  [PASS] 131,072 vectores de RESTA (BorrowIn=0 y BorrowIn=1) verificados con 100% de coincidencia." << std::endl;

    std::cout << "\n==========================================================" << std::endl;
    std::cout << "  TOTAL VECTORES VERIFICADOS: " << (suma_verificada + resta_verificada) << std::endl;
    std::cout << "  Adder8: Todas las pruebas combinacionales pasaron con EXITO!" << std::endl;
    std::cout << "==========================================================" << std::endl;

    return 0;
}
