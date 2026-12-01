#ifndef BYTECOMPRESS8_DECOMPRESS_PROGRAM_H
#define BYTECOMPRESS8_DECOMPRESS_PROGRAM_H

#include <string>
#include <vector>
#include "hardware/cpu/assembler.h"

namespace bc8 {
namespace firmware {

inline bool ensamblar_descompresor(std::vector<uint8_t>& imagen,
                                  std::string& error) {
    isa::Ensamblador a;
#define BC8_DECOMP_EMIT(expresion) \
    do { if (!(expresion)) { error = a.error(); return false; } } while (false)
#define BC8_DECOMP_CHECK_IMM(valor) \
    do { \
        BC8_DECOMP_EMIT(a.ldi(1, (valor))); \
        BC8_DECOMP_EMIT(a.operacion_alu(isa::OperacionAlu8::CMP, 0, 1)); \
        BC8_DECOMP_EMIT(a.jnz_etiqueta("input_error")); \
    } while (false)

    constexpr uint16_t TAMANO_0 = 0x110;
    constexpr uint16_t TAMANO_1 = 0x111;
    constexpr uint16_t TAMANO_2 = 0x112;
    constexpr uint16_t TAMANO_3 = 0x113;
    constexpr uint16_t MODO = 0x114;
    constexpr uint16_t BLOQUE_RESTANTE = 0x115;
    constexpr uint16_t ALMACENADO_RESTANTE = 0x116;
    constexpr uint16_t TOKEN_RESTANTE = 0x117;
    constexpr uint16_t VALOR_SECUENCIA = 0x118;
    constexpr uint16_t BLOQUE_ORIGINAL = 0x119;
    constexpr uint16_t CONTROL_TOKEN = 0x11A;
    constexpr uint8_t PUERTO_RX = 0x00;
    constexpr uint8_t PUERTO_TX = 0x01;
    constexpr uint8_t PUERTO_ESTADO = 0x02;

    BC8_DECOMP_EMIT(a.call_etiqueta("get_byte"));
    BC8_DECOMP_CHECK_IMM(0x42);
    BC8_DECOMP_EMIT(a.call_etiqueta("get_byte"));
    BC8_DECOMP_CHECK_IMM(0x43);
    BC8_DECOMP_EMIT(a.call_etiqueta("get_byte"));
    BC8_DECOMP_CHECK_IMM(0x38);
    BC8_DECOMP_EMIT(a.call_etiqueta("get_byte"));
    BC8_DECOMP_CHECK_IMM(0x01);
    BC8_DECOMP_EMIT(a.call_etiqueta("get_byte"));
    BC8_DECOMP_CHECK_IMM(0x01);
    BC8_DECOMP_EMIT(a.call_etiqueta("get_byte"));
    BC8_DECOMP_CHECK_IMM(0x00);
    BC8_DECOMP_EMIT(a.call_etiqueta("get_byte"));
    BC8_DECOMP_CHECK_IMM(0x80);
    BC8_DECOMP_EMIT(a.call_etiqueta("get_byte"));
    BC8_DECOMP_EMIT(a.store_dir(0, TAMANO_0));
    BC8_DECOMP_EMIT(a.call_etiqueta("get_byte"));
    BC8_DECOMP_EMIT(a.store_dir(0, TAMANO_1));
    BC8_DECOMP_EMIT(a.call_etiqueta("get_byte"));
    BC8_DECOMP_EMIT(a.store_dir(0, TAMANO_2));
    BC8_DECOMP_EMIT(a.call_etiqueta("get_byte"));
    BC8_DECOMP_EMIT(a.store_dir(0, TAMANO_3));

    BC8_DECOMP_EMIT(a.etiqueta("block_header"));
    BC8_DECOMP_EMIT(a.load_dir(0, TAMANO_0));
    BC8_DECOMP_EMIT(a.load_dir(1, TAMANO_1));
    BC8_DECOMP_EMIT(a.operacion_alu(isa::OperacionAlu8::OR, 0, 1));
    BC8_DECOMP_EMIT(a.load_dir(1, TAMANO_2));
    BC8_DECOMP_EMIT(a.operacion_alu(isa::OperacionAlu8::OR, 0, 1));
    BC8_DECOMP_EMIT(a.load_dir(1, TAMANO_3));
    BC8_DECOMP_EMIT(a.operacion_alu(isa::OperacionAlu8::OR, 0, 1));
    BC8_DECOMP_EMIT(a.jz_etiqueta("check_end_of_input"));

    BC8_DECOMP_EMIT(a.call_etiqueta("get_byte"));
    BC8_DECOMP_EMIT(a.store_dir(0, MODO));
    BC8_DECOMP_EMIT(a.operacion_alu(isa::OperacionAlu8::OR, 0, 0));
    BC8_DECOMP_EMIT(a.jz_etiqueta("mode_raw"));
    BC8_DECOMP_EMIT(a.ldi(1, 0x01));
    BC8_DECOMP_EMIT(a.operacion_alu(isa::OperacionAlu8::CMP, 0, 1));
    BC8_DECOMP_EMIT(a.jnz_etiqueta("input_error"));
    BC8_DECOMP_EMIT(a.jmp_etiqueta("mode_valid"));
    BC8_DECOMP_EMIT(a.etiqueta("mode_raw"));
    BC8_DECOMP_EMIT(a.etiqueta("mode_valid"));

    BC8_DECOMP_EMIT(a.call_etiqueta("get_byte"));
    BC8_DECOMP_EMIT(a.store_dir(0, BLOQUE_RESTANTE));
    BC8_DECOMP_EMIT(a.store_dir(0, BLOQUE_ORIGINAL));
    BC8_DECOMP_EMIT(a.operacion_alu(isa::OperacionAlu8::OR, 0, 0));
    BC8_DECOMP_EMIT(a.jz_etiqueta("input_error"));
    BC8_DECOMP_EMIT(a.ldi(1, 0x80));
    BC8_DECOMP_EMIT(a.operacion_alu(isa::OperacionAlu8::CMP, 0, 1));
    BC8_DECOMP_EMIT(a.jz_etiqueta("block_length_valid"));
    BC8_DECOMP_EMIT(a.jc_etiqueta("block_length_valid"));
    BC8_DECOMP_EMIT(a.jmp_etiqueta("input_error"));
    BC8_DECOMP_EMIT(a.etiqueta("block_length_valid"));

    BC8_DECOMP_EMIT(a.call_etiqueta("get_byte"));
    BC8_DECOMP_EMIT(a.operacion_alu(isa::OperacionAlu8::OR, 0, 0));
    BC8_DECOMP_EMIT(a.jnz_etiqueta("input_error"));
    BC8_DECOMP_EMIT(a.call_etiqueta("get_byte"));
    BC8_DECOMP_EMIT(a.store_dir(0, ALMACENADO_RESTANTE));

    BC8_DECOMP_EMIT(a.load_dir(0, TAMANO_1));
    BC8_DECOMP_EMIT(a.load_dir(1, TAMANO_2));
    BC8_DECOMP_EMIT(a.operacion_alu(isa::OperacionAlu8::OR, 0, 1));
    BC8_DECOMP_EMIT(a.load_dir(1, TAMANO_3));
    BC8_DECOMP_EMIT(a.operacion_alu(isa::OperacionAlu8::OR, 0, 1));
    BC8_DECOMP_EMIT(a.jnz_etiqueta("block_fits_total"));
    BC8_DECOMP_EMIT(a.load_dir(0, TAMANO_0));
    BC8_DECOMP_EMIT(a.load_dir(1, BLOQUE_RESTANTE));
    BC8_DECOMP_EMIT(a.operacion_alu(isa::OperacionAlu8::CMP, 0, 1));
    BC8_DECOMP_EMIT(a.jc_etiqueta("input_error"));
    BC8_DECOMP_EMIT(a.etiqueta("block_fits_total"));

    BC8_DECOMP_EMIT(a.load_dir(0, MODO));
    BC8_DECOMP_EMIT(a.operacion_alu(isa::OperacionAlu8::OR, 0, 0));
    BC8_DECOMP_EMIT(a.jz_etiqueta("raw_block"));

    BC8_DECOMP_EMIT(a.load_dir(0, ALMACENADO_RESTANTE));
    BC8_DECOMP_EMIT(a.load_dir(1, BLOQUE_RESTANTE));
    BC8_DECOMP_EMIT(a.operacion_alu(isa::OperacionAlu8::CMP, 0, 1));
    BC8_DECOMP_EMIT(a.jnc_etiqueta("input_error"));
    BC8_DECOMP_EMIT(a.jmp_etiqueta("rle_token"));

    BC8_DECOMP_EMIT(a.etiqueta("raw_block"));
    BC8_DECOMP_EMIT(a.load_dir(0, ALMACENADO_RESTANTE));
    BC8_DECOMP_EMIT(a.load_dir(1, BLOQUE_RESTANTE));
    BC8_DECOMP_EMIT(a.operacion_alu(isa::OperacionAlu8::CMP, 0, 1));
    BC8_DECOMP_EMIT(a.jnz_etiqueta("input_error"));
    BC8_DECOMP_EMIT(a.load_dir(2, BLOQUE_RESTANTE));
    BC8_DECOMP_EMIT(a.etiqueta("raw_copy"));
    BC8_DECOMP_EMIT(a.operacion_alu(isa::OperacionAlu8::OR, 2, 2));
    BC8_DECOMP_EMIT(a.jz_etiqueta("block_complete"));
    BC8_DECOMP_EMIT(a.call_etiqueta("get_byte"));
    BC8_DECOMP_EMIT(a.call_etiqueta("put_byte"));
    BC8_DECOMP_EMIT(a.dec(2));
    BC8_DECOMP_EMIT(a.jmp_etiqueta("raw_copy"));

    BC8_DECOMP_EMIT(a.etiqueta("rle_token"));
    BC8_DECOMP_EMIT(a.load_dir(0, ALMACENADO_RESTANTE));
    BC8_DECOMP_EMIT(a.operacion_alu(isa::OperacionAlu8::OR, 0, 0));
    BC8_DECOMP_EMIT(a.jz_etiqueta("rle_block_end"));
    BC8_DECOMP_EMIT(a.load_dir(0, BLOQUE_RESTANTE));
    BC8_DECOMP_EMIT(a.operacion_alu(isa::OperacionAlu8::OR, 0, 0));
    BC8_DECOMP_EMIT(a.jz_etiqueta("input_error"));

    BC8_DECOMP_EMIT(a.call_etiqueta("get_byte"));
    BC8_DECOMP_EMIT(a.store_dir(0, CONTROL_TOKEN));
    BC8_DECOMP_EMIT(a.load_dir(1, ALMACENADO_RESTANTE));
    BC8_DECOMP_EMIT(a.dec(1));
    BC8_DECOMP_EMIT(a.store_dir(1, ALMACENADO_RESTANTE));
    BC8_DECOMP_EMIT(a.load_dir(0, CONTROL_TOKEN));
    BC8_DECOMP_EMIT(a.ldi(1, 0x7F));
    BC8_DECOMP_EMIT(a.operacion_alu(isa::OperacionAlu8::AND, 0, 1));
    BC8_DECOMP_EMIT(a.inc(0));
    BC8_DECOMP_EMIT(a.store_dir(0, TOKEN_RESTANTE));
    BC8_DECOMP_EMIT(a.load_dir(1, BLOQUE_RESTANTE));
    BC8_DECOMP_EMIT(a.operacion_alu(isa::OperacionAlu8::CMP, 1, 0));
    BC8_DECOMP_EMIT(a.jc_etiqueta("input_error"));
    BC8_DECOMP_EMIT(a.load_dir(0, CONTROL_TOKEN));
    BC8_DECOMP_EMIT(a.ldi(1, 0x80));
    BC8_DECOMP_EMIT(a.operacion_alu(isa::OperacionAlu8::AND, 0, 1));
    BC8_DECOMP_EMIT(a.jz_etiqueta("literal_token"));
    BC8_DECOMP_EMIT(a.load_dir(0, TOKEN_RESTANTE));
    BC8_DECOMP_EMIT(a.ldi(1, 3));
    BC8_DECOMP_EMIT(a.operacion_alu(isa::OperacionAlu8::CMP, 0, 1));
    BC8_DECOMP_EMIT(a.jc_etiqueta("input_error"));
    BC8_DECOMP_EMIT(a.load_dir(1, ALMACENADO_RESTANTE));
    BC8_DECOMP_EMIT(a.operacion_alu(isa::OperacionAlu8::OR, 1, 1));
    BC8_DECOMP_EMIT(a.jz_etiqueta("input_error"));
    BC8_DECOMP_EMIT(a.call_etiqueta("get_byte"));
    BC8_DECOMP_EMIT(a.load_dir(1, ALMACENADO_RESTANTE));
    BC8_DECOMP_EMIT(a.dec(1));
    BC8_DECOMP_EMIT(a.store_dir(1, ALMACENADO_RESTANTE));
    BC8_DECOMP_EMIT(a.store_dir(0, VALOR_SECUENCIA));
    BC8_DECOMP_EMIT(a.jmp_etiqueta("run_output"));

    BC8_DECOMP_EMIT(a.etiqueta("literal_token"));
    BC8_DECOMP_EMIT(a.load_dir(0, TOKEN_RESTANTE));
    BC8_DECOMP_EMIT(a.store_dir(0, TOKEN_RESTANTE));
    BC8_DECOMP_EMIT(a.etiqueta("literal_output"));
    BC8_DECOMP_EMIT(a.load_dir(0, TOKEN_RESTANTE));
    BC8_DECOMP_EMIT(a.operacion_alu(isa::OperacionAlu8::OR, 0, 0));
    BC8_DECOMP_EMIT(a.jz_etiqueta("rle_token"));
    BC8_DECOMP_EMIT(a.load_dir(1, ALMACENADO_RESTANTE));
    BC8_DECOMP_EMIT(a.operacion_alu(isa::OperacionAlu8::OR, 1, 1));
    BC8_DECOMP_EMIT(a.jz_etiqueta("input_error"));
    BC8_DECOMP_EMIT(a.call_etiqueta("get_byte"));
    BC8_DECOMP_EMIT(a.push(2));
    BC8_DECOMP_EMIT(a.call_etiqueta("put_byte"));
    BC8_DECOMP_EMIT(a.pop(2));
    BC8_DECOMP_EMIT(a.load_dir(1, ALMACENADO_RESTANTE));
    BC8_DECOMP_EMIT(a.dec(1));
    BC8_DECOMP_EMIT(a.store_dir(1, ALMACENADO_RESTANTE));
    BC8_DECOMP_EMIT(a.load_dir(1, BLOQUE_RESTANTE));
    BC8_DECOMP_EMIT(a.dec(1));
    BC8_DECOMP_EMIT(a.store_dir(1, BLOQUE_RESTANTE));
    BC8_DECOMP_EMIT(a.load_dir(0, TOKEN_RESTANTE));
    BC8_DECOMP_EMIT(a.dec(0));
    BC8_DECOMP_EMIT(a.store_dir(0, TOKEN_RESTANTE));
    BC8_DECOMP_EMIT(a.jmp_etiqueta("literal_output"));

    BC8_DECOMP_EMIT(a.etiqueta("run_output"));
    BC8_DECOMP_EMIT(a.load_dir(0, TOKEN_RESTANTE));
    BC8_DECOMP_EMIT(a.etiqueta("run_output_loop"));
    BC8_DECOMP_EMIT(a.load_dir(0, VALOR_SECUENCIA));
    BC8_DECOMP_EMIT(a.call_etiqueta("put_byte"));
    BC8_DECOMP_EMIT(a.load_dir(1, BLOQUE_RESTANTE));
    BC8_DECOMP_EMIT(a.dec(1));
    BC8_DECOMP_EMIT(a.store_dir(1, BLOQUE_RESTANTE));
    BC8_DECOMP_EMIT(a.load_dir(1, TOKEN_RESTANTE));
    BC8_DECOMP_EMIT(a.dec(1));
    BC8_DECOMP_EMIT(a.store_dir(1, TOKEN_RESTANTE));
    BC8_DECOMP_EMIT(a.operacion_alu(isa::OperacionAlu8::OR, 1, 1));
    BC8_DECOMP_EMIT(a.jnz_etiqueta("run_output_loop"));
    BC8_DECOMP_EMIT(a.jmp_etiqueta("rle_token"));

    BC8_DECOMP_EMIT(a.etiqueta("rle_block_end"));
    BC8_DECOMP_EMIT(a.load_dir(0, BLOQUE_RESTANTE));
    BC8_DECOMP_EMIT(a.operacion_alu(isa::OperacionAlu8::OR, 0, 0));
    BC8_DECOMP_EMIT(a.jnz_etiqueta("input_error"));
    BC8_DECOMP_EMIT(a.jmp_etiqueta("block_complete"));

    BC8_DECOMP_EMIT(a.etiqueta("block_complete"));
    BC8_DECOMP_EMIT(a.load_dir(0, TAMANO_0));
    BC8_DECOMP_EMIT(a.load_dir(1, BLOQUE_ORIGINAL));
    BC8_DECOMP_EMIT(a.operacion_alu(isa::OperacionAlu8::CMP, 0, 1));
    BC8_DECOMP_EMIT(a.jc_etiqueta("subtract_with_borrow"));
    BC8_DECOMP_EMIT(a.operacion_alu(isa::OperacionAlu8::SUB, 0, 1));
    BC8_DECOMP_EMIT(a.store_dir(0, TAMANO_0));
    BC8_DECOMP_EMIT(a.jmp_etiqueta("block_header"));
    BC8_DECOMP_EMIT(a.etiqueta("subtract_with_borrow"));
    BC8_DECOMP_EMIT(a.operacion_alu(isa::OperacionAlu8::SUB, 0, 1));
    BC8_DECOMP_EMIT(a.store_dir(0, TAMANO_0));
    BC8_DECOMP_EMIT(a.load_dir(0, TAMANO_1));
    BC8_DECOMP_EMIT(a.operacion_alu(isa::OperacionAlu8::OR, 0, 0));
    BC8_DECOMP_EMIT(a.jz_etiqueta("borrow_size_2"));
    BC8_DECOMP_EMIT(a.dec(0));
    BC8_DECOMP_EMIT(a.store_dir(0, TAMANO_1));
    BC8_DECOMP_EMIT(a.jmp_etiqueta("block_header"));
    BC8_DECOMP_EMIT(a.etiqueta("borrow_size_2"));
    BC8_DECOMP_EMIT(a.load_dir(0, TAMANO_2));
    BC8_DECOMP_EMIT(a.operacion_alu(isa::OperacionAlu8::OR, 0, 0));
    BC8_DECOMP_EMIT(a.jnz_etiqueta("decrement_size_2"));
    BC8_DECOMP_EMIT(a.etiqueta("borrow_size_3"));
    BC8_DECOMP_EMIT(a.load_dir(0, TAMANO_3));
    BC8_DECOMP_EMIT(a.dec(0));
    BC8_DECOMP_EMIT(a.store_dir(0, TAMANO_3));
    BC8_DECOMP_EMIT(a.jmp_etiqueta("block_header"));
    BC8_DECOMP_EMIT(a.etiqueta("decrement_size_2"));
    BC8_DECOMP_EMIT(a.dec(0));
    BC8_DECOMP_EMIT(a.store_dir(0, TAMANO_2));
    BC8_DECOMP_EMIT(a.jmp_etiqueta("block_header"));

    BC8_DECOMP_EMIT(a.etiqueta("check_end_of_input"));
    BC8_DECOMP_EMIT(a.call_etiqueta("wait_input_end"));
    BC8_DECOMP_EMIT(a.ldi(0, 0));
    BC8_DECOMP_EMIT(a.halt());
    BC8_DECOMP_EMIT(a.etiqueta("input_error"));
    BC8_DECOMP_EMIT(a.ldi(0, 1));
    BC8_DECOMP_EMIT(a.halt());

    BC8_DECOMP_EMIT(a.etiqueta("get_byte"));
    BC8_DECOMP_EMIT(a.push(1));
    BC8_DECOMP_EMIT(a.push(2));
    BC8_DECOMP_EMIT(a.etiqueta("get_byte_wait"));
    BC8_DECOMP_EMIT(a.in_port(1, PUERTO_ESTADO));
    BC8_DECOMP_EMIT(a.ldi(2, 0x01));
    BC8_DECOMP_EMIT(a.operacion_alu(isa::OperacionAlu8::AND, 2, 1));
    BC8_DECOMP_EMIT(a.jnz_etiqueta("get_byte_ready"));
    BC8_DECOMP_EMIT(a.ldi(2, 0x04));
    BC8_DECOMP_EMIT(a.operacion_alu(isa::OperacionAlu8::AND, 2, 1));
    BC8_DECOMP_EMIT(a.jnz_etiqueta("input_error"));
    BC8_DECOMP_EMIT(a.ldi(2, 0x08));
    BC8_DECOMP_EMIT(a.operacion_alu(isa::OperacionAlu8::AND, 2, 1));
    BC8_DECOMP_EMIT(a.jnz_etiqueta("input_error"));
    BC8_DECOMP_EMIT(a.jmp_etiqueta("get_byte_wait"));
    BC8_DECOMP_EMIT(a.etiqueta("get_byte_ready"));
    BC8_DECOMP_EMIT(a.in_port(0, PUERTO_RX));
    BC8_DECOMP_EMIT(a.pop(2));
    BC8_DECOMP_EMIT(a.pop(1));
    BC8_DECOMP_EMIT(a.retorno());

    BC8_DECOMP_EMIT(a.etiqueta("put_byte"));
    BC8_DECOMP_EMIT(a.push(1));
    BC8_DECOMP_EMIT(a.push(2));
    BC8_DECOMP_EMIT(a.etiqueta("put_byte_wait"));
    BC8_DECOMP_EMIT(a.in_port(1, PUERTO_ESTADO));
    BC8_DECOMP_EMIT(a.ldi(2, 0x02));
    BC8_DECOMP_EMIT(a.operacion_alu(isa::OperacionAlu8::AND, 2, 1));
    BC8_DECOMP_EMIT(a.jnz_etiqueta("put_byte_ready"));
    BC8_DECOMP_EMIT(a.jmp_etiqueta("put_byte_wait"));
    BC8_DECOMP_EMIT(a.etiqueta("put_byte_ready"));
    BC8_DECOMP_EMIT(a.out_port(PUERTO_TX, 0));
    BC8_DECOMP_EMIT(a.pop(2));
    BC8_DECOMP_EMIT(a.pop(1));
    BC8_DECOMP_EMIT(a.retorno());

    BC8_DECOMP_EMIT(a.etiqueta("wait_input_end"));
    BC8_DECOMP_EMIT(a.push(1));
    BC8_DECOMP_EMIT(a.push(2));
    BC8_DECOMP_EMIT(a.etiqueta("wait_input_end_loop"));
    BC8_DECOMP_EMIT(a.in_port(1, PUERTO_ESTADO));
    BC8_DECOMP_EMIT(a.ldi(2, 0x01));
    BC8_DECOMP_EMIT(a.operacion_alu(isa::OperacionAlu8::AND, 2, 1));
    BC8_DECOMP_EMIT(a.jnz_etiqueta("input_error"));
    BC8_DECOMP_EMIT(a.ldi(2, 0x04));
    BC8_DECOMP_EMIT(a.operacion_alu(isa::OperacionAlu8::AND, 2, 1));
    BC8_DECOMP_EMIT(a.jnz_etiqueta("input_end_ready"));
    BC8_DECOMP_EMIT(a.ldi(2, 0x08));
    BC8_DECOMP_EMIT(a.operacion_alu(isa::OperacionAlu8::AND, 2, 1));
    BC8_DECOMP_EMIT(a.jnz_etiqueta("input_error"));
    BC8_DECOMP_EMIT(a.jmp_etiqueta("wait_input_end_loop"));
    BC8_DECOMP_EMIT(a.etiqueta("input_end_ready"));
    BC8_DECOMP_EMIT(a.pop(2));
    BC8_DECOMP_EMIT(a.pop(1));
    BC8_DECOMP_EMIT(a.retorno());

    BC8_DECOMP_EMIT(a.finalizar());
    imagen = a.imagen();
    error.clear();
#undef BC8_DECOMP_CHECK_IMM
#undef BC8_DECOMP_EMIT
    return true;
}

} // namespace firmware
} // namespace bc8

#endif // BYTECOMPRESS8_DECOMPRESS_PROGRAM_H
