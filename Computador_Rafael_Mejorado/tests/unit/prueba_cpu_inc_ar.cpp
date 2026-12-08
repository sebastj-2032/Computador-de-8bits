#include <systemc.h>
#include <cassert>
#include <cstdint>
#include "hardware/isa/ensamblador.h"
#include "hardware/cpu/cpu.h"
#include "hardware/memoria/memoria_datos.h"
#include "hardware/memoria/memoria_instrucciones.h"

int sc_main(int argc, char* argv[]) {
    (void)argc;
    (void)argv;

    sc_clock clk("clk", sc_time(10, SC_NS));
    sc_signal<bool> reset("reset");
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

    bc8::isa::Ensamblador programa;
    assert(programa.ldi10(0, 0x300));
    assert(programa.ldi(0, 0xA5));
    assert(programa.store_ind(0, 0));
    assert(programa.inc_ar(0));
    assert(programa.ldi(0, 0x5A));
    assert(programa.store_ind(0, 0));
    assert(programa.ldi10(1, 0x300));
    assert(programa.load_ind(2, 1));
    assert(programa.inc_ar(1));
    assert(programa.load_ind(3, 1));
    assert(programa.ldi10(0, 0x3FF));
    assert(programa.inc_ar(0));
    assert(programa.halt());
    assert(programa.finalizar());
    assert(memoria_instrucciones.cargar_programa(programa.imagen()));

    reset.write(true);
    sc_start(20, SC_NS);
    reset.write(false);
    for (unsigned int ciclo = 0; ciclo < 100 && !detenida.read(); ++ciclo) {
        sc_start(10, SC_NS);
    }

    assert(detenida.read());
    assert(!error_instruccion.read());
    assert(!error_direccion_instruccion.read());
    assert(!error_pila.read());
    assert(cpu.leer_registro(2) == 0xA5);
    assert(cpu.leer_registro(3) == 0x5A);
    assert(cpu.leer_registro_direccion(0) == 0x000);
    assert(cpu.leer_registro_direccion(1) == 0x301);

    return 0;
}
