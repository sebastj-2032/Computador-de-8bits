#include <systemc.h>
#include <cassert>
#include <cstdint>
#include <iostream>
#include <vector>
#include "hardware/isa/ensamblador.h"
#include "hardware/cpu/cpu.h"
#include "hardware/memoria/memoria_datos.h"
#include "hardware/memoria/memoria_instrucciones.h"

SC_MODULE(MonitorPuerto) {
    sc_in<bool> clk;
    sc_in<bool> habilitar_escritura;
    sc_in<sc_dt::sc_uint<8>> puerto;
    sc_in<bc8::dato_t> datos;

    uint8_t ultimo_puerto;
    uint8_t ultimo_dato;
    unsigned int cuenta_escrituras;

    void capturar_escritura() {
        if (habilitar_escritura.read()) {
            ultimo_puerto = (uint8_t)puerto.read();
            ultimo_dato = (uint8_t)datos.read();
            ++cuenta_escrituras;
        }
    }

    SC_CTOR(MonitorPuerto)
        : ultimo_puerto(0), ultimo_dato(0), cuenta_escrituras(0) {
        SC_METHOD(capturar_escritura);
        sensitive << clk.pos();
    }
};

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

    MonitorPuerto monitor_puerto("port_monitor");
    monitor_puerto.clk(clk);
    monitor_puerto.habilitar_escritura(habilitar_escritura_io);
    monitor_puerto.puerto(puerto_io);
    monitor_puerto.datos(dato_escritura_io);

    reset.write(true);
    dato_lectura_io.write(0);
    sc_start(25, SC_NS);
    reset.write(false);
    sc_start(1, SC_NS);

    const auto cargar_imagen = [&](const std::vector<uint8_t>& imagen) {
        reset.write(true);
        sc_start(20, SC_NS);
        memoria_instrucciones.clear();
        assert(memoria_instrucciones.cargar_programa(imagen));
        reset.write(false);
        sc_start(1, SC_NS);
        assert(!detenida.read());
        assert(!error_instruccion.read());
        assert(!error_direccion_instruccion.read());
        assert(!error_pila.read());
        assert(cpu.leer_contador_programa() == 0);
        assert(cpu.leer_puntero_pila() == 0x200);
    };

    const auto esperar_pc = [&](uint16_t esperado, unsigned int maximo_ciclos = 12) {
        for (unsigned int ciclo = 0;
             ciclo < maximo_ciclos && cpu.leer_contador_programa() != esperado;
             ++ciclo) {
            sc_start(10, SC_NS);
        }
        assert(cpu.leer_contador_programa() == esperado);
    };

    const auto ejecutar_hasta_detencion = [&](unsigned int maximo_ciclos) {
        for (unsigned int ciclo = 0; ciclo < maximo_ciclos && !detenida.read(); ++ciclo) {
            sc_start(10, SC_NS);
        }
        assert(detenida.read());
    };

    std::cout << "[1] Secuencia, ALU, transferencias, PC y HALT\n";
    {
        bc8::isa::Ensamblador ensamblador;
        assert(ensamblador.ldi(0, 0xFE));
        assert(ensamblador.ldi(1, 0x02));
        assert(ensamblador.operacion_alu(bc8::isa::OperacionAlu::ADD, 0, 1));
        assert(ensamblador.mov(2, 0));
        assert(ensamblador.inc(2));
        assert(ensamblador.dec(2));
        assert(ensamblador.bit_not(2));
        assert(ensamblador.nop());
        assert(ensamblador.halt());
        assert(ensamblador.finalizar());
        cargar_imagen(ensamblador.imagen());

        esperar_pc(2);
        assert(cpu.leer_registro(0) == 0xFE);
        esperar_pc(4);
        assert(cpu.leer_registro(1) == 0x02);
        esperar_pc(6);
        assert(cpu.leer_registro(0) == 0x00);
        assert(cpu.leer_banderas_estado().cero && cpu.leer_banderas_estado().acarreo);
        esperar_pc(8);
        assert(cpu.leer_registro(2) == 0x00);
        esperar_pc(9);
        assert(cpu.leer_registro(2) == 0x01);
        esperar_pc(10);
        assert(cpu.leer_registro(2) == 0x00);
        esperar_pc(11);
        assert(cpu.leer_registro(2) == 0xFF);
        assert(cpu.leer_banderas_estado().negativo);
        esperar_pc(12);
        ejecutar_hasta_detencion(8);
        assert(cpu.leer_contador_programa() == 12);
    }

    std::cout << "[2] Operaciones ALU restantes y CMP sin writeback\n";
    {
        bc8::isa::Ensamblador ensamblador;
        assert(ensamblador.ldi(0, 0xF0));
        assert(ensamblador.ldi(1, 0x0F));
        assert(ensamblador.operacion_alu(bc8::isa::OperacionAlu::AND, 0, 1));
        assert(ensamblador.operacion_alu(bc8::isa::OperacionAlu::OR, 0, 1));
        assert(ensamblador.operacion_alu(bc8::isa::OperacionAlu::XOR, 0, 1));
        assert(ensamblador.operacion_alu(bc8::isa::OperacionAlu::CMP, 0, 1));
        assert(ensamblador.operacion_alu(bc8::isa::OperacionAlu::SUB, 1, 0));
        assert(ensamblador.operacion_alu(bc8::isa::OperacionAlu::ADD, 1, 1));
        assert(ensamblador.halt());
        assert(ensamblador.finalizar());
        cargar_imagen(ensamblador.imagen());

        esperar_pc(2);
        esperar_pc(4);
        esperar_pc(6);
        assert(cpu.leer_registro(0) == 0x00);
        assert(cpu.leer_banderas_estado().cero);
        esperar_pc(8);
        assert(cpu.leer_registro(0) == 0x0F);
        esperar_pc(10);
        assert(cpu.leer_registro(0) == 0x00);
        esperar_pc(12);
        assert(cpu.leer_registro(0) == 0x00);
        assert(cpu.leer_banderas_estado().acarreo);
        esperar_pc(14);
        assert(cpu.leer_registro(1) == 0x0F);
        esperar_pc(16);
        assert(cpu.leer_registro(1) == 0x1E);
        ejecutar_hasta_detencion(8);
        assert(cpu.leer_contador_programa() == 16);
    }

    std::cout << "[3] LOAD/STORE directos e indirectos\n";
    {
        bc8::isa::Ensamblador ensamblador;
        assert(ensamblador.ldi10(0, 0x300));
        assert(ensamblador.ldi10(1, 0x301));
        assert(ensamblador.ldi(0, 0xA5));
        assert(ensamblador.store_ind(0, 0));
        assert(ensamblador.ldi(1, 0x5A));
        assert(ensamblador.store_dir(1, 0x2FF));
        assert(ensamblador.store_ind(1, 1));
        assert(ensamblador.load_ind(2, 0));
        assert(ensamblador.load_dir(3, 0x2FF));
        assert(ensamblador.load_ind(0, 1));
        assert(ensamblador.halt());
        assert(ensamblador.finalizar());
        cargar_imagen(ensamblador.imagen());

        esperar_pc(2);
        assert(cpu.leer_registro_direccion(0) == 0x300);
        esperar_pc(4);
        assert(cpu.leer_registro_direccion(1) == 0x301);
        esperar_pc(6);
        esperar_pc(8);
        bool es_valida = false;
        assert(memoria_datos.leer_byte(0x300, es_valida) == 0xA5 && es_valida);
        esperar_pc(10);
        esperar_pc(13);
        assert(memoria_datos.leer_byte(0x2FF, es_valida) == 0x5A && es_valida);
        esperar_pc(15);
        assert(memoria_datos.leer_byte(0x301, es_valida) == 0x5A && es_valida);
        esperar_pc(17);
        assert(cpu.leer_registro(2) == 0xA5);
        esperar_pc(20);
        assert(cpu.leer_registro(3) == 0x5A);
        esperar_pc(22);
        assert(cpu.leer_registro(0) == 0x5A);
        ejecutar_hasta_detencion(8);
        assert(cpu.leer_contador_programa() == 22);
    }

    std::cout << "[4] Saltos condicionales tomados/no tomados\n";
    {
        bc8::isa::Ensamblador ensamblador;
        assert(ensamblador.ldi(0, 0xFF));
        assert(ensamblador.inc(0));
        assert(ensamblador.jz_etiqueta("zero"));
        assert(ensamblador.ldi(2, 0xEE));
        assert(ensamblador.etiqueta("zero"));
        assert(ensamblador.jnz_etiqueta("nonzero"));
        assert(ensamblador.etiqueta("nonzero"));
        assert(ensamblador.jnc_etiqueta("no_carry"));
        assert(ensamblador.etiqueta("no_carry"));
        assert(ensamblador.jc_etiqueta("carry"));
        assert(ensamblador.ldi(3, 0xEE));
        assert(ensamblador.etiqueta("carry"));
        assert(ensamblador.halt());
        assert(ensamblador.finalizar());
        cargar_imagen(ensamblador.imagen());

        esperar_pc(2);
        esperar_pc(3);
        assert(cpu.leer_registro(0) == 0);
        assert(cpu.leer_banderas_estado().cero && cpu.leer_banderas_estado().acarreo);
        esperar_pc(7);
        esperar_pc(9);
        esperar_pc(11);
        esperar_pc(15);
        assert(cpu.leer_registro(2) == 0);
        assert(cpu.leer_registro(3) == 0);
        ejecutar_hasta_detencion(8);
        assert(cpu.leer_contador_programa() == 15);

        bc8::isa::Ensamblador condiciones_inversas;
        assert(condiciones_inversas.ldi(0, 1));
        assert(condiciones_inversas.ldi(1, 1));
        assert(condiciones_inversas.operacion_alu(bc8::isa::OperacionAlu::ADD, 0, 1));
        assert(condiciones_inversas.jz_etiqueta("after_zero"));
        assert(condiciones_inversas.ldi(2, 0x22));
        assert(condiciones_inversas.etiqueta("after_zero"));
        assert(condiciones_inversas.jnz_etiqueta("after_nonzero"));
        assert(condiciones_inversas.ldi(3, 0xEE));
        assert(condiciones_inversas.etiqueta("after_nonzero"));
        assert(condiciones_inversas.jnc_etiqueta("after_no_carry"));
        assert(condiciones_inversas.ldi(2, 0x33));
        assert(condiciones_inversas.etiqueta("after_no_carry"));
        assert(condiciones_inversas.jc_etiqueta("after_carry"));
        assert(condiciones_inversas.ldi(3, 0x44));
        assert(condiciones_inversas.etiqueta("after_carry"));
        assert(condiciones_inversas.halt());
        assert(condiciones_inversas.finalizar());
        cargar_imagen(condiciones_inversas.imagen());
        ejecutar_hasta_detencion(80);
        assert(cpu.leer_registro(2) == 0x22);
        assert(cpu.leer_registro(3) == 0x44);
    }

    std::cout << "[5] JMP, CALL/RET, PUSH/POP y retorno little-endian\n";
    {
        bc8::isa::Ensamblador ensamblador;
        assert(ensamblador.ldi(0, 0x5A));
        assert(ensamblador.push(0));
        assert(ensamblador.ldi(0, 0x00));
        assert(ensamblador.pop(1));
        assert(ensamblador.call_etiqueta("subroutine"));
        assert(ensamblador.halt());
        assert(ensamblador.etiqueta("subroutine"));
        assert(ensamblador.inc(1));
        assert(ensamblador.retorno());
        assert(ensamblador.finalizar());
        cargar_imagen(ensamblador.imagen());

        esperar_pc(2);
        esperar_pc(3);
        assert(cpu.leer_puntero_pila() == 0x1FF);
        esperar_pc(5);
        esperar_pc(6);
        assert(cpu.leer_registro(1) == 0x5A);
        assert(cpu.leer_puntero_pila() == 0x200);
        esperar_pc(9);
        assert(cpu.leer_puntero_pila() == 0x1FE);
        bool byte_retorno_correcto = false;
        assert(memoria_datos.leer_byte(0x1FE, byte_retorno_correcto) == 8 && byte_retorno_correcto);
        assert(memoria_datos.leer_byte(0x1FF, byte_retorno_correcto) == 0 && byte_retorno_correcto);
        esperar_pc(10);
        assert(cpu.leer_registro(1) == 0x5B);
        esperar_pc(8);
        assert(cpu.leer_puntero_pila() == 0x200);
        ejecutar_hasta_detencion(8);
        assert(cpu.leer_contador_programa() == 8);

        bc8::isa::Ensamblador salto;
        assert(salto.jmp_etiqueta("done"));
        assert(salto.ldi(2, 0xEE));
        assert(salto.etiqueta("done"));
        assert(salto.halt());
        assert(salto.finalizar());
        cargar_imagen(salto.imagen());
        esperar_pc(4);
        assert(cpu.leer_registro(2) == 0);
        ejecutar_hasta_detencion(8);
        assert(cpu.leer_contador_programa() == 4);
    }

    std::cout << "[6] Instrucciones IN/OUT aisladas\n";
    {
        bc8::isa::Ensamblador ensamblador;
        assert(ensamblador.in_port(0, 0x42));
        assert(ensamblador.out_port(0x43, 0));
        assert(ensamblador.halt());
        assert(ensamblador.finalizar());
        cargar_imagen(ensamblador.imagen());
        dato_lectura_io.write(0xA7);

        esperar_pc(2);
        assert(cpu.leer_registro(0) == 0xA7);
        esperar_pc(4);
        assert(monitor_puerto.cuenta_escrituras == 1);
        assert(monitor_puerto.ultimo_puerto == 0x43);
        assert(monitor_puerto.ultimo_dato == 0xA7);
        ejecutar_hasta_detencion(8);
    }

    std::cout << "[7] Instrucciones inválidas, errores de pila y límites de fetch\n";
    {
        cargar_imagen(std::vector<uint8_t>{0xC0});
        ejecutar_hasta_detencion(8);
        assert(error_instruccion.read());
        assert(!error_direccion_instruccion.read());
        assert(cpu.leer_contador_programa() == 0);
        assert(cpu.leer_registro(0) == 0);

        cargar_imagen(std::vector<uint8_t>{0x22});
        ejecutar_hasta_detencion(8);
        assert(error_instruccion.read());
        assert(cpu.leer_contador_programa() == 0);

        cargar_imagen(std::vector<uint8_t>{0x44, 0x01});
        ejecutar_hasta_detencion(8);
        assert(error_instruccion.read());
        assert(cpu.leer_contador_programa() == 0);

        cargar_imagen(std::vector<uint8_t>{0x57, 0xFF});
        ejecutar_hasta_detencion(8);
        assert(error_direccion_instruccion.read());
        assert(!error_instruccion.read());
        assert(cpu.leer_contador_programa() == 0);

        bc8::isa::Ensamblador subdesbordamiento;
        assert(subdesbordamiento.pop(0));
        assert(subdesbordamiento.halt());
        assert(subdesbordamiento.finalizar());
        cargar_imagen(subdesbordamiento.imagen());
        ejecutar_hasta_detencion(8);
        assert(error_pila.read());
        assert(cpu.leer_puntero_pila() == 0x200);
        assert(cpu.leer_contador_programa() == 0);

        bc8::isa::Ensamblador retorno_incorrecto;
        assert(retorno_incorrecto.ldi(0, 0x04));
        assert(retorno_incorrecto.push(0));
        assert(retorno_incorrecto.ldi(0, 0x00));
        assert(retorno_incorrecto.push(0));
        assert(retorno_incorrecto.retorno());
        assert(retorno_incorrecto.finalizar());
        cargar_imagen(retorno_incorrecto.imagen());
        esperar_pc(2);
        esperar_pc(3);
        esperar_pc(5);
        esperar_pc(6);
        ejecutar_hasta_detencion(8);
        assert(error_pila.read());
        assert(cpu.leer_puntero_pila() == 0x1FE);
        assert(cpu.leer_contador_programa() == 6);

        bc8::isa::Ensamblador retorno_rango_incorrecto;
        assert(retorno_rango_incorrecto.ldi(0, 0x03));
        assert(retorno_rango_incorrecto.push(0));
        assert(retorno_rango_incorrecto.ldi(0, 0xFF));
        assert(retorno_rango_incorrecto.push(0));
        assert(retorno_rango_incorrecto.retorno());
        assert(retorno_rango_incorrecto.finalizar());
        cargar_imagen(retorno_rango_incorrecto.imagen());
        esperar_pc(2);
        esperar_pc(3);
        esperar_pc(5);
        esperar_pc(6);
        ejecutar_hasta_detencion(8);
        assert(error_direccion_instruccion.read());
        assert(cpu.leer_puntero_pila() == 0x1FE);
        assert(cpu.leer_contador_programa() == 6);

        bc8::isa::Ensamblador desbordamiento;
        for (unsigned int i = 0; i < 129; ++i) {
            assert(desbordamiento.push(0));
        }
        assert(desbordamiento.halt());
        assert(desbordamiento.finalizar());
        cargar_imagen(desbordamiento.imagen());
        ejecutar_hasta_detencion(500);
        assert(error_pila.read());
        assert(cpu.leer_puntero_pila() == 0x180);
        assert(cpu.leer_contador_programa() == 128);

        bc8::isa::Ensamblador desbordamiento_llamada;
        for (unsigned int i = 0; i < 127; ++i) {
            assert(desbordamiento_llamada.push(0));
        }
        assert(desbordamiento_llamada.call_etiqueta("callee"));
        assert(desbordamiento_llamada.halt());
        assert(desbordamiento_llamada.etiqueta("callee"));
        assert(desbordamiento_llamada.retorno());
        assert(desbordamiento_llamada.finalizar());
        cargar_imagen(desbordamiento_llamada.imagen());
        ejecutar_hasta_detencion(450);
        assert(error_pila.read());
        assert(cpu.leer_puntero_pila() == 0x181);
        assert(cpu.leer_contador_programa() == 127);
        bool memoria_correcta = false;
        assert(memoria_datos.leer_byte(0x180, memoria_correcta) == 0 && memoria_correcta);

        std::vector<uint8_t> imagen_limite(1024, 0x00);
        imagen_limite[0] = 0x57; // JMP 0x3FE
        imagen_limite[1] = 0xFE;
        imagen_limite[0x3FE] = 0x40; // Prefijo de 2 bytes en el centinela
        cargar_imagen(imagen_limite);
        ejecutar_hasta_detencion(8);
        assert(error_direccion_instruccion.read());
        assert(cpu.leer_contador_programa() == 0x3FE);
    }

    std::cout << "CPU: todas las pruebas de programa pasaron.\n";
    return 0;
}
