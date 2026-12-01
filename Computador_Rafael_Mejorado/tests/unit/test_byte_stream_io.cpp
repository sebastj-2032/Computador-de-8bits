#include <systemc.h>
#include <cassert>
#include <cstdint>
#include <iostream>
#include <vector>
#include "hardware/peripherals/byte_stream_io.h"

SC_MODULE(ContadorReloj) {
    sc_in<bool> clk;
    unsigned int flancos;

    void contar_flanco() {
        ++flancos;
    }

    SC_CTOR(ContadorReloj) : flancos(0) {
        SC_METHOD(contar_flanco);
        sensitive << clk.pos();
    }
};

int sc_main(int argc, char* argv[]) {
    (void)argc;
    (void)argv;

    sc_clock clk("clk", sc_time(10, SC_NS));
    sc_signal<bool> reset("reset");
    sc_signal<sc_dt::sc_uint<8>> puerto("port");
    sc_signal<bc8::dato_t> dato_escritura_cpu("cpu_write_data");
    sc_signal<bool> habilitar_lectura_cpu("cpu_read_enable");
    sc_signal<bool> habilitar_escritura_cpu("cpu_write_enable");
    sc_signal<bc8::dato_t> dato_lectura_cpu("cpu_read_data");
    ContadorReloj contador_reloj("clock_counter");
    contador_reloj.clk(clk);

    bc8::ByteStreamIO dispositivo("byte_stream_io");
    dispositivo.clk(clk);
    dispositivo.reset(reset);
    dispositivo.puerto(puerto);
    dispositivo.dato_escritura_cpu(dato_escritura_cpu);
    dispositivo.habilitar_lectura_cpu(habilitar_lectura_cpu);
    dispositivo.habilitar_escritura_cpu(habilitar_escritura_cpu);
    dispositivo.dato_lectura_cpu(dato_lectura_cpu);

    const auto esperar_siguiente_flanco = [&]() {
        const unsigned int flancos_previos = contador_reloj.flancos;
        while (contador_reloj.flancos == flancos_previos) {
            sc_start(1, SC_NS);
        }
    };

    const auto reiniciar_dispositivo = [&]() {
        reset.write(true);
        sc_start(SC_ZERO_TIME);
        esperar_siguiente_flanco();
        esperar_siguiente_flanco();
        reset.write(false);
        sc_start(SC_ZERO_TIME);
    };

    const auto leer_puerto = [&](uint8_t puerto_seleccionado) {
        puerto.write(puerto_seleccionado);
        habilitar_lectura_cpu.write(true);
        sc_start(1, SC_PS);
        const uint8_t valor = (uint8_t)dato_lectura_cpu.read();
        esperar_siguiente_flanco();
        habilitar_lectura_cpu.write(false);
        sc_start(SC_ZERO_TIME);
        return valor;
    };

    const auto escribir_puerto = [&](uint8_t puerto_seleccionado, uint8_t valor) {
        puerto.write(puerto_seleccionado);
        dato_escritura_cpu.write(valor);
        habilitar_escritura_cpu.write(true);
        sc_start(1, SC_PS);
        esperar_siguiente_flanco();
        habilitar_escritura_cpu.write(false);
        sc_start(SC_ZERO_TIME);
    };

    reiniciar_dispositivo();
    assert(leer_puerto(bc8::ByteStreamIO::PUERTO_ESTADO) ==
           bc8::ByteStreamIO::ESTADO_TX_LISTO);
    assert(dispositivo.anfitrion_encolar_rx(0x10));
    assert(dispositivo.anfitrion_encolar_rx(0x20));
    assert(dispositivo.anfitrion_encolar_rx(0x30));
    dispositivo.anfitrion_fin_entrada();
    assert(leer_puerto(bc8::ByteStreamIO::PUERTO_ESTADO) ==
           (bc8::ByteStreamIO::ESTADO_RX_LISTO |
            bc8::ByteStreamIO::ESTADO_TX_LISTO));
    assert(leer_puerto(bc8::ByteStreamIO::PUERTO_RX_DATOS) == 0x10);
    assert(leer_puerto(bc8::ByteStreamIO::PUERTO_RX_DATOS) == 0x20);
    assert(leer_puerto(bc8::ByteStreamIO::PUERTO_RX_DATOS) == 0x30);
    assert(leer_puerto(bc8::ByteStreamIO::PUERTO_ESTADO) ==
           (bc8::ByteStreamIO::ESTADO_TX_LISTO |
            bc8::ByteStreamIO::ESTADO_RX_EOF));
    assert(leer_puerto(bc8::ByteStreamIO::PUERTO_RX_DATOS) == 0);
    assert((leer_puerto(bc8::ByteStreamIO::PUERTO_ESTADO) &
            bc8::ByteStreamIO::ESTADO_RX_ERROR) != 0);
    escribir_puerto(bc8::ByteStreamIO::PUERTO_ESTADO,
               bc8::ByteStreamIO::ESTADO_RX_ERROR);
    assert((leer_puerto(bc8::ByteStreamIO::PUERTO_ESTADO) &
            bc8::ByteStreamIO::ESTADO_RX_ERROR) == 0);

    reiniciar_dispositivo();
    for (uint8_t valor = 0; valor < bc8::ByteStreamIO::CAPACIDAD_FIFO; ++valor) {
        assert(dispositivo.anfitrion_encolar_rx(valor));
    }
    assert(!dispositivo.anfitrion_encolar_rx(0xEE));
    assert(dispositivo.tamano_rx() == bc8::ByteStreamIO::CAPACIDAD_FIFO);
    assert(leer_puerto(bc8::ByteStreamIO::PUERTO_RX_DATOS) == 0);
    assert(leer_puerto(bc8::ByteStreamIO::PUERTO_RX_DATOS) == 1);
    assert(dispositivo.anfitrion_encolar_rx(0xEE));
    for (uint8_t valor = 2; valor < bc8::ByteStreamIO::CAPACIDAD_FIFO; ++valor) {
        assert(leer_puerto(bc8::ByteStreamIO::PUERTO_RX_DATOS) == valor);
    }
    assert(leer_puerto(bc8::ByteStreamIO::PUERTO_RX_DATOS) == 0xEE);
    assert(dispositivo.tamano_rx() == 0);

    reiniciar_dispositivo();
    std::vector<uint8_t> recibido;
    for (uint8_t valor = 0; valor < 40; ++valor) {
        while (!dispositivo.anfitrion_encolar_rx(valor)) {
            recibido.push_back(leer_puerto(bc8::ByteStreamIO::PUERTO_RX_DATOS));
        }
    }
    dispositivo.anfitrion_fin_entrada();
    while (dispositivo.tamano_rx() != 0) {
        recibido.push_back(leer_puerto(bc8::ByteStreamIO::PUERTO_RX_DATOS));
    }
    assert(recibido.size() == 40);
    for (uint8_t valor = 0; valor < 40; ++valor) {
        assert(recibido[valor] == valor);
    }
    assert((leer_puerto(bc8::ByteStreamIO::PUERTO_ESTADO) &
            bc8::ByteStreamIO::ESTADO_RX_EOF) != 0);

    reiniciar_dispositivo();
    for (uint8_t valor = 0; valor < bc8::ByteStreamIO::CAPACIDAD_FIFO; ++valor) {
        escribir_puerto(bc8::ByteStreamIO::PUERTO_TX_DATOS, valor);
    }
    assert(dispositivo.tamano_tx() == bc8::ByteStreamIO::CAPACIDAD_FIFO);
    assert((leer_puerto(bc8::ByteStreamIO::PUERTO_ESTADO) &
            bc8::ByteStreamIO::ESTADO_TX_LISTO) == 0);
    escribir_puerto(bc8::ByteStreamIO::PUERTO_TX_DATOS, 0xEE);
    assert(dispositivo.tamano_tx() == bc8::ByteStreamIO::CAPACIDAD_FIFO);
    assert((leer_puerto(bc8::ByteStreamIO::PUERTO_ESTADO) &
            bc8::ByteStreamIO::ESTADO_TX_ERROR) != 0);
    for (uint8_t valor = 0; valor < bc8::ByteStreamIO::CAPACIDAD_FIFO; ++valor) {
        uint8_t enviado = 0;
        assert(dispositivo.anfitrion_desencolar_tx(enviado));
        assert(enviado == valor);
    }
    uint8_t no_usado = 0;
    assert(!dispositivo.anfitrion_desencolar_tx(no_usado));
    escribir_puerto(bc8::ByteStreamIO::PUERTO_ESTADO,
               bc8::ByteStreamIO::ESTADO_TX_ERROR);
    assert((leer_puerto(bc8::ByteStreamIO::PUERTO_ESTADO) &
            bc8::ByteStreamIO::ESTADO_TX_ERROR) == 0);

    reiniciar_dispositivo();
    std::vector<uint8_t> transmitido;
    for (uint8_t valor = 0; valor < 40; ++valor) {
        while (dispositivo.tamano_tx() == bc8::ByteStreamIO::CAPACIDAD_FIFO) {
            uint8_t enviado = 0;
            assert(dispositivo.anfitrion_desencolar_tx(enviado));
            transmitido.push_back(enviado);
        }
        escribir_puerto(bc8::ByteStreamIO::PUERTO_TX_DATOS, valor);
    }
    uint8_t enviado = 0;
    while (dispositivo.anfitrion_desencolar_tx(enviado)) {
        transmitido.push_back(enviado);
    }
    assert(transmitido.size() == 40);
    for (uint8_t valor = 0; valor < 40; ++valor) {
        assert(transmitido[valor] == valor);
    }

    dispositivo.anfitrion_reportar_error_rx();
    dispositivo.anfitrion_reportar_error_tx();
    assert((leer_puerto(bc8::ByteStreamIO::PUERTO_ESTADO) &
            (bc8::ByteStreamIO::ESTADO_RX_ERROR |
             bc8::ByteStreamIO::ESTADO_TX_ERROR)) ==
           (bc8::ByteStreamIO::ESTADO_RX_ERROR |
            bc8::ByteStreamIO::ESTADO_TX_ERROR));

    std::cout << "ByteStreamIO FIFO, polling, EOF and error tests passed.\n";
    return 0;
}
