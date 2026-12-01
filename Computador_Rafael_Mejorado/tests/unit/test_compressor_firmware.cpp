#include <systemc.h>
#include <algorithm>
#include <cassert>
#include <cstdint>
#include <iostream>
#include <vector>
#include "hardware/cpu/cpu.h"
#include "hardware/memory/data_memory.h"
#include "hardware/memory/instruction_memory.h"
#include "hardware/peripherals/byte_stream_io.h"
#include "software/host/bc8_container.h"
#include "software/firmware/compress_program.h"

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
    assert(bc8::firmware::assemble_compressor(program, assembly_error));
    assert(program.size() <= bc8::isa::MAX_IMAGE_BYTES);
    assert(instruction_memory.load_program(program));

    const auto run_case = [&](const std::vector<uint8_t>& raw) {
        std::vector<uint8_t> host_input = {
            static_cast<uint8_t>(raw.size()),
            static_cast<uint8_t>(raw.size() >> 8),
            static_cast<uint8_t>(raw.size() >> 16),
            static_cast<uint8_t>(raw.size() >> 24)
        };
        for (std::size_t offset = 0; offset < raw.size();) {
            const std::size_t length =
                std::min<std::size_t>(128, raw.size() - offset);
            host_input.push_back(static_cast<uint8_t>(length));
            host_input.insert(host_input.end(), raw.begin() + offset,
                              raw.begin() + offset + length);
            offset += length;
        }
        host_input.push_back(0);

        reset.write(true);
        sc_start(20, SC_NS);
        reset.write(false);
        std::vector<uint8_t> output;
        std::size_t host_offset = 0;
        bool eof_sent = false;
        unsigned int cycles = 0;
        while (!halted.read() && cycles < 30000) {
            while (host_offset < host_input.size() &&
                   byte_stream.host_push_rx(host_input[host_offset])) {
                ++host_offset;
            }
            if (host_offset == host_input.size() && !eof_sent) {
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

        if (!halted.read() || host_offset != host_input.size() ||
            cpu.read_register(0) != 0 ||
            instruction_error.read() || instruction_address_error.read() ||
            stack_error.read()) {
            std::cerr << "Compressor failed; firmware bytes=" << program.size()
                      << " cycles=" << cycles << " output bytes=" << output.size()
                      << '\n';
            return std::vector<uint8_t>{};
        }

        std::vector<uint8_t> decoded;
        const auto validation =
            bc8::format::validate_container(output, &decoded);
        if (!validation.valid || decoded != raw) {
            std::cerr << "Compressor produced invalid/non-roundtripping BC8: "
                      << validation.error << '\n';
            return std::vector<uint8_t>{};
        }
        return output;
    };

    const auto empty = run_case({});
    assert(empty.size() == bc8::format::HEADER_SIZE);

    const auto one_byte = run_case({0xA5});
    assert(one_byte.size() == bc8::format::HEADER_SIZE + 5);
    assert(one_byte[bc8::format::HEADER_SIZE] == bc8::format::MODE_RAW);

    const auto short_run = run_case({'A', 'A', 'A'});
    assert(short_run[bc8::format::HEADER_SIZE] == bc8::format::MODE_RLE);
    assert(short_run[bc8::format::HEADER_SIZE + 4] == 0x82);

    const auto maximum_run = run_case(std::vector<uint8_t>(128, 0x7E));
    assert(maximum_run[bc8::format::HEADER_SIZE] == bc8::format::MODE_RLE);
    assert(maximum_run[bc8::format::HEADER_SIZE + 4] == 0xFF);

    std::vector<uint8_t> long_run(260, 0x44);
    const auto split_run = run_case(long_run);
    assert(split_run[bc8::format::HEADER_SIZE] == bc8::format::MODE_RLE);
    assert(split_run[bc8::format::HEADER_SIZE + 6] ==
           bc8::format::MODE_RLE);
    assert(split_run[bc8::format::HEADER_SIZE + 12] ==
           bc8::format::MODE_RLE);

    std::vector<uint8_t> mixed = {
        'A', 'B', 'C', 'D', 'C', 'C', 'C', 'C', 'C', 'C', 'C', 'C'
    };
    const auto mixed_output = run_case(mixed);
    assert(mixed_output[bc8::format::HEADER_SIZE] == bc8::format::MODE_RLE);

    std::vector<uint8_t> incompressible(128);
    for (std::size_t i = 0; i < incompressible.size(); ++i) {
        incompressible[i] = static_cast<uint8_t>(i);
    }
    const auto raw_output = run_case(incompressible);
    assert(raw_output[bc8::format::HEADER_SIZE] == bc8::format::MODE_RAW);

    const auto run_invalid_frame = [&](const std::vector<uint8_t>& host_input) {
        reset.write(true);
        sc_start(20, SC_NS);
        reset.write(false);
        std::size_t host_offset = 0;
        bool eof_sent = false;
        unsigned int cycles = 0;
        while (!halted.read() && cycles < 30000) {
            while (host_offset < host_input.size() &&
                   byte_stream.host_push_rx(host_input[host_offset])) {
                ++host_offset;
            }
            if (host_offset == host_input.size() && !eof_sent) {
                byte_stream.host_end_input();
                eof_sent = true;
            }
            sc_start(10, SC_NS);
            ++cycles;
            uint8_t byte = 0;
            while (byte_stream.host_pop_tx(byte)) {}
        }
        assert(halted.read());
        assert(cpu.read_register(0) == 1);
    };

    run_invalid_frame({2, 0, 0, 0, 1, 0x55, 0});
    run_invalid_frame({1, 0, 0, 0, 2, 0x55, 0x55, 0});
    run_invalid_frame({0, 0, 0, 0, 0, 0x55});
    return 0;
}
