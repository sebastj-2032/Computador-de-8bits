#include <systemc.h>
#include <cassert>
#include <cstdint>
#include <iostream>
#include <vector>
#include "hardware/isa/ensamblador.h"
#include "hardware/cpu/cpu.h"
#include "hardware/memoria/memoria_datos.h"
#include "hardware/memoria/memoria_instrucciones.h"

SC_MODULE(ArnesCpu) {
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
    bc8::Cpu cpu;

    ArnesCpu(sc_module_name nombre, bool pipeline_habilitado)
        : sc_module(nombre),
          memoria_instrucciones("instruction_memory"),
          memoria_datos("data_memory"),
          cpu("cpu", pipeline_habilitado) {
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

        dato_lectura_io.write(0);
    }

    bool carga(const std::vector<uint8_t>& imagen) {
        memoria_instrucciones.clear();
        return memoria_instrucciones.cargar_programa(imagen);
    }
};

int sc_main(int argc, char* argv[]) {
    (void)argc;
    (void)argv;

    sc_clock clk("clk", sc_time(10, SC_NS));
    sc_signal<bool> reset("reset");
    ArnesCpu con_pipeline("pipelined", true);
    ArnesCpu secuencial("sequential", false);
    con_pipeline.clk(clk);
    secuencial.clk(clk);
    con_pipeline.reset(reset);
    secuencial.reset(reset);

    bc8::isa::Ensamblador ensamblador;
    assert(ensamblador.ldi(0, 5));
    assert(ensamblador.ldi(1, 7));
    assert(ensamblador.operacion_alu(bc8::isa::OperacionAlu::ADD, 0, 1));
    assert(ensamblador.operacion_alu(bc8::isa::OperacionAlu::ADD, 0, 0));
    assert(ensamblador.ldi10(0, 0x300));
    assert(ensamblador.store_ind(0, 0));
    assert(ensamblador.load_ind(2, 0));
    assert(ensamblador.operacion_alu(bc8::isa::OperacionAlu::CMP, 2, 0));
    assert(ensamblador.jz_etiqueta("equal"));
    assert(ensamblador.ldi(3, 0xEE));
    assert(ensamblador.etiqueta("equal"));
    assert(ensamblador.operacion_alu(bc8::isa::OperacionAlu::SUB, 2, 1));
    assert(ensamblador.store_dir(2, 0x301));
    assert(ensamblador.halt());
    assert(ensamblador.finalizar());

    reset.write(true);
    sc_start(20, SC_NS);
    assert(con_pipeline.carga(ensamblador.imagen()));
    assert(secuencial.carga(ensamblador.imagen()));
    sc_start(1, SC_NS);
    reset.write(false);

    unsigned int ciclos_transcurridos = 0;
    unsigned int ciclos_pipeline = 0;
    unsigned int ciclos_secuenciales = 0;
    while ((!con_pipeline.detenida.read() || !secuencial.detenida.read()) &&
           ciclos_transcurridos < 300) {
        sc_start(10, SC_NS);
        ++ciclos_transcurridos;
        if (con_pipeline.detenida.read() && ciclos_pipeline == 0) {
            ciclos_pipeline = ciclos_transcurridos;
        }
        if (secuencial.detenida.read() && ciclos_secuenciales == 0) {
            ciclos_secuenciales = ciclos_transcurridos;
        }
    }

    assert(con_pipeline.detenida.read());
    assert(secuencial.detenida.read());
    assert(!con_pipeline.error_instruccion.read());
    assert(!secuencial.error_instruccion.read());
    assert(!con_pipeline.error_direccion_instruccion.read());
    assert(!secuencial.error_direccion_instruccion.read());
    assert(!con_pipeline.error_pila.read());
    assert(!secuencial.error_pila.read());

    for (uint8_t indice = 0; indice < 4; ++indice) {
        assert(con_pipeline.cpu.leer_registro(indice) ==
               secuencial.cpu.leer_registro(indice));
    }
    for (uint8_t indice = 0; indice < 2; ++indice) {
        assert(con_pipeline.cpu.leer_registro_direccion(indice) ==
               secuencial.cpu.leer_registro_direccion(indice));
    }
    assert(con_pipeline.cpu.leer_puntero_pila() ==
           secuencial.cpu.leer_puntero_pila());
    assert(con_pipeline.cpu.leer_contador_programa() ==
           secuencial.cpu.leer_contador_programa());
    assert(con_pipeline.cpu.leer_contador_programa() == 25);
    assert(con_pipeline.cpu.leer_registro(0) == 24);
    assert(con_pipeline.cpu.leer_registro(2) == 17);
    assert(con_pipeline.cpu.leer_registro(3) == 0);
    assert(con_pipeline.cpu.leer_registro_direccion(0) == 0x300);

    const bc8::Banderas banderas_pipeline = con_pipeline.cpu.leer_banderas_estado();
    const bc8::Banderas banderas_secuenciales = secuencial.cpu.leer_banderas_estado();
    assert(banderas_pipeline.cero == banderas_secuenciales.cero);
    assert(banderas_pipeline.acarreo == banderas_secuenciales.acarreo);
    assert(banderas_pipeline.negativo == banderas_secuenciales.negativo);
    assert(banderas_pipeline.desbordamiento == banderas_secuenciales.desbordamiento);

    bool lectura_pipeline_correcta = false;
    bool lectura_secuencial_correcta = false;
    const uint8_t valor_pipeline =
        con_pipeline.memoria_datos.leer_byte(0x301, lectura_pipeline_correcta);
    const uint8_t valor_secuencial =
        secuencial.memoria_datos.leer_byte(0x301, lectura_secuencial_correcta);
    assert(lectura_pipeline_correcta && lectura_secuencial_correcta);
    assert(valor_pipeline == 17);
    assert(valor_pipeline == valor_secuencial);
    const uint8_t entrada_almacenada_pipeline =
        con_pipeline.memoria_datos.leer_byte(0x300, lectura_pipeline_correcta);
    const uint8_t entrada_almacenada_secuencial =
        secuencial.memoria_datos.leer_byte(0x300, lectura_secuencial_correcta);
    assert(lectura_pipeline_correcta && lectura_secuencial_correcta);
    assert(entrada_almacenada_pipeline == 24);
    assert(entrada_almacenada_pipeline == entrada_almacenada_secuencial);
    assert(ciclos_pipeline < ciclos_secuenciales);

    std::cout << "CPU pipeline equivalence passed: pipelined="
              << ciclos_pipeline << " cycles, sequential="
              << ciclos_secuenciales << " cycles.\n";
    return 0;
}
