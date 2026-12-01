#ifndef BYTECOMPRESS8_INSTRUCTION_MEMORY_H
#define BYTECOMPRESS8_INSTRUCTION_MEMORY_H

#include <systemc.h>
#include <array>
#include <vector>
#include <cstdint>
#include <iostream>
#include "hardware/common/types.h"

namespace bc8 {

// ============================================================================
// Memoria de Instrucciones de ByteCompress-8 (Organización Harvard)
// - Capacidad: exactamente 1 KiB (1024 bytes)
// - Direccionamiento: 10 bits (0x000 - 0x3FF)
// - Direccionable por byte
// - Mecanismo de carga de programas externo (Firmware / Flash simulada)
// - Detección de accesos fuera de rango (>= 1024)
// ============================================================================
SC_MODULE(InstructionMemory) {
    // Puertos
    sc_in<addr_t>  addr;                 // Bus de dirección de 10 bits
    sc_out<data_t> data_out;             // Byte de instrucción leído
    sc_out<bool>   error_out_of_range;   // Indicador de violación de rango

    // Evento interno para refrescar lecturas tras cargas de memoria
    sc_event mem_update_event;

    // Almacenamiento interno de 1024 bytes
    std::array<uint8_t, INSTR_MEM_SIZE_BYTES> storage;

    // Proceso combinacional de lectura continua
    void read_process() {
        raw_addr_t raw_a = (raw_addr_t)addr.read();
        if (raw_a >= INSTR_MEM_SIZE_BYTES) {
            error_out_of_range.write(true);
            data_out.write(0x00);
        } else {
            error_out_of_range.write(false);
            data_out.write(storage[raw_a]);
        }
    }

    // --- Mecanismos de Carga de Programas ---

    // Carga un vector de bytes a partir de la dirección inicial indicada
    bool load_program(const std::vector<uint8_t>& program, size_t start_addr = 0) {
        if (start_addr + program.size() > INSTR_MEM_SIZE_BYTES) {
            std::cerr << "[InstructionMemory] Error: El programa excede la capacidad de 1 KiB ("
                      << (start_addr + program.size()) << " > " << INSTR_MEM_SIZE_BYTES << ")" 
                      << std::endl;
            return false;
        }

        for (size_t i = 0; i < program.size(); ++i) {
            storage[start_addr + i] = program[i];
        }
        mem_update_event.notify(SC_ZERO_TIME);
        return true;
    }

    // Carga un arreglo plano de bytes
    bool load_program(const uint8_t* data, size_t len, size_t start_addr = 0) {
        if (!data || (start_addr + len > INSTR_MEM_SIZE_BYTES)) {
            return false;
        }
        for (size_t i = 0; i < len; ++i) {
            storage[start_addr + i] = data[i];
        }
        mem_update_event.notify(SC_ZERO_TIME);
        return true;
    }

    // Escritura directa de byte (para inicialización / cargador)
    bool write_byte(raw_addr_t target_addr, uint8_t value) {
        if (target_addr >= INSTR_MEM_SIZE_BYTES) {
            return false; // Fuera de rango
        }
        storage[target_addr] = value;
        mem_update_event.notify(SC_ZERO_TIME);
        return true;
    }

    // Lectura directa de byte por software / CPU
    uint8_t read_byte(raw_addr_t target_addr, bool& success) const {
        if (target_addr >= INSTR_MEM_SIZE_BYTES) {
            success = false;
            return 0x00;
        }
        success = true;
        return storage[target_addr];
    }

    // Lectura de palabra de 16 bits (Little Endian)
    uint16_t read_word(raw_addr_t target_addr, bool& success) const {
        if ((size_t)target_addr + 1 >= INSTR_MEM_SIZE_BYTES) {
            success = false;
            return 0x0000;
        }
        success = true;
        return (uint16_t)(storage[target_addr] | (storage[target_addr + 1] << 8));
    }

    // Limpia la memoria con ceros
    void clear() {
        storage.fill(0x00);
        mem_update_event.notify(SC_ZERO_TIME);
    }

    SC_CTOR(InstructionMemory) {
        clear();
        SC_METHOD(read_process);
        sensitive << addr << mem_update_event;
    }
};

} // namespace bc8

#endif // BYTECOMPRESS8_INSTRUCTION_MEMORY_H
