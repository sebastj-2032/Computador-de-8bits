#ifndef BYTECOMPRESS8_RIPPLE_CARRY_ADDER8_H
#define BYTECOMPRESS8_RIPPLE_CARRY_ADDER8_H

#include <systemc.h>
#include "hardware/comun/tipos.h"
#include "hardware/alu/sumador_completo.h"

namespace bc8 {

// ============================================================================
// Modulo Estructural: Sumador Ripple-Carry de 8 bits
// Instancia 8 celdas FullAdder interconectadas en cascada de acarreo.
// ============================================================================
SC_MODULE(SumadorAcarreoOndulado8) {
    // Puertos
    sc_in<dato_t> a;
    sc_in<dato_t> b;
    sc_in<bool>   cin;

    sc_out<dato_t> suma;
    sc_out<bool>   cout;

    // Senales internas de interconexion a nivel de bit
    sc_signal<bool> bits_a[8];
    sc_signal<bool> bits_b[8];
    sc_signal<bool> bits_suma[8];
    sc_signal<bool> acarreo[9]; // carry[0] = cin, carry[8] = cout

    // 8 instancias de FullAdder
    SumadorCompleto* fa[8];

    // Proceso combinacional para descomponer los buses de 8 bits a senales de 1 bit
    void separar_entradas() {
        dato_t va = a.read();
        dato_t vb = b.read();
        acarreo[0].write(cin.read());

        for (int i = 0; i < 8; ++i) {
            bits_a[i].write((va >> i) & 1);
            bits_b[i].write((vb >> i) & 1);
        }
    }

    // Proceso combinacional para empaquetar los bits resultantes al bus de salida
    void unir_salidas() {
        dato_t resultado = 0;
        for (int i = 0; i < 8; ++i) {
            if (bits_suma[i].read()) {
                resultado |= (1 << i);
            }
        }
        suma.write(resultado);
        cout.write(acarreo[8].read());
    }

    SC_CTOR(SumadorAcarreoOndulado8) {
        // Metodo para segmentar entradas
        SC_METHOD(separar_entradas);
        sensitive << a << b << cin;

        // Instanciar e interconectar los 8 sumadores completos
        for (int i = 0; i < 8; ++i) {
            std::string nombre = "fa_" + std::to_string(i);
            fa[i] = new SumadorCompleto(nombre.c_str());
            fa[i]->a(bits_a[i]);
            fa[i]->b(bits_b[i]);
            fa[i]->cin(acarreo[i]);
            fa[i]->suma(bits_suma[i]);
            fa[i]->cout(acarreo[i + 1]);
        }

        // Metodo para empaquetar salidas
        SC_METHOD(unir_salidas);
        for (int i = 0; i < 8; ++i) {
            sensitive << bits_suma[i];
        }
        sensitive << acarreo[8];
    }

    ~SumadorAcarreoOndulado8() {
        for (int i = 0; i < 8; ++i) {
            delete fa[i];
        }
    }
};

} // namespace bc8

#endif // BYTECOMPRESS8_RIPPLE_CARRY_ADDER8_H
