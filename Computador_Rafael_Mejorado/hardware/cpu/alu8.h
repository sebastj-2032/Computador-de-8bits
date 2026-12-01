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
    sc_in<dato_t>   operando_a;
    sc_in<dato_t>   operando_b;
    sc_in<op_alu_t> op_alu;

    // Salidas
    sc_out<dato_t> resultado;
    sc_out<bool>   bandera_z;
    sc_out<bool>   bandera_c;
    sc_out<bool>   bandera_n;

    // Sumador estructural de 8 bits (8 FullAdders en cascada) conectado a la ruta aritmetica
    SumadorAcarreoOndulado8 sumador_ondulado;
    sc_signal<dato_t> entrada_b_sumador;
    sc_signal<bool>   acarreo_entrada_sumador;
    sc_signal<dato_t> suma_sumador;
    sc_signal<bool>   acarreo_salida_sumador;

    // Evaluacion aritmetica mediante el sumador/restador validado de la Fase 2.
    // is_sub = false: A + B; is_sub = true: A - B.
    // out_c hereda la convencion de Adder8: acarreo en suma, prestamo en resta.
    static inline void evaluar_aritmetica(dato_t valor_a, dato_t valor_b, bool es_resta,
                                      dato_t& resultado, bool& salida_c) {
        bool cero = false;
        bool negativo = false;
        bool desbordamiento = false;
        dato_t acarreos = 0;
        Sumador8::evaluar_logica(valor_a, valor_b, false, es_resta,
                               resultado, salida_c, cero, negativo, desbordamiento, acarreos);
    }

    // Evaluacion pura de la ALU, sin puertos SystemC.
    static inline void evaluar_logica(dato_t valor_a, dato_t valor_b, op_alu_t op,
                                      dato_t& resultado, bool& salida_z,
                                      bool& salida_c, bool& salida_n) {
        uint8_t a = (uint8_t)valor_a;
        uint8_t b = (uint8_t)valor_b;
        uint8_t r = 0;
        bool c = false;

        switch ((uint8_t)op) {
            case ALU_ADD:
                evaluar_aritmetica(valor_a, valor_b, false, resultado, c);
                r = (uint8_t)resultado;
                break;
            case ALU_SUB:
                evaluar_aritmetica(valor_a, valor_b, true, resultado, c);
                r = (uint8_t)resultado;
                break;
            case ALU_INC:
                evaluar_aritmetica(valor_a, dato_t(1), false, resultado, c);
                r = (uint8_t)resultado;
                break;
            case ALU_DEC:
                evaluar_aritmetica(valor_a, dato_t(1), true, resultado, c);
                r = (uint8_t)resultado;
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
                evaluar_aritmetica(valor_a, valor_b, true, resultado, c);
                r = (uint8_t)resultado;
                break;
            default:
                // Codigos reservados: comportamiento NOP determinista.
                r = 0;
                c = false;
                break;
        }

        resultado = dato_t(r);
        salida_z = (r == 0);
        salida_c = c;
        salida_n = ((r >> 7) & 0x01) != 0;
    }

    // Prepara el operando B y el acarreo de entrada para el sumador estructural:
    //   ADD: A + B + 0
    //   SUB/CMP: A + (~B) + 1  (complemento a dos)
    //   INC: A + 1 + 0
    //   DEC: A + (~1) + 1
    void preparar_sumador() {
        switch ((uint8_t)op_alu.read()) {
            case ALU_ADD:
                entrada_b_sumador.write(operando_b.read());
                acarreo_entrada_sumador.write(false);
                break;
            case ALU_SUB:
            case ALU_CMP:
                entrada_b_sumador.write(dato_t((uint8_t)(~(uint8_t)operando_b.read())));
                acarreo_entrada_sumador.write(true);
                break;
            case ALU_INC:
                entrada_b_sumador.write(dato_t(1));
                acarreo_entrada_sumador.write(false);
                break;
            case ALU_DEC:
                entrada_b_sumador.write(dato_t((uint8_t)(~uint8_t(1))));
                acarreo_entrada_sumador.write(true);
                break;
            default:
                entrada_b_sumador.write(dato_t(0));
                acarreo_entrada_sumador.write(false);
                break;
        }
    }

    // Proceso combinacional principal de la ALU (usa RippleCarryAdder8 en aritmetica).
    void calcular() {
        uint8_t a = (uint8_t)operando_a.read();
        uint8_t b = (uint8_t)operando_b.read();
        uint8_t r = 0;
        bool c = false;

        switch ((uint8_t)op_alu.read()) {
            case ALU_ADD:
            case ALU_INC:
                r = (uint8_t)suma_sumador.read();
                c = acarreo_salida_sumador.read();
                break;
            case ALU_SUB:
            case ALU_DEC:
            case ALU_CMP:
                r = (uint8_t)suma_sumador.read();
                c = !acarreo_salida_sumador.read(); // convencion de ByteCompress-8: C = borrow en resta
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

        resultado.write(dato_t(r));
        bandera_z.write(r == 0);
        bandera_c.write(c);
        bandera_n.write(((r >> 7) & 0x01) != 0);
    }

    SC_CTOR(Alu8) : sumador_ondulado("rca") {
        sumador_ondulado.a(operando_a);
        sumador_ondulado.b(entrada_b_sumador);
        sumador_ondulado.cin(acarreo_entrada_sumador);
        sumador_ondulado.suma(suma_sumador);
        sumador_ondulado.cout(acarreo_salida_sumador);

        SC_METHOD(preparar_sumador);
        sensitive << operando_b << op_alu;

        SC_METHOD(calcular);
        sensitive << operando_a << operando_b << op_alu << suma_sumador << acarreo_salida_sumador;
    }
};

} // namespace bc8

#endif // BYTECOMPRESS8_ALU8_H
