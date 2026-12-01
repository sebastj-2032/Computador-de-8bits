#ifndef BYTECOMPRESS8_COMPRESS_PROGRAM_H
#define BYTECOMPRESS8_COMPRESS_PROGRAM_H

#include <string>
#include <vector>
#include "hardware/cpu/assembler.h"

namespace bc8 {
namespace firmware {

inline bool assemble_compressor(std::vector<uint8_t>& image,
                                std::string& error) {
    isa::Assembler a;
#define BC8_EMIT(expr) do { if (!(expr)) { error = a.error(); return false; } } while (false)
#define BC8_PUT_IMM(value) do { BC8_EMIT(a.ldi(0, (value))); BC8_EMIT(a.call_label("put_byte")); } while (false)

    constexpr uint16_t SIZE_0 = 0x102;
    constexpr uint16_t SIZE_1 = 0x103;
    constexpr uint16_t SIZE_2 = 0x104;
    constexpr uint16_t SIZE_3 = 0x105;
    constexpr uint16_t BLOCK_LENGTH = 0x106;
    constexpr uint16_t RUN_LENGTH = 0x107;
    constexpr uint16_t RUN_VALUE = 0x108;
    constexpr uint16_t OUTPUT_HIGH = 0x109;
    constexpr uint16_t LITERAL_VALUE = 0x10A;
    constexpr uint16_t PORT_RX = 0x00;
    constexpr uint16_t PORT_TX = 0x01;
    constexpr uint16_t PORT_STATUS = 0x02;

    BC8_EMIT(a.call_label("get_byte"));
    BC8_EMIT(a.store_dir(0, SIZE_0));
    BC8_EMIT(a.call_label("get_byte"));
    BC8_EMIT(a.store_dir(0, SIZE_1));
    BC8_EMIT(a.call_label("get_byte"));
    BC8_EMIT(a.store_dir(0, SIZE_2));
    BC8_EMIT(a.call_label("get_byte"));
    BC8_EMIT(a.store_dir(0, SIZE_3));

    BC8_PUT_IMM(0x42);
    BC8_PUT_IMM(0x43);
    BC8_PUT_IMM(0x38);
    BC8_PUT_IMM(0x01);
    BC8_PUT_IMM(0x01);
    BC8_PUT_IMM(0x00);
    BC8_PUT_IMM(0x80);
    BC8_EMIT(a.load_dir(0, SIZE_0));
    BC8_EMIT(a.call_label("put_byte"));
    BC8_EMIT(a.load_dir(0, SIZE_1));
    BC8_EMIT(a.call_label("put_byte"));
    BC8_EMIT(a.load_dir(0, SIZE_2));
    BC8_EMIT(a.call_label("put_byte"));
    BC8_EMIT(a.load_dir(0, SIZE_3));
    BC8_EMIT(a.call_label("put_byte"));

    BC8_EMIT(a.label("read_block_length"));
    BC8_EMIT(a.call_label("get_byte"));
    BC8_EMIT(a.alu(isa::AluOp8::OR, 0, 0));
    BC8_EMIT(a.jz_label("check_declared_size"));
    BC8_EMIT(a.ldi(1, 0x80));
    BC8_EMIT(a.alu(isa::AluOp8::CMP, 0, 1));
    BC8_EMIT(a.jz_label("valid_block_length"));
    BC8_EMIT(a.jc_label("valid_block_length"));
    BC8_EMIT(a.jmp_label("input_error"));
    BC8_EMIT(a.label("valid_block_length"));
    BC8_EMIT(a.store_dir(0, BLOCK_LENGTH));
    BC8_EMIT(a.load_dir(0, SIZE_1));
    BC8_EMIT(a.load_dir(1, SIZE_2));
    BC8_EMIT(a.alu(isa::AluOp8::OR, 0, 1));
    BC8_EMIT(a.load_dir(1, SIZE_3));
    BC8_EMIT(a.alu(isa::AluOp8::OR, 0, 1));
    BC8_EMIT(a.jnz_label("block_fits_remaining"));
    BC8_EMIT(a.load_dir(0, SIZE_0));
    BC8_EMIT(a.load_dir(1, BLOCK_LENGTH));
    BC8_EMIT(a.alu(isa::AluOp8::CMP, 0, 1));
    BC8_EMIT(a.jc_label("input_error"));
    BC8_EMIT(a.label("block_fits_remaining"));
    BC8_EMIT(a.load_dir(0, BLOCK_LENGTH));
    BC8_EMIT(a.mov(2, 0));
    BC8_EMIT(a.ldi10(0, 0x000));
    BC8_EMIT(a.label("read_block"));
    BC8_EMIT(a.call_label("get_byte"));
    BC8_EMIT(a.store_ind(0, 0));
    BC8_EMIT(a.inc_ar(0));
    BC8_EMIT(a.dec(2));
    BC8_EMIT(a.jnz_label("read_block"));

    BC8_EMIT(a.load_dir(2, BLOCK_LENGTH));
    BC8_EMIT(a.ldi10(0, 0x000));
    BC8_EMIT(a.ldi10(1, 0x200));
    BC8_EMIT(a.ldi(3, 0));
    BC8_EMIT(a.ldi(1, 0));
    BC8_EMIT(a.store_dir(1, OUTPUT_HIGH));
    BC8_EMIT(a.load_ind(0, 0));
    BC8_EMIT(a.inc_ar(0));
    BC8_EMIT(a.dec(2));
    BC8_EMIT(a.jmp_label("pending_one"));

    BC8_EMIT(a.label("pending_one"));
    BC8_EMIT(a.alu(isa::AluOp8::OR, 2, 2));
    BC8_EMIT(a.jz_label("flush_one"));
    BC8_EMIT(a.load_ind(1, 0));
    BC8_EMIT(a.inc_ar(0));
    BC8_EMIT(a.dec(2));
    BC8_EMIT(a.alu(isa::AluOp8::CMP, 0, 1));
    BC8_EMIT(a.jz_label("pending_two"));
    BC8_EMIT(a.call_label("flush_literal"));
    BC8_EMIT(a.mov(0, 1));
    BC8_EMIT(a.jmp_label("pending_one"));

    BC8_EMIT(a.label("pending_two"));
    BC8_EMIT(a.alu(isa::AluOp8::OR, 2, 2));
    BC8_EMIT(a.jz_label("flush_two"));
    BC8_EMIT(a.load_ind(1, 0));
    BC8_EMIT(a.inc_ar(0));
    BC8_EMIT(a.dec(2));
    BC8_EMIT(a.alu(isa::AluOp8::CMP, 0, 1));
    BC8_EMIT(a.jz_label("start_run"));
    BC8_EMIT(a.call_label("flush_literal"));
    BC8_EMIT(a.call_label("flush_literal"));
    BC8_EMIT(a.mov(0, 1));
    BC8_EMIT(a.jmp_label("pending_one"));

    BC8_EMIT(a.label("start_run"));
    BC8_EMIT(a.store_dir(0, RUN_VALUE));
    BC8_EMIT(a.ldi(1, 3));
    BC8_EMIT(a.store_dir(1, RUN_LENGTH));
    BC8_EMIT(a.jmp_label("run_state"));

    BC8_EMIT(a.label("run_state"));
    BC8_EMIT(a.alu(isa::AluOp8::OR, 2, 2));
    BC8_EMIT(a.jz_label("flush_run"));
    BC8_EMIT(a.load_ind(1, 0));
    BC8_EMIT(a.inc_ar(0));
    BC8_EMIT(a.dec(2));
    BC8_EMIT(a.alu(isa::AluOp8::CMP, 0, 1));
    BC8_EMIT(a.jz_label("extend_run"));
    BC8_EMIT(a.call_label("emit_run"));
    BC8_EMIT(a.mov(0, 1));
    BC8_EMIT(a.jmp_label("pending_one"));

    BC8_EMIT(a.label("extend_run"));
    BC8_EMIT(a.load_dir(1, RUN_LENGTH));
    BC8_EMIT(a.inc(1));
    BC8_EMIT(a.store_dir(1, RUN_LENGTH));
    BC8_EMIT(a.jmp_label("run_state"));

    BC8_EMIT(a.label("flush_one"));
    BC8_EMIT(a.call_label("flush_literal"));
    BC8_EMIT(a.jmp_label("block_ready"));
    BC8_EMIT(a.label("flush_two"));
    BC8_EMIT(a.call_label("flush_literal"));
    BC8_EMIT(a.call_label("flush_literal"));
    BC8_EMIT(a.jmp_label("block_ready"));
    BC8_EMIT(a.label("flush_run"));
    BC8_EMIT(a.call_label("emit_run"));
    BC8_EMIT(a.label("block_ready"));
    BC8_EMIT(a.load_dir(1, OUTPUT_HIGH));
    BC8_EMIT(a.alu(isa::AluOp8::OR, 1, 1));
    BC8_EMIT(a.jnz_label("write_raw"));
    BC8_EMIT(a.load_dir(1, BLOCK_LENGTH));
    BC8_EMIT(a.alu(isa::AluOp8::CMP, 3, 1));
    BC8_EMIT(a.jc_label("write_rle"));
    BC8_EMIT(a.jmp_label("write_raw"));

    BC8_EMIT(a.label("write_rle"));
    BC8_PUT_IMM(0x01);
    BC8_EMIT(a.load_dir(0, BLOCK_LENGTH));
    BC8_EMIT(a.call_label("put_byte"));
    BC8_PUT_IMM(0x00);
    BC8_EMIT(a.mov(0, 3));
    BC8_EMIT(a.call_label("put_byte"));
    BC8_EMIT(a.ldi10(0, 0x200));
    BC8_EMIT(a.mov(2, 3));
    BC8_EMIT(a.jmp_label("send_rle"));

    BC8_EMIT(a.label("write_raw"));
    BC8_PUT_IMM(0x00);
    BC8_EMIT(a.load_dir(0, BLOCK_LENGTH));
    BC8_EMIT(a.call_label("put_byte"));
    BC8_PUT_IMM(0x00);
    BC8_EMIT(a.load_dir(0, BLOCK_LENGTH));
    BC8_EMIT(a.call_label("put_byte"));
    BC8_EMIT(a.ldi10(0, 0x000));
    BC8_EMIT(a.load_dir(2, BLOCK_LENGTH));
    BC8_EMIT(a.jmp_label("send_raw"));

    BC8_EMIT(a.label("send_rle"));
    BC8_EMIT(a.alu(isa::AluOp8::OR, 2, 2));
    BC8_EMIT(a.jz_label("block_sent"));
    BC8_EMIT(a.load_ind(0, 0));
    BC8_EMIT(a.inc_ar(0));
    BC8_EMIT(a.call_label("put_byte"));
    BC8_EMIT(a.dec(2));
    BC8_EMIT(a.jmp_label("send_rle"));

    BC8_EMIT(a.label("send_raw"));
    BC8_EMIT(a.alu(isa::AluOp8::OR, 2, 2));
    BC8_EMIT(a.jz_label("block_sent"));
    BC8_EMIT(a.load_ind(0, 0));
    BC8_EMIT(a.inc_ar(0));
    BC8_EMIT(a.call_label("put_byte"));
    BC8_EMIT(a.dec(2));
    BC8_EMIT(a.jmp_label("send_raw"));

    BC8_EMIT(a.label("block_sent"));
    BC8_EMIT(a.load_dir(0, SIZE_0));
    BC8_EMIT(a.load_dir(1, BLOCK_LENGTH));
    BC8_EMIT(a.alu(isa::AluOp8::CMP, 0, 1));
    BC8_EMIT(a.jc_label("subtract_size_borrow"));
    BC8_EMIT(a.alu(isa::AluOp8::SUB, 0, 1));
    BC8_EMIT(a.store_dir(0, SIZE_0));
    BC8_EMIT(a.jmp_label("read_block_length"));
    BC8_EMIT(a.label("subtract_size_borrow"));
    BC8_EMIT(a.alu(isa::AluOp8::SUB, 0, 1));
    BC8_EMIT(a.store_dir(0, SIZE_0));
    BC8_EMIT(a.load_dir(0, SIZE_1));
    BC8_EMIT(a.alu(isa::AluOp8::OR, 0, 0));
    BC8_EMIT(a.jz_label("subtract_size_2"));
    BC8_EMIT(a.dec(0));
    BC8_EMIT(a.store_dir(0, SIZE_1));
    BC8_EMIT(a.jmp_label("read_block_length"));
    BC8_EMIT(a.label("subtract_size_2"));
    BC8_EMIT(a.load_dir(0, SIZE_2));
    BC8_EMIT(a.alu(isa::AluOp8::OR, 0, 0));
    BC8_EMIT(a.jz_label("subtract_size_3"));
    BC8_EMIT(a.dec(0));
    BC8_EMIT(a.store_dir(0, SIZE_2));
    BC8_EMIT(a.jmp_label("read_block_length"));
    BC8_EMIT(a.label("subtract_size_3"));
    BC8_EMIT(a.load_dir(0, SIZE_3));
    BC8_EMIT(a.dec(0));
    BC8_EMIT(a.store_dir(0, SIZE_3));
    BC8_EMIT(a.jmp_label("read_block_length"));

    BC8_EMIT(a.label("check_declared_size"));
    BC8_EMIT(a.load_dir(0, SIZE_0));
    BC8_EMIT(a.load_dir(1, SIZE_1));
    BC8_EMIT(a.alu(isa::AluOp8::OR, 0, 1));
    BC8_EMIT(a.load_dir(1, SIZE_2));
    BC8_EMIT(a.alu(isa::AluOp8::OR, 0, 1));
    BC8_EMIT(a.load_dir(1, SIZE_3));
    BC8_EMIT(a.alu(isa::AluOp8::OR, 0, 1));
    BC8_EMIT(a.jnz_label("input_error"));
    BC8_EMIT(a.label("finish"));
    BC8_EMIT(a.call_label("wait_input_end"));
    BC8_EMIT(a.ldi(0, 0));
    BC8_EMIT(a.halt());
    BC8_EMIT(a.label("input_error"));
    BC8_EMIT(a.ldi(0, 1));
    BC8_EMIT(a.halt());

    BC8_EMIT(a.label("flush_literal"));
    BC8_EMIT(a.push(1));
    BC8_EMIT(a.store_dir(0, LITERAL_VALUE));
    BC8_EMIT(a.ldi(0, 0));
    BC8_EMIT(a.call_label("candidate_put"));
    BC8_EMIT(a.load_dir(0, LITERAL_VALUE));
    BC8_EMIT(a.call_label("candidate_put"));
    BC8_EMIT(a.pop(1));
    BC8_EMIT(a.ret());

    BC8_EMIT(a.label("emit_run"));
    BC8_EMIT(a.push(1));
    BC8_EMIT(a.load_dir(0, RUN_LENGTH));
    BC8_EMIT(a.dec(0));
    BC8_EMIT(a.ldi(1, 0x80));
    BC8_EMIT(a.alu(isa::AluOp8::OR, 0, 1));
    BC8_EMIT(a.call_label("candidate_put"));
    BC8_EMIT(a.load_dir(0, RUN_VALUE));
    BC8_EMIT(a.call_label("candidate_put"));
    BC8_EMIT(a.pop(1));
    BC8_EMIT(a.ret());

    BC8_EMIT(a.label("candidate_put"));
    BC8_EMIT(a.push(1));
    BC8_EMIT(a.store_ind(0, 1));
    BC8_EMIT(a.inc_ar(1));
    BC8_EMIT(a.inc(3));
    BC8_EMIT(a.jnz_label("candidate_put_done"));
    BC8_EMIT(a.load_dir(1, OUTPUT_HIGH));
    BC8_EMIT(a.inc(1));
    BC8_EMIT(a.store_dir(1, OUTPUT_HIGH));
    BC8_EMIT(a.label("candidate_put_done"));
    BC8_EMIT(a.pop(1));
    BC8_EMIT(a.ret());

    BC8_EMIT(a.label("get_byte"));
    BC8_EMIT(a.push(1));
    BC8_EMIT(a.push(2));
    BC8_EMIT(a.label("get_byte_wait"));
    BC8_EMIT(a.in_port(1, PORT_STATUS));
    BC8_EMIT(a.ldi(2, 0x01));
    BC8_EMIT(a.alu(isa::AluOp8::AND, 2, 1));
    BC8_EMIT(a.jnz_label("get_byte_ready"));
    BC8_EMIT(a.ldi(2, 0x04));
    BC8_EMIT(a.alu(isa::AluOp8::AND, 2, 1));
    BC8_EMIT(a.jnz_label("input_error"));
    BC8_EMIT(a.ldi(2, 0x08));
    BC8_EMIT(a.alu(isa::AluOp8::AND, 2, 1));
    BC8_EMIT(a.jnz_label("input_error"));
    BC8_EMIT(a.jmp_label("get_byte_wait"));
    BC8_EMIT(a.label("get_byte_ready"));
    BC8_EMIT(a.in_port(0, PORT_RX));
    BC8_EMIT(a.pop(2));
    BC8_EMIT(a.pop(1));
    BC8_EMIT(a.ret());

    BC8_EMIT(a.label("put_byte"));
    BC8_EMIT(a.push(1));
    BC8_EMIT(a.push(2));
    BC8_EMIT(a.label("put_byte_wait"));
    BC8_EMIT(a.in_port(1, PORT_STATUS));
    BC8_EMIT(a.ldi(2, 0x02));
    BC8_EMIT(a.alu(isa::AluOp8::AND, 2, 1));
    BC8_EMIT(a.jnz_label("put_byte_ready"));
    BC8_EMIT(a.jmp_label("put_byte_wait"));
    BC8_EMIT(a.label("put_byte_ready"));
    BC8_EMIT(a.out_port(PORT_TX, 0));
    BC8_EMIT(a.pop(2));
    BC8_EMIT(a.pop(1));
    BC8_EMIT(a.ret());

    BC8_EMIT(a.label("wait_input_end"));
    BC8_EMIT(a.push(1));
    BC8_EMIT(a.push(2));
    BC8_EMIT(a.label("wait_input_end_loop"));
    BC8_EMIT(a.in_port(1, PORT_STATUS));
    BC8_EMIT(a.ldi(2, 0x01));
    BC8_EMIT(a.alu(isa::AluOp8::AND, 2, 1));
    BC8_EMIT(a.jnz_label("input_error"));
    BC8_EMIT(a.ldi(2, 0x04));
    BC8_EMIT(a.alu(isa::AluOp8::AND, 2, 1));
    BC8_EMIT(a.jnz_label("input_end_ready"));
    BC8_EMIT(a.ldi(2, 0x08));
    BC8_EMIT(a.alu(isa::AluOp8::AND, 2, 1));
    BC8_EMIT(a.jnz_label("input_error"));
    BC8_EMIT(a.jmp_label("wait_input_end_loop"));
    BC8_EMIT(a.label("input_end_ready"));
    BC8_EMIT(a.pop(2));
    BC8_EMIT(a.pop(1));
    BC8_EMIT(a.ret());

    BC8_EMIT(a.finalize());
    image = a.image();
    error.clear();
#undef BC8_PUT_IMM
#undef BC8_EMIT
    return true;
}

} // namespace firmware
} // namespace bc8

#endif // BYTECOMPRESS8_COMPRESS_PROGRAM_H
