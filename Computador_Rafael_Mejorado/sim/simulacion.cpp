#include <systemc.h>
#include <iostream>
#include "hardware/computador.h"
#include "hardware/isa/ensamblador.h"

namespace {

// Programa de demostracion: R0 = 0x28 + 0x14 = 0x3C, luego HALT.
std::vector<uint8_t> programa_demo() {
    bc8::isa::Ensamblador programa;
    programa.ldi(0, 0x28);
    programa.ldi(1, 0x14);
    programa.operacion_alu(bc8::isa::OperacionAlu::ADD, 0, 1);
    programa.halt();
    if (!programa.finalizar()) {
        std::cerr << "Assembler error: " << programa.error() << std::endl;
        return {};
    }
    return programa.imagen();
}

} // namespace

int sc_main(int argc, char* argv[]) {
    (void)argc;
    (void)argv;

    bc8::Computador computador("computador");

    const std::vector<uint8_t> programa = programa_demo();
    if (programa.empty() || !computador.cargar_programa(programa)) {
        std::cerr << "Unable to load demo program into instruction memory." << std::endl;
        return 1;
    }

    computador.reiniciar();

    unsigned int ciclos = 0;
    for (; ciclos < 100 && computador.ejecutando(); ++ciclos) {
        computador.paso();
    }

    std::cout << "ByteCompress-8 CPU demo\n"
              << "halted=" << computador.detenida.read()
              << " cycles=" << ciclos
              << " PC=0x" << std::hex << computador.leer_pc()
              << " R0=0x" << (unsigned)computador.leer_registro(0)
              << " R1=0x" << (unsigned)computador.leer_registro(1) << std::dec
              << std::endl;

    if (computador.ejecutando()) {
        std::cerr << "CPU did not halt before the simulation limit." << std::endl;
        return 1;
    }
    if (computador.tiene_error()) {
        std::cerr << "CPU stopped with an execution error." << std::endl;
        return 1;
    }
    return computador.leer_registro(0) == 0x3C ? 0 : 1;
}
