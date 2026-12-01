#ifndef BYTECOMPRESS8_DECOMPRESS_PROGRAM_H
#define BYTECOMPRESS8_DECOMPRESS_PROGRAM_H

#include <string>
#include <vector>
#include "hardware/cpu/assembler.h"

namespace bc8 {
namespace firmware {

inline bool assemble_decompressor(std::vector<uint8_t>& image,
                                  std::string& error) {
    isa::Assembler a;
#define BC8_DECOMP_EMIT(expr) \
    do { if (!(expr)) { error = a.error(); return false; } } while (false)
#define BC8_DECOMP_CHECK_IMM(value) \
    do { \
        BC8_DECOMP_EMIT(a.ldi(1, (value))); \
        BC8_DECOMP_EMIT(a.alu(isa::AluOp8::CMP, 0, 1)); \
        BC8_DECOMP_EMIT(a.jnz_label("input_error")); \
    } while (false)

    constexpr uint16_t SIZE_0 = 0x110;
    constexpr uint16_t SIZE_1 = 0x111;
    constexpr uint16_t SIZE_2 = 0x112;
    constexpr uint16_t SIZE_3 = 0x113;
    constexpr uint16_t MODE = 0x114;
    constexpr uint16_t BLOCK_REMAINING = 0x115;
    constexpr uint16_t STORED_REMAINING = 0x116;
    constexpr uint16_t TOKEN_REMAINING = 0x117;
    constexpr uint16_t RUN_VALUE = 0x118;
    constexpr uint16_t BLOCK_ORIGINAL = 0x119;
    constexpr uint16_t TOKEN_CONTROL = 0x11A;
    constexpr uint8_t PORT_RX = 0x00;
    constexpr uint8_t PORT_TX = 0x01;
    constexpr uint8_t PORT_STATUS = 0x02;

    BC8_DECOMP_EMIT(a.call_label("get_byte"));
    BC8_DECOMP_CHECK_IMM(0x42);
    BC8_DECOMP_EMIT(a.call_label("get_byte"));
    BC8_DECOMP_CHECK_IMM(0x43);
    BC8_DECOMP_EMIT(a.call_label("get_byte"));
    BC8_DECOMP_CHECK_IMM(0x38);
    BC8_DECOMP_EMIT(a.call_label("get_byte"));
    BC8_DECOMP_CHECK_IMM(0x01);
    BC8_DECOMP_EMIT(a.call_label("get_byte"));
    BC8_DECOMP_CHECK_IMM(0x01);
    BC8_DECOMP_EMIT(a.call_label("get_byte"));
    BC8_DECOMP_CHECK_IMM(0x00);
    BC8_DECOMP_EMIT(a.call_label("get_byte"));
    BC8_DECOMP_CHECK_IMM(0x80);
    BC8_DECOMP_EMIT(a.call_label("get_byte"));
    BC8_DECOMP_EMIT(a.store_dir(0, SIZE_0));
    BC8_DECOMP_EMIT(a.call_label("get_byte"));
    BC8_DECOMP_EMIT(a.store_dir(0, SIZE_1));
    BC8_DECOMP_EMIT(a.call_label("get_byte"));
    BC8_DECOMP_EMIT(a.store_dir(0, SIZE_2));
    BC8_DECOMP_EMIT(a.call_label("get_byte"));
    BC8_DECOMP_EMIT(a.store_dir(0, SIZE_3));

    BC8_DECOMP_EMIT(a.label("block_header"));
    BC8_DECOMP_EMIT(a.load_dir(0, SIZE_0));
    BC8_DECOMP_EMIT(a.load_dir(1, SIZE_1));
    BC8_DECOMP_EMIT(a.alu(isa::AluOp8::OR, 0, 1));
    BC8_DECOMP_EMIT(a.load_dir(1, SIZE_2));
    BC8_DECOMP_EMIT(a.alu(isa::AluOp8::OR, 0, 1));
    BC8_DECOMP_EMIT(a.load_dir(1, SIZE_3));
    BC8_DECOMP_EMIT(a.alu(isa::AluOp8::OR, 0, 1));
    BC8_DECOMP_EMIT(a.jz_label("check_end_of_input"));

    BC8_DECOMP_EMIT(a.call_label("get_byte"));
    BC8_DECOMP_EMIT(a.store_dir(0, MODE));
    BC8_DECOMP_EMIT(a.alu(isa::AluOp8::OR, 0, 0));
    BC8_DECOMP_EMIT(a.jz_label("mode_raw"));
    BC8_DECOMP_EMIT(a.ldi(1, 0x01));
    BC8_DECOMP_EMIT(a.alu(isa::AluOp8::CMP, 0, 1));
    BC8_DECOMP_EMIT(a.jnz_label("input_error"));
    BC8_DECOMP_EMIT(a.jmp_label("mode_valid"));
    BC8_DECOMP_EMIT(a.label("mode_raw"));
    BC8_DECOMP_EMIT(a.label("mode_valid"));

    BC8_DECOMP_EMIT(a.call_label("get_byte"));
    BC8_DECOMP_EMIT(a.store_dir(0, BLOCK_REMAINING));
    BC8_DECOMP_EMIT(a.store_dir(0, BLOCK_ORIGINAL));
    BC8_DECOMP_EMIT(a.alu(isa::AluOp8::OR, 0, 0));
    BC8_DECOMP_EMIT(a.jz_label("input_error"));
    BC8_DECOMP_EMIT(a.ldi(1, 0x80));
    BC8_DECOMP_EMIT(a.alu(isa::AluOp8::CMP, 0, 1));
    BC8_DECOMP_EMIT(a.jz_label("block_length_valid"));
    BC8_DECOMP_EMIT(a.jc_label("block_length_valid"));
    BC8_DECOMP_EMIT(a.jmp_label("input_error"));
    BC8_DECOMP_EMIT(a.label("block_length_valid"));

    BC8_DECOMP_EMIT(a.call_label("get_byte"));
    BC8_DECOMP_EMIT(a.alu(isa::AluOp8::OR, 0, 0));
    BC8_DECOMP_EMIT(a.jnz_label("input_error"));
    BC8_DECOMP_EMIT(a.call_label("get_byte"));
    BC8_DECOMP_EMIT(a.store_dir(0, STORED_REMAINING));

    BC8_DECOMP_EMIT(a.load_dir(0, SIZE_1));
    BC8_DECOMP_EMIT(a.load_dir(1, SIZE_2));
    BC8_DECOMP_EMIT(a.alu(isa::AluOp8::OR, 0, 1));
    BC8_DECOMP_EMIT(a.load_dir(1, SIZE_3));
    BC8_DECOMP_EMIT(a.alu(isa::AluOp8::OR, 0, 1));
    BC8_DECOMP_EMIT(a.jnz_label("block_fits_total"));
    BC8_DECOMP_EMIT(a.load_dir(0, SIZE_0));
    BC8_DECOMP_EMIT(a.load_dir(1, BLOCK_REMAINING));
    BC8_DECOMP_EMIT(a.alu(isa::AluOp8::CMP, 0, 1));
    BC8_DECOMP_EMIT(a.jc_label("input_error"));
    BC8_DECOMP_EMIT(a.label("block_fits_total"));

    BC8_DECOMP_EMIT(a.load_dir(0, MODE));
    BC8_DECOMP_EMIT(a.alu(isa::AluOp8::OR, 0, 0));
    BC8_DECOMP_EMIT(a.jz_label("raw_block"));

    BC8_DECOMP_EMIT(a.load_dir(0, STORED_REMAINING));
    BC8_DECOMP_EMIT(a.load_dir(1, BLOCK_REMAINING));
    BC8_DECOMP_EMIT(a.alu(isa::AluOp8::CMP, 0, 1));
    BC8_DECOMP_EMIT(a.jnc_label("input_error"));
    BC8_DECOMP_EMIT(a.jmp_label("rle_token"));

    BC8_DECOMP_EMIT(a.label("raw_block"));
    BC8_DECOMP_EMIT(a.load_dir(0, STORED_REMAINING));
    BC8_DECOMP_EMIT(a.load_dir(1, BLOCK_REMAINING));
    BC8_DECOMP_EMIT(a.alu(isa::AluOp8::CMP, 0, 1));
    BC8_DECOMP_EMIT(a.jnz_label("input_error"));
    BC8_DECOMP_EMIT(a.load_dir(2, BLOCK_REMAINING));
    BC8_DECOMP_EMIT(a.label("raw_copy"));
    BC8_DECOMP_EMIT(a.alu(isa::AluOp8::OR, 2, 2));
    BC8_DECOMP_EMIT(a.jz_label("block_complete"));
    BC8_DECOMP_EMIT(a.call_label("get_byte"));
    BC8_DECOMP_EMIT(a.call_label("put_byte"));
    BC8_DECOMP_EMIT(a.dec(2));
    BC8_DECOMP_EMIT(a.jmp_label("raw_copy"));

    BC8_DECOMP_EMIT(a.label("rle_token"));
    BC8_DECOMP_EMIT(a.load_dir(0, STORED_REMAINING));
    BC8_DECOMP_EMIT(a.alu(isa::AluOp8::OR, 0, 0));
    BC8_DECOMP_EMIT(a.jz_label("rle_block_end"));
    BC8_DECOMP_EMIT(a.load_dir(0, BLOCK_REMAINING));
    BC8_DECOMP_EMIT(a.alu(isa::AluOp8::OR, 0, 0));
    BC8_DECOMP_EMIT(a.jz_label("input_error"));

    BC8_DECOMP_EMIT(a.call_label("get_byte"));
    BC8_DECOMP_EMIT(a.store_dir(0, TOKEN_CONTROL));
    BC8_DECOMP_EMIT(a.load_dir(1, STORED_REMAINING));
    BC8_DECOMP_EMIT(a.dec(1));
    BC8_DECOMP_EMIT(a.store_dir(1, STORED_REMAINING));
    BC8_DECOMP_EMIT(a.load_dir(0, TOKEN_CONTROL));
    BC8_DECOMP_EMIT(a.ldi(1, 0x7F));
    BC8_DECOMP_EMIT(a.alu(isa::AluOp8::AND, 0, 1));
    BC8_DECOMP_EMIT(a.inc(0));
    BC8_DECOMP_EMIT(a.store_dir(0, TOKEN_REMAINING));
    BC8_DECOMP_EMIT(a.load_dir(1, BLOCK_REMAINING));
    BC8_DECOMP_EMIT(a.alu(isa::AluOp8::CMP, 1, 0));
    BC8_DECOMP_EMIT(a.jc_label("input_error"));
    BC8_DECOMP_EMIT(a.load_dir(0, TOKEN_CONTROL));
    BC8_DECOMP_EMIT(a.ldi(1, 0x80));
    BC8_DECOMP_EMIT(a.alu(isa::AluOp8::AND, 0, 1));
    BC8_DECOMP_EMIT(a.jz_label("literal_token"));
    BC8_DECOMP_EMIT(a.load_dir(0, TOKEN_REMAINING));
    BC8_DECOMP_EMIT(a.ldi(1, 3));
    BC8_DECOMP_EMIT(a.alu(isa::AluOp8::CMP, 0, 1));
    BC8_DECOMP_EMIT(a.jc_label("input_error"));
    BC8_DECOMP_EMIT(a.load_dir(1, STORED_REMAINING));
    BC8_DECOMP_EMIT(a.alu(isa::AluOp8::OR, 1, 1));
    BC8_DECOMP_EMIT(a.jz_label("input_error"));
    BC8_DECOMP_EMIT(a.call_label("get_byte"));
    BC8_DECOMP_EMIT(a.load_dir(1, STORED_REMAINING));
    BC8_DECOMP_EMIT(a.dec(1));
    BC8_DECOMP_EMIT(a.store_dir(1, STORED_REMAINING));
    BC8_DECOMP_EMIT(a.store_dir(0, RUN_VALUE));
    BC8_DECOMP_EMIT(a.jmp_label("run_output"));

    BC8_DECOMP_EMIT(a.label("literal_token"));
    BC8_DECOMP_EMIT(a.load_dir(0, TOKEN_REMAINING));
    BC8_DECOMP_EMIT(a.store_dir(0, TOKEN_REMAINING));
    BC8_DECOMP_EMIT(a.label("literal_output"));
    BC8_DECOMP_EMIT(a.load_dir(0, TOKEN_REMAINING));
    BC8_DECOMP_EMIT(a.alu(isa::AluOp8::OR, 0, 0));
    BC8_DECOMP_EMIT(a.jz_label("rle_token"));
    BC8_DECOMP_EMIT(a.load_dir(1, STORED_REMAINING));
    BC8_DECOMP_EMIT(a.alu(isa::AluOp8::OR, 1, 1));
    BC8_DECOMP_EMIT(a.jz_label("input_error"));
    BC8_DECOMP_EMIT(a.call_label("get_byte"));
    BC8_DECOMP_EMIT(a.push(2));
    BC8_DECOMP_EMIT(a.call_label("put_byte"));
    BC8_DECOMP_EMIT(a.pop(2));
    BC8_DECOMP_EMIT(a.load_dir(1, STORED_REMAINING));
    BC8_DECOMP_EMIT(a.dec(1));
    BC8_DECOMP_EMIT(a.store_dir(1, STORED_REMAINING));
    BC8_DECOMP_EMIT(a.load_dir(1, BLOCK_REMAINING));
    BC8_DECOMP_EMIT(a.dec(1));
    BC8_DECOMP_EMIT(a.store_dir(1, BLOCK_REMAINING));
    BC8_DECOMP_EMIT(a.load_dir(0, TOKEN_REMAINING));
    BC8_DECOMP_EMIT(a.dec(0));
    BC8_DECOMP_EMIT(a.store_dir(0, TOKEN_REMAINING));
    BC8_DECOMP_EMIT(a.jmp_label("literal_output"));

    BC8_DECOMP_EMIT(a.label("run_output"));
    BC8_DECOMP_EMIT(a.load_dir(0, TOKEN_REMAINING));
    BC8_DECOMP_EMIT(a.label("run_output_loop"));
    BC8_DECOMP_EMIT(a.load_dir(0, RUN_VALUE));
    BC8_DECOMP_EMIT(a.call_label("put_byte"));
    BC8_DECOMP_EMIT(a.load_dir(1, BLOCK_REMAINING));
    BC8_DECOMP_EMIT(a.dec(1));
    BC8_DECOMP_EMIT(a.store_dir(1, BLOCK_REMAINING));
    BC8_DECOMP_EMIT(a.load_dir(1, TOKEN_REMAINING));
    BC8_DECOMP_EMIT(a.dec(1));
    BC8_DECOMP_EMIT(a.store_dir(1, TOKEN_REMAINING));
    BC8_DECOMP_EMIT(a.alu(isa::AluOp8::OR, 1, 1));
    BC8_DECOMP_EMIT(a.jnz_label("run_output_loop"));
    BC8_DECOMP_EMIT(a.jmp_label("rle_token"));

    BC8_DECOMP_EMIT(a.label("rle_block_end"));
    BC8_DECOMP_EMIT(a.load_dir(0, BLOCK_REMAINING));
    BC8_DECOMP_EMIT(a.alu(isa::AluOp8::OR, 0, 0));
    BC8_DECOMP_EMIT(a.jnz_label("input_error"));
    BC8_DECOMP_EMIT(a.jmp_label("block_complete"));

    BC8_DECOMP_EMIT(a.label("block_complete"));
    BC8_DECOMP_EMIT(a.load_dir(0, SIZE_0));
    BC8_DECOMP_EMIT(a.load_dir(1, BLOCK_ORIGINAL));
    BC8_DECOMP_EMIT(a.alu(isa::AluOp8::CMP, 0, 1));
    BC8_DECOMP_EMIT(a.jc_label("subtract_with_borrow"));
    BC8_DECOMP_EMIT(a.alu(isa::AluOp8::SUB, 0, 1));
    BC8_DECOMP_EMIT(a.store_dir(0, SIZE_0));
    BC8_DECOMP_EMIT(a.jmp_label("block_header"));
    BC8_DECOMP_EMIT(a.label("subtract_with_borrow"));
    BC8_DECOMP_EMIT(a.alu(isa::AluOp8::SUB, 0, 1));
    BC8_DECOMP_EMIT(a.store_dir(0, SIZE_0));
    BC8_DECOMP_EMIT(a.load_dir(0, SIZE_1));
    BC8_DECOMP_EMIT(a.alu(isa::AluOp8::OR, 0, 0));
    BC8_DECOMP_EMIT(a.jz_label("borrow_size_2"));
    BC8_DECOMP_EMIT(a.dec(0));
    BC8_DECOMP_EMIT(a.store_dir(0, SIZE_1));
    BC8_DECOMP_EMIT(a.jmp_label("block_header"));
    BC8_DECOMP_EMIT(a.label("borrow_size_2"));
    BC8_DECOMP_EMIT(a.load_dir(0, SIZE_2));
    BC8_DECOMP_EMIT(a.alu(isa::AluOp8::OR, 0, 0));
    BC8_DECOMP_EMIT(a.jnz_label("decrement_size_2"));
    BC8_DECOMP_EMIT(a.label("borrow_size_3"));
    BC8_DECOMP_EMIT(a.load_dir(0, SIZE_3));
    BC8_DECOMP_EMIT(a.dec(0));
    BC8_DECOMP_EMIT(a.store_dir(0, SIZE_3));
    BC8_DECOMP_EMIT(a.jmp_label("block_header"));
    BC8_DECOMP_EMIT(a.label("decrement_size_2"));
    BC8_DECOMP_EMIT(a.dec(0));
    BC8_DECOMP_EMIT(a.store_dir(0, SIZE_2));
    BC8_DECOMP_EMIT(a.jmp_label("block_header"));

    BC8_DECOMP_EMIT(a.label("check_end_of_input"));
    BC8_DECOMP_EMIT(a.call_label("wait_input_end"));
    BC8_DECOMP_EMIT(a.ldi(0, 0));
    BC8_DECOMP_EMIT(a.halt());
    BC8_DECOMP_EMIT(a.label("input_error"));
    BC8_DECOMP_EMIT(a.ldi(0, 1));
    BC8_DECOMP_EMIT(a.halt());

    BC8_DECOMP_EMIT(a.label("get_byte"));
    BC8_DECOMP_EMIT(a.push(1));
    BC8_DECOMP_EMIT(a.push(2));
    BC8_DECOMP_EMIT(a.label("get_byte_wait"));
    BC8_DECOMP_EMIT(a.in_port(1, PORT_STATUS));
    BC8_DECOMP_EMIT(a.ldi(2, 0x01));
    BC8_DECOMP_EMIT(a.alu(isa::AluOp8::AND, 2, 1));
    BC8_DECOMP_EMIT(a.jnz_label("get_byte_ready"));
    BC8_DECOMP_EMIT(a.ldi(2, 0x04));
    BC8_DECOMP_EMIT(a.alu(isa::AluOp8::AND, 2, 1));
    BC8_DECOMP_EMIT(a.jnz_label("input_error"));
    BC8_DECOMP_EMIT(a.ldi(2, 0x08));
    BC8_DECOMP_EMIT(a.alu(isa::AluOp8::AND, 2, 1));
    BC8_DECOMP_EMIT(a.jnz_label("input_error"));
    BC8_DECOMP_EMIT(a.jmp_label("get_byte_wait"));
    BC8_DECOMP_EMIT(a.label("get_byte_ready"));
    BC8_DECOMP_EMIT(a.in_port(0, PORT_RX));
    BC8_DECOMP_EMIT(a.pop(2));
    BC8_DECOMP_EMIT(a.pop(1));
    BC8_DECOMP_EMIT(a.ret());

    BC8_DECOMP_EMIT(a.label("put_byte"));
    BC8_DECOMP_EMIT(a.push(1));
    BC8_DECOMP_EMIT(a.push(2));
    BC8_DECOMP_EMIT(a.label("put_byte_wait"));
    BC8_DECOMP_EMIT(a.in_port(1, PORT_STATUS));
    BC8_DECOMP_EMIT(a.ldi(2, 0x02));
    BC8_DECOMP_EMIT(a.alu(isa::AluOp8::AND, 2, 1));
    BC8_DECOMP_EMIT(a.jnz_label("put_byte_ready"));
    BC8_DECOMP_EMIT(a.jmp_label("put_byte_wait"));
    BC8_DECOMP_EMIT(a.label("put_byte_ready"));
    BC8_DECOMP_EMIT(a.out_port(PORT_TX, 0));
    BC8_DECOMP_EMIT(a.pop(2));
    BC8_DECOMP_EMIT(a.pop(1));
    BC8_DECOMP_EMIT(a.ret());

    BC8_DECOMP_EMIT(a.label("wait_input_end"));
    BC8_DECOMP_EMIT(a.push(1));
    BC8_DECOMP_EMIT(a.push(2));
    BC8_DECOMP_EMIT(a.label("wait_input_end_loop"));
    BC8_DECOMP_EMIT(a.in_port(1, PORT_STATUS));
    BC8_DECOMP_EMIT(a.ldi(2, 0x01));
    BC8_DECOMP_EMIT(a.alu(isa::AluOp8::AND, 2, 1));
    BC8_DECOMP_EMIT(a.jnz_label("input_error"));
    BC8_DECOMP_EMIT(a.ldi(2, 0x04));
    BC8_DECOMP_EMIT(a.alu(isa::AluOp8::AND, 2, 1));
    BC8_DECOMP_EMIT(a.jnz_label("input_end_ready"));
    BC8_DECOMP_EMIT(a.ldi(2, 0x08));
    BC8_DECOMP_EMIT(a.alu(isa::AluOp8::AND, 2, 1));
    BC8_DECOMP_EMIT(a.jnz_label("input_error"));
    BC8_DECOMP_EMIT(a.jmp_label("wait_input_end_loop"));
    BC8_DECOMP_EMIT(a.label("input_end_ready"));
    BC8_DECOMP_EMIT(a.pop(2));
    BC8_DECOMP_EMIT(a.pop(1));
    BC8_DECOMP_EMIT(a.ret());

    BC8_DECOMP_EMIT(a.finalize());
    image = a.image();
    error.clear();
#undef BC8_DECOMP_CHECK_IMM
#undef BC8_DECOMP_EMIT
    return true;
}

} // namespace firmware
} // namespace bc8

#endif // BYTECOMPRESS8_DECOMPRESS_PROGRAM_H
