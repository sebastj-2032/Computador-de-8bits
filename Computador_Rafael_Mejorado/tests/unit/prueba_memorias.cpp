#include <systemc.h>
#include <cassert>
#include <iostream>
#include <vector>
#include "hardware/memoria/memoria_instrucciones.h"
#include "hardware/memoria/memoria_datos.h"

int sc_main(int argc, char* argv[]) {
    (void)argc;
    (void)argv;

    std::cout << "==========================================================" << std::endl;
    std::cout << "  ByteCompress-8: Test Unitario - Memorias Harvard (1 KiB)" << std::endl;
    std::cout << "==========================================================" << std::endl;

    sc_clock clk("clk", sc_time(bc8::PERIODO_RELOJ_PREDETERMINADO_NS, SC_NS));
    sc_signal<bool> reset("reset");

    // Señales para InstructionMemory
    sc_signal<bc8::direccion_t> mem_instrucciones_direccion("imem_addr");
    sc_signal<bc8::dato_t> mem_instrucciones_dato_salida("imem_data_out");
    sc_signal<bool>        mem_instrucciones_error("imem_error");

    bc8::MemoriaInstrucciones mem_instrucciones("imem_inst");
    mem_instrucciones.direccion(mem_instrucciones_direccion);
    mem_instrucciones.dato_salida(mem_instrucciones_dato_salida);
    mem_instrucciones.error_fuera_rango(mem_instrucciones_error);

    // Señales para DataMemory
    sc_signal<bc8::direccion_t> mem_datos_direccion("dmem_addr");
    sc_signal<bc8::dato_t> mem_datos_dato_entrada("dmem_data_in");
    sc_signal<bool>        mem_datos_habilitar_escritura("dmem_write_en");
    sc_signal<bool>        mem_datos_habilitar_lectura("dmem_read_en");
    sc_signal<bc8::dato_t> mem_datos_dato_salida("dmem_data_out");
    sc_signal<bool>        mem_datos_error("dmem_error");

    bc8::MemoriaDatos mem_datos("dmem_inst");
    mem_datos.clk(clk);
    mem_datos.reset(reset);
    mem_datos.direccion(mem_datos_direccion);
    mem_datos.dato_entrada(mem_datos_dato_entrada);
    mem_datos.habilitar_escritura(mem_datos_habilitar_escritura);
    mem_datos.habilitar_lectura(mem_datos_habilitar_lectura);
    mem_datos.dato_salida(mem_datos_dato_salida);
    mem_datos.error_fuera_rango(mem_datos_error);

    // Reset inicial
    reset.write(true);
    mem_datos_habilitar_escritura.write(false);
    mem_datos_habilitar_lectura.write(false);
    sc_start(15, SC_NS);
    reset.write(false);
    sc_start(10, SC_NS);

    // ------------------------------------------------------------------------
    // 1. Lectura y escritura en la primera (0x000) y última (0x3FF) posición
    // ------------------------------------------------------------------------
    std::cout << "\n--- 1. Primera (0x000) y última posición (0x3FF = 1023) ---" << std::endl;

    // Memoria de Datos: escribir en 0x000 y 0x3FF
    mem_datos.escribir_byte(0x000, 0xA1);
    mem_datos.escribir_byte(0x3FF, 0xB2);

    bool lectura_correcta;
    assert(mem_datos.leer_byte(0x000, lectura_correcta) == 0xA1 && lectura_correcta);
    assert(mem_datos.leer_byte(0x3FF, lectura_correcta) == 0xB2 && lectura_correcta);

    // Memoria de Instrucciones: escribir en 0x000 y 0x3FF
    mem_instrucciones.escribir_byte(0x000, 0xC3);
    mem_instrucciones.escribir_byte(0x3FF, 0xD4);

    assert(mem_instrucciones.leer_byte(0x000, lectura_correcta) == 0xC3 && lectura_correcta);
    assert(mem_instrucciones.leer_byte(0x3FF, lectura_correcta) == 0xD4 && lectura_correcta);

    // Verificar también a través de los puertos SystemC
    mem_instrucciones_direccion.write(0x000);
    sc_start(1, SC_NS);
    assert(mem_instrucciones_dato_salida.read() == 0xC3);
    assert(mem_instrucciones_error.read() == false);

    mem_instrucciones_direccion.write(0x3FF);
    sc_start(1, SC_NS);
    assert(mem_instrucciones_dato_salida.read() == 0xD4);
    assert(mem_instrucciones_error.read() == false);

    mem_datos_direccion.write(0x000);
    mem_datos_habilitar_lectura.write(true);
    sc_start(1, SC_NS);
    assert(mem_datos_dato_salida.read() == 0xA1);
    assert(mem_datos_error.read() == false);

    mem_datos_direccion.write(0x3FF);
    sc_start(1, SC_NS);
    assert(mem_datos_dato_salida.read() == 0xB2);
    assert(mem_datos_error.read() == false);

    std::cout << "  [PASS] Posiciones 0x000 y 0x3FF escritas y leídas con éxito en ambas memorias." << std::endl;

    // ------------------------------------------------------------------------
    // 2. Detección de direcciones fuera de rango (>= 1024 / 0x400)
    // ------------------------------------------------------------------------
    std::cout << "\n--- 2. Detección de accesos fuera de rango ---" << std::endl;

    // Intentar escribir y leer en dirección 1024 (0x400)
    assert(!mem_datos.escribir_byte(1024, 0xFF));
    assert(!mem_instrucciones.escribir_byte(1024, 0xFF));

    mem_datos.leer_byte(1024, lectura_correcta);
    assert(!lectura_correcta);

    mem_instrucciones.leer_byte(1024, lectura_correcta);
    assert(!lectura_correcta);

    // Detección en puertos de SystemC:
    // Nótese: addr_t es sc_uint<10> (0 a 1023). Un desbordamiento en 10 bits se trunca,
    // pero los métodos de acceso verifican si una dirección externa excede 1024.
    assert(bc8::MapaMemoriaDatos::obtener_region(1024) == bc8::RegionMemoria::FUERA_DE_RANGO);
    assert(bc8::MapaMemoriaDatos::obtener_region(2048) == bc8::RegionMemoria::FUERA_DE_RANGO);
    std::cout << "  [PASS] Direcciones >= 1024 rechazadas correctamente por ambos módulos." << std::endl;

    // ------------------------------------------------------------------------
    // 3. Verificación exhaustiva de límites del Mapa de Memoria de Datos
    // ------------------------------------------------------------------------
    std::cout << "\n--- 3. Verificación de límites del Mapa de Memoria de Datos ---" << std::endl;
    // 0x000 - 0x080: Buffer de entrada (129 bytes)
    assert(bc8::MapaMemoriaDatos::obtener_region(0x000) == bc8::RegionMemoria::BUFFER_ENTRADA);
    assert(bc8::MapaMemoriaDatos::obtener_region(0x080) == bc8::RegionMemoria::BUFFER_ENTRADA);
    assert(bc8::MapaMemoriaDatos::TAMANO_BUFFER_ENTRADA == 129);

    // 0x081 - 0x101: Buffer de salida (129 bytes)
    assert(bc8::MapaMemoriaDatos::obtener_region(0x081) == bc8::RegionMemoria::BUFFER_SALIDA);
    assert(bc8::MapaMemoriaDatos::obtener_region(0x101) == bc8::RegionMemoria::BUFFER_SALIDA);
    assert(bc8::MapaMemoriaDatos::TAMANO_BUFFER_SALIDA == 129);

    // 0x102 - 0x17F: Metadatos y variables (126 bytes)
    assert(bc8::MapaMemoriaDatos::obtener_region(0x102) == bc8::RegionMemoria::VARIABLES_METADATOS);
    assert(bc8::MapaMemoriaDatos::obtener_region(0x17F) == bc8::RegionMemoria::VARIABLES_METADATOS);
    assert(bc8::MapaMemoriaDatos::TAMANO_METADATOS == 126);

    // 0x180 - 0x1FF: Pila (128 bytes)
    assert(bc8::MapaMemoriaDatos::obtener_region(0x180) == bc8::RegionMemoria::PILA);
    assert(bc8::MapaMemoriaDatos::obtener_region(0x1FF) == bc8::RegionMemoria::PILA);
    assert(bc8::MapaMemoriaDatos::TAMANO_PILA == 128);

    // 0x200 - 0x3FF: Espacio libre (512 bytes)
    assert(bc8::MapaMemoriaDatos::obtener_region(0x200) == bc8::RegionMemoria::ESPACIO_LIBRE);
    assert(bc8::MapaMemoriaDatos::obtener_region(0x3FF) == bc8::RegionMemoria::ESPACIO_LIBRE);
    assert(bc8::MapaMemoriaDatos::TAMANO_ESPACIO_LIBRE == 512);

    // Verificación de la suma total: 129 + 129 + 126 + 128 + 512 = 1024 bytes
    size_t total_regiones = bc8::MapaMemoriaDatos::TAMANO_BUFFER_ENTRADA +
                           bc8::MapaMemoriaDatos::TAMANO_BUFFER_SALIDA +
                           bc8::MapaMemoriaDatos::TAMANO_METADATOS +
                           bc8::MapaMemoriaDatos::TAMANO_PILA +
                           bc8::MapaMemoriaDatos::TAMANO_ESPACIO_LIBRE;
    assert(total_regiones == 1024);
    std::cout << "  [PASS] Mapa de memoria verificado: 5 regiones contiguas sumando exactamente 1024 bytes." << std::endl;

    // ------------------------------------------------------------------------
    // 4. Independencia estricta entre Memoria de Instrucciones y de Datos (Harvard)
    // ------------------------------------------------------------------------
    std::cout << "\n--- 4. Independencia Harvard entre memorias ---" << std::endl;
    // Escribir valores distintos en la misma dirección en ambas memorias
    const uint16_t direccion_prueba = 0x050; // Dirección dentro del buffer de entrada
    mem_instrucciones.escribir_byte(direccion_prueba, 0xEE); // Código de instrucción
    mem_datos.escribir_byte(direccion_prueba, 0x11); // Dato en RAM

    assert(mem_instrucciones.leer_byte(direccion_prueba, lectura_correcta) == 0xEE);
    assert(mem_datos.leer_byte(direccion_prueba, lectura_correcta) == 0x11);

    // Modificar la memoria de datos y verificar que la de instrucciones NO cambia
    mem_datos.escribir_byte(direccion_prueba, 0x99);
    assert(mem_datos.leer_byte(direccion_prueba, lectura_correcta) == 0x99);
    assert(mem_instrucciones.leer_byte(direccion_prueba, lectura_correcta) == 0xEE); // Sigue intacta

    // Modificar la memoria de instrucciones y verificar que la de datos NO cambia
    mem_instrucciones.escribir_byte(direccion_prueba, 0x77);
    assert(mem_instrucciones.leer_byte(direccion_prueba, lectura_correcta) == 0x77);
    assert(mem_datos.leer_byte(direccion_prueba, lectura_correcta) == 0x99); // Sigue intacta

    std::cout << "  [PASS] Aislamiento físico comprobado: escrituras cruzadas no interfieren entre memorias." << std::endl;

    // ------------------------------------------------------------------------
    // 5. Carga y lectura de un pequeño programa de prueba
    // ------------------------------------------------------------------------
    std::cout << "\n--- 5. Carga y lectura de programa en InstructionMemory ---" << std::endl;

    // Secuencia de prueba (opcodes de demostración)
    // 0x00: LDI R0, 0x42
    // 0x02: MOV R1, R0
    // 0x04: ADD R1, R0
    // 0x06: HALT
    std::vector<uint8_t> programa_prueba = {
        0x10, 0x42, // LDI R0, 0x42
        0x20, 0x01, // MOV R1, R0
        0x30, 0x01, // ADD R1, R0
        0xFF, 0x00  // HALT
    };

    mem_instrucciones.clear();
    bool cargado = mem_instrucciones.cargar_programa(programa_prueba, 0x000);
    assert(cargado);

    // Leer byte a byte simulando el avance del Program Counter (PC)
    for (size_t pc = 0; pc < programa_prueba.size(); ++pc) {
        mem_instrucciones_direccion.write(pc);
        sc_start(1, SC_NS);
        assert(mem_instrucciones_dato_salida.read() == programa_prueba[pc]);
    }

    // Probar lectura de palabras de 16 bits (Little Endian)
    uint16_t inst0 = mem_instrucciones.leer_palabra(0x000, lectura_correcta);
    assert(lectura_correcta && inst0 == 0x4210); // 0x10 en byte 0, 0x42 en byte 1

    uint16_t inst1 = mem_instrucciones.leer_palabra(0x002, lectura_correcta);
    assert(lectura_correcta && inst1 == 0x0120);

    std::cout << "  [PASS] Programa cargado y ejecutado/leído secuencialmente con éxito." << std::endl;

    std::cout << "\n==========================================================" << std::endl;
    std::cout << "  Memorias Harvard: Todas las pruebas pasaron con EXITO!  " << std::endl;
    std::cout << "==========================================================" << std::endl;

    return 0;
}
