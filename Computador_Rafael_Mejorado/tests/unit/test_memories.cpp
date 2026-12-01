#include <systemc.h>
#include <cassert>
#include <iostream>
#include <vector>
#include "hardware/memory/instruction_memory.h"
#include "hardware/memory/data_memory.h"

int sc_main(int argc, char* argv[]) {
    (void)argc;
    (void)argv;

    std::cout << "==========================================================" << std::endl;
    std::cout << "  ByteCompress-8: Test Unitario - Memorias Harvard (1 KiB)" << std::endl;
    std::cout << "==========================================================" << std::endl;

    sc_clock clk("clk", sc_time(bc8::DEFAULT_CLOCK_PERIOD_NS, SC_NS));
    sc_signal<bool> reset("reset");

    // Señales para InstructionMemory
    sc_signal<bc8::addr_t> imem_addr("imem_addr");
    sc_signal<bc8::data_t> imem_data_out("imem_data_out");
    sc_signal<bool>        imem_error("imem_error");

    bc8::InstructionMemory imem("imem_inst");
    imem.addr(imem_addr);
    imem.data_out(imem_data_out);
    imem.error_out_of_range(imem_error);

    // Señales para DataMemory
    sc_signal<bc8::addr_t> dmem_addr("dmem_addr");
    sc_signal<bc8::data_t> dmem_data_in("dmem_data_in");
    sc_signal<bool>        dmem_write_en("dmem_write_en");
    sc_signal<bool>        dmem_read_en("dmem_read_en");
    sc_signal<bc8::data_t> dmem_data_out("dmem_data_out");
    sc_signal<bool>        dmem_error("dmem_error");

    bc8::DataMemory dmem("dmem_inst");
    dmem.clk(clk);
    dmem.reset(reset);
    dmem.addr(dmem_addr);
    dmem.data_in(dmem_data_in);
    dmem.write_en(dmem_write_en);
    dmem.read_en(dmem_read_en);
    dmem.data_out(dmem_data_out);
    dmem.error_out_of_range(dmem_error);

    // Reset inicial
    reset.write(true);
    dmem_write_en.write(false);
    dmem_read_en.write(false);
    sc_start(15, SC_NS);
    reset.write(false);
    sc_start(10, SC_NS);

    // ------------------------------------------------------------------------
    // 1. Lectura y escritura en la primera (0x000) y última (0x3FF) posición
    // ------------------------------------------------------------------------
    std::cout << "\n--- 1. Primera (0x000) y última posición (0x3FF = 1023) ---" << std::endl;

    // Memoria de Datos: escribir en 0x000 y 0x3FF
    dmem.write_byte(0x000, 0xA1);
    dmem.write_byte(0x3FF, 0xB2);

    bool ok_read;
    assert(dmem.read_byte(0x000, ok_read) == 0xA1 && ok_read);
    assert(dmem.read_byte(0x3FF, ok_read) == 0xB2 && ok_read);

    // Memoria de Instrucciones: escribir en 0x000 y 0x3FF
    imem.write_byte(0x000, 0xC3);
    imem.write_byte(0x3FF, 0xD4);

    assert(imem.read_byte(0x000, ok_read) == 0xC3 && ok_read);
    assert(imem.read_byte(0x3FF, ok_read) == 0xD4 && ok_read);

    // Verificar también a través de los puertos SystemC
    imem_addr.write(0x000);
    sc_start(1, SC_NS);
    assert(imem_data_out.read() == 0xC3);
    assert(imem_error.read() == false);

    imem_addr.write(0x3FF);
    sc_start(1, SC_NS);
    assert(imem_data_out.read() == 0xD4);
    assert(imem_error.read() == false);

    dmem_addr.write(0x000);
    dmem_read_en.write(true);
    sc_start(1, SC_NS);
    assert(dmem_data_out.read() == 0xA1);
    assert(dmem_error.read() == false);

    dmem_addr.write(0x3FF);
    sc_start(1, SC_NS);
    assert(dmem_data_out.read() == 0xB2);
    assert(dmem_error.read() == false);

    std::cout << "  [PASS] Posiciones 0x000 y 0x3FF escritas y leídas con éxito en ambas memorias." << std::endl;

    // ------------------------------------------------------------------------
    // 2. Detección de direcciones fuera de rango (>= 1024 / 0x400)
    // ------------------------------------------------------------------------
    std::cout << "\n--- 2. Detección de accesos fuera de rango ---" << std::endl;

    // Intentar escribir y leer en dirección 1024 (0x400)
    assert(!dmem.write_byte(1024, 0xFF));
    assert(!imem.write_byte(1024, 0xFF));

    dmem.read_byte(1024, ok_read);
    assert(!ok_read);

    imem.read_byte(1024, ok_read);
    assert(!ok_read);

    // Detección en puertos de SystemC:
    // Nótese: addr_t es sc_uint<10> (0 a 1023). Un desbordamiento en 10 bits se trunca,
    // pero los métodos de acceso verifican si una dirección externa excede 1024.
    assert(bc8::DataMemoryMap::get_region(1024) == bc8::MemoryRegion::OUT_OF_BOUNDS);
    assert(bc8::DataMemoryMap::get_region(2048) == bc8::MemoryRegion::OUT_OF_BOUNDS);
    std::cout << "  [PASS] Direcciones >= 1024 rechazadas correctamente por ambos módulos." << std::endl;

    // ------------------------------------------------------------------------
    // 3. Verificación exhaustiva de límites del Mapa de Memoria de Datos
    // ------------------------------------------------------------------------
    std::cout << "\n--- 3. Verificación de límites del Mapa de Memoria de Datos ---" << std::endl;
    // 0x000 - 0x080: Buffer de entrada (129 bytes)
    assert(bc8::DataMemoryMap::get_region(0x000) == bc8::MemoryRegion::INPUT_BUFFER);
    assert(bc8::DataMemoryMap::get_region(0x080) == bc8::MemoryRegion::INPUT_BUFFER);
    assert(bc8::DataMemoryMap::INPUT_BUFFER_SIZE == 129);

    // 0x081 - 0x101: Buffer de salida (129 bytes)
    assert(bc8::DataMemoryMap::get_region(0x081) == bc8::MemoryRegion::OUTPUT_BUFFER);
    assert(bc8::DataMemoryMap::get_region(0x101) == bc8::MemoryRegion::OUTPUT_BUFFER);
    assert(bc8::DataMemoryMap::OUTPUT_BUFFER_SIZE == 129);

    // 0x102 - 0x17F: Metadatos y variables (126 bytes)
    assert(bc8::DataMemoryMap::get_region(0x102) == bc8::MemoryRegion::METADATA_VARS);
    assert(bc8::DataMemoryMap::get_region(0x17F) == bc8::MemoryRegion::METADATA_VARS);
    assert(bc8::DataMemoryMap::METADATA_SIZE == 126);

    // 0x180 - 0x1FF: Pila (128 bytes)
    assert(bc8::DataMemoryMap::get_region(0x180) == bc8::MemoryRegion::STACK);
    assert(bc8::DataMemoryMap::get_region(0x1FF) == bc8::MemoryRegion::STACK);
    assert(bc8::DataMemoryMap::STACK_SIZE == 128);

    // 0x200 - 0x3FF: Espacio libre (512 bytes)
    assert(bc8::DataMemoryMap::get_region(0x200) == bc8::MemoryRegion::FREE_SPACE);
    assert(bc8::DataMemoryMap::get_region(0x3FF) == bc8::MemoryRegion::FREE_SPACE);
    assert(bc8::DataMemoryMap::FREE_SPACE_SIZE == 512);

    // Verificación de la suma total: 129 + 129 + 126 + 128 + 512 = 1024 bytes
    size_t total_regions = bc8::DataMemoryMap::INPUT_BUFFER_SIZE +
                           bc8::DataMemoryMap::OUTPUT_BUFFER_SIZE +
                           bc8::DataMemoryMap::METADATA_SIZE +
                           bc8::DataMemoryMap::STACK_SIZE +
                           bc8::DataMemoryMap::FREE_SPACE_SIZE;
    assert(total_regions == 1024);
    std::cout << "  [PASS] Mapa de memoria verificado: 5 regiones contiguas sumando exactamente 1024 bytes." << std::endl;

    // ------------------------------------------------------------------------
    // 4. Independencia estricta entre Memoria de Instrucciones y de Datos (Harvard)
    // ------------------------------------------------------------------------
    std::cout << "\n--- 4. Independencia Harvard entre memorias ---" << std::endl;
    // Escribir valores distintos en la misma dirección en ambas memorias
    const uint16_t test_addr = 0x050; // Dirección dentro del buffer de entrada
    imem.write_byte(test_addr, 0xEE); // Código de instrucción
    dmem.write_byte(test_addr, 0x11); // Dato en RAM

    assert(imem.read_byte(test_addr, ok_read) == 0xEE);
    assert(dmem.read_byte(test_addr, ok_read) == 0x11);

    // Modificar la memoria de datos y verificar que la de instrucciones NO cambia
    dmem.write_byte(test_addr, 0x99);
    assert(dmem.read_byte(test_addr, ok_read) == 0x99);
    assert(imem.read_byte(test_addr, ok_read) == 0xEE); // Sigue intacta

    // Modificar la memoria de instrucciones y verificar que la de datos NO cambia
    imem.write_byte(test_addr, 0x77);
    assert(imem.read_byte(test_addr, ok_read) == 0x77);
    assert(dmem.read_byte(test_addr, ok_read) == 0x99); // Sigue intacta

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
    std::vector<uint8_t> test_program = {
        0x10, 0x42, // LDI R0, 0x42
        0x20, 0x01, // MOV R1, R0
        0x30, 0x01, // ADD R1, R0
        0xFF, 0x00  // HALT
    };

    imem.clear();
    bool loaded = imem.load_program(test_program, 0x000);
    assert(loaded);

    // Leer byte a byte simulando el avance del Program Counter (PC)
    for (size_t pc = 0; pc < test_program.size(); ++pc) {
        imem_addr.write(pc);
        sc_start(1, SC_NS);
        assert(imem_data_out.read() == test_program[pc]);
    }

    // Probar lectura de palabras de 16 bits (Little Endian)
    uint16_t inst0 = imem.read_word(0x000, ok_read);
    assert(ok_read && inst0 == 0x4210); // 0x10 en byte 0, 0x42 en byte 1

    uint16_t inst1 = imem.read_word(0x002, ok_read);
    assert(ok_read && inst1 == 0x0120);

    std::cout << "  [PASS] Programa cargado y ejecutado/leído secuencialmente con éxito." << std::endl;

    std::cout << "\n==========================================================" << std::endl;
    std::cout << "  Memorias Harvard: Todas las pruebas pasaron con EXITO!  " << std::endl;
    std::cout << "==========================================================" << std::endl;

    return 0;
}
