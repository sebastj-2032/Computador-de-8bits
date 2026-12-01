#include <systemc.h>
#include <cassert>
#include <cstdint>
#include "hardware/cpu/assembler.h"
#include "hardware/cpu/cpu.h"
#include "hardware/memory/data_memory.h"
#include "hardware/memory/instruction_memory.h"

int sc_main(int argc, char* argv[]) {
    (void)argc;
    (void)argv;

    sc_clock clk("clk", sc_time(10, SC_NS));
    sc_signal<bool> reset("reset");
    sc_signal<bc8::addr_t> instruction_address("instruction_address");
    sc_signal<bc8::data_t> instruction_data("instruction_data");
    sc_signal<bool> instruction_range_error("instruction_range_error");
    sc_signal<bc8::addr_t> data_address("data_address");
    sc_signal<bc8::data_t> data_write_data("data_write_data");
    sc_signal<bool> data_read_enable("data_read_enable");
    sc_signal<bool> data_write_enable("data_write_enable");
    sc_signal<bc8::data_t> data_read_data("data_read_data");
    sc_signal<bool> data_range_error("data_range_error");
    sc_signal<sc_dt::sc_uint<8>> io_port("io_port");
    sc_signal<bc8::data_t> io_write_data("io_write_data");
    sc_signal<bool> io_read_enable("io_read_enable");
    sc_signal<bool> io_write_enable("io_write_enable");
    sc_signal<bc8::data_t> io_read_data("io_read_data");
    sc_signal<bool> halted("halted");
    sc_signal<bool> instruction_error("instruction_error");
    sc_signal<bool> instruction_address_error("instruction_address_error");
    sc_signal<bool> stack_error("stack_error");

    bc8::InstructionMemory instruction_memory("instruction_memory");
    instruction_memory.addr(instruction_address);
    instruction_memory.data_out(instruction_data);
    instruction_memory.error_out_of_range(instruction_range_error);

    bc8::DataMemory data_memory("data_memory");
    data_memory.clk(clk);
    data_memory.reset(reset);
    data_memory.addr(data_address);
    data_memory.data_in(data_write_data);
    data_memory.write_en(data_write_enable);
    data_memory.read_en(data_read_enable);
    data_memory.data_out(data_read_data);
    data_memory.error_out_of_range(data_range_error);

    bc8::Cpu cpu("cpu");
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

    bc8::isa::Assembler program;
    assert(program.ldi10(0, 0x300));
    assert(program.ldi(0, 0xA5));
    assert(program.store_ind(0, 0));
    assert(program.inc_ar(0));
    assert(program.ldi(0, 0x5A));
    assert(program.store_ind(0, 0));
    assert(program.ldi10(1, 0x300));
    assert(program.load_ind(2, 1));
    assert(program.inc_ar(1));
    assert(program.load_ind(3, 1));
    assert(program.ldi10(0, 0x3FF));
    assert(program.inc_ar(0));
    assert(program.halt());
    assert(program.finalize());
    assert(instruction_memory.load_program(program.image()));

    reset.write(true);
    sc_start(20, SC_NS);
    reset.write(false);
    for (unsigned int cycle = 0; cycle < 100 && !halted.read(); ++cycle) {
        sc_start(10, SC_NS);
    }

    assert(halted.read());
    assert(!instruction_error.read());
    assert(!instruction_address_error.read());
    assert(!stack_error.read());
    assert(cpu.read_register(2) == 0xA5);
    assert(cpu.read_register(3) == 0x5A);
    assert(cpu.read_address_register(0) == 0x000);
    assert(cpu.read_address_register(1) == 0x301);

    return 0;
}
