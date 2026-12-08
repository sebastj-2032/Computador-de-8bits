#ifndef BYTECOMPRESS8_ADDER8_H
#define BYTECOMPRESS8_ADDER8_H

#include <systemc.h>
#include "hardware/comun/tipos.h"
#include "hardware/alu/sumador_completo.h"

namespace bc8 {

// ============================================================================
// Modulo Funcional: Sumador/Restador de 8 bits para la ALU de ByteCompress-8
// - Realiza suma binaria (sub = 0): A + B + Cin
// - Realiza resta binaria (sub = 1): A - B - BorrowIn (A + ~B + !Cin)
// - Genera flags aritmeticos completos de la arquitectura: Z, C, N, V
// - Expone la cadena de acarreos internos para inspeccion y depuracion
// ============================================================================
SC_MODULE(Sumador8) {
    // Puertos de entrada
    sc_in<dato_t> a;    // Operando A (8 bits)
    sc_in<dato_t> b;    // Operando B (8 bits)
    sc_in<bool>   cin;  // Acarreo o prestamo entrante
    sc_in<bool>   sub;  // Control de operacion (0: suma, 1: resta)

    // Puertos de salida
    sc_out<dato_t> suma;      // Resultado aritmetico de 8 bits
    sc_out<bool>   cout;     // Acarreo saliente / Prestamo (Borrow out)
    sc_out<bool>   cero;     // Bandera Z (1 si sum == 0)
    sc_out<bool>   negativo; // Bandera N (1 si bit 7 == 1)
    sc_out<bool>   desbordamiento; // Bandera V (desbordamiento con signo en complemento a 2)

    // Puerto de observabilidad de la propagacion de acarreo
    sc_out<dato_t> acarreos;  // Acarreo saliente de cada etapa de bit [7:0]

    // Proceso combinacional principal
    void calcular() {
        dato_t valor_a = a.read();
        dato_t valor_b = b.read();
        bool es_resta  = sub.read();
        bool acarreo_entrada  = cin.read();

        // En suma: acarreo inicial = cin.
        // En resta: A - B = A + ~B + 1. Si cin representa borrow previo (cin == 1),
        // entonces A - B - 1 = A + ~B + 0. Por ende, c_in_eff = is_sub ? !in_cin : in_cin.
        bool c = es_resta ? !acarreo_entrada : acarreo_entrada;

        dato_t resultado = 0;
        dato_t cadena_acarreo = 0;
        bool c6 = false; // Acarreo entrante al bit 7 (bit de signo)
        bool c7 = false; // Acarreo saliente del bit 7

        for (int i = 0; i < 8; ++i) {
            bool bit_a = (valor_a >> i) & 1;
            bool bit_b = (valor_b >> i) & 1;
            bool bit_b_efectivo = es_resta ? !bit_b : bit_b;

            bool bit_suma, acarreo_siguiente;
            SumadorCompleto::calcular_logica(bit_a, bit_b_efectivo, c, bit_suma, acarreo_siguiente);

            if (bit_suma) {
                resultado |= (1 << i);
            }
            if (acarreo_siguiente) {
                cadena_acarreo |= (1 << i);
            }

            if (i == 6) c6 = acarreo_siguiente;
            if (i == 7) c7 = acarreo_siguiente;

            c = acarreo_siguiente;
        }

        // Escritura a puertos de salida
        suma.write(resultado);

        // Acarreo sin signo (C):
        // En suma: C = c7 (acarreo saliente normal).
        // En resta: Borrow = !c7 (activo si A < B sin signo).
        cout.write(es_resta ? !c7 : c7);

        // Bandera Zero (Z): Activa si todos los bits son cero
        cero.write(resultado == 0);

        // Bandera Negative (N): Refleja el bit más significativo (bit 7)
        negativo.write((resultado >> 7) & 1);

        // Bandera Overflow (V): Desbordamiento en complemento a 2 (c6 ^ c7)
        desbordamiento.write(c6 ^ c7);

        // Registro de la cadena de acarreo para verificacion
        acarreos.write(cadena_acarreo);
    }

    // Metodo estatico para evaluacion pura sin puertos SystemC
    static inline void evaluar_logica(
        dato_t valor_a, dato_t valor_b, bool acarreo_entrada, bool es_resta,
        dato_t& resultado, bool& acarreo_salida, bool& salida_z, bool& salida_n, bool& salida_v, dato_t& acarreos_salida
    ) {
        bool c = es_resta ? !acarreo_entrada : acarreo_entrada;
        resultado = 0;
        acarreos_salida = 0;
        bool c6 = false;
        bool c7 = false;

        for (int i = 0; i < 8; ++i) {
            bool bit_a = (valor_a >> i) & 1;
            bool bit_b = (valor_b >> i) & 1;
            bool bit_b_efectivo = es_resta ? !bit_b : bit_b;

            bool bit_suma, acarreo_siguiente;
            SumadorCompleto::calcular_logica(bit_a, bit_b_efectivo, c, bit_suma, acarreo_siguiente);

            if (bit_suma) resultado |= (1 << i);
            if (acarreo_siguiente) acarreos_salida |= (1 << i);

            if (i == 6) c6 = acarreo_siguiente;
            if (i == 7) c7 = acarreo_siguiente;

            c = acarreo_siguiente;
        }

        acarreo_salida = es_resta ? !c7 : c7;
        salida_z = (resultado == 0);
        salida_n = (resultado >> 7) & 1;
        salida_v = c6 ^ c7;
    }

    SC_CTOR(Sumador8) {
        SC_METHOD(calcular);
        sensitive << a << b << cin << sub;
    }
};

} // namespace bc8

#endif // BYTECOMPRESS8_ADDER8_H
