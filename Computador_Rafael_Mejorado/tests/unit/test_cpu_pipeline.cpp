#include <systemc.h>
#include <cassert>
#include <cstdint>
#include <iostream>
#include <vector>
#include "hardware/cpu/assembler.h"
#include "hardware/cpu/cpu.h"
#include "hardware/memory/data_memory.h"
#include "hardware/memory/instruction_memory.h"

SC_MODULE(CpuHarness) {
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
    bc8::Cpu cpu;

    CpuHarness(sc_module_name name, bool pipeline_enabled)
        : sc_module(name),
          instruction_memory("instruction_memory"),
          data_memory("data_memory"),
          cpu("cpu", pipeline_enabled) {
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

        io_read_data.write(0);
    }

    bool load(const std::vector<uint8_t>& image) {
        instruction_memory.clear();
        return instruction_memory.load_program(image);
    }
};

int sc_main(int argc, char* argv[]) {
    (void)argc;
    (void)argv;

    sc_clock clk("clk", sc_time(10, SC_NS));
    sc_signal<bool> reset("reset");
    CpuHarness pipelined("pipelined", true);
    CpuHarness sequential("sequential", false);
    pipelined.clk(clk);
    sequential.clk(clk);
    pipelined.reset(reset);
    sequential.reset(reset);

    bc8::isa::Assembler assembler;
    assert(assembler.ldi(0, 5));
    assert(assembler.ldi(1, 7));
    assert(assembler.alu(bc8::isa::AluOp8::ADD, 0, 1));
    assert(assembler.alu(bc8::isa::AluOp8::ADD, 0, 0));
    assert(assembler.ldi10(0, 0x300));
    assert(assembler.store_ind(0, 0));
    assert(assembler.load_ind(2, 0));
    assert(assembler.alu(bc8::isa::AluOp8::CMP, 2, 0));
    assert(assembler.jz_label("equal"));
    assert(assembler.ldi(3, 0xEE));
    assert(assembler.label("equal"));
    assert(assembler.alu(bc8::isa::AluOp8::SUB, 2, 1));
    assert(assembler.store_dir(2, 0x301));
    assert(assembler.halt());
    assert(assembler.finalize());

    reset.write(true);
    sc_start(20, SC_NS);
    assert(pipelined.load(assembler.image()));
    assert(sequential.load(assembler.image()));
    sc_start(1, SC_NS);
    reset.write(false);

    unsigned int elapsed_cycles = 0;
    unsigned int pipelined_cycles = 0;
    unsigned int sequential_cycles = 0;
    while ((!pipelined.halted.read() || !sequential.halted.read()) &&
           elapsed_cycles < 300) {
        sc_start(10, SC_NS);
        ++elapsed_cycles;
        if (pipelined.halted.read() && pipelined_cycles == 0) {
            pipelined_cycles = elapsed_cycles;
        }
        if (sequential.halted.read() && sequential_cycles == 0) {
            sequential_cycles = elapsed_cycles;
        }
    }

    assert(pipelined.halted.read());
    assert(sequential.halted.read());
    assert(!pipelined.instruction_error.read());
    assert(!sequential.instruction_error.read());
    assert(!pipelined.instruction_address_error.read());
    assert(!sequential.instruction_address_error.read());
    assert(!pipelined.stack_error.read());
    assert(!sequential.stack_error.read());

    for (uint8_t index = 0; index < 4; ++index) {
        assert(pipelined.cpu.read_register(index) ==
               sequential.cpu.read_register(index));
    }
    for (uint8_t index = 0; index < 2; ++index) {
        assert(pipelined.cpu.read_address_register(index) ==
               sequential.cpu.read_address_register(index));
    }
    assert(pipelined.cpu.read_stack_pointer() ==
           sequential.cpu.read_stack_pointer());
    assert(pipelined.cpu.read_program_counter() ==
           sequential.cpu.read_program_counter());
    assert(pipelined.cpu.read_program_counter() == 25);
    assert(pipelined.cpu.read_register(0) == 24);
    assert(pipelined.cpu.read_register(2) == 17);
    assert(pipelined.cpu.read_register(3) == 0);
    assert(pipelined.cpu.read_address_register(0) == 0x300);

    const bc8::Flags pipelined_flags = pipelined.cpu.read_status_flags();
    const bc8::Flags sequential_flags = sequential.cpu.read_status_flags();
    assert(pipelined_flags.zero == sequential_flags.zero);
    assert(pipelined_flags.carry == sequential_flags.carry);
    assert(pipelined_flags.negative == sequential_flags.negative);
    assert(pipelined_flags.overflow == sequential_flags.overflow);

    bool pipeline_read_ok = false;
    bool sequential_read_ok = false;
    const uint8_t pipeline_value =
        pipelined.data_memory.read_byte(0x301, pipeline_read_ok);
    const uint8_t sequential_value =
        sequential.data_memory.read_byte(0x301, sequential_read_ok);
    assert(pipeline_read_ok && sequential_read_ok);
    assert(pipeline_value == 17);
    assert(pipeline_value == sequential_value);
    const uint8_t pipeline_stored_input =
        pipelined.data_memory.read_byte(0x300, pipeline_read_ok);
    const uint8_t sequential_stored_input =
        sequential.data_memory.read_byte(0x300, sequential_read_ok);
    assert(pipeline_read_ok && sequential_read_ok);
    assert(pipeline_stored_input == 24);
    assert(pipeline_stored_input == sequential_stored_input);
    assert(pipelined_cycles < sequential_cycles);

    std::cout << "CPU pipeline equivalence passed: pipelined="
              << pipelined_cycles << " cycles, sequential="
              << sequential_cycles << " cycles.\n";
    return 0;
}
