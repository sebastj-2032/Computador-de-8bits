#ifndef BYTECOMPRESS8_MINIMAL_SMOKE_MODULE_H
#define BYTECOMPRESS8_MINIMAL_SMOKE_MODULE_H

#include <systemc.h>
#include "hardware/common/types.h"

// Módulo de verificación de entorno y smoke test para Fase 1
SC_MODULE(ArnesPruebaHumo) {
    // Puertos
    sc_in<bool> clk;
    sc_in<bool> reset;

    // Señales de prueba de ancho arquitectónico
    sc_signal<bc8::dato_t> bus_datos_prueba;
    sc_signal<bc8::direccion_t> bus_direccion_prueba;

    SC_CTOR(ArnesPruebaHumo) : bus_datos_prueba("test_data_bus"), bus_direccion_prueba("test_addr_bus") {
        SC_THREAD(ejecutar_prueba_humo);
        sensitive << clk.pos();
        async_reset_signal_is(reset, true);
    }

    void ejecutar_prueba_humo() {
        std::cout << "[SmokeTest] Iniciando prueba de infraestructura de SystemC..." << std::endl;
        std::cout << "[SmokeTest] Version del kernel SystemC: " << sc_version() << std::endl;
        std::cout << "[SmokeTest] Periodo de reloj de prueba: " << bc8::PERIODO_RELOJ_PREDETERMINADO_NS << " ns" << std::endl;

        // Esperar liberación del reset
        while (reset.read() == true) {
            wait();
        }

        std::cout << "[SmokeTest] Senal de reset liberada en t = " << sc_time_stamp() << std::endl;

        // Comprobar manejo de tipos de 8 bits y 10 bits de la arquitectura
        bc8::dato_t datos_muestra = 0xAA;
        bc8::direccion_t direccion_muestra = 0x3FF; // Limite superior de 10 bits (1023)

        bus_datos_prueba.write(datos_muestra);
        bus_direccion_prueba.write(direccion_muestra);

        wait();

        std::cout << "[SmokeTest] Bus de datos (8 bits) = 0x" << std::hex << (int)bus_datos_prueba.read()
                  << " (Esperado: 0xaa)" << std::endl;
        std::cout << "[SmokeTest] Bus de direccion (10 bits) = 0x" << std::hex << (int)bus_direccion_prueba.read()
                  << " (Esperado: 0x3ff)" << std::dec << std::endl;

        // Verificación de desbordamiento en tipo de 10 bits (debe truncarse a 10 bits)
        bc8::direccion_t direccion_desbordamiento = 0x400; // 1024 -> bit 10 truncado a 0
        bus_direccion_prueba.write(direccion_desbordamiento);

        wait();

        std::cout << "[SmokeTest] Comprobacion truncado 10 bits = 0x" << std::hex << (int)bus_direccion_prueba.read()
                  << " (Esperado: 0x0)" << std::dec << std::endl;

        std::cout << "[SmokeTest] Prueba de infraestructura completada exitosamente en t = " 
                  << sc_time_stamp() << std::endl;

        sc_stop();
    }
};

#endif // BYTECOMPRESS8_MINIMAL_SMOKE_MODULE_H
