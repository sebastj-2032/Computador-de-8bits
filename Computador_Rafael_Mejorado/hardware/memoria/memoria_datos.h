#ifndef BYTECOMPRESS8_DATA_MEMORY_H
#define BYTECOMPRESS8_DATA_MEMORY_H

#include <systemc.h>
#include <array>
#include <cstdint>
#include <iostream>
#include "hardware/comun/tipos.h"
#include "hardware/comun/mapa_memoria.h"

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
SC_MODULE(MemoriaDatos) {
    // Puertos
    sc_in<bool>    clk;
    sc_in<bool>    reset;

    sc_in<direccion_t>  direccion;                 // Bus de dirección de 10 bits
    sc_in<dato_t>  dato_entrada;              // Bus de datos de entrada (8 bits)
    sc_in<bool>    habilitar_escritura;             // Habilitador de escritura
    sc_in<bool>    habilitar_lectura;              // Habilitador de lectura

    sc_out<dato_t> dato_salida;             // Bus de datos de salida (8 bits)
    sc_out<bool>   error_fuera_rango;   // Indicador de dirección fuera de límite

    // Evento interno para refrescar la lectura tras escrituras
    sc_event evento_actualizacion_memoria;

    // Almacenamiento interno de 1024 bytes (RAM)
    std::array<uint8_t, TAMANO_MEM_DATOS_BYTES> almacenamiento;

    // Proceso combinacional de lectura continua / control de errores
    void proceso_lectura() {
        direccion_cruda_t direccion_cruda = (direccion_cruda_t)direccion.read();
        if (direccion_cruda >= TAMANO_MEM_DATOS_BYTES) {
            error_fuera_rango.write(true);
            dato_salida.write(0x00);
        } else {
            error_fuera_rango.write(false);
            if (habilitar_lectura.read() == true) {
                dato_salida.write(almacenamiento[direccion_cruda]);
            } else {
                dato_salida.write(0x00);
            }
        }
    }

    // Proceso síncrono de escritura al flanco de subida de reloj
    void proceso_escritura() {
        if (reset.read() == true) {
            clear();
            return;
        }

        if (habilitar_escritura.read() == true) {
            direccion_cruda_t direccion_cruda = (direccion_cruda_t)direccion.read();
            if (direccion_cruda < TAMANO_MEM_DATOS_BYTES) {
                almacenamiento[direccion_cruda] = (uint8_t)dato_entrada.read();
                evento_actualizacion_memoria.notify(SC_ZERO_TIME);
            }
        }
    }

    // --- Métodos de acceso directo para inspección y pruebas ---

    // Escritura directa de byte
    bool escribir_byte(direccion_cruda_t direccion_destino, uint8_t valor) {
        if (direccion_destino >= TAMANO_MEM_DATOS_BYTES) {
            return false; // Fuera de rango
        }
        almacenamiento[direccion_destino] = valor;
        evento_actualizacion_memoria.notify(SC_ZERO_TIME);
        return true;
    }

    // Lectura directa de byte
    uint8_t leer_byte(direccion_cruda_t direccion_destino, bool& exito) const {
        if (direccion_destino >= TAMANO_MEM_DATOS_BYTES) {
            exito = false;
            return 0x00;
        }
        exito = true;
        return almacenamiento[direccion_destino];
    }

    // Consulta de región de memoria correspondiente a la dirección
    RegionMemoria::Tipo obtener_region(direccion_cruda_t direccion_destino) const {
        return MapaMemoriaDatos::obtener_region(direccion_destino);
    }

    // Limpia la memoria RAM con ceros
    void clear() {
        almacenamiento.fill(0x00);
        evento_actualizacion_memoria.notify(SC_ZERO_TIME);
    }

    SC_CTOR(MemoriaDatos) {
        clear();

        SC_METHOD(proceso_escritura);
        sensitive << clk.pos();
        sensitive << reset;

        SC_METHOD(proceso_lectura);
        sensitive << direccion << habilitar_lectura << evento_actualizacion_memoria;
    }
};

} // namespace bc8

#endif // BYTECOMPRESS8_DATA_MEMORY_H
