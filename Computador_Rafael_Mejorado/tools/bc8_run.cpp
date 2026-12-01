#include <systemc.h>
#include <algorithm>
#include <chrono>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <iterator>
#include <limits>
#include <string>
#include <vector>
#include "tools/bc8_cli_files.h"
#include "hardware/cpu/cpu.h"
#include "hardware/memory/data_memory.h"
#include "hardware/memory/instruction_memory.h"
#include "hardware/peripherals/byte_stream_io.h"
#include "software/firmware/compress_program.h"
#include "software/firmware/decompress_program.h"
#include "software/host/bc8_container.h"

namespace {

class InputDisposition {
public:
    InputDisposition(const std::filesystem::path& input, bool replace)
        : input_(input), replace_(replace), removed_(false) {}

    ~InputDisposition() {
        if (replace_ && !removed_) {
            std::cerr << "Input was not removed by bc8: "
                      << input_.string() << '\n';
        }
    }

    void mark_removed() { removed_ = true; }

private:
    std::filesystem::path input_;
    bool replace_;
    bool removed_;
};

bool read_file(const std::string& path, std::vector<uint8_t>& bytes) {
    std::ifstream input(path, std::ios::binary);
    if (!input) {
        std::cerr << "Cannot open input file: " << path << '\n';
        return false;
    }
    bytes.assign(std::istreambuf_iterator<char>(input),
                 std::istreambuf_iterator<char>());
    if (input.bad()) {
        std::cerr << "Failed while reading input file: " << path << '\n';
        return false;
    }
    return true;
}

std::vector<uint8_t> frame_compressor_input(
    const std::vector<uint8_t>& original) {
    std::vector<uint8_t> framed;
    framed.reserve(original.size() + 4 + original.size() / 128 + 1);
    const uint32_t size = static_cast<uint32_t>(original.size());
    for (unsigned int shift = 0; shift < 32; shift += 8) {
        framed.push_back(static_cast<uint8_t>(size >> shift));
    }
    for (std::size_t offset = 0; offset < original.size();) {
        const std::size_t length =
            std::min<std::size_t>(128, original.size() - offset);
        framed.push_back(static_cast<uint8_t>(length));
        framed.insert(framed.end(), original.begin() + offset,
                      original.begin() + offset + length);
        offset += length;
    }
    framed.push_back(0);
    return framed;
}

std::string trace_base_name(std::string path) {
    if (path.size() >= 4 && path.substr(path.size() - 4) == ".vcd") {
        path.resize(path.size() - 4);
    }
    return path;
}

void add_trace_signals(sc_trace_file* trace, sc_clock& clk,
                       sc_signal<bool>& reset,
                       sc_signal<bc8::addr_t>& instruction_address,
                       sc_signal<bc8::data_t>& instruction_data,
                       sc_signal<bc8::addr_t>& data_address,
                       sc_signal<bc8::data_t>& data_write_data,
                       sc_signal<bool>& data_read_enable,
                       sc_signal<bool>& data_write_enable,
                       sc_signal<bc8::data_t>& data_read_data,
                       sc_signal<sc_dt::sc_uint<8>>& io_port,
                       sc_signal<bc8::data_t>& io_write_data,
                       sc_signal<bool>& io_read_enable,
                       sc_signal<bool>& io_write_enable,
                       sc_signal<bc8::data_t>& io_read_data,
                       bc8::Cpu& cpu) {
    sc_trace(trace, clk, "clock");
    sc_trace(trace, reset, "reset");
    sc_trace(trace, instruction_address, "imem_address");
    sc_trace(trace, instruction_data, "imem_data");
    sc_trace(trace, cpu.fetch_state, "pipeline_fetch_state");
    sc_trace(trace, cpu.fetch_pc_signal, "pipeline_fetch_pc");
    sc_trace(trace, cpu.state, "cpu_execute_state");
    sc_trace(trace, cpu.pc_sig, "cpu_pc");
    sc_trace(trace, cpu.r_read1_idx_sig, "register_read_index");
    sc_trace(trace, cpu.r_read1_data_sig, "register_read_data");
    sc_trace(trace, cpu.r_write_idx_sig, "register_write_index");
    sc_trace(trace, cpu.r_write_data_sig, "register_write_data");
    sc_trace(trace, cpu.r_write_enable_sig, "register_write_enable");
    sc_trace(trace, cpu.alu_op_sig, "alu_operation");
    sc_trace(trace, cpu.alu_result_sig, "alu_result");
    sc_trace(trace, data_address, "data_address");
    sc_trace(trace, data_read_enable, "data_read_enable");
    sc_trace(trace, data_write_enable, "data_write_enable");
    sc_trace(trace, data_read_data, "data_read_data");
    sc_trace(trace, data_write_data, "data_write_data");
    sc_trace(trace, io_port, "io_port");
    sc_trace(trace, io_read_enable, "io_read_enable");
    sc_trace(trace, io_write_enable, "io_write_enable");
    sc_trace(trace, io_read_data, "io_read_data");
    sc_trace(trace, io_write_data, "io_write_data");
}

} // namespace

