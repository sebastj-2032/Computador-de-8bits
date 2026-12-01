#include <systemc.h>
#include <cassert>
#include <iostream>
#include <iomanip>
#include "hardware/cpu/register_bank.h"

int sc_main(int argc, char* argv[]) {
    (void)argc;
    (void)argv;

    std::cout << "==========================================================" << std::endl;
    std::cout << "  ByteCompress-8: Test Unitario - RegisterBank            " << std::endl;
    std::cout << "==========================================================" << std::endl;

    // Reloj y señales de control
    sc_clock clk("clk", sc_time(bc8::DEFAULT_CLOCK_PERIOD_NS, SC_NS));
    sc_signal<bool> reset("reset");

    // GPR
    sc_signal<bc8::reg_id_t> r_read1_idx("r_read1_idx");
    sc_signal<bc8::data_t>   r_read1_data("r_read1_data");
    sc_signal<bc8::reg_id_t> r_read2_idx("r_read2_idx");
    sc_signal<bc8::data_t>   r_read2_data("r_read2_data");

    sc_signal<bc8::reg_id_t> r_write_idx("r_write_idx");
    sc_signal<bc8::data_t>   r_write_data("r_write_data");
    sc_signal<bool>          r_write_en("r_write_en");

    // AR
    sc_signal<bool>          ar_read_idx("ar_read_idx");
    sc_signal<bc8::addr_t>   ar_read_data("ar_read_data");
    sc_signal<bool>          ar_write_idx("ar_write_idx");
    sc_signal<bc8::addr_t>   ar_write_data("ar_write_data");
    sc_signal<bool>          ar_write_en("ar_write_en");

    // SP
    sc_signal<bc8::addr_t>   sp_out("sp_out");
    sc_signal<bc8::addr_t>   sp_in("sp_in");
    sc_signal<bool>          sp_write_en("sp_write_en");
    sc_signal<bool>          sp_inc("sp_inc");
    sc_signal<bool>          sp_dec("sp_dec");

    // PC
    sc_signal<bc8::addr_t>   pc_out("pc_out");
    sc_signal<bc8::addr_t>   pc_in("pc_in");
    sc_signal<bool>          pc_write_en("pc_write_en");
    sc_signal<bool>          pc_inc("pc_inc");

    // Flags
    sc_signal<bool>          flag_z_out("flag_z_out");
    sc_signal<bool>          flag_c_out("flag_c_out");
    sc_signal<bool>          flag_n_out("flag_n_out");
    sc_signal<bool>          flag_v_out("flag_v_out");
    sc_signal<bool>          flag_z_in("flag_z_in");
    sc_signal<bool>          flag_c_in("flag_c_in");
    sc_signal<bool>          flag_n_in("flag_n_in");
    sc_signal<bool>          flag_v_in("flag_v_in");
    sc_signal<bool>          flags_write_en("flags_write_en");

    bc8::RegisterBank rb("reg_bank");
    rb.clk(clk);
    rb.reset(reset);

    rb.r_read1_idx(r_read1_idx);
    rb.r_read1_data(r_read1_data);
    rb.r_read2_idx(r_read2_idx);
    rb.r_read2_data(r_read2_data);
    rb.r_write_idx(r_write_idx);
    rb.r_write_data(r_write_data);
    rb.r_write_en(r_write_en);

    rb.ar_read_idx(ar_read_idx);
    rb.ar_read_data(ar_read_data);
    rb.ar_write_idx(ar_write_idx);
    rb.ar_write_data(ar_write_data);
    rb.ar_write_en(ar_write_en);

    rb.sp_out(sp_out);
    rb.sp_in(sp_in);
    rb.sp_write_en(sp_write_en);
    rb.sp_inc(sp_inc);
    rb.sp_dec(sp_dec);

    rb.pc_out(pc_out);
    rb.pc_in(pc_in);
    rb.pc_write_en(pc_write_en);
    rb.pc_inc(pc_inc);

    rb.flag_z_out(flag_z_out);
    rb.flag_c_out(flag_c_out);
    rb.flag_n_out(flag_n_out);
    rb.flag_v_out(flag_v_out);
    rb.flag_z_in(flag_z_in);
    rb.flag_c_in(flag_c_in);
    rb.flag_n_in(flag_n_in);
    rb.flag_v_in(flag_v_in);
    rb.flags_write_en(flags_write_en);

    // Inicializar señales
    reset.write(true);
    r_write_en.write(false);
    ar_write_en.write(false);
    sp_write_en.write(false);
    sp_inc.write(false);
    sp_dec.write(false);
    pc_write_en.write(false);
    pc_inc.write(false);
    flags_write_en.write(false);

    sc_start(15, SC_NS); // Reset activo

    reset.write(false);
    sc_start(10, SC_NS);

    // ------------------------------------------------------------------------
    // 1. Verificación del estado inicial tras Reset
    // ------------------------------------------------------------------------
    std::cout << "\n--- 1. Estado inicial tras Reset ---" << std::endl;
    assert(rb.read_r(0) == 0 && rb.read_r(1) == 0 && rb.read_r(2) == 0 && rb.read_r(3) == 0);
    assert(rb.read_ar(0) == 0 && rb.read_ar(1) == 0);
    assert(rb.read_sp() == bc8::DataMemoryMap::STACK_INIT_SP); // 0x200
    assert(rb.read_pc() == 0x000);
    assert(!rb.read_flags().zero && !rb.read_flags().carry && !rb.read_flags().negative && !rb.read_flags().overflow);
    std::cout << "  [PASS] GPRs=0, ARs=0, PC=0x000, SP=0x200 (pila vacia), Flags=0." << std::endl;

    // ------------------------------------------------------------------------
    // 2. Lectura y escritura individual de cada registro GPR (R0, R1, R2, R3)
    // ------------------------------------------------------------------------
    std::cout << "\n--- 2. Lectura y escritura individual de GPRs (8 bits) ---" << std::endl;
    const uint8_t gpr_test_vals[4] = {0x12, 0x34, 0xAB, 0xCD};

    for (uint8_t i = 0; i < 4; ++i) {
        r_write_idx.write(i);
        r_write_data.write(gpr_test_vals[i]);
        r_write_en.write(true);
        sc_start(10, SC_NS); // Flanco positivo de reloj
        r_write_en.write(false);
        sc_start(10, SC_NS);

        assert(rb.read_r(i) == gpr_test_vals[i]);
    }

    // Verificar lectura dual-port combinacional
    r_read1_idx.write(0);
    r_read2_idx.write(2);
    sc_start(1, SC_NS);
    assert(r_read1_data.read() == 0x12);
    assert(r_read2_data.read() == 0xAB);

    r_read1_idx.write(1);
    r_read2_idx.write(3);
    sc_start(1, SC_NS);
    assert(r_read1_data.read() == 0x34);
    assert(r_read2_data.read() == 0xCD);
    std::cout << "  [PASS] Escritura síncrona y lectura dual-port de R0-R3 correcta." << std::endl;

    // ------------------------------------------------------------------------
    // 3. Lectura y escritura de registros de dirección (AR0, AR1 - 10 bits)
    // ------------------------------------------------------------------------
    std::cout << "\n--- 3. Registros de dirección AR0 y AR1 (10 bits) ---" << std::endl;
    ar_write_idx.write(0);
    ar_write_data.write(0x1A5); // 421 en 10 bits
    ar_write_en.write(true);
    sc_start(10, SC_NS);
    ar_write_en.write(false);

    ar_write_idx.write(1);
    ar_write_data.write(0x3FF); // 1023 (valor máximo de 10 bits)
    ar_write_en.write(true);
    sc_start(10, SC_NS);
    ar_write_en.write(false);

    ar_read_idx.write(0);
    sc_start(1, SC_NS);
    assert(ar_read_data.read() == 0x1A5);

    ar_read_idx.write(1);
    sc_start(1, SC_NS);
    assert(ar_read_data.read() == 0x3FF);
    std::cout << "  [PASS] AR0=0x1A5 y AR1=0x3FF preservados y leídos correctamente." << std::endl;

    // ------------------------------------------------------------------------
    // 4. Stack Pointer (SP - 10 bits): PUSH / POP auto-indexing
    // ------------------------------------------------------------------------
    std::cout << "\n--- 4. Stack Pointer (SP - 10 bits) ---" << std::endl;
    assert(sp_out.read() == 0x200);

    // Simular PUSH: decremento de SP (-1)
    sp_dec.write(true);
    sc_start(10, SC_NS);
    sp_dec.write(false);
    sc_start(10, SC_NS);
    assert(sp_out.read() == 0x1FF);

    // Simular segundo PUSH (-1)
    sp_dec.write(true);
    sc_start(10, SC_NS);
    sp_dec.write(false);
    sc_start(10, SC_NS);
    assert(sp_out.read() == 0x1FE);

    // Simular POP: incremento de SP (+1)
    sp_inc.write(true);
    sc_start(10, SC_NS);
    sp_inc.write(false);
    sc_start(10, SC_NS);
    assert(sp_out.read() == 0x1FF);

    // Escritura directa de SP
    sp_in.write(0x180); // Inicio de la región de pila
    sp_write_en.write(true);
    sc_start(10, SC_NS);
    sp_write_en.write(false);
    sc_start(10, SC_NS);
    assert(sp_out.read() == 0x180);
    std::cout << "  [PASS] Operaciones de carga, decremento (PUSH) e incremento (POP) de SP verificadas." << std::endl;

    // ------------------------------------------------------------------------
    // 5. Program Counter (PC - 10 bits): Incremento secuencial y Saltos
    // ------------------------------------------------------------------------
    std::cout << "\n--- 5. Program Counter (PC - 10 bits) ---" << std::endl;
    assert(pc_out.read() == 0x000);

    // Incremento secuencial (+1) por 3 ciclos
    pc_inc.write(true);
    for (int cycle = 1; cycle <= 3; ++cycle) {
        sc_start(10, SC_NS);
        assert(pc_out.read() == (uint16_t)cycle);
    }
    pc_inc.write(false);
    sc_start(10, SC_NS);

    // Salto arbitrario (Branch / Jump)
    pc_in.write(0x250); // Salto a dirección 0x250
    pc_write_en.write(true);
    sc_start(10, SC_NS);
    pc_write_en.write(false);
    sc_start(10, SC_NS);
    assert(pc_out.read() == 0x250);
    std::cout << "  [PASS] Incremento secuencial (+1) y salto arbitrario a 0x250 de PC verificados." << std::endl;

    // ------------------------------------------------------------------------
    // 6. Conservación de anchos y truncamiento estricto (8 vs 10 bits)
    // ------------------------------------------------------------------------
    std::cout << "\n--- 6. No intercambiabilidad y truncamiento de 8 y 10 bits ---" << std::endl;
    // GPR (8 bits): Escribir 0x155 (341) debe truncarse a 0x55 (85)
    r_write_idx.write(0);
    r_write_data.write(0x155); // Bit 8 activo se trunca
    r_write_en.write(true);
    sc_start(10, SC_NS);
    r_write_en.write(false);
    sc_start(10, SC_NS);
    assert(rb.read_r(0) == 0x55);
    std::cout << "  [PASS] R0 truncado estrictamente a 8 bits (0x155 -> 0x55)." << std::endl;

    // AR0 (10 bits): Escribir 0x7FF (2047) debe truncarse a 0x3FF (1023)
    ar_write_idx.write(0);
    ar_write_data.write(0x7FF);
    ar_write_en.write(true);
    sc_start(10, SC_NS);
    ar_write_en.write(false);
    sc_start(10, SC_NS);
    assert(rb.read_ar(0) == 0x3FF);
    std::cout << "  [PASS] AR0 truncado estrictamente a 10 bits (0x7FF -> 0x3FF)." << std::endl;

    // PC (10 bits): Escribir 0x400 (1024) debe truncarse a 0x000 (0)
    pc_in.write(0x400);
    pc_write_en.write(true);
    sc_start(10, SC_NS);
    pc_write_en.write(false);
    sc_start(10, SC_NS);
    assert(rb.read_pc() == 0x000);
    std::cout << "  [PASS] PC truncado estrictamente a 10 bits (0x400 -> 0x000)." << std::endl;

    // ------------------------------------------------------------------------
    // 7. Banderas de Estado (Z, C, N, V)
    // ------------------------------------------------------------------------
    std::cout << "\n--- 7. Banderas de Estado de la CPU ---" << std::endl;
    flag_z_in.write(true);
    flag_c_in.write(false);
    flag_n_in.write(true);
    flag_v_in.write(false);
    flags_write_en.write(true);
    sc_start(10, SC_NS);
    flags_write_en.write(false);
    sc_start(10, SC_NS);

    assert(flag_z_out.read() == true);
    assert(flag_c_out.read() == false);
    assert(flag_n_out.read() == true);
    assert(flag_v_out.read() == false);
    std::cout << "  [PASS] Banderas Z=1, C=0, N=1, V=0 actualizadas y retenidas correctamente." << std::endl;

    std::cout << "\n==========================================================" << std::endl;
    std::cout << "  RegisterBank: Todas las pruebas pasaron con EXITO!      " << std::endl;
    std::cout << "==========================================================" << std::endl;

    return 0;
}
