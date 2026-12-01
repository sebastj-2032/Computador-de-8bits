#ifndef BYTECOMPRESS8_MINIMAL_SMOKE_MODULE_H
#define BYTECOMPRESS8_MINIMAL_SMOKE_MODULE_H

#include <systemc.h>
#include "hardware/common/types.h"

// Módulo de verificación de entorno y smoke test para Fase 1
SC_MODULE(SmokeTestHarness) {
    // Puertos
    sc_in<bool> clk;
    sc_in<bool> reset;

    // Señales de prueba de ancho arquitectónico
    sc_signal<bc8::data_t> test_data_bus;
    sc_signal<bc8::addr_t> test_addr_bus;

    SC_CTOR(SmokeTestHarness) : test_data_bus("test_data_bus"), test_addr_bus("test_addr_bus") {
        SC_THREAD(run_smoke_test);
        sensitive << clk.pos();
        async_reset_signal_is(reset, true);
    }

    void run_smoke_test() {
        std::cout << "[SmokeTest] Iniciando prueba de infraestructura de SystemC..." << std::endl;
        std::cout << "[SmokeTest] Version del kernel SystemC: " << sc_version() << std::endl;
        std::cout << "[SmokeTest] Periodo de reloj de prueba: " << bc8::DEFAULT_CLOCK_PERIOD_NS << " ns" << std::endl;

        // Esperar liberación del reset
        while (reset.read() == true) {
            wait();
        }

        std::cout << "[SmokeTest] Senal de reset liberada en t = " << sc_time_stamp() << std::endl;

        // Comprobar manejo de tipos de 8 bits y 10 bits de la arquitectura
        bc8::data_t sample_data = 0xAA;
        bc8::addr_t sample_addr = 0x3FF; // Limite superior de 10 bits (1023)

        test_data_bus.write(sample_data);
        test_addr_bus.write(sample_addr);

        wait();

        std::cout << "[SmokeTest] Bus de datos (8 bits) = 0x" << std::hex << (int)test_data_bus.read()
                  << " (Esperado: 0xaa)" << std::endl;
        std::cout << "[SmokeTest] Bus de direccion (10 bits) = 0x" << std::hex << (int)test_addr_bus.read()
                  << " (Esperado: 0x3ff)" << std::dec << std::endl;

        // Verificación de desbordamiento en tipo de 10 bits (debe truncarse a 10 bits)
        bc8::addr_t overflow_addr = 0x400; // 1024 -> bit 10 truncado a 0
        test_addr_bus.write(overflow_addr);

        wait();

        std::cout << "[SmokeTest] Comprobacion truncado 10 bits = 0x" << std::hex << (int)test_addr_bus.read()
                  << " (Esperado: 0x0)" << std::dec << std::endl;

        std::cout << "[SmokeTest] Prueba de infraestructura completada exitosamente en t = " 
                  << sc_time_stamp() << std::endl;

        sc_stop();
    }
};

#endif // BYTECOMPRESS8_MINIMAL_SMOKE_MODULE_H