int sc_main(int argc, char* argv[]) {
    bc8::cli::Options options;
    bool show_help = false;
    bool show_version = false;
    std::string error;
    if (!bc8::cli::parse_options(argc, argv, options, show_help, show_version,
                                 error)) {
        std::cerr << error << "\nUse 'bc8 --help' for usage.\n";
        return 2;
    }
    if (show_help) {
        bc8::cli::print_help(std::cout);
        return 0;
    }
    if (show_version) {
        std::cout << "ByteCompress-8 " << BYTECOMPRESS8_VERSION << '\n';
        return 0;
    }
    if (options.command == bc8::cli::Options::Command::Validate) {
        std::vector<uint8_t> bytes;
        if (!read_file(options.input.string(), bytes)) return 1;
        const auto result = bc8::format::validate_container(bytes);
        if (!result.valid) {
            std::cerr << "Invalid BC8 at byte " << result.error_offset
                      << ": " << result.error << '\n';
            return 1;
        }
        std::cout << "Valid BC8 v1.0: original_size=" << result.original_size
                  << " blocks=" << result.block_count << '\n';
        return 0;
    }

    const bool compress =
        options.command == bc8::cli::Options::Command::Compress;
    const std::string mode = compress ? "compress" : "decompress";
    InputDisposition input_disposition(options.input, options.replace);
    std::filesystem::path input_path;
    std::filesystem::path output_path;
    std::filesystem::path trace_path;
    bool trace_provided = false;
    if (!bc8::cli::prepare_paths(options, input_path, output_path, trace_path,
                                 trace_provided, error)) {
        std::cerr << error << '\n';
        return 1;
    }

    std::vector<uint8_t> file_input;
    if (!read_file(input_path.string(), file_input)) return 1;
    if (compress &&
        file_input.size() > std::numeric_limits<uint32_t>::max()) {
        std::cerr << "Input exceeds the .bc8 v1.0 32-bit size limit.\n";
        return 1;
    }
    const std::vector<uint8_t> host_input =
        compress ? frame_compressor_input(file_input) : file_input;

    std::vector<uint8_t> program;
    std::string assembly_error;
    const bool assembled =
        compress
            ? bc8::firmware::assemble_compressor(program, assembly_error)
            : bc8::firmware::assemble_decompressor(program, assembly_error);
    if (!assembled) {
        std::cerr << "Firmware assembly failed: " << assembly_error << '\n';
        return 1;
    }

    bc8::cli::TemporaryFile output_temp;
    if (!output_temp.create_next_to(output_path, ".tmp", error)) {
        std::cerr << error << '\n';
        return 1;
    }
    bc8::cli::TemporaryFile trace_temp;
    if (trace_provided &&
        (!trace_temp.create_next_to(trace_path, ".vcd", error) ||
         !trace_temp.close_for_external_writer(error))) {
        std::cerr << error << '\n';
        return 1;
    }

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

    instruction_memory.clear();
    if (!instruction_memory.load_program(program)) {
        std::cerr << "Firmware exceeds instruction memory capacity.\n";
        return 1;
    }

    sc_trace_file* trace = nullptr;
    if (trace_provided) {
        const std::string base = trace_base_name(trace_temp.path().string());
        trace = sc_create_vcd_trace_file(base.c_str());
        if (trace == nullptr) {
            std::cerr << "Cannot create VCD trace beside: "
                      << trace_path.string() << '\n';
            return 1;
        }
        add_trace_signals(trace, clk, reset, instruction_address,
                          instruction_data, data_address, data_write_data,
                          data_read_enable, data_write_enable, data_read_data,
                          io_port, io_write_data, io_read_enable,
                          io_write_enable, io_read_data, cpu);
    }

    reset.write(true);
    sc_start(20, SC_NS);
    reset.write(false);
    sc_start(1, SC_NS);

    std::vector<uint8_t> output;
    output.reserve(mode == "compress" ? file_input.size() : 0);
    std::size_t host_offset = 0;
    bool eof_sent = false;
    uint64_t cycles = 0;
    uint64_t expected_output = file_input.size();
    if (mode == "decompress" && file_input.size() >= bc8::format::HEADER_SIZE) {
        expected_output =
            static_cast<uint64_t>(file_input[7]) |
            (static_cast<uint64_t>(file_input[8]) << 8) |
            (static_cast<uint64_t>(file_input[9]) << 16) |
            (static_cast<uint64_t>(file_input[10]) << 24);
    }
    const uint64_t max_cycles = std::min<uint64_t>(
        1000000000ULL,
        std::max<uint64_t>(300000ULL,
                           (host_input.size() + expected_output + 1) * 1000ULL));
    const auto wall_start = std::chrono::steady_clock::now();
    while (!halted.read() && cycles < max_cycles) {
        while (host_offset < host_input.size() &&
               byte_stream_io.host_push_rx(host_input[host_offset])) {
            ++host_offset;
        }
        if (host_offset == host_input.size() && !eof_sent) {
            byte_stream_io.host_end_input();
            eof_sent = true;
        }
        sc_start(bc8::DEFAULT_CLOCK_PERIOD_NS, SC_NS);
        ++cycles;
        uint8_t byte = 0;
        while (byte_stream_io.host_pop_tx(byte)) output.push_back(byte);
    }
    uint8_t byte = 0;
    while (byte_stream_io.host_pop_tx(byte)) output.push_back(byte);
    const auto wall_end = std::chrono::steady_clock::now();
    if (trace != nullptr) sc_close_vcd_trace_file(trace);

    if (!halted.read() || host_offset != host_input.size() ||
        instruction_error.read() || instruction_address_error.read() ||
        stack_error.read()) {
        std::cerr << "CPU did not complete successfully (halted="
                  << halted.read() << ", cycles=" << cycles
                  << ", input-fed=" << host_offset << '/' << host_input.size()
                  << ", output=" << output.size() << ").\n";
        return 1;
    }
    if (cpu.read_register(0) != 0) {
        std::cerr << "Firmware rejected the input (status="
                  << static_cast<unsigned>(cpu.read_register(0)) << ").\n";
        return 1;
    }

    if (compress) {
        const auto validation = bc8::format::validate_container(output);
        if (!validation.valid ||
            validation.original_size != file_input.size()) {
            std::cerr << "CPU output is not a valid .bc8 container: "
                      << validation.error << '\n';
            return 1;
        }
    } else {
        if (file_input.size() < bc8::format::HEADER_SIZE ||
            output.size() != expected_output) {
            std::cerr << "CPU output length does not match the container header.\n";
            return 1;
        }
    }
    if (!output_temp.write_all(output, error)) {
        std::cerr << error << '\n';
        return 1;
    }
    if (trace_provided &&
        !trace_temp.publish(trace_path, false, error)) {
        std::cerr << error << '\n';
        return 1;
    }
    if (trace_provided) {
        std::cout << "Created VCD trace: " << trace_path.string() << '\n';
    }
    if (!output_temp.publish(output_path, options.replace, error)) {
        std::cerr << error << '\n';
        if (trace_provided) {
            std::cerr << "The VCD trace was created: "
                      << trace_path.string() << '\n';
        }
        return 1;
    }
    if (options.replace &&
        !bc8::cli::remove_input_after_publish(input_path, file_input, error)) {
        std::cerr << error << '\n';
        std::cerr << "Created output: " << output_path.string() << '\n';
        return 1;
    }
    if (options.replace) input_disposition.mark_removed();

    const double ratio = file_input.empty()
                             ? 0.0
                             : static_cast<double>(output.size()) /
                                   static_cast<double>(file_input.size());
    const auto wall_ms =
        std::chrono::duration_cast<std::chrono::milliseconds>(wall_end -
                                                               wall_start)
            .count();
    std::cout << "ByteCompress-8 CPU " << mode << " completed\n"
              << "  firmware bytes: " << program.size() << '\n'
              << "  cycles: " << cycles << '\n'
              << "  simulated time: "
              << cycles * bc8::DEFAULT_CLOCK_PERIOD_NS << " ns\n"
              << "  simulation wall time: " << wall_ms << " ms\n"
              << "  input bytes: " << file_input.size() << '\n'
              << "  output bytes: " << output.size() << '\n';
    if (mode == "compress") {
        std::cout << "  stored/original ratio: " << ratio << '\n';
    }
    std::cout << "  output file: " << output_path.string() << '\n';
    if (options.replace) {
        std::cout << "  removed input: " << input_path.string() << '\n';
    } else {
        std::cout << "  preserved input: " << input_path.string() << '\n';
    }
    return 0;
}
