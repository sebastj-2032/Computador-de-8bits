#include <systemc.h>
#include <cassert>
#include "hardware/common/types.h"

SC_MODULE(ModuloEntornoPrueba) {
    sc_in<bool> clk;
    sc_out<int> cuenta_ciclos;

    int contador = 0;

    SC_CTOR(ModuloEntornoPrueba) {
        SC_METHOD(contar_ciclos);
        sensitive << clk.pos();
    }

    void contar_ciclos() {
        contador++;
        cuenta_ciclos.write(contador);
        if (contador >= 10) {
            sc_stop();
        }
    }
};

int sc_main(int argc, char* argv[]) {
    (void)argc;
    (void)argv;
    std::cout << "[Integration Test] Ejecutando verificacion del entorno SystemC..." << std::endl;

    sc_clock clk("test_clk", 10, SC_NS);
    sc_signal<int> cuenta_ciclos("cycle_count");

    ModuloEntornoPrueba modulo("modulo");
    modulo.clk(clk);
    modulo.cuenta_ciclos(cuenta_ciclos);

    sc_start();

    std::cout << "[Integration Test] Ciclos contabilizados: " << cuenta_ciclos.read() << std::endl;
    assert(cuenta_ciclos.read() == 10);
    std::cout << "[Integration Test] Kernel de SystemC inicio y detuvo la simulacion correctamente." << std::endl;

    return 0;
}
