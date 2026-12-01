#include <systemc.h>
#include <iostream>
#include "hardware/cpu/assembler.h"
#include "hardware/cpu/cpu.h"
#include "hardware/memory/data_memory.h"
#include "hardware/memory/instruction_memory.h"
#include "hardware/peripherals/byte_stream_io.h"

int sc_main(int argc, char* argv[]) {
    (void)argc;
    (void)argv;

    sc_clock clk("system_clk", sc_time(bc8::DEFAULT_CLOCK_PERIOD_NS, SC_NS));
    sc_signal<bool> reset("system_reset");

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

    bc8::ByteStreamIO byte_stream_io("byte_stream_io");
    byte_stream_io.clk(clk);
    byte_stream_io.reset(reset);
    byte_stream_io.port(io_port);
    byte_stream_io.cpu_write_data(io_write_data);
    byte_stream_io.cpu_read_enable(io_read_enable);
    byte_stream_io.cpu_write_enable(io_write_enable);
    byte_stream_io.cpu_read_data(io_read_data);

    bc8::isa::Assembler program;
    program.ldi(0, 0x28);
    program.ldi(1, 0x14);
    program.alu(bc8::isa::AluOp8::ADD, 0, 1);
    program.halt();
    if (!program.finalize()) {
        std::cerr << "Assembler error: " << program.error() << std::endl;
        return 1;
    }

    instruction_memory.clear();
    if (!instruction_memory.load_program(program.image())) {
        std::cerr << "Unable to load demo program into instruction memory." << std::endl;
        return 1;
    }

    reset.write(true);
    sc_start(20, SC_NS);
    sc_start(1, SC_NS);

    reset.write(false);
    unsigned int cycles = 0;
    for (; cycles < 100 && !halted.read(); ++cycles) {
        sc_start(bc8::DEFAULT_CLOCK_PERIOD_NS, SC_NS);
    }

    std::cout << "ByteCompress-8 CPU demo\n"
              << "halted=" << halted.read()
              << " cycles=" << cycles
              << " PC=0x" << std::hex << cpu.read_program_counter()
              << " R0=0x" << (unsigned)cpu.read_register(0)
              << " R1=0x" << (unsigned)cpu.read_register(1) << std::dec
              << std::endl;

    if (!halted.read()) {
        std::cerr << "CPU did not halt before the simulation limit." << std::endl;
        return 1;
    }
    if (instruction_error.read() || instruction_address_error.read() ||
        stack_error.read()) {
        std::cerr << "CPU stopped with an execution error." << std::endl;
        return 1;
    }
    return cpu.read_register(0) == 0x3C ? 0 : 1;
}
