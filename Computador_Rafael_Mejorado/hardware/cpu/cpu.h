#ifndef BYTECOMPRESS8_CPU_H
#define BYTECOMPRESS8_CPU_H

#include <array>
#include <cstdint>
#include <systemc.h>
#include "hardware/common/types.h"
#include "hardware/cpu/alu8.h"
#include "hardware/cpu/decoder.h"
#include "hardware/cpu/register_bank.h"

namespace bc8 {

enum class EstadoCpu : uint8_t {
    INACTIVA = 0,
    EJECUTAR,
    LEER_MEMORIA,
    CONFIRMAR_MEMORIA,
    ESCRIBIR_MEMORIA,
    ESCRIBIR_PILA,
    LEER_PILA,
    CONFIRMAR_PILA,
    LLAMADA_ALTA,
    LLAMADA_BAJA,
    CONFIRMAR_LLAMADA,
    RETORNO_BAJO,
    RETORNO_ALTO,
    CONFIRMAR_RETORNO,
    LEER_IO,
    CONFIRMAR_LEER_IO,
    ESCRIBIR_IO,
    DETENIDA
};

enum class EstadoBusqueda : uint8_t {
    ESPERAR_RANURA = 0,
    BUSCAR_PRIMERO,
    BUSCAR_SEGUNDO,
    BUSCAR_TERCERO
};

SC_MODULE(Cpu) {
    sc_in<bool> clk;
    sc_in<bool> reset;

    sc_out<direccion_t> direccion_instruccion;
    sc_in<dato_t> dato_instruccion;

    sc_out<direccion_t> direccion_datos;
    sc_out<dato_t> dato_escritura_datos;
    sc_out<bool> habilitar_lectura_datos;
    sc_out<bool> habilitar_escritura_datos;
    sc_in<dato_t> dato_lectura_datos;

    sc_out<sc_dt::sc_uint<8>> puerto_io;
    sc_out<dato_t> dato_escritura_io;
    sc_out<bool> habilitar_lectura_io;
    sc_out<bool> habilitar_escritura_io;
    sc_in<dato_t> dato_lectura_io;

    sc_out<bool> detenida;
    sc_out<bool> error_instruccion;
    sc_out<bool> error_direccion_instruccion;
    sc_out<bool> error_pila;

    // Puertos opcionales para integracion binucleo (bus compartido, MMU e IRQ).
    // Si no se conectan, before_end_of_elaboration() los enlaza a valores por defecto.
    static constexpr uint16_t VECTOR_INT = 0x002;
    sc_in<bool>  concesion_bus{"concesion_bus"};
    sc_in<bool>  fallo_bus{"fallo_bus"};
    sc_in<bool>  irq{"irq"};
    sc_out<bool> iack{"iack"};

    sc_signal<bool> bus_grant_predeterminado_{"default_bus_grant"};
    sc_signal<bool> bus_fault_predeterminado_{"default_bus_fault"};
    sc_signal<bool> irq_predeterminado_{"default_irq"};
    sc_signal<bool> iack_predeterminado_{"default_iack"};

    uint64_t paradas_bus = 0;
    uint64_t accesos_bus = 0;
    uint64_t instrucciones_retiradas = 0;

    BancoRegistros registros;
    Alu8 operacion_alu;

    sc_signal<sc_dt::sc_uint<5>> estado;
    sc_signal<sc_dt::sc_uint<2>> estado_busqueda;
    sc_signal<direccion_t> senal_pc_busqueda;
    sc_signal<bool> senal_alternar_paquete_ejecucion;

    sc_signal<id_reg_t> r_indice_lectura1_senal;
    sc_signal<dato_t> r_dato_lectura1_senal;
    sc_signal<id_reg_t> r_indice_lectura2_senal;
    sc_signal<dato_t> r_dato_lectura2_senal;
    sc_signal<id_reg_t> r_indice_escritura_senal;
    sc_signal<dato_t> r_dato_escritura_senal;
    sc_signal<bool> r_habilitar_escritura_senal;

    sc_signal<bool> ar_indice_lectura_senal;
    sc_signal<direccion_t> ar_dato_lectura_senal;
    sc_signal<bool> ar_indice_escritura_senal;
    sc_signal<direccion_t> ar_dato_escritura_senal;
    sc_signal<bool> ar_habilitar_escritura_senal;

    sc_signal<direccion_t> sp_senal;
    sc_signal<direccion_t> sp_dato_escritura_senal;
    sc_signal<bool> sp_habilitar_escritura_senal;
    sc_signal<bool> sp_incremento_senal;
    sc_signal<bool> sp_decremento_senal;

    sc_signal<direccion_t> pc_senal;
    sc_signal<direccion_t> pc_dato_escritura_senal;
    sc_signal<bool> pc_habilitar_escritura_senal;
    sc_signal<bool> pc_incremento_senal;

    sc_signal<bool> bandera_z_senal;
    sc_signal<bool> bandera_c_senal;
    sc_signal<bool> bandera_n_senal;
    sc_signal<bool> bandera_v_senal;
    sc_signal<bool> bandera_z_entrada_senal;
    sc_signal<bool> bandera_c_entrada_senal;
    sc_signal<bool> bandera_n_entrada_senal;
    sc_signal<bool> bandera_v_entrada_senal;
    sc_signal<bool> habilitar_escritura_banderas_senal;

    sc_signal<op_alu_t> op_alu_senal;
    sc_signal<dato_t> resultado_alu_senal;
    sc_signal<bool> bandera_z_alu_senal;
    sc_signal<bool> bandera_c_alu_senal;
    sc_signal<bool> bandera_n_alu_senal;

    std::array<uint8_t, 3> bytes_instruccion_;
    uint8_t longitud_instruccion_;
    uint16_t pc_instruccion_;
    uint16_t direccion_retorno_;
    uint16_t destino_retorno_;
    uint8_t dato_guardado_;
    uint8_t retorno_bajo_;
    uint8_t retorno_alto_;
    isa::InstruccionDecodificada decodificada_;
    struct EntradaPipeline {
        bool valida;
        uint16_t pc;
        uint8_t longitud;
        std::array<uint8_t, 3> bytes;
        isa::InstruccionDecodificada instruccion;

        EntradaPipeline()
            : valida(false), pc(0), longitud(0), bytes{{0, 0, 0}},
              instruccion() {}
    };
    std::array<uint8_t, 3> bytes_busqueda_;
    uint8_t longitud_busqueda_;
    uint16_t pc_instruccion_busqueda_;
    EntradaPipeline entrada_decodificacion_busqueda_;
    bool alternar_paquete_ejecucion_;
    bool pipeline_habilitado_;
    bool error_instruccion_;
    bool error_direccion_instruccion_;
    bool error_pila_;
    bool fallo_memoria_;

    void before_end_of_elaboration() override {
        bus_grant_predeterminado_.write(true);
        bus_fault_predeterminado_.write(false);
        irq_predeterminado_.write(false);
        if (concesion_bus.bind_count() == 0) concesion_bus(bus_grant_predeterminado_);
        if (fallo_bus.bind_count() == 0) fallo_bus(bus_fault_predeterminado_);
        if (irq.bind_count() == 0)       irq(irq_predeterminado_);
        if (iack.bind_count() == 0)      iack(iack_predeterminado_);
    }

    SC_HAS_PROCESS(Cpu);

    // Disabling overlap provides the serialized reference mode used by tests.
    explicit Cpu(sc_module_name nombre, bool pipeline_habilitado = true)
        : sc_module(nombre),
          registros("registers"),
          operacion_alu("alu"),
          bytes_instruccion_{{0, 0, 0}},
          longitud_instruccion_(0),
          pc_instruccion_(0),
          direccion_retorno_(0),
          destino_retorno_(0),
          dato_guardado_(0),
          retorno_bajo_(0),
          retorno_alto_(0),
          decodificada_(),
          bytes_busqueda_{{0, 0, 0}},
          longitud_busqueda_(0),
          pc_instruccion_busqueda_(0),
          entrada_decodificacion_busqueda_(),
          alternar_paquete_ejecucion_(false),
          pipeline_habilitado_(pipeline_habilitado),
          error_instruccion_(false),
          error_direccion_instruccion_(false),
          error_pila_(false),
          fallo_memoria_(false) {
        conectar_registros();
        conectar_alu();

        SC_METHOD(tic);
        sensitive << clk.pos() << reset.pos();
        dont_initialize();

        SC_METHOD(conducir_salidas);
        sensitive << estado << estado_busqueda << senal_pc_busqueda
                  << senal_alternar_paquete_ejecucion << reset << pc_senal << sp_senal
                  << r_dato_lectura1_senal << r_dato_lectura2_senal << ar_dato_lectura_senal
                  << bandera_z_senal << bandera_c_senal
                  << resultado_alu_senal << bandera_z_alu_senal << bandera_c_alu_senal << bandera_n_alu_senal
                  << dato_lectura_datos << dato_lectura_io
                  << concesion_bus << fallo_bus;
    }

    bool fallo_memoria() const { return fallo_memoria_; }

    uint8_t leer_registro(uint8_t indice) const {
        return registros.leer_r(indice);
    }

    uint16_t leer_registro_direccion(uint8_t indice) const {
        return registros.leer_ar(indice);
    }

    uint16_t leer_puntero_pila() const {
        return registros.leer_sp();
    }

    uint16_t leer_contador_programa() const {
        return registros.leer_pc();
    }

    Banderas leer_banderas_estado() const {
        return registros.leer_banderas();
    }

private:
    static EstadoCpu estado_actual(const sc_signal<sc_dt::sc_uint<5>>& senal) {
        return static_cast<EstadoCpu>(senal.read().to_uint());
    }

    void establecer_estado(EstadoCpu siguiente) {
        estado.write(static_cast<uint8_t>(siguiente));
    }

    static EstadoBusqueda estado_busqueda_actual(
        const sc_signal<sc_dt::sc_uint<2>>& senal) {
        return static_cast<EstadoBusqueda>(senal.read().to_uint());
    }

    void establecer_estado_busqueda(EstadoBusqueda siguiente) {
        estado_busqueda.write(static_cast<uint8_t>(siguiente));
    }

    void establecer_pc_busqueda(uint16_t valor) {
        senal_pc_busqueda.write((direccion_t)(valor & MASCARA_DIRECCION));
    }

    void conectar_registros() {
        registros.clk(clk);
        registros.reset(reset);

        registros.r_indice_lectura1(r_indice_lectura1_senal);
        registros.r_dato_lectura1(r_dato_lectura1_senal);
        registros.r_indice_lectura2(r_indice_lectura2_senal);
        registros.r_dato_lectura2(r_dato_lectura2_senal);
        registros.r_indice_escritura(r_indice_escritura_senal);
        registros.r_dato_escritura(r_dato_escritura_senal);
        registros.r_habilitar_escritura(r_habilitar_escritura_senal);

        registros.ar_indice_lectura(ar_indice_lectura_senal);
        registros.ar_dato_lectura(ar_dato_lectura_senal);
        registros.ar_indice_escritura(ar_indice_escritura_senal);
        registros.ar_dato_escritura(ar_dato_escritura_senal);
        registros.ar_habilitar_escritura(ar_habilitar_escritura_senal);

        registros.sp_salida(sp_senal);
        registros.sp_entrada(sp_dato_escritura_senal);
        registros.sp_habilitar_escritura(sp_habilitar_escritura_senal);
        registros.sp_incremento(sp_incremento_senal);
        registros.sp_decremento(sp_decremento_senal);

        registros.pc_salida(pc_senal);
        registros.pc_entrada(pc_dato_escritura_senal);
        registros.pc_habilitar_escritura(pc_habilitar_escritura_senal);
        registros.pc_incremento(pc_incremento_senal);

        registros.bandera_z_salida(bandera_z_senal);
        registros.bandera_c_salida(bandera_c_senal);
        registros.bandera_n_salida(bandera_n_senal);
        registros.bandera_v_salida(bandera_v_senal);
        registros.bandera_z_entrada(bandera_z_entrada_senal);
        registros.bandera_c_entrada(bandera_c_entrada_senal);
        registros.bandera_n_entrada(bandera_n_entrada_senal);
        registros.bandera_v_entrada(bandera_v_entrada_senal);
        registros.habilitar_escritura_banderas(habilitar_escritura_banderas_senal);
    }

    void conectar_alu() {
        operacion_alu.operando_a(r_dato_lectura1_senal);
        operacion_alu.operando_b(r_dato_lectura2_senal);
        operacion_alu.op_alu(op_alu_senal);
        operacion_alu.resultado(resultado_alu_senal);
        operacion_alu.bandera_z(bandera_z_alu_senal);
        operacion_alu.bandera_c(bandera_c_alu_senal);
        operacion_alu.bandera_n(bandera_n_alu_senal);
    }

    void establecer_predeterminados() {
        direccion_instruccion.write(0);

        r_indice_lectura1_senal.write(0);
        r_indice_lectura2_senal.write(0);
        r_indice_escritura_senal.write(0);
        r_dato_escritura_senal.write(0);
        r_habilitar_escritura_senal.write(false);

        ar_indice_lectura_senal.write(false);
        ar_indice_escritura_senal.write(false);
        ar_dato_escritura_senal.write(0);
        ar_habilitar_escritura_senal.write(false);

        sp_dato_escritura_senal.write(0);
        sp_habilitar_escritura_senal.write(false);
        sp_incremento_senal.write(false);
        sp_decremento_senal.write(false);

        pc_dato_escritura_senal.write(0);
        pc_habilitar_escritura_senal.write(false);
        pc_incremento_senal.write(false);

        bandera_z_entrada_senal.write(false);
        bandera_c_entrada_senal.write(false);
        bandera_n_entrada_senal.write(false);
        bandera_v_entrada_senal.write(false);
        habilitar_escritura_banderas_senal.write(false);

        op_alu_senal.write(ALU_ADD);

        direccion_datos.write(0);
        dato_escritura_datos.write(0);
        habilitar_lectura_datos.write(false);
        habilitar_escritura_datos.write(false);

        puerto_io.write(0);
        dato_escritura_io.write(0);
        habilitar_lectura_io.write(false);
        habilitar_escritura_io.write(false);
    }

    void escribir_siguiente_pc(uint16_t valor) {
        pc_dato_escritura_senal.write((direccion_t)(valor & MASCARA_DIRECCION));
        pc_habilitar_escritura_senal.write(true);
    }

    void establecer_operacion_alu(isa::OperacionAlu8 operacion) {
        OperacionAlu operacion_hardware = ALU_ADD;
        if (isa::a_operacion_alu_hardware(operacion, operacion_hardware)) {
            op_alu_senal.write(operacion_hardware);
        }
    }

    bool salto_tomado(isa::Operacion op) const {
        switch (op) {
            case isa::Operacion::JMP: return true;
            case isa::Operacion::JZ:  return bandera_z_senal.read();
            case isa::Operacion::JNZ: return !bandera_z_senal.read();
            case isa::Operacion::JC:  return bandera_c_senal.read();
            case isa::Operacion::JNC: return !bandera_c_senal.read();
            default:           return false;
        }
    }

    void conducir_ejecucion() {
        const uint16_t pc_secuencial =
            static_cast<uint16_t>(pc_instruccion_ + decodificada_.longitud);

        switch (decodificada_.op) {
            case isa::Operacion::ALU:
                r_indice_lectura1_senal.write(decodificada_.rd);
                r_indice_lectura2_senal.write(decodificada_.rs);
                establecer_operacion_alu(decodificada_.operacion_alu);
                r_indice_escritura_senal.write(decodificada_.rd);
                r_dato_escritura_senal.write(resultado_alu_senal.read());
                r_habilitar_escritura_senal.write(decodificada_.escritura_registro);
                bandera_z_entrada_senal.write(bandera_z_alu_senal.read());
                bandera_c_entrada_senal.write(bandera_c_alu_senal.read());
                bandera_n_entrada_senal.write(bandera_n_alu_senal.read());
                habilitar_escritura_banderas_senal.write(true);
                escribir_siguiente_pc(pc_secuencial);
                break;

            case isa::Operacion::INC:
            case isa::Operacion::DEC:
            case isa::Operacion::NOT:
                r_indice_lectura1_senal.write(decodificada_.rd);
                r_indice_escritura_senal.write(decodificada_.rd);
                r_dato_escritura_senal.write(resultado_alu_senal.read());
                r_habilitar_escritura_senal.write(true);
                if (decodificada_.op == isa::Operacion::INC || decodificada_.op == isa::Operacion::DEC) {
                    r_indice_lectura2_senal.write(0);
                    op_alu_senal.write(decodificada_.op == isa::Operacion::INC ? ALU_INC : ALU_DEC);
                } else {
                    op_alu_senal.write(ALU_NOT);
                }
                bandera_z_entrada_senal.write(bandera_z_alu_senal.read());
                bandera_c_entrada_senal.write(bandera_c_alu_senal.read());
                bandera_n_entrada_senal.write(bandera_n_alu_senal.read());
                habilitar_escritura_banderas_senal.write(true);
                escribir_siguiente_pc(pc_secuencial);
                break;

            case isa::Operacion::MOV:
                r_indice_lectura1_senal.write(decodificada_.rs);
                r_indice_escritura_senal.write(decodificada_.rd);
                r_dato_escritura_senal.write(r_dato_lectura1_senal.read());
                r_habilitar_escritura_senal.write(true);
                escribir_siguiente_pc(pc_secuencial);
                break;

            case isa::Operacion::LDI:
                r_indice_escritura_senal.write(decodificada_.rd);
                r_dato_escritura_senal.write(decodificada_.inm8);
                r_habilitar_escritura_senal.write(true);
                escribir_siguiente_pc(pc_secuencial);
                break;

            case isa::Operacion::LDI10_AR0:
            case isa::Operacion::LDI10_AR1:
                ar_indice_escritura_senal.write(decodificada_.op == isa::Operacion::LDI10_AR1);
                ar_dato_escritura_senal.write(decodificada_.dir10);
                ar_habilitar_escritura_senal.write(true);
                escribir_siguiente_pc(pc_secuencial);
                break;

            case isa::Operacion::INC_AR:
                ar_indice_lectura_senal.write(decodificada_.ar != 0);
                ar_indice_escritura_senal.write(decodificada_.ar != 0);
                ar_dato_escritura_senal.write(
                    (direccion_t)((ar_dato_lectura_senal.read() + 1u) & MASCARA_DIRECCION));
                ar_habilitar_escritura_senal.write(true);
                escribir_siguiente_pc(pc_secuencial);
                break;

            case isa::Operacion::JMP:
            case isa::Operacion::JZ:
            case isa::Operacion::JNZ:
            case isa::Operacion::JC:
            case isa::Operacion::JNC:
                escribir_siguiente_pc(salto_tomado(decodificada_.op) ? decodificada_.dir10 : pc_secuencial);
                break;

            case isa::Operacion::NOP:
                escribir_siguiente_pc(pc_secuencial);
                break;

            case isa::Operacion::LOAD_IND:
                ar_indice_lectura_senal.write(decodificada_.ar != 0);
                break;

            case isa::Operacion::LOAD_DIR:
            case isa::Operacion::STORE_IND:
            case isa::Operacion::STORE_DIR:
            case isa::Operacion::POP:
            case isa::Operacion::RET:
            case isa::Operacion::CALL:
            case isa::Operacion::IN_PORT:
            case isa::Operacion::OUT_PORT:
            case isa::Operacion::HALT:
            case isa::Operacion::INVALIDA:
                break;

            case isa::Operacion::PUSH:
                r_indice_lectura1_senal.write(decodificada_.rs);
                break;
        }
    }

    void conducir_salidas() {
        establecer_predeterminados();
        detenida.write(false);
        error_instruccion.write(error_instruccion_);
        error_direccion_instruccion.write(error_direccion_instruccion_);
        error_pila.write(error_pila_);

        if (reset.read()) {
            direccion_instruccion.write(0);
            return;
        }

        const uint16_t pc_busqueda =
            static_cast<uint16_t>(senal_pc_busqueda.read());
        switch (estado_busqueda_actual(estado_busqueda)) {
            case EstadoBusqueda::BUSCAR_PRIMERO:
                direccion_instruccion.write(
                    pc_busqueda <= isa::ULTIMO_BYTE_INSTRUCCION ? (direccion_t)pc_busqueda
                                                     : (direccion_t)0);
                break;
            case EstadoBusqueda::BUSCAR_SEGUNDO:
                direccion_instruccion.write((direccion_t)(pc_instruccion_busqueda_ + 1u));
                break;
            case EstadoBusqueda::BUSCAR_TERCERO:
                direccion_instruccion.write((direccion_t)(pc_instruccion_busqueda_ + 2u));
                break;
            case EstadoBusqueda::ESPERAR_RANURA:
                break;
        }

        const EstadoCpu actual = estado_actual(estado);
        switch (actual) {
            case EstadoCpu::INACTIVA:
                break;

            case EstadoCpu::EJECUTAR:
                conducir_ejecucion();
                break;

            case EstadoCpu::LEER_MEMORIA:
                if (decodificada_.op == isa::Operacion::LOAD_IND) {
                    ar_indice_lectura_senal.write(decodificada_.ar != 0);
                }
                direccion_datos.write(decodificada_.op == isa::Operacion::LOAD_IND
                                       ? ar_dato_lectura_senal.read()
                                       : (direccion_t)decodificada_.dir10);
                habilitar_lectura_datos.write(true);
                break;

            case EstadoCpu::CONFIRMAR_MEMORIA:
                r_indice_escritura_senal.write(decodificada_.rd);
                r_dato_escritura_senal.write(dato_guardado_);
                r_habilitar_escritura_senal.write(true);
                escribir_siguiente_pc((uint16_t)(pc_instruccion_ + decodificada_.longitud));
                break;

            case EstadoCpu::ESCRIBIR_MEMORIA:
                r_indice_lectura1_senal.write(decodificada_.op == isa::Operacion::STORE_IND ||
                                      decodificada_.op == isa::Operacion::STORE_DIR
                                          ? decodificada_.rs : 0);
                if (decodificada_.op == isa::Operacion::STORE_IND) {
                    ar_indice_lectura_senal.write(decodificada_.ar != 0);
                }
                direccion_datos.write(decodificada_.op == isa::Operacion::STORE_IND
                                       ? ar_dato_lectura_senal.read()
                                       : (direccion_t)decodificada_.dir10);
                dato_escritura_datos.write(r_dato_lectura1_senal.read());
                habilitar_escritura_datos.write(true);
                if (concesion_bus.read() && !fallo_bus.read()) {
                    escribir_siguiente_pc((uint16_t)(pc_instruccion_ + decodificada_.longitud));
                }
                break;

            case EstadoCpu::ESCRIBIR_PILA:
                direccion_datos.write((direccion_t)(static_cast<uint16_t>(sp_senal.read()) - 1u));
                dato_escritura_datos.write(dato_guardado_);
                habilitar_escritura_datos.write(true);
                if (concesion_bus.read() && !fallo_bus.read()) {
                    sp_dato_escritura_senal.write((direccion_t)(static_cast<uint16_t>(sp_senal.read()) - 1u));
                    sp_habilitar_escritura_senal.write(true);
                    escribir_siguiente_pc((uint16_t)(pc_instruccion_ + decodificada_.longitud));
                }
                break;

            case EstadoCpu::LEER_PILA:
                direccion_datos.write(sp_senal.read());
                habilitar_lectura_datos.write(true);
                break;

            case EstadoCpu::CONFIRMAR_PILA:
                r_indice_escritura_senal.write(decodificada_.rd);
                r_dato_escritura_senal.write(dato_guardado_);
                r_habilitar_escritura_senal.write(true);
                sp_dato_escritura_senal.write((direccion_t)(static_cast<uint16_t>(sp_senal.read()) + 1u));
                sp_habilitar_escritura_senal.write(true);
                escribir_siguiente_pc((uint16_t)(pc_instruccion_ + decodificada_.longitud));
                break;

            case EstadoCpu::LLAMADA_ALTA:
                direccion_datos.write((direccion_t)(static_cast<uint16_t>(sp_senal.read()) - 1u));
                dato_escritura_datos.write((uint8_t)((direccion_retorno_ >> 8) & 0x03u));
                habilitar_escritura_datos.write(true);
                break;

            case EstadoCpu::LLAMADA_BAJA:
                direccion_datos.write((direccion_t)(static_cast<uint16_t>(sp_senal.read()) - 2u));
                dato_escritura_datos.write((uint8_t)(direccion_retorno_ & 0xFFu));
                habilitar_escritura_datos.write(true);
                break;

            case EstadoCpu::CONFIRMAR_LLAMADA:
                sp_dato_escritura_senal.write((direccion_t)(static_cast<uint16_t>(sp_senal.read()) - 2u));
                sp_habilitar_escritura_senal.write(true);
                escribir_siguiente_pc(destino_retorno_);
                break;

            case EstadoCpu::RETORNO_BAJO:
                direccion_datos.write(sp_senal.read());
                habilitar_lectura_datos.write(true);
                break;

            case EstadoCpu::RETORNO_ALTO:
                direccion_datos.write((direccion_t)(static_cast<uint16_t>(sp_senal.read()) + 1u));
                habilitar_lectura_datos.write(true);
                break;

            case EstadoCpu::CONFIRMAR_RETORNO:
                sp_dato_escritura_senal.write((direccion_t)(static_cast<uint16_t>(sp_senal.read()) + 2u));
                sp_habilitar_escritura_senal.write(true);
                escribir_siguiente_pc(destino_retorno_);
                break;

            case EstadoCpu::LEER_IO:
                puerto_io.write(decodificada_.puerto8);
                habilitar_lectura_io.write(true);
                break;

            case EstadoCpu::CONFIRMAR_LEER_IO:
                r_indice_escritura_senal.write(decodificada_.rd);
                r_dato_escritura_senal.write(dato_guardado_);
                r_habilitar_escritura_senal.write(true);
                escribir_siguiente_pc((uint16_t)(pc_instruccion_ + decodificada_.longitud));
                break;

            case EstadoCpu::ESCRIBIR_IO:
                r_indice_lectura1_senal.write(decodificada_.rs);
                puerto_io.write(decodificada_.puerto8);
                dato_escritura_io.write(r_dato_lectura1_senal.read());
                habilitar_escritura_io.write(true);
                escribir_siguiente_pc((uint16_t)(pc_instruccion_ + decodificada_.longitud));
                break;

            case EstadoCpu::DETENIDA:
                detenida.write(true);
                break;
        }
    }

    void limpiar_errores() {
        error_instruccion_ = false;
        error_direccion_instruccion_ = false;
        error_pila_ = false;
        fallo_memoria_ = false;
    }

    bool tiene_error_fatal() const {
        return error_instruccion_ || error_direccion_instruccion_ ||
               error_pila_ || fallo_memoria_;
    }

    void detener_con_error_instruccion(bool error_direccion) {
        if (error_direccion) {
            error_direccion_instruccion_ = true;
        } else {
            error_instruccion_ = true;
        }
        establecer_estado(EstadoCpu::DETENIDA);
    }

    void detener_con_error_pila() {
        error_pila_ = true;
        establecer_estado(EstadoCpu::DETENIDA);
    }

    void encolar_entrada_busqueda(isa::ErrorDecodificacion error_forzado =
                               isa::ErrorDecodificacion::NINGUNO) {
        entrada_decodificacion_busqueda_.valida = true;
        entrada_decodificacion_busqueda_.pc = pc_instruccion_busqueda_;
        entrada_decodificacion_busqueda_.longitud = longitud_busqueda_;
        entrada_decodificacion_busqueda_.bytes = bytes_busqueda_;
        if (error_forzado == isa::ErrorDecodificacion::NINGUNO) {
            entrada_decodificacion_busqueda_.instruccion =
                isa::decodificar(bytes_busqueda_.data(),
                            longitud_busqueda_ == 0 ? 1 : longitud_busqueda_,
                            pc_instruccion_busqueda_);
        } else {
            entrada_decodificacion_busqueda_.instruccion = isa::InstruccionDecodificada{};
            entrada_decodificacion_busqueda_.instruccion.longitud = longitud_busqueda_;
            entrada_decodificacion_busqueda_.instruccion.error = error_forzado;
        }
        if (longitud_busqueda_ != 0) {
            establecer_pc_busqueda((uint16_t)(pc_instruccion_busqueda_ + longitud_busqueda_));
        }
        establecer_estado_busqueda(EstadoBusqueda::ESPERAR_RANURA);
    }

    void avanzar_etapa_busqueda() {
        if (entrada_decodificacion_busqueda_.valida) {
            establecer_estado_busqueda(EstadoBusqueda::ESPERAR_RANURA);
            return;
        }

        const EstadoBusqueda actual = estado_busqueda_actual(estado_busqueda);
        if (actual == EstadoBusqueda::ESPERAR_RANURA) {
            establecer_estado_busqueda(EstadoBusqueda::BUSCAR_PRIMERO);
            return;
        }

        switch (actual) {
            case EstadoBusqueda::BUSCAR_PRIMERO: {
                pc_instruccion_busqueda_ =
                    static_cast<uint16_t>(senal_pc_busqueda.read());
                if (pc_instruccion_busqueda_ > isa::ULTIMO_BYTE_INSTRUCCION) {
                    longitud_busqueda_ = 0;
                    encolar_entrada_busqueda(isa::ErrorDecodificacion::FUERA_DE_RANGO);
                    return;
                }

                bytes_busqueda_ = {{0, 0, 0}};
                bytes_busqueda_[0] = (uint8_t)dato_instruccion.read();
                longitud_busqueda_ = isa::longitud_instruccion(bytes_busqueda_[0]);
                if (longitud_busqueda_ == 0) {
                    encolar_entrada_busqueda();
                    return;
                }

                const uint32_t ultimo_byte =
                    (uint32_t)pc_instruccion_busqueda_ + longitud_busqueda_ - 1u;
                if (ultimo_byte > isa::ULTIMO_BYTE_INSTRUCCION) {
                    encolar_entrada_busqueda(isa::ErrorDecodificacion::FUERA_DE_RANGO);
                    return;
                }
                if (longitud_busqueda_ == 1) {
                    encolar_entrada_busqueda();
                } else {
                    establecer_estado_busqueda(EstadoBusqueda::BUSCAR_SEGUNDO);
                }
                break;
            }

            case EstadoBusqueda::BUSCAR_SEGUNDO:
                bytes_busqueda_[1] = (uint8_t)dato_instruccion.read();
                if (longitud_busqueda_ == 2) {
                    encolar_entrada_busqueda();
                } else {
                    establecer_estado_busqueda(EstadoBusqueda::BUSCAR_TERCERO);
                }
                break;

            case EstadoBusqueda::BUSCAR_TERCERO:
                bytes_busqueda_[2] = (uint8_t)dato_instruccion.read();
                encolar_entrada_busqueda();
                break;

            case EstadoBusqueda::ESPERAR_RANURA:
                break;
        }
    }

    bool emitir_entrada_busqueda() {
        if (!entrada_decodificacion_busqueda_.valida) return false;

        entrada_decodificacion_busqueda_.valida = false;
        pc_instruccion_ = entrada_decodificacion_busqueda_.pc;
        longitud_instruccion_ = entrada_decodificacion_busqueda_.longitud;
        bytes_instruccion_ = entrada_decodificacion_busqueda_.bytes;
        decodificada_ = entrada_decodificacion_busqueda_.instruccion;

        if (!decodificada_.es_valida()) {
            const bool error_direccion =
                decodificada_.error == isa::ErrorDecodificacion::DESTINO_INVALIDO ||
                decodificada_.error == isa::ErrorDecodificacion::FUERA_DE_RANGO;
            detener_con_error_instruccion(error_direccion);
            return false;
        }

        establecer_estado(EstadoCpu::EJECUTAR);
        alternar_paquete_ejecucion_ = !alternar_paquete_ejecucion_;
        senal_alternar_paquete_ejecucion.write(alternar_paquete_ejecucion_);
        return true;
    }

    void vaciar_etapa_busqueda(uint16_t destino) {
        entrada_decodificacion_busqueda_ = EntradaPipeline{};
        bytes_busqueda_ = {{0, 0, 0}};
        longitud_busqueda_ = 0;
        pc_instruccion_busqueda_ = destino;
        establecer_pc_busqueda(destino);
        establecer_estado_busqueda(EstadoBusqueda::BUSCAR_PRIMERO);
    }

    void detener_etapa_busqueda() {
        entrada_decodificacion_busqueda_ = EntradaPipeline{};
        establecer_estado_busqueda(EstadoBusqueda::ESPERAR_RANURA);
    }

    void avanzar_etapa_ejecucion(bool& completado, bool& redirigir,
                               uint16_t& destino_redireccion, bool& detenido) {
        const EstadoCpu actual = estado_actual(estado);
        switch (actual) {
            case EstadoCpu::INACTIVA:
                completado = true;
                break;

            case EstadoCpu::EJECUTAR:
                switch (decodificada_.op) {
                    case isa::Operacion::LOAD_IND:
                    case isa::Operacion::LOAD_DIR:
                        establecer_estado(EstadoCpu::LEER_MEMORIA);
                        break;

                    case isa::Operacion::STORE_IND:
                    case isa::Operacion::STORE_DIR:
                        establecer_estado(EstadoCpu::ESCRIBIR_MEMORIA);
                        break;

                    case isa::Operacion::PUSH: {
                        const uint16_t sp = static_cast<uint16_t>(sp_senal.read());
                        if (sp < 0x181u || sp > 0x200u) {
                            detener_con_error_pila();
                            detenido = true;
                            break;
                        }
                        dato_guardado_ = (uint8_t)r_dato_lectura1_senal.read();
                        establecer_estado(EstadoCpu::ESCRIBIR_PILA);
                        break;
                    }

                    case isa::Operacion::POP: {
                        const uint16_t sp = static_cast<uint16_t>(sp_senal.read());
                        if (sp < 0x180u || sp > 0x1FFu) {
                            detener_con_error_pila();
                            detenido = true;
                            break;
                        }
                        establecer_estado(EstadoCpu::LEER_PILA);
                        break;
                    }

                    case isa::Operacion::CALL: {
                        const uint16_t sp = static_cast<uint16_t>(sp_senal.read());
                        const uint16_t retorno =
                            static_cast<uint16_t>(pc_instruccion_ + decodificada_.longitud);
                        if (sp < 0x182u || sp > 0x200u) {
                            detener_con_error_pila();
                            detenido = true;
                            break;
                        }
                        if (decodificada_.dir10 > isa::ULTIMO_BYTE_INSTRUCCION ||
                            retorno > isa::ULTIMO_BYTE_INSTRUCCION) {
                            detener_con_error_instruccion(true);
                            detenido = true;
                            break;
                        }
                        direccion_retorno_ = retorno;
                        destino_retorno_ = decodificada_.dir10;
                        establecer_estado(EstadoCpu::LLAMADA_ALTA);
                        break;
                    }

                    case isa::Operacion::RET: {
                        const uint16_t sp = static_cast<uint16_t>(sp_senal.read());
                        if (sp < 0x180u || sp > 0x1FEu) {
                            detener_con_error_pila();
                            detenido = true;
                            break;
                        }
                        establecer_estado(EstadoCpu::RETORNO_BAJO);
                        break;
                    }

                    case isa::Operacion::IN_PORT:
                        establecer_estado(EstadoCpu::LEER_IO);
                        break;

                    case isa::Operacion::OUT_PORT:
                        establecer_estado(EstadoCpu::ESCRIBIR_IO);
                        break;

                    case isa::Operacion::HALT:
                        establecer_estado(EstadoCpu::DETENIDA);
                        detenido = true;
                        break;

                    default:
                        if (decodificada_.op == isa::Operacion::JMP ||
                            decodificada_.op == isa::Operacion::JZ ||
                            decodificada_.op == isa::Operacion::JNZ ||
                            decodificada_.op == isa::Operacion::JC ||
                            decodificada_.op == isa::Operacion::JNC) {
                            if (salto_tomado(decodificada_.op)) {
                                redirigir = true;
                                destino_redireccion = decodificada_.dir10;
                            }
                        }
                        establecer_estado(EstadoCpu::INACTIVA);
                        completado = true;
                        break;
                }
                break;

            case EstadoCpu::LEER_MEMORIA:
                if (fallo_bus.read()) { fallo_memoria_ = true; establecer_estado(EstadoCpu::DETENIDA); detenido = true; break; }
                if (!concesion_bus.read()) { ++paradas_bus; break; }
                ++accesos_bus;
                dato_guardado_ = (uint8_t)dato_lectura_datos.read();
                establecer_estado(EstadoCpu::CONFIRMAR_MEMORIA);
                break;

            case EstadoCpu::ESCRIBIR_MEMORIA:
            case EstadoCpu::ESCRIBIR_PILA:
                if (fallo_bus.read()) { fallo_memoria_ = true; establecer_estado(EstadoCpu::DETENIDA); detenido = true; break; }
                if (!concesion_bus.read()) { ++paradas_bus; break; }
                ++accesos_bus;
                establecer_estado(EstadoCpu::INACTIVA);
                completado = true;
                break;

            case EstadoCpu::CONFIRMAR_MEMORIA:
            case EstadoCpu::CONFIRMAR_PILA:
            case EstadoCpu::CONFIRMAR_LEER_IO:
            case EstadoCpu::ESCRIBIR_IO:
                establecer_estado(EstadoCpu::INACTIVA);
                completado = true;
                break;

            case EstadoCpu::LEER_PILA:
                if (fallo_bus.read()) { fallo_memoria_ = true; establecer_estado(EstadoCpu::DETENIDA); detenido = true; break; }
                if (!concesion_bus.read()) { ++paradas_bus; break; }
                ++accesos_bus;
                dato_guardado_ = (uint8_t)dato_lectura_datos.read();
                establecer_estado(EstadoCpu::CONFIRMAR_PILA);
                break;

            case EstadoCpu::LLAMADA_ALTA:
                if (fallo_bus.read()) { fallo_memoria_ = true; establecer_estado(EstadoCpu::DETENIDA); detenido = true; break; }
                if (!concesion_bus.read()) { ++paradas_bus; break; }
                ++accesos_bus;
                establecer_estado(EstadoCpu::LLAMADA_BAJA);
                break;

            case EstadoCpu::LLAMADA_BAJA:
                if (fallo_bus.read()) { fallo_memoria_ = true; establecer_estado(EstadoCpu::DETENIDA); detenido = true; break; }
                if (!concesion_bus.read()) { ++paradas_bus; break; }
                ++accesos_bus;
                establecer_estado(EstadoCpu::CONFIRMAR_LLAMADA);
                break;

            case EstadoCpu::CONFIRMAR_LLAMADA:
                establecer_estado(EstadoCpu::INACTIVA);
                completado = true;
                redirigir = true;
                destino_redireccion = destino_retorno_;
                break;

            case EstadoCpu::RETORNO_BAJO:
                if (fallo_bus.read()) { fallo_memoria_ = true; establecer_estado(EstadoCpu::DETENIDA); detenido = true; break; }
                if (!concesion_bus.read()) { ++paradas_bus; break; }
                ++accesos_bus;
                retorno_bajo_ = (uint8_t)dato_lectura_datos.read();
                establecer_estado(EstadoCpu::RETORNO_ALTO);
                break;

            case EstadoCpu::RETORNO_ALTO: {
                if (fallo_bus.read()) { fallo_memoria_ = true; establecer_estado(EstadoCpu::DETENIDA); detenido = true; break; }
                if (!concesion_bus.read()) { ++paradas_bus; break; }
                ++accesos_bus;
                retorno_alto_ = (uint8_t)dato_lectura_datos.read();
                const uint16_t destino =
                    (uint16_t)(((uint16_t)(retorno_alto_ & 0x03u) << 8) |
                               retorno_bajo_);
                if ((retorno_alto_ & 0xFCu) != 0) {
                    detener_con_error_pila();
                    detenido = true;
                    break;
                }
                if (destino > isa::ULTIMO_BYTE_INSTRUCCION) {
                    detener_con_error_instruccion(true);
                    detenido = true;
                    break;
                }
                destino_retorno_ = destino;
                establecer_estado(EstadoCpu::CONFIRMAR_RETORNO);
                break;
            }

            case EstadoCpu::CONFIRMAR_RETORNO:
                establecer_estado(EstadoCpu::INACTIVA);
                completado = true;
                redirigir = true;
                destino_redireccion = destino_retorno_;
                break;

            case EstadoCpu::LEER_IO:
                dato_guardado_ = (uint8_t)dato_lectura_io.read();
                establecer_estado(EstadoCpu::CONFIRMAR_LEER_IO);
                break;

            case EstadoCpu::DETENIDA:
                detenido = true;
                break;
        }
    }

    void tic() {
        if (reset.read()) {
            bytes_instruccion_ = {{0, 0, 0}};
            longitud_instruccion_ = 0;
            pc_instruccion_ = 0;
            direccion_retorno_ = 0;
            destino_retorno_ = 0;
            dato_guardado_ = 0;
            retorno_bajo_ = 0;
            retorno_alto_ = 0;
            decodificada_ = isa::InstruccionDecodificada{};
            bytes_busqueda_ = {{0, 0, 0}};
            longitud_busqueda_ = 0;
            pc_instruccion_busqueda_ = 0;
            entrada_decodificacion_busqueda_ = EntradaPipeline{};
            alternar_paquete_ejecucion_ = false;
            senal_alternar_paquete_ejecucion.write(false);
            establecer_pc_busqueda(0);
            establecer_estado_busqueda(EstadoBusqueda::BUSCAR_PRIMERO);
            limpiar_errores();
            iack.write(false);
            establecer_estado(EstadoCpu::INACTIVA);
            return;
        }

        if (!clk.event() || !clk.read()) return;

        iack.write(false);

        const EstadoCpu actual = estado_actual(estado);
        if (actual == EstadoCpu::DETENIDA && irq.read() && !tiene_error_fatal()) {
            iack.write(true);
            establecer_estado(EstadoCpu::INACTIVA);
            vaciar_etapa_busqueda(VECTOR_INT);
            return;
        }

        bool completado = false;
        bool redirigir = false;
        bool detenido = false;
        uint16_t destino_redireccion = 0;
        avanzar_etapa_ejecucion(completado, redirigir, destino_redireccion, detenido);
        if (completado && actual != EstadoCpu::INACTIVA) {
            ++instrucciones_retiradas;
        }

        if (redirigir) {
            vaciar_etapa_busqueda(destino_redireccion);
            return;
        }
        if (detenido || estado_actual(estado) == EstadoCpu::DETENIDA) {
            detener_etapa_busqueda();
            return;
        }

        if (completado && entrada_decodificacion_busqueda_.valida) {
            emitir_entrada_busqueda();
            if (estado_actual(estado) == EstadoCpu::DETENIDA) {
                detener_etapa_busqueda();
                return;
            }
        }

        if (!pipeline_habilitado_ && actual != EstadoCpu::INACTIVA) {
            establecer_estado_busqueda(EstadoBusqueda::ESPERAR_RANURA);
            return;
        }
        avanzar_etapa_busqueda();
    }
};

} // namespace bc8

#endif // BYTECOMPRESS8_CPU_H
