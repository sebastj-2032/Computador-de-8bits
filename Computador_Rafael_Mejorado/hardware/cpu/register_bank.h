#ifndef BYTECOMPRESS8_REGISTER_BANK_H
#define BYTECOMPRESS8_REGISTER_BANK_H

#include <systemc.h>
#include <array>
#include "hardware/common/types.h"

namespace bc8 {

// ============================================================================
// Banco de Registros de ByteCompress-8
// - 4 Registros de Propósito General de 8 bits: R0, R1, R2, R3
// - 2 Registros de Dirección de 10 bits: AR0, AR1
// - 1 Puntero de Pila (SP) de 10 bits (inicializado a 0x200, pila vacia)
// - 1 Contador de Programa (PC) de 10 bits (inicializado a 0x000)
// - Banderas de estado: Z (Zero), C (Carry), N (Negative), V (Overflow)
// ============================================================================
SC_MODULE(RegisterBank) {
    // Señales de control global
    sc_in<bool> clk;
    sc_in<bool> reset;

    // --- Puertos para Registros de Propósito General (8 bits) ---
    // Lectura de 2 puertos asíncrona / combinacional (manejados por comb_read)
    sc_in<reg_id_t>  r_read1_idx;
    sc_out<data_t>   r_read1_data;

    sc_in<reg_id_t>  r_read2_idx;
    sc_out<data_t>   r_read2_data;

    // Escritura síncrona
    sc_in<reg_id_t>  r_write_idx;
    sc_in<data_t>    r_write_data;
    sc_in<bool>      r_write_en;

    // --- Puertos para Registros de Dirección (10 bits: AR0, AR1) ---
    sc_in<bool>      ar_read_idx;
    sc_out<addr_t>   ar_read_data;

    sc_in<bool>      ar_write_idx;
    sc_in<addr_t>    ar_write_data;
    sc_in<bool>      ar_write_en;

    // --- Puertos para Stack Pointer (SP - 10 bits) ---
    sc_out<addr_t>   sp_out;
    sc_in<addr_t>    sp_in;
    sc_in<bool>      sp_write_en;
    sc_in<bool>      sp_inc; // Incremento (+1) para POP
    sc_in<bool>      sp_dec; // Decremento (-1) para PUSH

    // --- Puertos para Program Counter (PC - 10 bits) ---
    sc_out<addr_t>   pc_out;
    sc_in<addr_t>    pc_in;
    sc_in<bool>      pc_write_en;
    sc_in<bool>      pc_inc; // Incremento normal (+1)

    // --- Puertos para Banderas de Estado (Z, C, N, V) ---
    sc_out<bool>     flag_z_out;
    sc_out<bool>     flag_c_out;
    sc_out<bool>     flag_n_out;
    sc_out<bool>     flag_v_out;

    sc_in<bool>      flag_z_in;
    sc_in<bool>      flag_c_in;
    sc_in<bool>      flag_n_in;
    sc_in<bool>      flag_v_in;
    sc_in<bool>      flags_write_en;

    // Evento interno de notificación para lectura combinacional
    sc_event reg_updated_event;

    // --- Almacenamiento Interno ---
    std::array<data_t, 4> gpr;       // R0, R1, R2, R3 (8 bits)
    std::array<addr_t, 2> ar;        // AR0, AR1 (10 bits)
    addr_t sp;                       // SP (10 bits)
    addr_t pc;                       // PC (10 bits)
    Flags  flags;                    // Z, C, N, V

    // Proceso combinacional para puertos de lectura indexados (GPR y AR)
    void comb_read() {
        uint8_t idx1 = (uint8_t)r_read1_idx.read();
        uint8_t idx2 = (uint8_t)r_read2_idx.read();
        r_read1_data.write(gpr[idx1 & 0x03]);
        r_read2_data.write(gpr[idx2 & 0x03]);

        bool ar_idx = ar_read_idx.read();
        ar_read_data.write(ar[ar_idx ? 1 : 0]);
    }

    // Proceso síncrono al flanco de reloj (maneja SP, PC, Flags y escrituras)
    void sync_update() {
        if (reset.read() == true) {
            reset_state();
            update_sync_outputs();
            reg_updated_event.notify(SC_ZERO_TIME);
            return;
        }

        bool modified_regs = false;

        // Escritura en GPR (8 bits)
        if (r_write_en.read() == true) {
            uint8_t widx = (uint8_t)(r_write_idx.read() & 0x03);
            gpr[widx] = r_write_data.read();
            modified_regs = true;
        }

        // Escritura en AR (10 bits)
        if (ar_write_en.read() == true) {
            uint8_t widx = ar_write_idx.read() ? 1 : 0;
            ar[widx] = (addr_t)(ar_write_data.read() & ADDR_MASK);
            modified_regs = true;
        }

        // Modificación de SP (10 bits)
        if (sp_write_en.read() == true) {
            sp = (addr_t)(sp_in.read() & ADDR_MASK);
        } else if (sp_inc.read() == true) {
            sp = (addr_t)((sp + 1) & ADDR_MASK);
        } else if (sp_dec.read() == true) {
            sp = (addr_t)((sp - 1) & ADDR_MASK);
        }

        // Modificación de PC (10 bits)
        if (pc_write_en.read() == true) {
            pc = (addr_t)(pc_in.read() & ADDR_MASK);
        } else if (pc_inc.read() == true) {
            pc = (addr_t)((pc + 1) & ADDR_MASK);
        }

        // Actualización de Banderas
        if (flags_write_en.read() == true) {
            flags.zero     = flag_z_in.read();
            flags.carry    = flag_c_in.read();
            flags.negative = flag_n_in.read();
            flags.overflow = flag_v_in.read();
        }

        // Actualizar salidas síncronas dedicadas
        update_sync_outputs();

        if (modified_regs) {
            reg_updated_event.notify(SC_ZERO_TIME);
        }
    }

    void update_sync_outputs() {
        sp_out.write(sp);
        pc_out.write(pc);
        flag_z_out.write(flags.zero);
        flag_c_out.write(flags.carry);
        flag_n_out.write(flags.negative);
        flag_v_out.write(flags.overflow);
    }

    // Reinicialización de estado
    void reset_state() {
        for (auto& r : gpr) r = 0;
        for (auto& a : ar) a = 0;
        sp = DataMemoryMap::STACK_INIT_SP; // 0x200
        pc = 0x000;
        flags = Flags{};
    }

    // --- Métodos de acceso directo para inspección y pruebas ---
    uint8_t read_r(uint8_t idx) const {
        return (uint8_t)gpr[idx & 0x03];
    }

    void write_r(uint8_t idx, uint8_t val) {
        gpr[idx & 0x03] = val;
        reg_updated_event.notify(SC_ZERO_TIME);
    }

    uint16_t read_ar(uint8_t idx) const {
        return (uint16_t)ar[idx ? 1 : 0];
    }

    void write_ar(uint8_t idx, uint16_t val) {
        ar[idx ? 1 : 0] = (addr_t)(val & ADDR_MASK);
        reg_updated_event.notify(SC_ZERO_TIME);
    }

    uint16_t read_sp() const {
        return (uint16_t)sp;
    }

    void write_sp(uint16_t val) {
        sp = (addr_t)(val & ADDR_MASK);
        sp_out.write(sp);
    }

    uint16_t read_pc() const {
        return (uint16_t)pc;
    }

    void write_pc(uint16_t val) {
        pc = (addr_t)(val & ADDR_MASK);
        pc_out.write(pc);
    }

    Flags read_flags() const {
        return flags;
    }

    void write_flags(const Flags& f) {
        flags = f;
        flag_z_out.write(flags.zero);
        flag_c_out.write(flags.carry);
        flag_n_out.write(flags.negative);
        flag_v_out.write(flags.overflow);
    }

    SC_CTOR(RegisterBank) {
        reset_state();

        SC_METHOD(sync_update);
        sensitive << clk.pos();
        sensitive << reset;

        SC_METHOD(comb_read);
        sensitive << r_read1_idx << r_read2_idx << ar_read_idx << reg_updated_event;
    }
};

} // namespace bc8

#endif // BYTECOMPRESS8_REGISTER_BANK_H
