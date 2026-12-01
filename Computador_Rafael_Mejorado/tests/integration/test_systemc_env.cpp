#include <systemc.h>
#include <cassert>
#include "hardware/common/types.h"

SC_MODULE(TestEnvModule) {
    sc_in<bool> clk;
    sc_out<int> cycle_count;

    int counter = 0;

    SC_CTOR(TestEnvModule) {
        SC_METHOD(count_cycles);
        sensitive << clk.pos();
    }

    void count_cycles() {
        counter++;
        cycle_count.write(counter);
        if (counter >= 10) {
            sc_stop();
        }
    }
};

int sc_main(int argc, char* argv[]) {
    (void)argc;
    (void)argv;
    std::cout << "[Integration Test] Ejecutando verificacion del entorno SystemC..." << std::endl;

    sc_clock clk("test_clk", 10, SC_NS);
    sc_signal<int> cycle_count("cycle_count");

    TestEnvModule mod("mod");
    mod.clk(clk);
    mod.cycle_count(cycle_count);

    sc_start();

    std::cout << "[Integration Test] Ciclos contabilizados: " << cycle_count.read() << std::endl;
    assert(cycle_count.read() == 10);
    std::cout << "[Integration Test] Kernel de SystemC inicio y detuvo la simulacion correctamente." << std::endl;

    return 0;
}
