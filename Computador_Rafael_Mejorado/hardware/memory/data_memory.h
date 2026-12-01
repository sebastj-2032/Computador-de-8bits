#ifndef BYTECOMPRESS8_DATA_MEMORY_H
#define BYTECOMPRESS8_DATA_MEMORY_H

#include <systemc.h>
#include <array>
#include <cstdint>
#include <iostream>
#include "hardware/common/types.h"

namespace bc8 {

// ============================================================================
// Memoria de Datos de ByteCompress-8 (Organización Harvard)
// - Capacidad: exactamente 1 KiB (1024 bytes)
// - Direccionamiento: 10 bits (0x000 - 0x3FF)
// - Direccionable por byte
// - Soporta operaciones síncronas de lectura y escritura
// - Integra la segmentación del Mapa de Memoria de Datos de referencia
// - Detección de accesos fuera de rango (>= 1024)
// ============================================================================
SC_MODULE(DataMemory) {
    // Puertos
    sc_in<bool>    clk;
    sc_in<bool>    reset;

    sc_in<addr_t>  addr;                 // Bus de dirección de 10 bits
    sc_in<data_t>  data_in;              // Bus de datos de entrada (8 bits)
    sc_in<bool>    write_en;             // Habilitador de escritura
    sc_in<bool>    read_en;              // Habilitador de lectura

    sc_out<data_t> data_out;             // Bus de datos de salida (8 bits)
    sc_out<bool>   error_out_of_range;   // Indicador de dirección fuera de límite

    // Evento interno para refrescar la lectura tras escrituras
    sc_event mem_update_event;

    // Almacenamiento interno de 1024 bytes (RAM)
    std::array<uint8_t, DATA_MEM_SIZE_BYTES> storage;

    // Proceso combinacional de lectura continua / control de errores
    void read_process() {
        raw_addr_t raw_a = (raw_addr_t)addr.read();
        if (raw_a >= DATA_MEM_SIZE_BYTES) {
            error_out_of_range.write(true);
            data_out.write(0x00);
        } else {
            error_out_of_range.write(false);
            if (read_en.read() == true) {
                data_out.write(storage[raw_a]);
            } else {
                data_out.write(0x00);
            }
        }
    }

    // Proceso síncrono de escritura al flanco de subida de reloj
    void write_process() {
        if (reset.read() == true) {
            clear();
            return;
        }

        if (write_en.read() == true) {
            raw_addr_t raw_a = (raw_addr_t)addr.read();
            if (raw_a < DATA_MEM_SIZE_BYTES) {
                storage[raw_a] = (uint8_t)data_in.read();
                mem_update_event.notify(SC_ZERO_TIME);
            }
        }
    }

    // --- Métodos de acceso directo para inspección y pruebas ---

    // Escritura directa de byte
    bool write_byte(raw_addr_t target_addr, uint8_t value) {
        if (target_addr >= DATA_MEM_SIZE_BYTES) {
            return false; // Fuera de rango
        }
        storage[target_addr] = value;
        mem_update_event.notify(SC_ZERO_TIME);
        return true;
    }

    // Lectura directa de byte
    uint8_t read_byte(raw_addr_t target_addr, bool& success) const {
        if (target_addr >= DATA_MEM_SIZE_BYTES) {
            success = false;
            return 0x00;
        }
        success = true;
        return storage[target_addr];
    }

    // Consulta de región de memoria correspondiente a la dirección
    MemoryRegion::Type get_region(raw_addr_t target_addr) const {
        return DataMemoryMap::get_region(target_addr);
    }

    // Limpia la memoria RAM con ceros
    void clear() {
        storage.fill(0x00);
        mem_update_event.notify(SC_ZERO_TIME);
    }

    SC_CTOR(DataMemory) {
        clear();

        SC_METHOD(write_process);
        sensitive << clk.pos();
        sensitive << reset;

        SC_METHOD(read_process);
        sensitive << addr << read_en << mem_update_event;
    }
};

} // namespace bc8

#endif // BYTECOMPRESS8_DATA_MEMORY_H
