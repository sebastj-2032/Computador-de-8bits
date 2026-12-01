#ifndef BYTECOMPRESS8_FULL_ADDER_H
#define BYTECOMPRESS8_FULL_ADDER_H

#include <systemc.h>

namespace bc8 {

// ============================================================================
// Modulo combinacional: Sumador Completo de 1 bit (Full Adder)
// Implementa las ecuaciones booleanas fundamentales:
//   sum  = a ^ b ^ cin
//   cout = (a & b) | (cin & (a ^ b))
// ============================================================================
SC_MODULE(FullAdder) {
    // Puertos de entrada
    sc_in<bool> a;
    sc_in<bool> b;
    sc_in<bool> cin;

    // Puertos de salida
    sc_out<bool> sum;
    sc_out<bool> cout;

    // Proceso combinacional sensible a las entradas
    void compute() {
        bool va = a.read();
        bool vb = b.read();
        bool vc = cin.read();

        bool s, c;
        compute_logic(va, vb, vc, s, c);

        sum.write(s);
        cout.write(c);
    }

    // Evaluacion logica directa reutilizable
    static inline void compute_logic(bool va, bool vb, bool vc, bool& s, bool& c) {
        s = va ^ vb ^ vc;
        c = (va & vb) | (vc & (va ^ vb));
    }

    SC_CTOR(FullAdder) {
        SC_METHOD(compute);
        sensitive << a << b << cin;
    }
};

} // namespace bc8

#endif // BYTECOMPRESS8_FULL_ADDER_H
