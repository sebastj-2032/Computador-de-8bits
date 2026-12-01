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

    bc8::ByteStreamIO byte_stream("byte_stream");
    byte_stream.clk(clk);
    byte_stream.reset(reset);
    byte_stream.port(io_port);
    byte_stream.cpu_write_data(io_write_data);
    byte_stream.cpu_read_enable(io_read_enable);
    byte_stream.cpu_write_enable(io_write_enable);
    byte_stream.cpu_read_data(io_read_data);

    std::vector<uint8_t> program;
    std::string assembly_error;
    if (!bc8::firmware::assemble_decompressor(program, assembly_error)) {
        std::cerr << "Decompressor assembly failed: " << assembly_error << '\n';
        return 1;
    }
    assert(program.size() <= bc8::isa::MAX_IMAGE_BYTES);
    assert(instruction_memory.load_program(program));

    const auto run_case = [&](const std::vector<uint8_t>& input,
                              bool expect_success) {
        reset.write(true);
        sc_start(20, SC_NS);
        reset.write(false);

        std::size_t input_offset = 0;
        std::vector<uint8_t> output;
        bool eof_sent = false;
        unsigned int cycles = 0;
        while (!halted.read() && cycles < 300000) {
            while (input_offset < input.size() &&
                   byte_stream.host_push_rx(input[input_offset])) {
                ++input_offset;
            }
            if (input_offset == input.size() && !eof_sent) {
                byte_stream.host_end_input();
                eof_sent = true;
            }
            sc_start(10, SC_NS);
            ++cycles;
            uint8_t byte = 0;
            while (byte_stream.host_pop_tx(byte)) output.push_back(byte);
        }
        uint8_t byte = 0;
        while (byte_stream.host_pop_tx(byte)) output.push_back(byte);

        if (!halted.read() ||
            cpu.read_register(0) != (expect_success ? 0 : 1)) {
            std::cerr << "Decompressor case failed: expected_success="
                      << expect_success << " halted=" << halted.read()
                      << " R0=" << (unsigned)cpu.read_register(0)
                      << " cycles=" << cycles << " input=" << input.size()
                      << " output=" << output.size() << " PC=0x" << std::hex
                      << cpu.read_program_counter() << std::dec << '\n';
        }
        assert(halted.read());
        assert(!instruction_error.read());
        assert(!instruction_address_error.read());
        assert(!stack_error.read());
        assert(cpu.read_register(0) == (expect_success ? 0 : 1));
        if (expect_success) assert(input_offset == input.size());
        return output;
    };

    std::vector<uint8_t> original;
    for (unsigned int i = 0; i < 128; ++i) {
        original.push_back(static_cast<uint8_t>(i));
    }
    original.insert(original.end(), 128, 0x7E);
    original.insert(original.end(), {0xA1, 0xB2, 0xC3, 0xD4});

    std::vector<uint8_t> container = {
        0x42, 0x43, 0x38, 0x01, 0x01, 0x00, 0x80,
        0x04, 0x01, 0x00, 0x00,
        0x00, 0x80, 0x00, 0x80
    };
    for (unsigned int i = 0; i < 128; ++i) {
        container.push_back(static_cast<uint8_t>(i));
    }
    container.insert(container.end(), {0x01, 0x80, 0x00, 0x02, 0xFF, 0x7E});
    container.insert(container.end(), {0x00, 0x04, 0x00, 0x04,
                                       0xA1, 0xB2, 0xC3, 0xD4});
    assert(run_case(container, true) == original);

    const std::vector<uint8_t> empty = {
        0x42, 0x43, 0x38, 0x01, 0x01, 0x00, 0x80,
        0x00, 0x00, 0x00, 0x00
    };
    assert(run_case(empty, true).empty());

    const std::vector<uint8_t> literal_and_run = {
        0x42, 0x43, 0x38, 0x01, 0x01, 0x00, 0x80,
        0x05, 0x00, 0x00, 0x00,
        0x01, 0x05, 0x00, 0x04, 0x00, 'A', 0x83, 'B'
    };
    assert((run_case(literal_and_run, true) ==
            std::vector<uint8_t>{'A', 'B', 'B', 'B', 'B'}));

    std::vector<uint8_t> truncated = empty;
    truncated.pop_back();
    assert(run_case(truncated, false).empty());

    std::vector<uint8_t> invalid_metadata = container;
    invalid_metadata[13] = 1;
    assert(run_case(invalid_metadata, false).empty());

    const std::vector<uint8_t> invalid_short_run = {
        0x42, 0x43, 0x38, 0x01, 0x01, 0x00, 0x80,
        0x03, 0x00, 0x00, 0x00,
        0x01, 0x03, 0x00, 0x02, 0x81, 0x55
    };
    assert(run_case(invalid_short_run, false).empty());

    const std::vector<uint8_t> overproducing_run = {
        0x42, 0x43, 0x38, 0x01, 0x01, 0x00, 0x80,
        0x03, 0x00, 0x00, 0x00,
        0x01, 0x03, 0x00, 0x02, 0x83, 0x55
    };
    assert(run_case(overproducing_run, false).empty());

    const std::vector<uint8_t> truncated_payload = {
        0x42, 0x43, 0x38, 0x01, 0x01, 0x00, 0x80,
        0x03, 0x00, 0x00, 0x00,
        0x00, 0x03, 0x00, 0x03, 0x11, 0x22
    };
    (void)run_case(truncated_payload, false);

    std::vector<uint8_t> trailing = empty;
    trailing.push_back(0xAA);
    assert(run_case(trailing, false).empty());
    return 0;
}
