#ifndef BYTECOMPRESS8_REGISTER_BANK_H
#define BYTECOMPRESS8_REGISTER_BANK_H

#include <systemc.h>
#include <array>
#include "hardware/comun/tipos.h"
#include "hardware/comun/mapa_memoria.h"

namespace bc8 {

// ============================================================================
// Banco de Registros de ByteCompress-8
// - 4 Registros de Propósito General de 8 bits: R0, R1, R2, R3
// - 2 Registros de Dirección de 10 bits: AR0, AR1
// - 1 Puntero de Pila (SP) de 10 bits (inicializado a 0x200, pila vacia)
// - 1 Contador de Programa (PC) de 10 bits (inicializado a 0x000)
// - Banderas de estado: Z (Zero), C (Carry), N (Negative), V (Overflow)
// ============================================================================
SC_MODULE(BancoRegistros) {
    // Señales de control global
    sc_in<bool> clk;
    sc_in<bool> reset;

    // --- Puertos para Registros de Propósito General (8 bits) ---
    // Lectura de 2 puertos asíncrona / combinacional (manejados por comb_read)
    sc_in<id_reg_t>  r_indice_lectura1;
    sc_out<dato_t>   r_dato_lectura1;

    sc_in<id_reg_t>  r_indice_lectura2;
    sc_out<dato_t>   r_dato_lectura2;

    // Escritura síncrona
    sc_in<id_reg_t>  r_indice_escritura;
    sc_in<dato_t>    r_dato_escritura;
    sc_in<bool>      r_habilitar_escritura;

    // --- Puertos para Registros de Dirección (10 bits: AR0, AR1) ---
    sc_in<bool>      ar_indice_lectura;
    sc_out<direccion_t>   ar_dato_lectura;

    sc_in<bool>      ar_indice_escritura;
    sc_in<direccion_t>    ar_dato_escritura;
    sc_in<bool>      ar_habilitar_escritura;

    // --- Puertos para Stack Pointer (SP - 10 bits) ---
    sc_out<direccion_t>   sp_salida;
    sc_in<direccion_t>    sp_entrada;
    sc_in<bool>      sp_habilitar_escritura;
    sc_in<bool>      sp_incremento; // Incremento (+1) para POP
    sc_in<bool>      sp_decremento; // Decremento (-1) para PUSH

    // --- Puertos para Program Counter (PC - 10 bits) ---
    sc_out<direccion_t>   pc_salida;
    sc_in<direccion_t>    pc_entrada;
    sc_in<bool>      pc_habilitar_escritura;
    sc_in<bool>      pc_incremento; // Incremento normal (+1)

    // --- Puertos para Banderas de Estado (Z, C, N, V) ---
    sc_out<bool>     bandera_z_salida;
    sc_out<bool>     bandera_c_salida;
    sc_out<bool>     bandera_n_salida;
    sc_out<bool>     bandera_v_salida;

    sc_in<bool>      bandera_z_entrada;
    sc_in<bool>      bandera_c_entrada;
    sc_in<bool>      bandera_n_entrada;
    sc_in<bool>      bandera_v_entrada;
    sc_in<bool>      habilitar_escritura_banderas;

    // Evento interno de notificación para lectura combinacional
    sc_event evento_registros_actualizados;

    // --- Almacenamiento Interno ---
    std::array<dato_t, 4> gpr;       // R0, R1, R2, R3 (8 bits)
    std::array<direccion_t, 2> ar;        // AR0, AR1 (10 bits)
    direccion_t sp;                       // SP (10 bits)
    direccion_t pc;                       // PC (10 bits)
    Banderas  banderas;                    // Z, C, N, V

    // Proceso combinacional para puertos de lectura indexados (GPR y AR)
    void lectura_combinacional() {
        uint8_t indice1 = (uint8_t)r_indice_lectura1.read();
        uint8_t indice2 = (uint8_t)r_indice_lectura2.read();
        r_dato_lectura1.write(gpr[indice1 & 0x03]);
        r_dato_lectura2.write(gpr[indice2 & 0x03]);

        bool indice_ar = ar_indice_lectura.read();
        ar_dato_lectura.write(ar[indice_ar ? 1 : 0]);
    }

    // Proceso síncrono al flanco de reloj (maneja SP, PC, Flags y escrituras)
    void actualizacion_sincrona() {
        if (reset.read() == true) {
            reiniciar_estado();
            actualizar_salidas_sincronas();
            evento_registros_actualizados.notify(SC_ZERO_TIME);
            return;
        }

        bool registros_modificados = false;

        // Escritura en GPR (8 bits)
        if (r_habilitar_escritura.read() == true) {
            uint8_t indice_escritura = (uint8_t)(r_indice_escritura.read() & 0x03);
            gpr[indice_escritura] = r_dato_escritura.read();
            registros_modificados = true;
        }

        // Escritura en AR (10 bits)
        if (ar_habilitar_escritura.read() == true) {
            uint8_t indice_escritura = ar_indice_escritura.read() ? 1 : 0;
            ar[indice_escritura] = (direccion_t)(ar_dato_escritura.read() & MASCARA_DIRECCION);
            registros_modificados = true;
        }

        // Modificación de SP (10 bits)
        if (sp_habilitar_escritura.read() == true) {
            sp = (direccion_t)(sp_entrada.read() & MASCARA_DIRECCION);
        } else if (sp_incremento.read() == true) {
            sp = (direccion_t)((sp + 1) & MASCARA_DIRECCION);
        } else if (sp_decremento.read() == true) {
            sp = (direccion_t)((sp - 1) & MASCARA_DIRECCION);
        }

        // Modificación de PC (10 bits)
        if (pc_habilitar_escritura.read() == true) {
            pc = (direccion_t)(pc_entrada.read() & MASCARA_DIRECCION);
        } else if (pc_incremento.read() == true) {
            pc = (direccion_t)((pc + 1) & MASCARA_DIRECCION);
        }

        // Actualización de Banderas
        if (habilitar_escritura_banderas.read() == true) {
            banderas.cero     = bandera_z_entrada.read();
            banderas.acarreo    = bandera_c_entrada.read();
            banderas.negativo = bandera_n_entrada.read();
            banderas.desbordamiento = bandera_v_entrada.read();
        }

        // Actualizar salidas síncronas dedicadas
        actualizar_salidas_sincronas();

        if (registros_modificados) {
            evento_registros_actualizados.notify(SC_ZERO_TIME);
        }
    }

    void actualizar_salidas_sincronas() {
        sp_salida.write(sp);
        pc_salida.write(pc);
        bandera_z_salida.write(banderas.cero);
        bandera_c_salida.write(banderas.acarreo);
        bandera_n_salida.write(banderas.negativo);
        bandera_v_salida.write(banderas.desbordamiento);
    }

    // Reinicialización de estado
    void reiniciar_estado() {
        for (auto& r : gpr) r = 0;
        for (auto& a : ar) a = 0;
        sp = MapaMemoriaDatos::SP_INICIAL_PILA; // 0x200
        pc = 0x000;
        banderas = Banderas{};
    }

    // --- Métodos de acceso directo para inspección y pruebas ---
    uint8_t leer_r(uint8_t indice) const {
        return (uint8_t)gpr[indice & 0x03];
    }

    void escribir_r(uint8_t indice, uint8_t valor) {
        gpr[indice & 0x03] = valor;
        evento_registros_actualizados.notify(SC_ZERO_TIME);
    }

    uint16_t leer_ar(uint8_t indice) const {
        return (uint16_t)ar[indice ? 1 : 0];
    }

    void escribir_ar(uint8_t indice, uint16_t valor) {
        ar[indice ? 1 : 0] = (direccion_t)(valor & MASCARA_DIRECCION);
        evento_registros_actualizados.notify(SC_ZERO_TIME);
    }

    uint16_t leer_sp() const {
        return (uint16_t)sp;
    }

    void escribir_sp(uint16_t valor) {
        sp = (direccion_t)(valor & MASCARA_DIRECCION);
        sp_salida.write(sp);
    }

    uint16_t leer_pc() const {
        return (uint16_t)pc;
    }

    void escribir_pc(uint16_t valor) {
        pc = (direccion_t)(valor & MASCARA_DIRECCION);
        pc_salida.write(pc);
    }

    Banderas leer_banderas() const {
        return banderas;
    }

    void escribir_banderas(const Banderas& f) {
        banderas = f;
        bandera_z_salida.write(banderas.cero);
        bandera_c_salida.write(banderas.acarreo);
        bandera_n_salida.write(banderas.negativo);
        bandera_v_salida.write(banderas.desbordamiento);
    }

    SC_CTOR(BancoRegistros) {
        reiniciar_estado();

        SC_METHOD(actualizacion_sincrona);
        sensitive << clk.pos();
        sensitive << reset;

        SC_METHOD(lectura_combinacional);
        sensitive << r_indice_lectura1 << r_indice_lectura2 << ar_indice_lectura << evento_registros_actualizados;
    }
};

} // namespace bc8

#endif // BYTECOMPRESS8_REGISTER_BANK_H
