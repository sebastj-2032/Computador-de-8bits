#ifndef BYTECOMPRESS8_BYTE_STREAM_IO_H
#define BYTECOMPRESS8_BYTE_STREAM_IO_H

#include <array>
#include <cstddef>
#include <cstdint>
#include <systemc.h>
#include "hardware/common/types.h"

namespace bc8 {

SC_MODULE(ByteStreamIO) {
    static constexpr std::size_t FIFO_CAPACITY = 16;

    static constexpr uint8_t PORT_RX_DATA = 0x00;
    static constexpr uint8_t PORT_TX_DATA = 0x01;
    static constexpr uint8_t PORT_STATUS = 0x02;

    static constexpr uint8_t STATUS_RX_READY = 0x01;
    static constexpr uint8_t STATUS_TX_READY = 0x02;
    static constexpr uint8_t STATUS_RX_EOF = 0x04;
    static constexpr uint8_t STATUS_RX_ERROR = 0x08;
    static constexpr uint8_t STATUS_TX_ERROR = 0x10;

    sc_in<bool> clk;
    sc_in<bool> reset;

    sc_in<sc_dt::sc_uint<8>> port;
    sc_in<data_t> cpu_write_data;
    sc_in<bool> cpu_read_enable;
    sc_in<bool> cpu_write_enable;
    sc_out<data_t> cpu_read_data;

    std::array<uint8_t, FIFO_CAPACITY> rx_fifo_;
    std::array<uint8_t, FIFO_CAPACITY> tx_fifo_;
    std::size_t rx_head_;
    std::size_t rx_tail_;
    std::size_t rx_count_;
    std::size_t tx_head_;
    std::size_t tx_tail_;
    std::size_t tx_count_;
    bool input_eof_;
    bool rx_error_;
    bool tx_error_;
    sc_event state_changed_event_;

    SC_HAS_PROCESS(ByteStreamIO);

    explicit ByteStreamIO(sc_module_name name)
        : sc_module(name),
          rx_fifo_{{0}},
          tx_fifo_{{0}},
          rx_head_(0),
          rx_tail_(0),
          rx_count_(0),
          tx_head_(0),
          tx_tail_(0),
          tx_count_(0),
          input_eof_(false),
          rx_error_(false),
          tx_error_(false) {
        SC_METHOD(tick);
        sensitive << clk.pos() << reset;
        dont_initialize();

        SC_METHOD(drive_read_data);
        sensitive << port << cpu_read_enable << state_changed_event_;
    }

    bool host_push_rx(uint8_t value) {
        if (input_eof_ || rx_count_ == FIFO_CAPACITY) return false;
        rx_fifo_[rx_tail_] = value;
        rx_tail_ = (rx_tail_ + 1u) % FIFO_CAPACITY;
        ++rx_count_;
        state_changed_event_.notify(SC_ZERO_TIME);
        return true;
    }

    bool host_pop_tx(uint8_t& value) {
        if (tx_count_ == 0) return false;
        value = tx_fifo_[tx_head_];
        tx_head_ = (tx_head_ + 1u) % FIFO_CAPACITY;
        --tx_count_;
        state_changed_event_.notify(SC_ZERO_TIME);
        return true;
    }

    void host_end_input() {
        input_eof_ = true;
        state_changed_event_.notify(SC_ZERO_TIME);
    }

    void host_report_rx_error() {
        rx_error_ = true;
        state_changed_event_.notify(SC_ZERO_TIME);
    }

    void host_report_tx_error() {
        tx_error_ = true;
        state_changed_event_.notify(SC_ZERO_TIME);
    }

    std::size_t rx_size() const {
        return rx_count_;
    }

    std::size_t tx_size() const {
        return tx_count_;
    }

    uint8_t status() const {
        uint8_t value = 0;
        if (rx_count_ != 0) value |= STATUS_RX_READY;
        if (tx_count_ < FIFO_CAPACITY) value |= STATUS_TX_READY;
        if (input_eof_ && rx_count_ == 0) value |= STATUS_RX_EOF;
        if (rx_error_) value |= STATUS_RX_ERROR;
        if (tx_error_) value |= STATUS_TX_ERROR;
        return value;
    }

private:
    void reset_state() {
        rx_fifo_.fill(0);
        tx_fifo_.fill(0);
        rx_head_ = 0;
        rx_tail_ = 0;
        rx_count_ = 0;
        tx_head_ = 0;
        tx_tail_ = 0;
        tx_count_ = 0;
        input_eof_ = false;
        rx_error_ = false;
        tx_error_ = false;
        state_changed_event_.notify(SC_ZERO_TIME);
    }

    void drive_read_data() {
        if (!cpu_read_enable.read()) {
            cpu_read_data.write(0);
            return;
        }

        switch ((uint8_t)port.read()) {
            case PORT_RX_DATA:
                cpu_read_data.write(rx_count_ == 0 ? 0 : rx_fifo_[rx_head_]);
                break;
            case PORT_STATUS:
                cpu_read_data.write(status());
                break;
            case PORT_TX_DATA:
            default:
                cpu_read_data.write(0);
                break;
        }
    }

    void tick() {
        if (reset.read()) {
            reset_state();
            return;
        }
        if (!clk.event() || !clk.read()) return;

        const uint8_t selected_port = (uint8_t)port.read();
        bool changed = false;

        if (cpu_read_enable.read()) {
            if (selected_port == PORT_RX_DATA) {
                if (rx_count_ == 0) {
                    rx_error_ = true;
                } else {
                    rx_head_ = (rx_head_ + 1u) % FIFO_CAPACITY;
                    --rx_count_;
                }
                changed = true;
            } else if (selected_port != PORT_STATUS) {
                rx_error_ = true;
                changed = true;
            }
        }

        if (cpu_write_enable.read()) {
            const uint8_t value = (uint8_t)cpu_write_data.read();
            if (selected_port == PORT_TX_DATA) {
                if (tx_count_ == FIFO_CAPACITY) {
                    tx_error_ = true;
                } else {
                    tx_fifo_[tx_tail_] = value;
                    tx_tail_ = (tx_tail_ + 1u) % FIFO_CAPACITY;
                    ++tx_count_;
                }
                changed = true;
            } else if (selected_port == PORT_STATUS) {
                if ((value & STATUS_RX_ERROR) != 0) rx_error_ = false;
                if ((value & STATUS_TX_ERROR) != 0) tx_error_ = false;
                changed = true;
            } else {
                tx_error_ = true;
                changed = true;
            }
        }

        if (changed) state_changed_event_.notify(SC_ZERO_TIME);
    }
};

} // namespace bc8

#endif // BYTECOMPRESS8_BYTE_STREAM_IO_H
