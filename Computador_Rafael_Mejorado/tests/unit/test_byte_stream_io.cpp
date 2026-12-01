#include <systemc.h>
#include <cassert>
#include <cstdint>
#include <iostream>
#include <vector>
#include "hardware/peripherals/byte_stream_io.h"

SC_MODULE(ClockCounter) {
    sc_in<bool> clk;
    unsigned int edges;

    void count_edge() {
        ++edges;
    }

    SC_CTOR(ClockCounter) : edges(0) {
        SC_METHOD(count_edge);
        sensitive << clk.pos();
    }
};

int sc_main(int argc, char* argv[]) {
    (void)argc;
    (void)argv;

    sc_clock clk("clk", sc_time(10, SC_NS));
    sc_signal<bool> reset("reset");
    sc_signal<sc_dt::sc_uint<8>> port("port");
    sc_signal<bc8::data_t> cpu_write_data("cpu_write_data");
    sc_signal<bool> cpu_read_enable("cpu_read_enable");
    sc_signal<bool> cpu_write_enable("cpu_write_enable");
    sc_signal<bc8::data_t> cpu_read_data("cpu_read_data");
    ClockCounter clock_counter("clock_counter");
    clock_counter.clk(clk);

    bc8::ByteStreamIO device("byte_stream_io");
    device.clk(clk);
    device.reset(reset);
    device.port(port);
    device.cpu_write_data(cpu_write_data);
    device.cpu_read_enable(cpu_read_enable);
    device.cpu_write_enable(cpu_write_enable);
    device.cpu_read_data(cpu_read_data);

    const auto wait_for_next_edge = [&]() {
        const unsigned int previous_edges = clock_counter.edges;
        while (clock_counter.edges == previous_edges) {
            sc_start(1, SC_NS);
        }
    };

    const auto reset_device = [&]() {
        reset.write(true);
        sc_start(SC_ZERO_TIME);
        wait_for_next_edge();
        wait_for_next_edge();
        reset.write(false);
        sc_start(SC_ZERO_TIME);
    };

    const auto read_port = [&](uint8_t selected_port) {
        port.write(selected_port);
        cpu_read_enable.write(true);
        sc_start(1, SC_PS);
        const uint8_t value = (uint8_t)cpu_read_data.read();
        wait_for_next_edge();
        cpu_read_enable.write(false);
        sc_start(SC_ZERO_TIME);
        return value;
    };

    const auto write_port = [&](uint8_t selected_port, uint8_t value) {
        port.write(selected_port);
        cpu_write_data.write(value);
        cpu_write_enable.write(true);
        sc_start(1, SC_PS);
        wait_for_next_edge();
        cpu_write_enable.write(false);
        sc_start(SC_ZERO_TIME);
    };

    reset_device();
    assert(read_port(bc8::ByteStreamIO::PORT_STATUS) ==
           bc8::ByteStreamIO::STATUS_TX_READY);
    assert(device.host_push_rx(0x10));
    assert(device.host_push_rx(0x20));
    assert(device.host_push_rx(0x30));
    device.host_end_input();
    assert(read_port(bc8::ByteStreamIO::PORT_STATUS) ==
           (bc8::ByteStreamIO::STATUS_RX_READY |
            bc8::ByteStreamIO::STATUS_TX_READY));
    assert(read_port(bc8::ByteStreamIO::PORT_RX_DATA) == 0x10);
    assert(read_port(bc8::ByteStreamIO::PORT_RX_DATA) == 0x20);
    assert(read_port(bc8::ByteStreamIO::PORT_RX_DATA) == 0x30);
    assert(read_port(bc8::ByteStreamIO::PORT_STATUS) ==
           (bc8::ByteStreamIO::STATUS_TX_READY |
            bc8::ByteStreamIO::STATUS_RX_EOF));
    assert(read_port(bc8::ByteStreamIO::PORT_RX_DATA) == 0);
    assert((read_port(bc8::ByteStreamIO::PORT_STATUS) &
            bc8::ByteStreamIO::STATUS_RX_ERROR) != 0);
    write_port(bc8::ByteStreamIO::PORT_STATUS,
               bc8::ByteStreamIO::STATUS_RX_ERROR);
    assert((read_port(bc8::ByteStreamIO::PORT_STATUS) &
            bc8::ByteStreamIO::STATUS_RX_ERROR) == 0);

    reset_device();
    for (uint8_t value = 0; value < bc8::ByteStreamIO::FIFO_CAPACITY; ++value) {
        assert(device.host_push_rx(value));
    }
    assert(!device.host_push_rx(0xEE));
    assert(device.rx_size() == bc8::ByteStreamIO::FIFO_CAPACITY);
    assert(read_port(bc8::ByteStreamIO::PORT_RX_DATA) == 0);
    assert(read_port(bc8::ByteStreamIO::PORT_RX_DATA) == 1);
    assert(device.host_push_rx(0xEE));
    for (uint8_t value = 2; value < bc8::ByteStreamIO::FIFO_CAPACITY; ++value) {
        assert(read_port(bc8::ByteStreamIO::PORT_RX_DATA) == value);
    }
    assert(read_port(bc8::ByteStreamIO::PORT_RX_DATA) == 0xEE);
    assert(device.rx_size() == 0);

    reset_device();
    std::vector<uint8_t> received;
    for (uint8_t value = 0; value < 40; ++value) {
        while (!device.host_push_rx(value)) {
            received.push_back(read_port(bc8::ByteStreamIO::PORT_RX_DATA));
        }
    }
    device.host_end_input();
    while (device.rx_size() != 0) {
        received.push_back(read_port(bc8::ByteStreamIO::PORT_RX_DATA));
    }
    assert(received.size() == 40);
    for (uint8_t value = 0; value < 40; ++value) {
        assert(received[value] == value);
    }
    assert((read_port(bc8::ByteStreamIO::PORT_STATUS) &
            bc8::ByteStreamIO::STATUS_RX_EOF) != 0);

    reset_device();
    for (uint8_t value = 0; value < bc8::ByteStreamIO::FIFO_CAPACITY; ++value) {
        write_port(bc8::ByteStreamIO::PORT_TX_DATA, value);
    }
    assert(device.tx_size() == bc8::ByteStreamIO::FIFO_CAPACITY);
    assert((read_port(bc8::ByteStreamIO::PORT_STATUS) &
            bc8::ByteStreamIO::STATUS_TX_READY) == 0);
    write_port(bc8::ByteStreamIO::PORT_TX_DATA, 0xEE);
    assert(device.tx_size() == bc8::ByteStreamIO::FIFO_CAPACITY);
    assert((read_port(bc8::ByteStreamIO::PORT_STATUS) &
            bc8::ByteStreamIO::STATUS_TX_ERROR) != 0);
    for (uint8_t value = 0; value < bc8::ByteStreamIO::FIFO_CAPACITY; ++value) {
        uint8_t sent = 0;
        assert(device.host_pop_tx(sent));
        assert(sent == value);
    }
    uint8_t unused = 0;
    assert(!device.host_pop_tx(unused));
    write_port(bc8::ByteStreamIO::PORT_STATUS,
               bc8::ByteStreamIO::STATUS_TX_ERROR);
    assert((read_port(bc8::ByteStreamIO::PORT_STATUS) &
            bc8::ByteStreamIO::STATUS_TX_ERROR) == 0);

    reset_device();
    std::vector<uint8_t> transmitted;
    for (uint8_t value = 0; value < 40; ++value) {
        while (device.tx_size() == bc8::ByteStreamIO::FIFO_CAPACITY) {
            uint8_t sent = 0;
            assert(device.host_pop_tx(sent));
            transmitted.push_back(sent);
        }
        write_port(bc8::ByteStreamIO::PORT_TX_DATA, value);
    }
    uint8_t sent = 0;
    while (device.host_pop_tx(sent)) {
        transmitted.push_back(sent);
    }
    assert(transmitted.size() == 40);
    for (uint8_t value = 0; value < 40; ++value) {
        assert(transmitted[value] == value);
    }

    device.host_report_rx_error();
    device.host_report_tx_error();
    assert((read_port(bc8::ByteStreamIO::PORT_STATUS) &
            (bc8::ByteStreamIO::STATUS_RX_ERROR |
             bc8::ByteStreamIO::STATUS_TX_ERROR)) ==
           (bc8::ByteStreamIO::STATUS_RX_ERROR |
            bc8::ByteStreamIO::STATUS_TX_ERROR));

    std::cout << "ByteStreamIO FIFO, polling, EOF and error tests passed.\n";
    return 0;
}
