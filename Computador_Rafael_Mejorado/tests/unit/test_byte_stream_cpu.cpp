#include <systemc.h>
#include <cassert>
#include <cstdint>
#include <iostream>
#include "hardware/cpu/assembler.h"
#include "hardware/cpu/cpu.h"
#include "hardware/memory/data_memory.h"
#include "hardware/memory/instruction_memory.h"
#include "hardware/peripherals/byte_stream_io.h"

SC_MODULE(CpuByteStreamHarness) {
    sc_in<bool> clk;
    sc_in<bool> reset;

    sc_signal<bc8::addr_t> instruction_address;
    sc_signal<bc8::data_t> instruction_data;
    sc_signal<bool> instruction_range_error;
    sc_signal<bc8::addr_t> data_address;
    sc_signal<bc8::data_t> data_write_data;
    sc_signal<bool> data_read_enable;
    sc_signal<bool> data_write_enable;
    sc_signal<bc8::data_t> data_read_data;
    sc_signal<bool> data_range_error;
    sc_signal<sc_dt::sc_uint<8>> io_port;
    sc_signal<bc8::data_t> io_write_data;
    sc_signal<bool> io_read_enable;
    sc_signal<bool> io_write_enable;
    sc_signal<bc8::data_t> io_read_data;
    sc_signal<bool> halted;
    sc_signal<bool> instruction_error;
    sc_signal<bool> instruction_address_error;
    sc_signal<bool> stack_error;

    bc8::InstructionMemory instruction_memory;
    bc8::DataMemory data_memory;
    bc8::ByteStreamIO byte_stream_io;
    bc8::Cpu cpu;

    SC_CTOR(CpuByteStreamHarness)
        : instruction_memory("instruction_memory"),
          data_memory("data_memory"),
          byte_stream_io("byte_stream_io"),
          cpu("cpu") {
        instruction_memory.addr(instruction_address);
        instruction_memory.data_out(instruction_data);
        instruction_memory.error_out_of_range(instruction_range_error);

        data_memory.clk(clk);
        data_memory.reset(reset);
        data_memory.addr(data_address);
        data_memory.data_in(data_write_data);
        data_memory.write_en(data_write_enable);
        data_memory.read_en(data_read_enable);
        data_memory.data_out(data_read_data);
        data_memory.error_out_of_range(data_range_error);

        cpu.clk(clk);
        cpu.reset(reset);
        cpu.instruction_address(instruction_address);
        cpu.instruction_data(instruction_data);
        cpu.data_address(data_address);
        cpu.data_write_data(data_write_data);
        cpu.data_read_enable(data_read_enable);
        cpu.data_write_enable(data_write_enable);
        cpu.data_read_data(data_read_data);
        cpu.io_port(io_port);
        cpu.io_write_data(io_write_data);
        cpu.io_read_enable(io_read_enable);
        cpu.io_write_enable(io_write_enable);
        cpu.io_read_data(io_read_data);
        cpu.halted(halted);
        cpu.instruction_error(instruction_error);
        cpu.instruction_address_error(instruction_address_error);
        cpu.stack_error(stack_error);

        byte_stream_io.clk(clk);
        byte_stream_io.reset(reset);
        byte_stream_io.port(io_port);
        byte_stream_io.cpu_write_data(io_write_data);
        byte_stream_io.cpu_read_enable(io_read_enable);
        byte_stream_io.cpu_write_enable(io_write_enable);
        byte_stream_io.cpu_read_data(io_read_data);
    }
};

int sc_main(int argc, char* argv[]) {
    (void)argc;
    (void)argv;

    sc_clock clk("clk", sc_time(10, SC_NS));
    sc_signal<bool> reset("reset");
    CpuByteStreamHarness harness("harness");
    harness.clk(clk);
    harness.reset(reset);

    bc8::isa::Assembler program;
    assert(program.in_port(0, bc8::ByteStreamIO::PORT_RX_DATA));
    assert(program.out_port(bc8::ByteStreamIO::PORT_TX_DATA, 0));
    assert(program.in_port(1, bc8::ByteStreamIO::PORT_STATUS));
    assert(program.halt());
    assert(program.finalize());

    reset.write(true);
    assert(harness.instruction_memory.load_program(program.image()));
    sc_start(30, SC_NS);
    reset.write(false);
    sc_start(1, SC_NS);
    assert(harness.byte_stream_io.host_push_rx(0xA6));
    harness.byte_stream_io.host_end_input();
    assert((harness.byte_stream_io.status() &
            (bc8::ByteStreamIO::STATUS_RX_READY |
             bc8::ByteStreamIO::STATUS_TX_READY)) ==
           (bc8::ByteStreamIO::STATUS_RX_READY |
            bc8::ByteStreamIO::STATUS_TX_READY));

    unsigned int cycles = 0;
    while (!harness.halted.read() && cycles < 100) {
        sc_start(10, SC_NS);
        ++cycles;
    }
    assert(harness.halted.read());
    assert(!harness.instruction_error.read());
    assert(!harness.instruction_address_error.read());
    assert(!harness.stack_error.read());
    assert(harness.cpu.read_register(0) == 0xA6);
    assert(harness.cpu.read_register(1) ==
           (bc8::ByteStreamIO::STATUS_TX_READY |
            bc8::ByteStreamIO::STATUS_RX_EOF));
    assert(harness.cpu.read_program_counter() == 6);

    uint8_t transmitted = 0;
    assert(harness.byte_stream_io.host_pop_tx(transmitted));
    assert(transmitted == 0xA6);
    assert(!harness.byte_stream_io.host_pop_tx(transmitted));

    std::cout << "CPU IN/OUT ByteStreamIO integration passed in "
              << cycles << " cycles.\n";
    return 0;
}
