#ifndef BYTECOMPRESS8_RIPPLE_CARRY_ADDER8_H
#define BYTECOMPRESS8_RIPPLE_CARRY_ADDER8_H

#include <systemc.h>
#include "hardware/common/types.h"
#include "hardware/cpu/full_adder.h"

namespace bc8 {

// ============================================================================
// Modulo Estructural: Sumador Ripple-Carry de 8 bits
// Instancia 8 celdas FullAdder interconectadas en cascada de acarreo.
// ============================================================================
SC_MODULE(RippleCarryAdder8) {
    // Puertos
    sc_in<data_t> a;
    sc_in<data_t> b;
    sc_in<bool>   cin;

    sc_out<data_t> sum;
    sc_out<bool>   cout;

    // Senales internas de interconexion a nivel de bit
    sc_signal<bool> a_bits[8];
    sc_signal<bool> b_bits[8];
    sc_signal<bool> sum_bits[8];
    sc_signal<bool> carry[9]; // carry[0] = cin, carry[8] = cout

    // 8 instancias de FullAdder
    FullAdder* fa[8];

    // Proceso combinacional para descomponer los buses de 8 bits a senales de 1 bit
    void split_inputs() {
        data_t va = a.read();
        data_t vb = b.read();
        carry[0].write(cin.read());

        for (int i = 0; i < 8; ++i) {
            a_bits[i].write((va >> i) & 1);
            b_bits[i].write((vb >> i) & 1);
        }
    }

    // Proceso combinacional para empaquetar los bits resultantes al bus de salida
    void merge_outputs() {
        data_t res = 0;
        for (int i = 0; i < 8; ++i) {
            if (sum_bits[i].read()) {
                res |= (1 << i);
            }
        }
        sum.write(res);
        cout.write(carry[8].read());
    }

    SC_CTOR(RippleCarryAdder8) {
        // Metodo para segmentar entradas
        SC_METHOD(split_inputs);
        sensitive << a << b << cin;

        // Instanciar e interconectar los 8 sumadores completos
        for (int i = 0; i < 8; ++i) {
            std::string name = "fa_" + std::to_string(i);
            fa[i] = new FullAdder(name.c_str());
            fa[i]->a(a_bits[i]);
            fa[i]->b(b_bits[i]);
            fa[i]->cin(carry[i]);
            fa[i]->sum(sum_bits[i]);
            fa[i]->cout(carry[i + 1]);
        }

        // Metodo para empaquetar salidas
        SC_METHOD(merge_outputs);
        for (int i = 0; i < 8; ++i) {
            sensitive << sum_bits[i];
        }
        sensitive << carry[8];
    }

    ~RippleCarryAdder8() {
        for (int i = 0; i < 8; ++i) {
            delete fa[i];
        }
    }
};

} // namespace bc8

#endif // BYTECOMPRESS8_RIPPLE_CARRY_ADDER8_H
