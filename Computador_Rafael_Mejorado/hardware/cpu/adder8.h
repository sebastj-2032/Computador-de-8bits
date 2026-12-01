#ifndef BYTECOMPRESS8_ADDER8_H
#define BYTECOMPRESS8_ADDER8_H

#include <systemc.h>
#include "hardware/common/types.h"
#include "hardware/cpu/full_adder.h"

namespace bc8 {

// ============================================================================
// Modulo Funcional: Sumador/Restador de 8 bits para la ALU de ByteCompress-8
// - Realiza suma binaria (sub = 0): A + B + Cin
// - Realiza resta binaria (sub = 1): A - B - BorrowIn (A + ~B + !Cin)
// - Genera flags aritmeticos completos de la arquitectura: Z, C, N, V
// - Expone la cadena de acarreos internos para inspeccion y depuracion
// ============================================================================
SC_MODULE(Adder8) {
    // Puertos de entrada
    sc_in<data_t> a;    // Operando A (8 bits)
    sc_in<data_t> b;    // Operando B (8 bits)
    sc_in<bool>   cin;  // Acarreo o prestamo entrante
    sc_in<bool>   sub;  // Control de operacion (0: suma, 1: resta)

    // Puertos de salida
    sc_out<data_t> sum;      // Resultado aritmetico de 8 bits
    sc_out<bool>   cout;     // Acarreo saliente / Prestamo (Borrow out)
    sc_out<bool>   zero;     // Bandera Z (1 si sum == 0)
    sc_out<bool>   negative; // Bandera N (1 si bit 7 == 1)
    sc_out<bool>   overflow; // Bandera V (desbordamiento con signo en complemento a 2)

    // Puerto de observabilidad de la propagacion de acarreo
    sc_out<data_t> carries;  // Acarreo saliente de cada etapa de bit [7:0]

    // Proceso combinacional principal
    void compute() {
        data_t val_a = a.read();
        data_t val_b = b.read();
        bool is_sub  = sub.read();
        bool in_cin  = cin.read();

        // En suma: acarreo inicial = cin.
        // En resta: A - B = A + ~B + 1. Si cin representa borrow previo (cin == 1),
        // entonces A - B - 1 = A + ~B + 0. Por ende, c_in_eff = is_sub ? !in_cin : in_cin.
        bool c = is_sub ? !in_cin : in_cin;

        data_t res = 0;
        data_t carry_chain = 0;
        bool c6 = false; // Acarreo entrante al bit 7 (bit de signo)
        bool c7 = false; // Acarreo saliente del bit 7

        for (int i = 0; i < 8; ++i) {
            bool bit_a = (val_a >> i) & 1;
            bool bit_b = (val_b >> i) & 1;
            bool bit_b_eff = is_sub ? !bit_b : bit_b;

            bool s_bit, c_next;
            FullAdder::compute_logic(bit_a, bit_b_eff, c, s_bit, c_next);

            if (s_bit) {
                res |= (1 << i);
            }
            if (c_next) {
                carry_chain |= (1 << i);
            }

            if (i == 6) c6 = c_next;
            if (i == 7) c7 = c_next;

            c = c_next;
        }

        // Escritura a puertos de salida
        sum.write(res);

        // Acarreo sin signo (C):
        // En suma: C = c7 (acarreo saliente normal).
        // En resta: Borrow = !c7 (activo si A < B sin signo).
        cout.write(is_sub ? !c7 : c7);

        // Bandera Zero (Z): Activa si todos los bits son cero
        zero.write(res == 0);

        // Bandera Negative (N): Refleja el bit más significativo (bit 7)
        negative.write((res >> 7) & 1);

        // Bandera Overflow (V): Desbordamiento en complemento a 2 (c6 ^ c7)
        overflow.write(c6 ^ c7);

        // Registro de la cadena de acarreo para verificacion
        carries.write(carry_chain);
    }

    // Metodo estatico para evaluacion pura sin puertos SystemC
    static inline void evaluate_logic(
        data_t val_a, data_t val_b, bool in_cin, bool is_sub,
        data_t& res, bool& out_cout, bool& out_z, bool& out_n, bool& out_v, data_t& out_carries
    ) {
        bool c = is_sub ? !in_cin : in_cin;
        res = 0;
        out_carries = 0;
        bool c6 = false;
        bool c7 = false;

        for (int i = 0; i < 8; ++i) {
            bool bit_a = (val_a >> i) & 1;
            bool bit_b = (val_b >> i) & 1;
            bool bit_b_eff = is_sub ? !bit_b : bit_b;

            bool s_bit, c_next;
            FullAdder::compute_logic(bit_a, bit_b_eff, c, s_bit, c_next);

            if (s_bit) res |= (1 << i);
            if (c_next) out_carries |= (1 << i);

            if (i == 6) c6 = c_next;
            if (i == 7) c7 = c_next;

            c = c_next;
        }

        out_cout = is_sub ? !c7 : c7;
        out_z = (res == 0);
        out_n = (res >> 7) & 1;
        out_v = c6 ^ c7;
    }

    SC_CTOR(Adder8) {
        SC_METHOD(compute);
        sensitive << a << b << cin << sub;
    }
};

} // namespace bc8

#endif // BYTECOMPRESS8_ADDER8_H
