#ifndef BYTECOMPRESS8_ALU8_H
#define BYTECOMPRESS8_ALU8_H

#include <systemc.h>
#include "hardware/common/types.h"
#include "hardware/cpu/adder8.h"
#include "hardware/cpu/ripple_carry_adder8.h"

namespace bc8 {

// ============================================================================
// Modulo Funcional: ALU de 8 bits de ByteCompress-8 (Fase 4)
//
// Operaciones implementadas:
//   Aritmeticas : ADD, SUB, INC, DEC
//   Logicas     : AND, OR, XOR, NOT
//   Comparacion : CMP (calcula A - B y actualiza banderas)
//
// Convenciones de banderas:
//   Z : 1 si el resultado es 0x00; 0 en caso contrario.
//   N : copia del bit 7 del resultado.
//   C :
//     - ADD e INC: acarreo sin signo fuera del bit 7.
//       ADD: 1 si A + B > 0xFF. INC: 1 si A == 0xFF.
//     - SUB, DEC y CMP: prestamo (borrow) sin signo.
//       SUB/CMP: 1 si A < B. DEC: 1 si A == 0x00.
//     - AND, OR, XOR y NOT: siempre 0.
//
// Convencion con/sin signo:
//   - La operacion binaria es identica; solo cambia la interpretacion.
//   - C es una bandera sin signo (acarreo/prestamo).
//   - N es el bit de signo en complemento a dos.
//   - Esta fase no genera V (desbordamiento con signo). Por tanto, el
//     ordenamiento con signo no puede resolverse solo con Z, C y N.
//   - CMP permite comparaciones sin signo: A < B <=> C=1; A == B <=> Z=1;
//     A > B <=> C=0 y Z=0.
//
// Otras convenciones:
//   - INC y DEC ignoran operand_b.
//   - NOT ignora operand_b.
//   - Los codigos de operacion no asignados (0x9-0xF) producen resultado
//     0x00, Z=1, C=0, N=0, de forma determinista.
//   - CMP produce el mismo resultado que SUB; la CPU debe inhibir la
//     escritura del registro destino cuando ejecute CMP.
//
// Implementacion SystemC:
//   - Un unico SC_METHOD(compute), combinacional y sensible a operand_a,
//     operand_b y alu_op.
//   - compute() asigna todas las salidas en cada ejecucion (sin latches).
//   - La aritmetica reutiliza Adder8::evaluate_logic, ya validado.
// ============================================================================
SC_MODULE(Alu8) {
    // Entradas
    sc_in<data_t>   operand_a;
    sc_in<data_t>   operand_b;
    sc_in<alu_op_t> alu_op;

    // Salidas
    sc_out<data_t> result;
    sc_out<bool>   flag_z;
    sc_out<bool>   flag_c;
    sc_out<bool>   flag_n;

    // Sumador estructural de 8 bits (8 FullAdders en cascada) conectado a la ruta aritmetica
    RippleCarryAdder8 rca;
    sc_signal<data_t> rca_b;
    sc_signal<bool>   rca_cin;
    sc_signal<data_t> rca_sum;
    sc_signal<bool>   rca_cout;

    // Evaluacion aritmetica mediante el sumador/restador validado de la Fase 2.
    // is_sub = false: A + B; is_sub = true: A - B.
    // out_c hereda la convencion de Adder8: acarreo en suma, prestamo en resta.
    static inline void evaluate_arith(data_t val_a, data_t val_b, bool is_sub,
                                      data_t& res, bool& out_c) {
        bool zero = false;
        bool negative = false;
        bool overflow = false;
        data_t carries = 0;
        Adder8::evaluate_logic(val_a, val_b, false, is_sub,
                               res, out_c, zero, negative, overflow, carries);
    }

    // Evaluacion pura de la ALU, sin puertos SystemC.
    static inline void evaluate_logic(data_t val_a, data_t val_b, alu_op_t op,
                                      data_t& res, bool& out_z,
                                      bool& out_c, bool& out_n) {
        uint8_t a = (uint8_t)val_a;
        uint8_t b = (uint8_t)val_b;
        uint8_t r = 0;
        bool c = false;

        switch ((uint8_t)op) {
            case ALU_ADD:
                evaluate_arith(val_a, val_b, false, res, c);
                r = (uint8_t)res;
                break;
            case ALU_SUB:
                evaluate_arith(val_a, val_b, true, res, c);
                r = (uint8_t)res;
                break;
            case ALU_INC:
                evaluate_arith(val_a, data_t(1), false, res, c);
                r = (uint8_t)res;
                break;
            case ALU_DEC:
                evaluate_arith(val_a, data_t(1), true, res, c);
                r = (uint8_t)res;
                break;
            case ALU_AND:
                r = (uint8_t)(a & b);
                c = false;
                break;
            case ALU_OR:
                r = (uint8_t)(a | b);
                c = false;
                break;
            case ALU_XOR:
                r = (uint8_t)(a ^ b);
                c = false;
                break;
            case ALU_NOT:
                r = (uint8_t)(~a);
                c = false;
                break;
            case ALU_CMP:
                // Misma operacion que SUB; la CPU descarta el resultado.
                evaluate_arith(val_a, val_b, true, res, c);
                r = (uint8_t)res;
                break;
            default:
                // Codigos reservados: comportamiento NOP determinista.
                r = 0;
                c = false;
                break;
        }

        res = data_t(r);
        out_z = (r == 0);
        out_c = c;
        out_n = ((r >> 7) & 0x01) != 0;
    }

    // Prepara el operando B y el acarreo de entrada para el sumador estructural:
    //   ADD: A + B + 0
    //   SUB/CMP: A + (~B) + 1  (complemento a dos)
    //   INC: A + 1 + 0
    //   DEC: A + (~1) + 1
    void prepare_adder() {
        switch ((uint8_t)alu_op.read()) {
            case ALU_ADD:
                rca_b.write(operand_b.read());
                rca_cin.write(false);
                break;
            case ALU_SUB:
            case ALU_CMP:
                rca_b.write(data_t((uint8_t)(~(uint8_t)operand_b.read())));
                rca_cin.write(true);
                break;
            case ALU_INC:
                rca_b.write(data_t(1));
                rca_cin.write(false);
                break;
            case ALU_DEC:
                rca_b.write(data_t((uint8_t)(~uint8_t(1))));
                rca_cin.write(true);
                break;
            default:
                rca_b.write(data_t(0));
                rca_cin.write(false);
                break;
        }
    }

    // Proceso combinacional principal de la ALU (usa RippleCarryAdder8 en aritmetica).
    void compute() {
        uint8_t a = (uint8_t)operand_a.read();
        uint8_t b = (uint8_t)operand_b.read();
        uint8_t r = 0;
        bool c = false;

        switch ((uint8_t)alu_op.read()) {
            case ALU_ADD:
            case ALU_INC:
                r = (uint8_t)rca_sum.read();
                c = rca_cout.read();
                break;
            case ALU_SUB:
            case ALU_DEC:
            case ALU_CMP:
                r = (uint8_t)rca_sum.read();
                c = !rca_cout.read(); // convencion de ByteCompress-8: C = borrow en resta
                break;
            case ALU_AND:
                r = (uint8_t)(a & b);
                c = false;
                break;
            case ALU_OR:
                r = (uint8_t)(a | b);
                c = false;
                break;
            case ALU_XOR:
                r = (uint8_t)(a ^ b);
                c = false;
                break;
            case ALU_NOT:
                r = (uint8_t)(~a);
                c = false;
                break;
            default:
                r = 0;
                c = false;
                break;
        }

        result.write(data_t(r));
        flag_z.write(r == 0);
        flag_c.write(c);
        flag_n.write(((r >> 7) & 0x01) != 0);
    }

    SC_CTOR(Alu8) : rca("rca") {
        rca.a(operand_a);
        rca.b(rca_b);
        rca.cin(rca_cin);
        rca.sum(rca_sum);
        rca.cout(rca_cout);

        SC_METHOD(prepare_adder);
        sensitive << operand_b << alu_op;

        SC_METHOD(compute);
        sensitive << operand_a << operand_b << alu_op << rca_sum << rca_cout;
    }
};

} // namespace bc8

#endif // BYTECOMPRESS8_ALU8_H
