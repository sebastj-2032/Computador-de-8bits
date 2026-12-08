#include <systemc.h>
#include <cassert>
#include <iostream>
#include <iomanip>
#include "hardware/registros/banco_registros.h"

int sc_main(int argc, char* argv[]) {
    (void)argc;
    (void)argv;

    std::cout << "==========================================================" << std::endl;
    std::cout << "  ByteCompress-8: Test Unitario - RegisterBank            " << std::endl;
    std::cout << "==========================================================" << std::endl;

    // Reloj y señales de control
    sc_clock clk("clk", sc_time(bc8::PERIODO_RELOJ_PREDETERMINADO_NS, SC_NS));
    sc_signal<bool> reset("reset");

    // GPR
    sc_signal<bc8::id_reg_t> r_indice_lectura1("r_read1_idx");
    sc_signal<bc8::dato_t>   r_dato_lectura1("r_read1_data");
    sc_signal<bc8::id_reg_t> r_indice_lectura2("r_read2_idx");
    sc_signal<bc8::dato_t>   r_dato_lectura2("r_read2_data");

    sc_signal<bc8::id_reg_t> r_indice_escritura("r_write_idx");
    sc_signal<bc8::dato_t>   r_dato_escritura("r_write_data");
    sc_signal<bool>          r_habilitar_escritura("r_write_en");

    // AR
    sc_signal<bool>          ar_indice_lectura("ar_read_idx");
    sc_signal<bc8::direccion_t>   ar_dato_lectura("ar_read_data");
    sc_signal<bool>          ar_indice_escritura("ar_write_idx");
    sc_signal<bc8::direccion_t>   ar_dato_escritura("ar_write_data");
    sc_signal<bool>          ar_habilitar_escritura("ar_write_en");

    // SP
    sc_signal<bc8::direccion_t>   sp_salida("sp_out");
    sc_signal<bc8::direccion_t>   sp_entrada("sp_in");
    sc_signal<bool>          sp_habilitar_escritura("sp_write_en");
    sc_signal<bool>          sp_incremento("sp_inc");
    sc_signal<bool>          sp_decremento("sp_dec");

    // PC
    sc_signal<bc8::direccion_t>   pc_salida("pc_out");
    sc_signal<bc8::direccion_t>   pc_entrada("pc_in");
    sc_signal<bool>          pc_habilitar_escritura("pc_write_en");
    sc_signal<bool>          pc_incremento("pc_inc");

    // Flags
    sc_signal<bool>          bandera_z_salida("flag_z_out");
    sc_signal<bool>          bandera_c_salida("flag_c_out");
    sc_signal<bool>          bandera_n_salida("flag_n_out");
    sc_signal<bool>          bandera_v_salida("flag_v_out");
    sc_signal<bool>          bandera_z_entrada("flag_z_in");
    sc_signal<bool>          bandera_c_entrada("flag_c_in");
    sc_signal<bool>          bandera_n_entrada("flag_n_in");
    sc_signal<bool>          bandera_v_entrada("flag_v_in");
    sc_signal<bool>          habilitar_escritura_banderas("flags_write_en");

    bc8::BancoRegistros banco("reg_bank");
    banco.clk(clk);
    banco.reset(reset);

    banco.r_indice_lectura1(r_indice_lectura1);
    banco.r_dato_lectura1(r_dato_lectura1);
    banco.r_indice_lectura2(r_indice_lectura2);
    banco.r_dato_lectura2(r_dato_lectura2);
    banco.r_indice_escritura(r_indice_escritura);
    banco.r_dato_escritura(r_dato_escritura);
    banco.r_habilitar_escritura(r_habilitar_escritura);

    banco.ar_indice_lectura(ar_indice_lectura);
    banco.ar_dato_lectura(ar_dato_lectura);
    banco.ar_indice_escritura(ar_indice_escritura);
    banco.ar_dato_escritura(ar_dato_escritura);
    banco.ar_habilitar_escritura(ar_habilitar_escritura);

    banco.sp_salida(sp_salida);
    banco.sp_entrada(sp_entrada);
    banco.sp_habilitar_escritura(sp_habilitar_escritura);
    banco.sp_incremento(sp_incremento);
    banco.sp_decremento(sp_decremento);

    banco.pc_salida(pc_salida);
    banco.pc_entrada(pc_entrada);
    banco.pc_habilitar_escritura(pc_habilitar_escritura);
    banco.pc_incremento(pc_incremento);

    banco.bandera_z_salida(bandera_z_salida);
    banco.bandera_c_salida(bandera_c_salida);
    banco.bandera_n_salida(bandera_n_salida);
    banco.bandera_v_salida(bandera_v_salida);
    banco.bandera_z_entrada(bandera_z_entrada);
    banco.bandera_c_entrada(bandera_c_entrada);
    banco.bandera_n_entrada(bandera_n_entrada);
    banco.bandera_v_entrada(bandera_v_entrada);
    banco.habilitar_escritura_banderas(habilitar_escritura_banderas);

    // Inicializar señales
    reset.write(true);
    r_habilitar_escritura.write(false);
    ar_habilitar_escritura.write(false);
    sp_habilitar_escritura.write(false);
    sp_incremento.write(false);
    sp_decremento.write(false);
    pc_habilitar_escritura.write(false);
    pc_incremento.write(false);
    habilitar_escritura_banderas.write(false);

    sc_start(15, SC_NS); // Reset activo

    reset.write(false);
    sc_start(10, SC_NS);

    // ------------------------------------------------------------------------
    // 1. Verificación del estado inicial tras Reset
    // ------------------------------------------------------------------------
    std::cout << "\n--- 1. Estado inicial tras Reset ---" << std::endl;
    assert(banco.leer_r(0) == 0 && banco.leer_r(1) == 0 && banco.leer_r(2) == 0 && banco.leer_r(3) == 0);
    assert(banco.leer_ar(0) == 0 && banco.leer_ar(1) == 0);
    assert(banco.leer_sp() == bc8::MapaMemoriaDatos::SP_INICIAL_PILA); // 0x200
    assert(banco.leer_pc() == 0x000);
    assert(!banco.leer_banderas().cero && !banco.leer_banderas().acarreo && !banco.leer_banderas().negativo && !banco.leer_banderas().desbordamiento);
    std::cout << "  [PASS] GPRs=0, ARs=0, PC=0x000, SP=0x200 (pila vacia), Flags=0." << std::endl;

    // ------------------------------------------------------------------------
    // 2. Lectura y escritura individual de cada registro GPR (R0, R1, R2, R3)
    // ------------------------------------------------------------------------
    std::cout << "\n--- 2. Lectura y escritura individual de GPRs (8 bits) ---" << std::endl;
    const uint8_t valores_prueba_gpr[4] = {0x12, 0x34, 0xAB, 0xCD};

    for (uint8_t i = 0; i < 4; ++i) {
        r_indice_escritura.write(i);
        r_dato_escritura.write(valores_prueba_gpr[i]);
        r_habilitar_escritura.write(true);
        sc_start(10, SC_NS); // Flanco positivo de reloj
        r_habilitar_escritura.write(false);
        sc_start(10, SC_NS);

        assert(banco.leer_r(i) == valores_prueba_gpr[i]);
    }

    // Verificar lectura dual-port combinacional
    r_indice_lectura1.write(0);
    r_indice_lectura2.write(2);
    sc_start(1, SC_NS);
    assert(r_dato_lectura1.read() == 0x12);
    assert(r_dato_lectura2.read() == 0xAB);

    r_indice_lectura1.write(1);
    r_indice_lectura2.write(3);
    sc_start(1, SC_NS);
    assert(r_dato_lectura1.read() == 0x34);
    assert(r_dato_lectura2.read() == 0xCD);
    std::cout << "  [PASS] Escritura síncrona y lectura dual-port de R0-R3 correcta." << std::endl;

    // ------------------------------------------------------------------------
    // 3. Lectura y escritura de registros de dirección (AR0, AR1 - 10 bits)
    // ------------------------------------------------------------------------
    std::cout << "\n--- 3. Registros de dirección AR0 y AR1 (10 bits) ---" << std::endl;
    ar_indice_escritura.write(0);
    ar_dato_escritura.write(0x1A5); // 421 en 10 bits
    ar_habilitar_escritura.write(true);
    sc_start(10, SC_NS);
    ar_habilitar_escritura.write(false);

    ar_indice_escritura.write(1);
    ar_dato_escritura.write(0x3FF); // 1023 (valor máximo de 10 bits)
    ar_habilitar_escritura.write(true);
    sc_start(10, SC_NS);
    ar_habilitar_escritura.write(false);

    ar_indice_lectura.write(0);
    sc_start(1, SC_NS);
    assert(ar_dato_lectura.read() == 0x1A5);

    ar_indice_lectura.write(1);
    sc_start(1, SC_NS);
    assert(ar_dato_lectura.read() == 0x3FF);
    std::cout << "  [PASS] AR0=0x1A5 y AR1=0x3FF preservados y leídos correctamente." << std::endl;

    // ------------------------------------------------------------------------
    // 4. Stack Pointer (SP - 10 bits): PUSH / POP auto-indexing
    // ------------------------------------------------------------------------
    std::cout << "\n--- 4. Stack Pointer (SP - 10 bits) ---" << std::endl;
    assert(sp_salida.read() == 0x200);

    // Simular PUSH: decremento de SP (-1)
    sp_decremento.write(true);
    sc_start(10, SC_NS);
    sp_decremento.write(false);
    sc_start(10, SC_NS);
    assert(sp_salida.read() == 0x1FF);

    // Simular segundo PUSH (-1)
    sp_decremento.write(true);
    sc_start(10, SC_NS);
    sp_decremento.write(false);
    sc_start(10, SC_NS);
    assert(sp_salida.read() == 0x1FE);

    // Simular POP: incremento de SP (+1)
    sp_incremento.write(true);
    sc_start(10, SC_NS);
    sp_incremento.write(false);
    sc_start(10, SC_NS);
    assert(sp_salida.read() == 0x1FF);

    // Escritura directa de SP
    sp_entrada.write(0x180); // Inicio de la región de pila
    sp_habilitar_escritura.write(true);
    sc_start(10, SC_NS);
    sp_habilitar_escritura.write(false);
    sc_start(10, SC_NS);
    assert(sp_salida.read() == 0x180);
    std::cout << "  [PASS] Operaciones de carga, decremento (PUSH) e incremento (POP) de SP verificadas." << std::endl;

    // ------------------------------------------------------------------------
    // 5. Program Counter (PC - 10 bits): Incremento secuencial y Saltos
    // ------------------------------------------------------------------------
    std::cout << "\n--- 5. Program Counter (PC - 10 bits) ---" << std::endl;
    assert(pc_salida.read() == 0x000);

    // Incremento secuencial (+1) por 3 ciclos
    pc_incremento.write(true);
    for (int ciclo = 1; ciclo <= 3; ++ciclo) {
        sc_start(10, SC_NS);
        assert(pc_salida.read() == (uint16_t)ciclo);
    }
    pc_incremento.write(false);
    sc_start(10, SC_NS);

    // Salto arbitrario (Branch / Jump)
    pc_entrada.write(0x250); // Salto a dirección 0x250
    pc_habilitar_escritura.write(true);
    sc_start(10, SC_NS);
    pc_habilitar_escritura.write(false);
    sc_start(10, SC_NS);
    assert(pc_salida.read() == 0x250);
    std::cout << "  [PASS] Incremento secuencial (+1) y salto arbitrario a 0x250 de PC verificados." << std::endl;

    // ------------------------------------------------------------------------
    // 6. Conservación de anchos y truncamiento estricto (8 vs 10 bits)
    // ------------------------------------------------------------------------
    std::cout << "\n--- 6. No intercambiabilidad y truncamiento de 8 y 10 bits ---" << std::endl;
    // GPR (8 bits): Escribir 0x155 (341) debe truncarse a 0x55 (85)
    r_indice_escritura.write(0);
    r_dato_escritura.write(0x155); // Bit 8 activo se trunca
    r_habilitar_escritura.write(true);
    sc_start(10, SC_NS);
    r_habilitar_escritura.write(false);
    sc_start(10, SC_NS);
    assert(banco.leer_r(0) == 0x55);
    std::cout << "  [PASS] R0 truncado estrictamente a 8 bits (0x155 -> 0x55)." << std::endl;

    // AR0 (10 bits): Escribir 0x7FF (2047) debe truncarse a 0x3FF (1023)
    ar_indice_escritura.write(0);
    ar_dato_escritura.write(0x7FF);
    ar_habilitar_escritura.write(true);
    sc_start(10, SC_NS);
    ar_habilitar_escritura.write(false);
    sc_start(10, SC_NS);
    assert(banco.leer_ar(0) == 0x3FF);
    std::cout << "  [PASS] AR0 truncado estrictamente a 10 bits (0x7FF -> 0x3FF)." << std::endl;

    // PC (10 bits): Escribir 0x400 (1024) debe truncarse a 0x000 (0)
    pc_entrada.write(0x400);
    pc_habilitar_escritura.write(true);
    sc_start(10, SC_NS);
    pc_habilitar_escritura.write(false);
    sc_start(10, SC_NS);
    assert(banco.leer_pc() == 0x000);
    std::cout << "  [PASS] PC truncado estrictamente a 10 bits (0x400 -> 0x000)." << std::endl;

    // ------------------------------------------------------------------------
    // 7. Banderas de Estado (Z, C, N, V)
    // ------------------------------------------------------------------------
    std::cout << "\n--- 7. Banderas de Estado de la CPU ---" << std::endl;
    bandera_z_entrada.write(true);
    bandera_c_entrada.write(false);
    bandera_n_entrada.write(true);
    bandera_v_entrada.write(false);
    habilitar_escritura_banderas.write(true);
    sc_start(10, SC_NS);
    habilitar_escritura_banderas.write(false);
    sc_start(10, SC_NS);

    assert(bandera_z_salida.read() == true);
    assert(bandera_c_salida.read() == false);
    assert(bandera_n_salida.read() == true);
    assert(bandera_v_salida.read() == false);
    std::cout << "  [PASS] Banderas Z=1, C=0, N=1, V=0 actualizadas y retenidas correctamente." << std::endl;

    std::cout << "\n==========================================================" << std::endl;
    std::cout << "  RegisterBank: Todas las pruebas pasaron con EXITO!      " << std::endl;
    std::cout << "==========================================================" << std::endl;

    return 0;
}
