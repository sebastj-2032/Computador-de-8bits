#include <systemc.h>
#include <algorithm>
#include <cassert>
#include <cstdint>
#include <iostream>
#include <vector>
#include "hardware/cpu/cpu.h"
#include "hardware/memoria/memoria_datos.h"
#include "hardware/memoria/memoria_instrucciones.h"
#include "hardware/perifericos/flujo_bytes.h"
#include "software/anfitrion/contenedor_bc8.h"
#include "software/firmware/compresor.h"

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
    assert(bc8::firmware::ensamblar_compresor(programa, error_ensamblado));
    assert(programa.size() <= bc8::isa::MAX_BYTES_IMAGEN);
    assert(memoria_instrucciones.cargar_programa(programa));

    const auto ejecutar_caso = [&](const std::vector<uint8_t>& crudo) {
        std::vector<uint8_t> entrada_anfitrion = {
            static_cast<uint8_t>(crudo.size()),
            static_cast<uint8_t>(crudo.size() >> 8),
            static_cast<uint8_t>(crudo.size() >> 16),
            static_cast<uint8_t>(crudo.size() >> 24)
        };
        for (std::size_t desplazamiento = 0; desplazamiento < crudo.size();) {
            const std::size_t longitud =
                std::min<std::size_t>(128, crudo.size() - desplazamiento);
            entrada_anfitrion.push_back(static_cast<uint8_t>(longitud));
            entrada_anfitrion.insert(entrada_anfitrion.end(), crudo.begin() + desplazamiento,
                              crudo.begin() + desplazamiento + longitud);
            desplazamiento += longitud;
        }
        entrada_anfitrion.push_back(0);

        reset.write(true);
        sc_start(20, SC_NS);
        reset.write(false);
        std::vector<uint8_t> salida;
        std::size_t desplazamiento_anfitrion = 0;
        bool eof_enviado = false;
        unsigned int ciclos = 0;
        while (!detenida.read() && ciclos < 30000) {
            while (desplazamiento_anfitrion < entrada_anfitrion.size() &&
                   byte_stream.anfitrion_encolar_rx(entrada_anfitrion[desplazamiento_anfitrion])) {
                ++desplazamiento_anfitrion;
            }
            if (desplazamiento_anfitrion == entrada_anfitrion.size() && !eof_enviado) {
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

        if (!detenida.read() || desplazamiento_anfitrion != entrada_anfitrion.size() ||
            cpu.leer_registro(0) != 0 ||
            error_instruccion.read() || error_direccion_instruccion.read() ||
            error_pila.read()) {
            std::cerr << "Compressor failed; firmware bytes=" << programa.size()
                      << " cycles=" << ciclos << " output bytes=" << salida.size()
                      << '\n';
            return std::vector<uint8_t>{};
        }

        std::vector<uint8_t> decodificado;
        const auto validacion =
            bc8::formato::validar_contenedor(salida, &decodificado);
        if (!validacion.valida || decodificado != crudo) {
            std::cerr << "Compressor produced invalid/non-roundtripping BC8: "
                      << validacion.error << '\n';
            return std::vector<uint8_t>{};
        }
        return salida;
    };

    const auto vacio = ejecutar_caso({});
    assert(vacio.size() == bc8::formato::TAMANO_CABECERA);

    const auto un_byte = ejecutar_caso({0xA5});
    assert(un_byte.size() == bc8::formato::TAMANO_CABECERA + 5);
    assert(un_byte[bc8::formato::TAMANO_CABECERA] == bc8::formato::MODO_RAW);

    const auto secuencia_corta = ejecutar_caso({'A', 'A', 'A'});
    assert(secuencia_corta[bc8::formato::TAMANO_CABECERA] == bc8::formato::MODO_RLE);
    assert(secuencia_corta[bc8::formato::TAMANO_CABECERA + 4] == 0x82);

    const auto secuencia_maxima_permitida = ejecutar_caso(std::vector<uint8_t>(128, 0x7E));
    assert(secuencia_maxima_permitida[bc8::formato::TAMANO_CABECERA] == bc8::formato::MODO_RLE);
    assert(secuencia_maxima_permitida[bc8::formato::TAMANO_CABECERA + 4] == 0xFF);

    std::vector<uint8_t> secuencia_larga(260, 0x44);
    const auto secuencia_dividida = ejecutar_caso(secuencia_larga);
    assert(secuencia_dividida[bc8::formato::TAMANO_CABECERA] == bc8::formato::MODO_RLE);
    assert(secuencia_dividida[bc8::formato::TAMANO_CABECERA + 6] ==
           bc8::formato::MODO_RLE);
    assert(secuencia_dividida[bc8::formato::TAMANO_CABECERA + 12] ==
           bc8::formato::MODO_RLE);

    std::vector<uint8_t> mixto = {
        'A', 'B', 'C', 'D', 'C', 'C', 'C', 'C', 'C', 'C', 'C', 'C'
    };
    const auto salida_mixta = ejecutar_caso(mixto);
    assert(salida_mixta[bc8::formato::TAMANO_CABECERA] == bc8::formato::MODO_RLE);

    std::vector<uint8_t> incompresible(128);
    for (std::size_t i = 0; i < incompresible.size(); ++i) {
        incompresible[i] = static_cast<uint8_t>(i);
    }
    const auto salida_cruda = ejecutar_caso(incompresible);
    assert(salida_cruda[bc8::formato::TAMANO_CABECERA] == bc8::formato::MODO_RAW);

    const auto ejecutar_trama_invalida = [&](const std::vector<uint8_t>& entrada_anfitrion) {
        reset.write(true);
        sc_start(20, SC_NS);
        reset.write(false);
        std::size_t desplazamiento_anfitrion = 0;
        bool eof_enviado = false;
        unsigned int ciclos = 0;
        while (!detenida.read() && ciclos < 30000) {
            while (desplazamiento_anfitrion < entrada_anfitrion.size() &&
                   byte_stream.anfitrion_encolar_rx(entrada_anfitrion[desplazamiento_anfitrion])) {
                ++desplazamiento_anfitrion;
            }
            if (desplazamiento_anfitrion == entrada_anfitrion.size() && !eof_enviado) {
                byte_stream.anfitrion_fin_entrada();
                eof_enviado = true;
            }
            sc_start(10, SC_NS);
            ++ciclos;
            uint8_t byte = 0;
            while (byte_stream.anfitrion_desencolar_tx(byte)) {}
        }
        assert(detenida.read());
        assert(cpu.leer_registro(0) == 1);
    };

    ejecutar_trama_invalida({2, 0, 0, 0, 1, 0x55, 0});
    ejecutar_trama_invalida({1, 0, 0, 0, 2, 0x55, 0x55, 0});
    ejecutar_trama_invalida({0, 0, 0, 0, 0, 0x55});
    return 0;
}
