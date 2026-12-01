#ifndef BYTECOMPRESS8_BYTE_STREAM_IO_H
#define BYTECOMPRESS8_BYTE_STREAM_IO_H

#include <array>
#include <cstddef>
#include <cstdint>
#include <systemc.h>
#include "hardware/common/types.h"

namespace bc8 {

SC_MODULE(ByteStreamIO) {
    static constexpr std::size_t CAPACIDAD_FIFO = 16;

    static constexpr uint8_t PUERTO_RX_DATOS = 0x00;
    static constexpr uint8_t PUERTO_TX_DATOS = 0x01;
    static constexpr uint8_t PUERTO_ESTADO = 0x02;

    static constexpr uint8_t ESTADO_RX_LISTO = 0x01;
    static constexpr uint8_t ESTADO_TX_LISTO = 0x02;
    static constexpr uint8_t ESTADO_RX_EOF = 0x04;
    static constexpr uint8_t ESTADO_RX_ERROR = 0x08;
    static constexpr uint8_t ESTADO_TX_ERROR = 0x10;

    sc_in<bool> clk;
    sc_in<bool> reset;

    sc_in<sc_dt::sc_uint<8>> puerto;
    sc_in<dato_t> dato_escritura_cpu;
    sc_in<bool> habilitar_lectura_cpu;
    sc_in<bool> habilitar_escritura_cpu;
    sc_out<dato_t> dato_lectura_cpu;

    std::array<uint8_t, CAPACIDAD_FIFO> fifo_rx_;
    std::array<uint8_t, CAPACIDAD_FIFO> fifo_tx_;
    std::size_t cabeza_rx_;
    std::size_t cola_rx_;
    std::size_t cuenta_rx_;
    std::size_t cabeza_tx_;
    std::size_t cola_tx_;
    std::size_t cuenta_tx_;
    bool entrada_eof_;
    bool error_rx_;
    bool error_tx_;
    sc_event evento_estado_cambiado_;

    SC_HAS_PROCESS(ByteStreamIO);

    explicit ByteStreamIO(sc_module_name nombre)
        : sc_module(nombre),
          fifo_rx_{{0}},
          fifo_tx_{{0}},
          cabeza_rx_(0),
          cola_rx_(0),
          cuenta_rx_(0),
          cabeza_tx_(0),
          cola_tx_(0),
          cuenta_tx_(0),
          entrada_eof_(false),
          error_rx_(false),
          error_tx_(false) {
        SC_METHOD(tic);
        sensitive << clk.pos() << reset;
        dont_initialize();

        SC_METHOD(conducir_dato_lectura);
        sensitive << puerto << habilitar_lectura_cpu << evento_estado_cambiado_;
    }

    bool anfitrion_encolar_rx(uint8_t valor) {
        if (entrada_eof_ || cuenta_rx_ == CAPACIDAD_FIFO) return false;
        fifo_rx_[cola_rx_] = valor;
        cola_rx_ = (cola_rx_ + 1u) % CAPACIDAD_FIFO;
        ++cuenta_rx_;
        evento_estado_cambiado_.notify(SC_ZERO_TIME);
        return true;
    }

    bool anfitrion_desencolar_tx(uint8_t& valor) {
        if (cuenta_tx_ == 0) return false;
        valor = fifo_tx_[cabeza_tx_];
        cabeza_tx_ = (cabeza_tx_ + 1u) % CAPACIDAD_FIFO;
        --cuenta_tx_;
        evento_estado_cambiado_.notify(SC_ZERO_TIME);
        return true;
    }

    void anfitrion_fin_entrada() {
        entrada_eof_ = true;
        evento_estado_cambiado_.notify(SC_ZERO_TIME);
    }

    void anfitrion_reportar_error_rx() {
        error_rx_ = true;
        evento_estado_cambiado_.notify(SC_ZERO_TIME);
    }

    void anfitrion_reportar_error_tx() {
        error_tx_ = true;
        evento_estado_cambiado_.notify(SC_ZERO_TIME);
    }

    std::size_t tamano_rx() const {
        return cuenta_rx_;
    }

    std::size_t tamano_tx() const {
        return cuenta_tx_;
    }

    uint8_t estado() const {
        uint8_t valor = 0;
        if (cuenta_rx_ != 0) valor |= ESTADO_RX_LISTO;
        if (cuenta_tx_ < CAPACIDAD_FIFO) valor |= ESTADO_TX_LISTO;
        if (entrada_eof_ && cuenta_rx_ == 0) valor |= ESTADO_RX_EOF;
        if (error_rx_) valor |= ESTADO_RX_ERROR;
        if (error_tx_) valor |= ESTADO_TX_ERROR;
        return valor;
    }

private:
    void reiniciar_estado() {
        fifo_rx_.fill(0);
        fifo_tx_.fill(0);
        cabeza_rx_ = 0;
        cola_rx_ = 0;
        cuenta_rx_ = 0;
        cabeza_tx_ = 0;
        cola_tx_ = 0;
        cuenta_tx_ = 0;
        entrada_eof_ = false;
        error_rx_ = false;
        error_tx_ = false;
        evento_estado_cambiado_.notify(SC_ZERO_TIME);
    }

    void conducir_dato_lectura() {
        if (!habilitar_lectura_cpu.read()) {
            dato_lectura_cpu.write(0);
            return;
        }

        switch ((uint8_t)puerto.read()) {
            case PUERTO_RX_DATOS:
                dato_lectura_cpu.write(cuenta_rx_ == 0 ? 0 : fifo_rx_[cabeza_rx_]);
                break;
            case PUERTO_ESTADO:
                dato_lectura_cpu.write(estado());
                break;
            case PUERTO_TX_DATOS:
            default:
                dato_lectura_cpu.write(0);
                break;
        }
    }

    void tic() {
        if (reset.read()) {
            reiniciar_estado();
            return;
        }
        if (!clk.event() || !clk.read()) return;

        const uint8_t puerto_seleccionado = (uint8_t)puerto.read();
        bool cambiado = false;

        if (habilitar_lectura_cpu.read()) {
            if (puerto_seleccionado == PUERTO_RX_DATOS) {
                if (cuenta_rx_ == 0) {
                    error_rx_ = true;
                } else {
                    cabeza_rx_ = (cabeza_rx_ + 1u) % CAPACIDAD_FIFO;
                    --cuenta_rx_;
                }
                cambiado = true;
            } else if (puerto_seleccionado != PUERTO_ESTADO) {
                error_rx_ = true;
                cambiado = true;
            }
        }

        if (habilitar_escritura_cpu.read()) {
            const uint8_t valor = (uint8_t)dato_escritura_cpu.read();
            if (puerto_seleccionado == PUERTO_TX_DATOS) {
                if (cuenta_tx_ == CAPACIDAD_FIFO) {
                    error_tx_ = true;
                } else {
                    fifo_tx_[cola_tx_] = valor;
                    cola_tx_ = (cola_tx_ + 1u) % CAPACIDAD_FIFO;
                    ++cuenta_tx_;
                }
                cambiado = true;
            } else if (puerto_seleccionado == PUERTO_ESTADO) {
                if ((valor & ESTADO_RX_ERROR) != 0) error_rx_ = false;
                if ((valor & ESTADO_TX_ERROR) != 0) error_tx_ = false;
                cambiado = true;
            } else {
                error_tx_ = true;
                cambiado = true;
            }
        }

        if (cambiado) evento_estado_cambiado_.notify(SC_ZERO_TIME);
    }
};

} // namespace bc8

#endif // BYTECOMPRESS8_BYTE_STREAM_IO_H
