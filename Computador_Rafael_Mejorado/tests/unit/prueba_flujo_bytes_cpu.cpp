#include <systemc.h>
#include <cassert>
#include <cstdint>
#include <iostream>
#include "hardware/isa/ensamblador.h"
#include "hardware/cpu/cpu.h"
#include "hardware/memoria/memoria_datos.h"
#include "hardware/memoria/memoria_instrucciones.h"
#include "hardware/perifericos/flujo_bytes.h"

SC_MODULE(ArnesCpuFlujoBytes) {
    sc_in<bool> clk;
    sc_in<bool> reset;

    sc_signal<bc8::direccion_t> direccion_instruccion;
    sc_signal<bc8::dato_t> dato_instruccion;
    sc_signal<bool> error_rango_instruccion;
    sc_signal<bc8::direccion_t> direccion_datos;
    sc_signal<bc8::dato_t> dato_escritura_datos;
    sc_signal<bool> habilitar_lectura_datos;
    sc_signal<bool> habilitar_escritura_datos;
    sc_signal<bc8::dato_t> dato_lectura_datos;
    sc_signal<bool> error_rango_datos;
    sc_signal<sc_dt::sc_uint<8>> puerto_io;
    sc_signal<bc8::dato_t> dato_escritura_io;
    sc_signal<bool> habilitar_lectura_io;
    sc_signal<bool> habilitar_escritura_io;
    sc_signal<bc8::dato_t> dato_lectura_io;
    sc_signal<bool> detenida;
    sc_signal<bool> error_instruccion;
    sc_signal<bool> error_direccion_instruccion;
    sc_signal<bool> error_pila;

    bc8::MemoriaInstrucciones memoria_instrucciones;
    bc8::MemoriaDatos memoria_datos;
    bc8::ByteStreamIO flujo_bytes_io;
    bc8::Cpu cpu;

    SC_CTOR(ArnesCpuFlujoBytes)
        : memoria_instrucciones("instruction_memory"),
          memoria_datos("data_memory"),
          flujo_bytes_io("byte_stream_io"),
          cpu("cpu") {
        memoria_instrucciones.direccion(direccion_instruccion);
        memoria_instrucciones.dato_salida(dato_instruccion);
        memoria_instrucciones.error_fuera_rango(error_rango_instruccion);

        memoria_datos.clk(clk);
        memoria_datos.reset(reset);
        memoria_datos.direccion(direccion_datos);
        memoria_datos.dato_entrada(dato_escritura_datos);
        memoria_datos.habilitar_escritura(habilitar_escritura_datos);
        memoria_datos.habilitar_lectura(habilitar_lectura_datos);
        memoria_datos.dato_salida(dato_lectura_datos);
        memoria_datos.error_fuera_rango(error_rango_datos);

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

        flujo_bytes_io.clk(clk);
        flujo_bytes_io.reset(reset);
        flujo_bytes_io.puerto(puerto_io);
        flujo_bytes_io.dato_escritura_cpu(dato_escritura_io);
        flujo_bytes_io.habilitar_lectura_cpu(habilitar_lectura_io);
        flujo_bytes_io.habilitar_escritura_cpu(habilitar_escritura_io);
        flujo_bytes_io.dato_lectura_cpu(dato_lectura_io);
    }
};

int sc_main(int argc, char* argv[]) {
    (void)argc;
    (void)argv;

    sc_clock clk("clk", sc_time(10, SC_NS));
    sc_signal<bool> reset("reset");
    ArnesCpuFlujoBytes arnes("harness");
    arnes.clk(clk);
    arnes.reset(reset);

    bc8::isa::Ensamblador programa;
    assert(programa.in_port(0, bc8::ByteStreamIO::PUERTO_RX_DATOS));
    assert(programa.out_port(bc8::ByteStreamIO::PUERTO_TX_DATOS, 0));
    assert(programa.in_port(1, bc8::ByteStreamIO::PUERTO_ESTADO));
    assert(programa.halt());
    assert(programa.finalizar());

    reset.write(true);
    assert(arnes.memoria_instrucciones.cargar_programa(programa.imagen()));
    sc_start(30, SC_NS);
    reset.write(false);
    sc_start(1, SC_NS);
    assert(arnes.flujo_bytes_io.anfitrion_encolar_rx(0xA6));
    arnes.flujo_bytes_io.anfitrion_fin_entrada();
    assert((arnes.flujo_bytes_io.estado() &
            (bc8::ByteStreamIO::ESTADO_RX_LISTO |
             bc8::ByteStreamIO::ESTADO_TX_LISTO)) ==
           (bc8::ByteStreamIO::ESTADO_RX_LISTO |
            bc8::ByteStreamIO::ESTADO_TX_LISTO));

    unsigned int ciclos = 0;
    while (!arnes.detenida.read() && ciclos < 100) {
        sc_start(10, SC_NS);
        ++ciclos;
    }
    assert(arnes.detenida.read());
    assert(!arnes.error_instruccion.read());
    assert(!arnes.error_direccion_instruccion.read());
    assert(!arnes.error_pila.read());
    assert(arnes.cpu.leer_registro(0) == 0xA6);
    assert(arnes.cpu.leer_registro(1) ==
           (bc8::ByteStreamIO::ESTADO_TX_LISTO |
            bc8::ByteStreamIO::ESTADO_RX_EOF));
    assert(arnes.cpu.leer_contador_programa() == 6);

    uint8_t transmitido = 0;
    assert(arnes.flujo_bytes_io.anfitrion_desencolar_tx(transmitido));
    assert(transmitido == 0xA6);
    assert(!arnes.flujo_bytes_io.anfitrion_desencolar_tx(transmitido));

    std::cout << "CPU IN/OUT ByteStreamIO integration passed in "
              << ciclos << " cycles.\n";
    return 0;
}
