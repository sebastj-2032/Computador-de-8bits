#include <systemc.h>
#include <iostream>
#include "hardware/cpu/assembler.h"
#include "hardware/cpu/cpu.h"
#include "hardware/memory/data_memory.h"
#include "hardware/memory/instruction_memory.h"
#include "hardware/peripherals/byte_stream_io.h"

int sc_main(int argc, char* argv[]) {
    (void)argc;
    (void)argv;

    sc_clock clk("system_clk", sc_time(bc8::PERIODO_RELOJ_PREDETERMINADO_NS, SC_NS));
    sc_signal<bool> reset("system_reset");

    sc_signal<bc8::direccion_t> direccion_instruccion("instruction_address");
    sc_signal<bc8::dato_t> dato_instruccion("instruction_data");
    sc_signal<bool> error_rango_instruccion("instruction_range_error");

    sc_signal<bc8::direccion_t> direccion_datos("data_address");
    sc_signal<bc8::dato_t> dato_escritura_datos("data_write_data");
    sc_signal<bool> habilitar_lectura_datos("data_read_enable");
    sc_signal<bool> habilitar_escritura_datos("data_write_enable");
    sc_signal<bc8::dato_t> dato_lectura_datos("data_read_data");
    sc_signal<bool> error_rango_datos("data_range_error");

    sc_signal<sc_dt::sc_uint<8>> puerto_io("io_port");
    sc_signal<bc8::dato_t> dato_escritura_io("io_write_data");
    sc_signal<bool> habilitar_lectura_io("io_read_enable");
    sc_signal<bool> habilitar_escritura_io("io_write_enable");
    sc_signal<bc8::dato_t> dato_lectura_io("io_read_data");

    sc_signal<bool> detenida("halted");
    sc_signal<bool> error_instruccion("instruction_error");
    sc_signal<bool> error_direccion_instruccion("instruction_address_error");
    sc_signal<bool> error_pila("stack_error");

    bc8::MemoriaInstrucciones memoria_instrucciones("instruction_memory");
    memoria_instrucciones.direccion(direccion_instruccion);
    memoria_instrucciones.dato_salida(dato_instruccion);
    memoria_instrucciones.error_fuera_rango(error_rango_instruccion);

    bc8::MemoriaDatos memoria_datos("data_memory");
    memoria_datos.clk(clk);
    memoria_datos.reset(reset);
    memoria_datos.direccion(direccion_datos);
    memoria_datos.dato_entrada(dato_escritura_datos);
    memoria_datos.habilitar_escritura(habilitar_escritura_datos);
    memoria_datos.habilitar_lectura(habilitar_lectura_datos);
    memoria_datos.dato_salida(dato_lectura_datos);
    memoria_datos.error_fuera_rango(error_rango_datos);

    bc8::Cpu cpu("cpu");
    cpu.clk(clk);
    cpu.reset(reset);
    cpu.direccion_instruccion(direccion_instruccion);
    cpu.dato_instruccion(dato_instruccion);
    cpu.direccion_datos(direccion_datos);
    cpu.dato_escritura_datos(dato_escritura_datos);
    cpu.habilitar_lectura_datos(habilitar_lectura_datos);
    cpu.habilitar_escritura_datos(habilitar_escritura_datos);
    cpu.dato_lectura_datos(dato_lectura_datos);
    cpu.puerto_io(puerto_io);
    cpu.dato_escritura_io(dato_escritura_io);
    cpu.habilitar_lectura_io(habilitar_lectura_io);
    cpu.habilitar_escritura_io(habilitar_escritura_io);
    cpu.dato_lectura_io(dato_lectura_io);
    cpu.detenida(detenida);
    cpu.error_instruccion(error_instruccion);
    cpu.error_direccion_instruccion(error_direccion_instruccion);
    cpu.error_pila(error_pila);

    bc8::ByteStreamIO flujo_bytes_io("byte_stream_io");
    flujo_bytes_io.clk(clk);
    flujo_bytes_io.reset(reset);
    flujo_bytes_io.puerto(puerto_io);
    flujo_bytes_io.dato_escritura_cpu(dato_escritura_io);
    flujo_bytes_io.habilitar_lectura_cpu(habilitar_lectura_io);
    flujo_bytes_io.habilitar_escritura_cpu(habilitar_escritura_io);
    flujo_bytes_io.dato_lectura_cpu(dato_lectura_io);

    bc8::isa::Ensamblador programa;
    programa.ldi(0, 0x28);
    programa.ldi(1, 0x14);
    programa.operacion_alu(bc8::isa::OperacionAlu8::ADD, 0, 1);
    programa.halt();
    if (!programa.finalizar()) {
        std::cerr << "Assembler error: " << programa.error() << std::endl;
        return 1;
    }

    memoria_instrucciones.clear();
    if (!memoria_instrucciones.cargar_programa(programa.imagen())) {
        std::cerr << "Unable to load demo program into instruction memory." << std::endl;
        return 1;
    }

    reset.write(true);
    sc_start(20, SC_NS);
    sc_start(1, SC_NS);

    reset.write(false);
    unsigned int ciclos = 0;
    for (; ciclos < 100 && !detenida.read(); ++ciclos) {
        sc_start(bc8::PERIODO_RELOJ_PREDETERMINADO_NS, SC_NS);
    }

    std::cout << "ByteCompress-8 CPU demo\n"
              << "halted=" << detenida.read()
              << " cycles=" << ciclos
              << " PC=0x" << std::hex << cpu.leer_contador_programa()
              << " R0=0x" << (unsigned)cpu.leer_registro(0)
              << " R1=0x" << (unsigned)cpu.leer_registro(1) << std::dec
              << std::endl;

    if (!detenida.read()) {
        std::cerr << "CPU did not halt before the simulation limit." << std::endl;
        return 1;
    }
    if (error_instruccion.read() || error_direccion_instruccion.read() ||
        error_pila.read()) {
        std::cerr << "CPU stopped with an execution error." << std::endl;
        return 1;
    }
    return cpu.leer_registro(0) == 0x3C ? 0 : 1;
}
