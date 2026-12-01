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
SC_MODULE(MemoriaInstrucciones) {
    // Puertos
    sc_in<direccion_t>  direccion;                 // Bus de dirección de 10 bits
    sc_out<dato_t> dato_salida;             // Byte de instrucción leído
    sc_out<bool>   error_fuera_rango;   // Indicador de violación de rango

    // Evento interno para refrescar lecturas tras cargas de memoria
    sc_event evento_actualizacion_memoria;

    // Almacenamiento interno de 1024 bytes
    std::array<uint8_t, TAMANO_MEM_INSTRUCCIONES_BYTES> almacenamiento;

    // Proceso combinacional de lectura continua
    void proceso_lectura() {
        direccion_cruda_t direccion_cruda = (direccion_cruda_t)direccion.read();
        if (direccion_cruda >= TAMANO_MEM_INSTRUCCIONES_BYTES) {
            error_fuera_rango.write(true);
            dato_salida.write(0x00);
        } else {
            error_fuera_rango.write(false);
            dato_salida.write(almacenamiento[direccion_cruda]);
        }
    }

    // --- Mecanismos de Carga de Programas ---

    // Carga un vector de bytes a partir de la dirección inicial indicada
    bool cargar_programa(const std::vector<uint8_t>& programa, size_t direccion_inicio = 0) {
        if (direccion_inicio + programa.size() > TAMANO_MEM_INSTRUCCIONES_BYTES) {
            std::cerr << "[InstructionMemory] Error: El programa excede la capacidad de 1 KiB ("
                      << (direccion_inicio + programa.size()) << " > " << TAMANO_MEM_INSTRUCCIONES_BYTES << ")" 
                      << std::endl;
            return false;
        }

        for (size_t i = 0; i < programa.size(); ++i) {
            almacenamiento[direccion_inicio + i] = programa[i];
        }
        evento_actualizacion_memoria.notify(SC_ZERO_TIME);
        return true;
    }

    // Carga un arreglo plano de bytes
    bool cargar_programa(const uint8_t* datos, size_t longitud, size_t direccion_inicio = 0) {
        if (!datos || (direccion_inicio + longitud > TAMANO_MEM_INSTRUCCIONES_BYTES)) {
            return false;
        }
        for (size_t i = 0; i < longitud; ++i) {
            almacenamiento[direccion_inicio + i] = datos[i];
        }
        evento_actualizacion_memoria.notify(SC_ZERO_TIME);
        return true;
    }

    // Escritura directa de byte (para inicialización / cargador)
    bool escribir_byte(direccion_cruda_t direccion_destino, uint8_t valor) {
        if (direccion_destino >= TAMANO_MEM_INSTRUCCIONES_BYTES) {
            return false; // Fuera de rango
        }
        almacenamiento[direccion_destino] = valor;
        evento_actualizacion_memoria.notify(SC_ZERO_TIME);
        return true;
    }

    // Lectura directa de byte por software / CPU
    uint8_t leer_byte(direccion_cruda_t direccion_destino, bool& exito) const {
        if (direccion_destino >= TAMANO_MEM_INSTRUCCIONES_BYTES) {
            exito = false;
            return 0x00;
        }
        exito = true;
        return almacenamiento[direccion_destino];
    }

    // Lectura de palabra de 16 bits (Little Endian)
    uint16_t leer_palabra(direccion_cruda_t direccion_destino, bool& exito) const {
        if ((size_t)direccion_destino + 1 >= TAMANO_MEM_INSTRUCCIONES_BYTES) {
            exito = false;
            return 0x0000;
        }
        exito = true;
        return (uint16_t)(almacenamiento[direccion_destino] | (almacenamiento[direccion_destino + 1] << 8));
    }

    // Limpia la memoria con ceros
    void clear() {
        almacenamiento.fill(0x00);
        evento_actualizacion_memoria.notify(SC_ZERO_TIME);
    }

    SC_CTOR(MemoriaInstrucciones) {
        clear();
        SC_METHOD(proceso_lectura);
        sensitive << direccion << evento_actualizacion_memoria;
    }
};

} // namespace bc8

#endif // BYTECOMPRESS8_INSTRUCTION_MEMORY_H
