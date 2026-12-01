#include <systemc.h>
#include <cassert>
#include <cstdint>
#include <iostream>
#include <vector>
#include "hardware/cpu/cpu.h"
#include "hardware/memory/data_memory.h"
#include "hardware/memory/instruction_memory.h"
#include "hardware/peripherals/byte_stream_io.h"
#include "software/firmware/decompress_program.h"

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

    bc8::ByteStreamIO byte_stream("byte_stream");
    byte_stream.clk(clk);
    byte_stream.reset(reset);
    byte_stream.puerto(puerto_io);
    byte_stream.dato_escritura_cpu(dato_escritura_io);
    byte_stream.habilitar_lectura_cpu(habilitar_lectura_io);
    byte_stream.habilitar_escritura_cpu(habilitar_escritura_io);
    byte_stream.dato_lectura_cpu(dato_lectura_io);

    std::vector<uint8_t> programa;
    std::string error_ensamblado;
    if (!bc8::firmware::ensamblar_descompresor(programa, error_ensamblado)) {
        std::cerr << "Decompressor assembly failed: " << error_ensamblado << '\n';
        return 1;
    }
    assert(programa.size() <= bc8::isa::MAX_BYTES_IMAGEN);
    assert(memoria_instrucciones.cargar_programa(programa));

    const auto ejecutar_caso = [&](const std::vector<uint8_t>& entrada,
                              bool esperar_exito) {
        reset.write(true);
        sc_start(20, SC_NS);
        reset.write(false);

        std::size_t desplazamiento_entrada = 0;
        std::vector<uint8_t> salida;
        bool eof_enviado = false;
        unsigned int ciclos = 0;
        while (!detenida.read() && ciclos < 300000) {
            while (desplazamiento_entrada < entrada.size() &&
                   byte_stream.anfitrion_encolar_rx(entrada[desplazamiento_entrada])) {
                ++desplazamiento_entrada;
            }
            if (desplazamiento_entrada == entrada.size() && !eof_enviado) {
                byte_stream.anfitrion_fin_entrada();
                eof_enviado = true;
            }
            sc_start(10, SC_NS);
            ++ciclos;
            uint8_t byte = 0;
            while (byte_stream.anfitrion_desencolar_tx(byte)) salida.push_back(byte);
        }
        uint8_t byte = 0;
        while (byte_stream.anfitrion_desencolar_tx(byte)) salida.push_back(byte);

        if (!detenida.read() ||
            cpu.leer_registro(0) != (esperar_exito ? 0 : 1)) {
            std::cerr << "Decompressor case failed: expected_success="
                      << esperar_exito << " halted=" << detenida.read()
                      << " R0=" << (unsigned)cpu.leer_registro(0)
                      << " cycles=" << ciclos << " input=" << entrada.size()
                      << " output=" << salida.size() << " PC=0x" << std::hex
                      << cpu.leer_contador_programa() << std::dec << '\n';
        }
        assert(detenida.read());
        assert(!error_instruccion.read());
        assert(!error_direccion_instruccion.read());
        assert(!error_pila.read());
        assert(cpu.leer_registro(0) == (esperar_exito ? 0 : 1));
        if (esperar_exito) assert(desplazamiento_entrada == entrada.size());
        return salida;
    };

    std::vector<uint8_t> original;
    for (unsigned int i = 0; i < 128; ++i) {
        original.push_back(static_cast<uint8_t>(i));
    }
    original.insert(original.end(), 128, 0x7E);
    original.insert(original.end(), {0xA1, 0xB2, 0xC3, 0xD4});

    std::vector<uint8_t> contenedor = {
        0x42, 0x43, 0x38, 0x01, 0x01, 0x00, 0x80,
        0x04, 0x01, 0x00, 0x00,
        0x00, 0x80, 0x00, 0x80
    };
    for (unsigned int i = 0; i < 128; ++i) {
        contenedor.push_back(static_cast<uint8_t>(i));
    }
    contenedor.insert(contenedor.end(), {0x01, 0x80, 0x00, 0x02, 0xFF, 0x7E});
    contenedor.insert(contenedor.end(), {0x00, 0x04, 0x00, 0x04,
                                       0xA1, 0xB2, 0xC3, 0xD4});
    assert(ejecutar_caso(contenedor, true) == original);

    const std::vector<uint8_t> vacio = {
        0x42, 0x43, 0x38, 0x01, 0x01, 0x00, 0x80,
        0x00, 0x00, 0x00, 0x00
    };
    assert(ejecutar_caso(vacio, true).empty());

    const std::vector<uint8_t> literal_y_secuencia = {
        0x42, 0x43, 0x38, 0x01, 0x01, 0x00, 0x80,
        0x05, 0x00, 0x00, 0x00,
        0x01, 0x05, 0x00, 0x04, 0x00, 'A', 0x83, 'B'
    };
    assert((ejecutar_caso(literal_y_secuencia, true) ==
            std::vector<uint8_t>{'A', 'B', 'B', 'B', 'B'}));

    std::vector<uint8_t> truncado = vacio;
    truncado.pop_back();
    assert(ejecutar_caso(truncado, false).empty());

    std::vector<uint8_t> metadatos_invalidos = contenedor;
    metadatos_invalidos[13] = 1;
    assert(ejecutar_caso(metadatos_invalidos, false).empty());

    const std::vector<uint8_t> secuencia_corta_invalida = {
        0x42, 0x43, 0x38, 0x01, 0x01, 0x00, 0x80,
        0x03, 0x00, 0x00, 0x00,
        0x01, 0x03, 0x00, 0x02, 0x81, 0x55
    };
    assert(ejecutar_caso(secuencia_corta_invalida, false).empty());

    const std::vector<uint8_t> secuencia_excedida = {
        0x42, 0x43, 0x38, 0x01, 0x01, 0x00, 0x80,
        0x03, 0x00, 0x00, 0x00,
        0x01, 0x03, 0x00, 0x02, 0x83, 0x55
    };
    assert(ejecutar_caso(secuencia_excedida, false).empty());

    const std::vector<uint8_t> carga_truncada = {
        0x42, 0x43, 0x38, 0x01, 0x01, 0x00, 0x80,
        0x03, 0x00, 0x00, 0x00,
        0x00, 0x03, 0x00, 0x03, 0x11, 0x22
    };
    (void)ejecutar_caso(carga_truncada, false);

    std::vector<uint8_t> sobrante = vacio;
    sobrante.push_back(0xAA);
    assert(ejecutar_caso(sobrante, false).empty());
    return 0;
}
