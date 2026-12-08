#ifndef BYTECOMPRESS8_COMPUTADOR_H
#define BYTECOMPRESS8_COMPUTADOR_H

#include <systemc.h>
#include <cstdint>
#include <vector>
#include "hardware/comun/tipos.h"
#include "hardware/cpu/cpu.h"
#include "hardware/memoria/memoria_instrucciones.h"
#include "hardware/memoria/memoria_datos.h"
#include "hardware/perifericos/flujo_bytes.h"

namespace bc8 {

// ============================================================================
// Computador ByteCompress-8: CPU + memorias Harvard + periferico de E/S.
//
// Este modulo concentra el cableado que antes repetian `sim/simulacion.cpp` y
// `tools/ejecutor_bc8.cpp`. Los buses y senales de estado son publicos para
// que las trazas VCD y las pruebas puedan observarlos.
// ============================================================================
SC_MODULE(Computador) {
    sc_clock reloj{"reloj", sc_time(PERIODO_RELOJ_PREDETERMINADO_NS, SC_NS)};
    sc_signal<bool> reinicio{"reinicio"};

    // Bus de instrucciones
    sc_signal<direccion_t> direccion_instruccion{"direccion_instruccion"};
    sc_signal<dato_t> dato_instruccion{"dato_instruccion"};
    sc_signal<bool> error_rango_instruccion{"error_rango_instruccion"};

    // Bus de datos
    sc_signal<direccion_t> direccion_datos{"direccion_datos"};
    sc_signal<dato_t> dato_escritura_datos{"dato_escritura_datos"};
    sc_signal<bool> habilitar_lectura_datos{"habilitar_lectura_datos"};
    sc_signal<bool> habilitar_escritura_datos{"habilitar_escritura_datos"};
    sc_signal<dato_t> dato_lectura_datos{"dato_lectura_datos"};
    sc_signal<bool> error_rango_datos{"error_rango_datos"};

    // Bus de E/S aislada
    sc_signal<sc_dt::sc_uint<8>> puerto_io{"puerto_io"};
    sc_signal<dato_t> dato_escritura_io{"dato_escritura_io"};
    sc_signal<bool> habilitar_lectura_io{"habilitar_lectura_io"};
    sc_signal<bool> habilitar_escritura_io{"habilitar_escritura_io"};
    sc_signal<dato_t> dato_lectura_io{"dato_lectura_io"};

    // Estado de la CPU
    sc_signal<bool> detenida{"detenida"};
    sc_signal<bool> error_instruccion{"error_instruccion"};
    sc_signal<bool> error_direccion_instruccion{"error_direccion_instruccion"};
    sc_signal<bool> error_pila{"error_pila"};

    // Componentes
    MemoriaInstrucciones memoria_instrucciones{"memoria_instrucciones"};
    MemoriaDatos memoria_datos{"memoria_datos"};
    Cpu cpu{"cpu"};
    ByteStreamIO flujo_bytes{"flujo_bytes"};

    SC_CTOR(Computador) {
        conectar();
    }

    void conectar() {
        memoria_instrucciones.direccion(direccion_instruccion);
        memoria_instrucciones.dato_salida(dato_instruccion);
        memoria_instrucciones.error_fuera_rango(error_rango_instruccion);

        memoria_datos.clk(reloj);
        memoria_datos.reset(reinicio);
        memoria_datos.direccion(direccion_datos);
        memoria_datos.dato_entrada(dato_escritura_datos);
        memoria_datos.habilitar_escritura(habilitar_escritura_datos);
        memoria_datos.habilitar_lectura(habilitar_lectura_datos);
        memoria_datos.dato_salida(dato_lectura_datos);
        memoria_datos.error_fuera_rango(error_rango_datos);

        cpu.clk(reloj);
        cpu.reset(reinicio);
        cpu.direccion_instruccion(direccion_instruccion);
        cpu.dato_instruccion(dato_instruccion);
        cpu.direccion_datos(direccion_datos);
        cpu.dato_escritura_datos(dato_escritura_datos);
        cpu.habilitar_lectura_datos(habilitar_lectura_datos);
        cpu.habilitar_escritura_datos(habilitar_escritura_datos);
        cpu.dato_lectura_datos(dato_lectura_datos);
        cpu.puerto_io(puerto_io);
        cpu.dato_escritura_io(dato_escritura_io);
        cpu.habilitar_lectura_io(habilitar_lectura_io);
        cpu.habilitar_escritura_io(habilitar_escritura_io);
        cpu.dato_lectura_io(dato_lectura_io);
        cpu.detenida(detenida);
        cpu.error_instruccion(error_instruccion);
        cpu.error_direccion_instruccion(error_direccion_instruccion);
        cpu.error_pila(error_pila);

        flujo_bytes.clk(reloj);
        flujo_bytes.reset(reinicio);
        flujo_bytes.puerto(puerto_io);
        flujo_bytes.dato_escritura_cpu(dato_escritura_io);
        flujo_bytes.habilitar_lectura_cpu(habilitar_lectura_io);
        flujo_bytes.habilitar_escritura_cpu(habilitar_escritura_io);
        flujo_bytes.dato_lectura_cpu(dato_lectura_io);
    }

    // Carga una imagen ISA en la memoria de instrucciones.
    bool cargar_programa(const std::vector<uint8_t>& programa) {
        memoria_instrucciones.clear();
        return memoria_instrucciones.cargar_programa(programa);
    }

    // Aplica reset durante 20 ns y lo libera, dejando el sistema listo.
    void reiniciar() {
        reinicio.write(true);
        sc_start(20, SC_NS);
        reinicio.write(false);
        sc_start(1, SC_NS);
    }

    // Avanza un ciclo de reloj.
    void paso() {
        sc_start(PERIODO_RELOJ_PREDETERMINADO_NS, SC_NS);
    }

    bool ejecutando() const { return !detenida.read(); }

    bool tiene_error() const {
        return error_instruccion.read() || error_direccion_instruccion.read() ||
               error_pila.read();
    }

    uint8_t leer_registro(uint8_t indice) const { return cpu.leer_registro(indice); }
    uint16_t leer_pc() const { return cpu.leer_contador_programa(); }
};

} // namespace bc8

#endif // BYTECOMPRESS8_COMPUTADOR_H
