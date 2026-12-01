#ifndef BYTECOMPRESS8_COMPRESS_PROGRAM_H
#define BYTECOMPRESS8_COMPRESS_PROGRAM_H

#include <string>
#include <vector>
#include "hardware/cpu/assembler.h"

namespace bc8 {
namespace firmware {

inline bool ensamblar_compresor(std::vector<uint8_t>& imagen,
                                std::string& error) {
    isa::Ensamblador a;
#define BC8_EMIT(expresion) do { if (!(expresion)) { error = a.error(); return false; } } while (false)
#define BC8_PUT_IMM(valor) do { BC8_EMIT(a.ldi(0, (valor))); BC8_EMIT(a.call_etiqueta("put_byte")); } while (false)

    constexpr uint16_t TAMANO_0 = 0x102;
    constexpr uint16_t TAMANO_1 = 0x103;
    constexpr uint16_t TAMANO_2 = 0x104;
    constexpr uint16_t TAMANO_3 = 0x105;
    constexpr uint16_t LONGITUD_BLOQUE = 0x106;
    constexpr uint16_t LONGITUD_SECUENCIA = 0x107;
    constexpr uint16_t VALOR_SECUENCIA = 0x108;
    constexpr uint16_t SALIDA_ALTA = 0x109;
    constexpr uint16_t VALOR_LITERAL = 0x10A;
    constexpr uint16_t PUERTO_RX = 0x00;
    constexpr uint16_t PUERTO_TX = 0x01;
    constexpr uint16_t PUERTO_ESTADO = 0x02;

    BC8_EMIT(a.call_etiqueta("get_byte"));
    BC8_EMIT(a.store_dir(0, TAMANO_0));
    BC8_EMIT(a.call_etiqueta("get_byte"));
    BC8_EMIT(a.store_dir(0, TAMANO_1));
    BC8_EMIT(a.call_etiqueta("get_byte"));
    BC8_EMIT(a.store_dir(0, TAMANO_2));
    BC8_EMIT(a.call_etiqueta("get_byte"));
    BC8_EMIT(a.store_dir(0, TAMANO_3));

    BC8_PUT_IMM(0x42);
    BC8_PUT_IMM(0x43);
    BC8_PUT_IMM(0x38);
    BC8_PUT_IMM(0x01);
    BC8_PUT_IMM(0x01);
    BC8_PUT_IMM(0x00);
    BC8_PUT_IMM(0x80);
    BC8_EMIT(a.load_dir(0, TAMANO_0));
    BC8_EMIT(a.call_etiqueta("put_byte"));
    BC8_EMIT(a.load_dir(0, TAMANO_1));
    BC8_EMIT(a.call_etiqueta("put_byte"));
    BC8_EMIT(a.load_dir(0, TAMANO_2));
    BC8_EMIT(a.call_etiqueta("put_byte"));
    BC8_EMIT(a.load_dir(0, TAMANO_3));
    BC8_EMIT(a.call_etiqueta("put_byte"));

    BC8_EMIT(a.etiqueta("read_block_length"));
    BC8_EMIT(a.call_etiqueta("get_byte"));
    BC8_EMIT(a.operacion_alu(isa::OperacionAlu8::OR, 0, 0));
    BC8_EMIT(a.jz_etiqueta("check_declared_size"));
    BC8_EMIT(a.ldi(1, 0x80));
    BC8_EMIT(a.operacion_alu(isa::OperacionAlu8::CMP, 0, 1));
    BC8_EMIT(a.jz_etiqueta("valid_block_length"));
    BC8_EMIT(a.jc_etiqueta("valid_block_length"));
    BC8_EMIT(a.jmp_etiqueta("input_error"));
    BC8_EMIT(a.etiqueta("valid_block_length"));
    BC8_EMIT(a.store_dir(0, LONGITUD_BLOQUE));
    BC8_EMIT(a.load_dir(0, TAMANO_1));
    BC8_EMIT(a.load_dir(1, TAMANO_2));
    BC8_EMIT(a.operacion_alu(isa::OperacionAlu8::OR, 0, 1));
    BC8_EMIT(a.load_dir(1, TAMANO_3));
    BC8_EMIT(a.operacion_alu(isa::OperacionAlu8::OR, 0, 1));
    BC8_EMIT(a.jnz_etiqueta("block_fits_remaining"));
    BC8_EMIT(a.load_dir(0, TAMANO_0));
    BC8_EMIT(a.load_dir(1, LONGITUD_BLOQUE));
    BC8_EMIT(a.operacion_alu(isa::OperacionAlu8::CMP, 0, 1));
    BC8_EMIT(a.jc_etiqueta("input_error"));
    BC8_EMIT(a.etiqueta("block_fits_remaining"));
    BC8_EMIT(a.load_dir(0, LONGITUD_BLOQUE));
    BC8_EMIT(a.mov(2, 0));
    BC8_EMIT(a.ldi10(0, 0x000));
    BC8_EMIT(a.etiqueta("read_block"));
    BC8_EMIT(a.call_etiqueta("get_byte"));
    BC8_EMIT(a.store_ind(0, 0));
    BC8_EMIT(a.inc_ar(0));
    BC8_EMIT(a.dec(2));
    BC8_EMIT(a.jnz_etiqueta("read_block"));

    BC8_EMIT(a.load_dir(2, LONGITUD_BLOQUE));
    BC8_EMIT(a.ldi10(0, 0x000));
    BC8_EMIT(a.ldi10(1, 0x200));
    BC8_EMIT(a.ldi(3, 0));
    BC8_EMIT(a.ldi(1, 0));
    BC8_EMIT(a.store_dir(1, SALIDA_ALTA));
    BC8_EMIT(a.load_ind(0, 0));
    BC8_EMIT(a.inc_ar(0));
    BC8_EMIT(a.dec(2));
    BC8_EMIT(a.jmp_etiqueta("pending_one"));

    BC8_EMIT(a.etiqueta("pending_one"));
    BC8_EMIT(a.operacion_alu(isa::OperacionAlu8::OR, 2, 2));
    BC8_EMIT(a.jz_etiqueta("flush_one"));
    BC8_EMIT(a.load_ind(1, 0));
    BC8_EMIT(a.inc_ar(0));
    BC8_EMIT(a.dec(2));
    BC8_EMIT(a.operacion_alu(isa::OperacionAlu8::CMP, 0, 1));
    BC8_EMIT(a.jz_etiqueta("pending_two"));
    BC8_EMIT(a.call_etiqueta("flush_literal"));
    BC8_EMIT(a.mov(0, 1));
    BC8_EMIT(a.jmp_etiqueta("pending_one"));

    BC8_EMIT(a.etiqueta("pending_two"));
    BC8_EMIT(a.operacion_alu(isa::OperacionAlu8::OR, 2, 2));
    BC8_EMIT(a.jz_etiqueta("flush_two"));
    BC8_EMIT(a.load_ind(1, 0));
    BC8_EMIT(a.inc_ar(0));
    BC8_EMIT(a.dec(2));
    BC8_EMIT(a.operacion_alu(isa::OperacionAlu8::CMP, 0, 1));
    BC8_EMIT(a.jz_etiqueta("start_run"));
    BC8_EMIT(a.call_etiqueta("flush_literal"));
    BC8_EMIT(a.call_etiqueta("flush_literal"));
    BC8_EMIT(a.mov(0, 1));
    BC8_EMIT(a.jmp_etiqueta("pending_one"));

    BC8_EMIT(a.etiqueta("start_run"));
    BC8_EMIT(a.store_dir(0, VALOR_SECUENCIA));
    BC8_EMIT(a.ldi(1, 3));
    BC8_EMIT(a.store_dir(1, LONGITUD_SECUENCIA));
    BC8_EMIT(a.jmp_etiqueta("run_state"));

    BC8_EMIT(a.etiqueta("run_state"));
    BC8_EMIT(a.operacion_alu(isa::OperacionAlu8::OR, 2, 2));
    BC8_EMIT(a.jz_etiqueta("flush_run"));
    BC8_EMIT(a.load_ind(1, 0));
    BC8_EMIT(a.inc_ar(0));
    BC8_EMIT(a.dec(2));
    BC8_EMIT(a.operacion_alu(isa::OperacionAlu8::CMP, 0, 1));
    BC8_EMIT(a.jz_etiqueta("extend_run"));
    BC8_EMIT(a.call_etiqueta("emit_run"));
    BC8_EMIT(a.mov(0, 1));
    BC8_EMIT(a.jmp_etiqueta("pending_one"));

    BC8_EMIT(a.etiqueta("extend_run"));
    BC8_EMIT(a.load_dir(1, LONGITUD_SECUENCIA));
    BC8_EMIT(a.inc(1));
    BC8_EMIT(a.store_dir(1, LONGITUD_SECUENCIA));
    BC8_EMIT(a.jmp_etiqueta("run_state"));

    BC8_EMIT(a.etiqueta("flush_one"));
    BC8_EMIT(a.call_etiqueta("flush_literal"));
    BC8_EMIT(a.jmp_etiqueta("block_ready"));
    BC8_EMIT(a.etiqueta("flush_two"));
    BC8_EMIT(a.call_etiqueta("flush_literal"));
    BC8_EMIT(a.call_etiqueta("flush_literal"));
    BC8_EMIT(a.jmp_etiqueta("block_ready"));
    BC8_EMIT(a.etiqueta("flush_run"));
    BC8_EMIT(a.call_etiqueta("emit_run"));
    BC8_EMIT(a.etiqueta("block_ready"));
    BC8_EMIT(a.load_dir(1, SALIDA_ALTA));
    BC8_EMIT(a.operacion_alu(isa::OperacionAlu8::OR, 1, 1));
    BC8_EMIT(a.jnz_etiqueta("write_raw"));
    BC8_EMIT(a.load_dir(1, LONGITUD_BLOQUE));
    BC8_EMIT(a.operacion_alu(isa::OperacionAlu8::CMP, 3, 1));
    BC8_EMIT(a.jc_etiqueta("write_rle"));
    BC8_EMIT(a.jmp_etiqueta("write_raw"));

    BC8_EMIT(a.etiqueta("write_rle"));
    BC8_PUT_IMM(0x01);
    BC8_EMIT(a.load_dir(0, LONGITUD_BLOQUE));
    BC8_EMIT(a.call_etiqueta("put_byte"));
    BC8_PUT_IMM(0x00);
    BC8_EMIT(a.mov(0, 3));
    BC8_EMIT(a.call_etiqueta("put_byte"));
    BC8_EMIT(a.ldi10(0, 0x200));
    BC8_EMIT(a.mov(2, 3));
    BC8_EMIT(a.jmp_etiqueta("send_rle"));

    BC8_EMIT(a.etiqueta("write_raw"));
    BC8_PUT_IMM(0x00);
    BC8_EMIT(a.load_dir(0, LONGITUD_BLOQUE));
    BC8_EMIT(a.call_etiqueta("put_byte"));
    BC8_PUT_IMM(0x00);
    BC8_EMIT(a.load_dir(0, LONGITUD_BLOQUE));
    BC8_EMIT(a.call_etiqueta("put_byte"));
    BC8_EMIT(a.ldi10(0, 0x000));
    BC8_EMIT(a.load_dir(2, LONGITUD_BLOQUE));
    BC8_EMIT(a.jmp_etiqueta("send_raw"));

    BC8_EMIT(a.etiqueta("send_rle"));
    BC8_EMIT(a.operacion_alu(isa::OperacionAlu8::OR, 2, 2));
    BC8_EMIT(a.jz_etiqueta("block_sent"));
    BC8_EMIT(a.load_ind(0, 0));
    BC8_EMIT(a.inc_ar(0));
    BC8_EMIT(a.call_etiqueta("put_byte"));
    BC8_EMIT(a.dec(2));
    BC8_EMIT(a.jmp_etiqueta("send_rle"));

    BC8_EMIT(a.etiqueta("send_raw"));
    BC8_EMIT(a.operacion_alu(isa::OperacionAlu8::OR, 2, 2));
    BC8_EMIT(a.jz_etiqueta("block_sent"));
    BC8_EMIT(a.load_ind(0, 0));
    BC8_EMIT(a.inc_ar(0));
    BC8_EMIT(a.call_etiqueta("put_byte"));
    BC8_EMIT(a.dec(2));
    BC8_EMIT(a.jmp_etiqueta("send_raw"));

    BC8_EMIT(a.etiqueta("block_sent"));
    BC8_EMIT(a.load_dir(0, TAMANO_0));
    BC8_EMIT(a.load_dir(1, LONGITUD_BLOQUE));
    BC8_EMIT(a.operacion_alu(isa::OperacionAlu8::CMP, 0, 1));
    BC8_EMIT(a.jc_etiqueta("subtract_size_borrow"));
    BC8_EMIT(a.operacion_alu(isa::OperacionAlu8::SUB, 0, 1));
    BC8_EMIT(a.store_dir(0, TAMANO_0));
    BC8_EMIT(a.jmp_etiqueta("read_block_length"));
    BC8_EMIT(a.etiqueta("subtract_size_borrow"));
    BC8_EMIT(a.operacion_alu(isa::OperacionAlu8::SUB, 0, 1));
    BC8_EMIT(a.store_dir(0, TAMANO_0));
    BC8_EMIT(a.load_dir(0, TAMANO_1));
    BC8_EMIT(a.operacion_alu(isa::OperacionAlu8::OR, 0, 0));
    BC8_EMIT(a.jz_etiqueta("subtract_size_2"));
    BC8_EMIT(a.dec(0));
    BC8_EMIT(a.store_dir(0, TAMANO_1));
    BC8_EMIT(a.jmp_etiqueta("read_block_length"));
    BC8_EMIT(a.etiqueta("subtract_size_2"));
    BC8_EMIT(a.load_dir(0, TAMANO_2));
    BC8_EMIT(a.operacion_alu(isa::OperacionAlu8::OR, 0, 0));
    BC8_EMIT(a.jz_etiqueta("subtract_size_3"));
    BC8_EMIT(a.dec(0));
    BC8_EMIT(a.store_dir(0, TAMANO_2));
    BC8_EMIT(a.jmp_etiqueta("read_block_length"));
    BC8_EMIT(a.etiqueta("subtract_size_3"));
    BC8_EMIT(a.load_dir(0, TAMANO_3));
    BC8_EMIT(a.dec(0));
    BC8_EMIT(a.store_dir(0, TAMANO_3));
    BC8_EMIT(a.jmp_etiqueta("read_block_length"));

    BC8_EMIT(a.etiqueta("check_declared_size"));
    BC8_EMIT(a.load_dir(0, TAMANO_0));
    BC8_EMIT(a.load_dir(1, TAMANO_1));
    BC8_EMIT(a.operacion_alu(isa::OperacionAlu8::OR, 0, 1));
    BC8_EMIT(a.load_dir(1, TAMANO_2));
    BC8_EMIT(a.operacion_alu(isa::OperacionAlu8::OR, 0, 1));
    BC8_EMIT(a.load_dir(1, TAMANO_3));
    BC8_EMIT(a.operacion_alu(isa::OperacionAlu8::OR, 0, 1));
    BC8_EMIT(a.jnz_etiqueta("input_error"));
    BC8_EMIT(a.etiqueta("finish"));
    BC8_EMIT(a.call_etiqueta("wait_input_end"));
    BC8_EMIT(a.ldi(0, 0));
    BC8_EMIT(a.halt());
    BC8_EMIT(a.etiqueta("input_error"));
    BC8_EMIT(a.ldi(0, 1));
    BC8_EMIT(a.halt());

    BC8_EMIT(a.etiqueta("flush_literal"));
    BC8_EMIT(a.push(1));
    BC8_EMIT(a.store_dir(0, VALOR_LITERAL));
    BC8_EMIT(a.ldi(0, 0));
    BC8_EMIT(a.call_etiqueta("candidate_put"));
    BC8_EMIT(a.load_dir(0, VALOR_LITERAL));
    BC8_EMIT(a.call_etiqueta("candidate_put"));
    BC8_EMIT(a.pop(1));
    BC8_EMIT(a.retorno());

    BC8_EMIT(a.etiqueta("emit_run"));
    BC8_EMIT(a.push(1));
    BC8_EMIT(a.load_dir(0, LONGITUD_SECUENCIA));
    BC8_EMIT(a.dec(0));
    BC8_EMIT(a.ldi(1, 0x80));
    BC8_EMIT(a.operacion_alu(isa::OperacionAlu8::OR, 0, 1));
    BC8_EMIT(a.call_etiqueta("candidate_put"));
    BC8_EMIT(a.load_dir(0, VALOR_SECUENCIA));
    BC8_EMIT(a.call_etiqueta("candidate_put"));
    BC8_EMIT(a.pop(1));
    BC8_EMIT(a.retorno());

    BC8_EMIT(a.etiqueta("candidate_put"));
    BC8_EMIT(a.push(1));
    BC8_EMIT(a.store_ind(0, 1));
    BC8_EMIT(a.inc_ar(1));
    BC8_EMIT(a.inc(3));
    BC8_EMIT(a.jnz_etiqueta("candidate_put_done"));
    BC8_EMIT(a.load_dir(1, SALIDA_ALTA));
    BC8_EMIT(a.inc(1));
    BC8_EMIT(a.store_dir(1, SALIDA_ALTA));
    BC8_EMIT(a.etiqueta("candidate_put_done"));
    BC8_EMIT(a.pop(1));
    BC8_EMIT(a.retorno());

    BC8_EMIT(a.etiqueta("get_byte"));
    BC8_EMIT(a.push(1));
    BC8_EMIT(a.push(2));
    BC8_EMIT(a.etiqueta("get_byte_wait"));
    BC8_EMIT(a.in_port(1, PUERTO_ESTADO));
    BC8_EMIT(a.ldi(2, 0x01));
    BC8_EMIT(a.operacion_alu(isa::OperacionAlu8::AND, 2, 1));
    BC8_EMIT(a.jnz_etiqueta("get_byte_ready"));
    BC8_EMIT(a.ldi(2, 0x04));
    BC8_EMIT(a.operacion_alu(isa::OperacionAlu8::AND, 2, 1));
    BC8_EMIT(a.jnz_etiqueta("input_error"));
    BC8_EMIT(a.ldi(2, 0x08));
    BC8_EMIT(a.operacion_alu(isa::OperacionAlu8::AND, 2, 1));
    BC8_EMIT(a.jnz_etiqueta("input_error"));
    BC8_EMIT(a.jmp_etiqueta("get_byte_wait"));
    BC8_EMIT(a.etiqueta("get_byte_ready"));
    BC8_EMIT(a.in_port(0, PUERTO_RX));
    BC8_EMIT(a.pop(2));
    BC8_EMIT(a.pop(1));
    BC8_EMIT(a.retorno());

    BC8_EMIT(a.etiqueta("put_byte"));
    BC8_EMIT(a.push(1));
    BC8_EMIT(a.push(2));
    BC8_EMIT(a.etiqueta("put_byte_wait"));
    BC8_EMIT(a.in_port(1, PUERTO_ESTADO));
    BC8_EMIT(a.ldi(2, 0x02));
    BC8_EMIT(a.operacion_alu(isa::OperacionAlu8::AND, 2, 1));
    BC8_EMIT(a.jnz_etiqueta("put_byte_ready"));
    BC8_EMIT(a.jmp_etiqueta("put_byte_wait"));
    BC8_EMIT(a.etiqueta("put_byte_ready"));
    BC8_EMIT(a.out_port(PUERTO_TX, 0));
    BC8_EMIT(a.pop(2));
    BC8_EMIT(a.pop(1));
    BC8_EMIT(a.retorno());

    BC8_EMIT(a.etiqueta("wait_input_end"));
    BC8_EMIT(a.push(1));
    BC8_EMIT(a.push(2));
    BC8_EMIT(a.etiqueta("wait_input_end_loop"));
    BC8_EMIT(a.in_port(1, PUERTO_ESTADO));
    BC8_EMIT(a.ldi(2, 0x01));
    BC8_EMIT(a.operacion_alu(isa::OperacionAlu8::AND, 2, 1));
    BC8_EMIT(a.jnz_etiqueta("input_error"));
    BC8_EMIT(a.ldi(2, 0x04));
    BC8_EMIT(a.operacion_alu(isa::OperacionAlu8::AND, 2, 1));
    BC8_EMIT(a.jnz_etiqueta("input_end_ready"));
    BC8_EMIT(a.ldi(2, 0x08));
    BC8_EMIT(a.operacion_alu(isa::OperacionAlu8::AND, 2, 1));
    BC8_EMIT(a.jnz_etiqueta("input_error"));
    BC8_EMIT(a.jmp_etiqueta("wait_input_end_loop"));
    BC8_EMIT(a.etiqueta("input_end_ready"));
    BC8_EMIT(a.pop(2));
    BC8_EMIT(a.pop(1));
    BC8_EMIT(a.retorno());

    BC8_EMIT(a.finalizar());
    imagen = a.imagen();
    error.clear();
#undef BC8_PUT_IMM
#undef BC8_EMIT
    return true;
}

} // namespace firmware
} // namespace bc8

#endif // BYTECOMPRESS8_COMPRESS_PROGRAM_H
