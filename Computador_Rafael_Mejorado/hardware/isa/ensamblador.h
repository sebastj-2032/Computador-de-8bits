#ifndef BYTECOMPRESS8_ASSEMBLER_H
#define BYTECOMPRESS8_ASSEMBLER_H

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>
#include "hardware/isa/isa.h"

namespace bc8 {
namespace isa {

// ============================================================================
// Ensamblador de referencia para la ISA v2.1 de 1/2/3 bytes (ADR-013/014)
//
// Emite una imagen de bytes coherente con hardware/isa/decodificador.h, resuelve
// etiquetas y aplica las restricciones de docs/ISA.md:
//   - La imagen ocupa como maximo 0x000..0x3FE (1023 bytes).
//   - Ninguna instruccion puede terminar en 0x3FF.
//   - Los destinos de JMP/Jcc/CALL deben ser <= 0x3FE y apuntar al inicio
//     real de una instruccion.
//   - El retorno de CALL (PC + 2) debe ser <= 0x3FE.
//   - Las etiquetas duplicadas, vacias o no definidas se rechazan.
//
// El ensamblador no carga memoria ni ejecuta programas: solo produce bytes.
// Es una herramienta de validacion, no parte del hardware sintetizable.
// ============================================================================
class Ensamblador {
public:
    Ensamblador() : inicios_() { inicios_.fill(false); }

    bool es_valida() const { return error_.empty(); }
    const std::string& error() const { return error_; }
    const std::vector<uint8_t>& imagen() const { return imagen_; }
    std::size_t tamano() const { return imagen_.size(); }
    uint16_t direccion() const { return (uint16_t)imagen_.size(); }

    // ------------------------------------------------------------------ etiquetas
    bool etiqueta(const std::string& nombre) {
        if (!es_valida()) return false;
        if (nombre.empty()) return fallar("empty label name");
        if (etiquetas_.find(nombre) != etiquetas_.end()) {
            return fallar("duplicate label: " + nombre);
        }
        if (imagen_.size() > (std::size_t)ULTIMO_BYTE_INSTRUCCION) {
            return fallar("label address out of range: " + nombre);
        }
        etiquetas_[nombre] = (uint16_t)imagen_.size();
        return true;
    }

    // Resuelve etiquetas y valida que todo destino de control sea el inicio
    // real de una instruccion. Debe llamarse al terminar de emitir.
    bool finalizar() {
        if (!es_valida()) return false;

        for (const Correccion& f : correcciones_) {
            const auto iterador = etiquetas_.find(f.etiqueta);
            if (iterador == etiquetas_.end()) {
                return fallar("undefined label: " + f.etiqueta);
            }
            const uint16_t destino = iterador->second;
            if (destino > ULTIMO_BYTE_INSTRUCCION) {
                return fallar("label out of range: " + f.etiqueta);
            }
            parchear_dir10(f.desplazamiento, destino);
        }
        correcciones_.clear();

        for (std::size_t sitio : sitios_salto_) {
            const uint16_t destino = leer_dir10(sitio);
            if (destino > ULTIMO_BYTE_INSTRUCCION) {
                return fallar("control target out of range");
            }
            if (!inicios_[destino]) {
                return fallar("control target is not an instruction start");
            }
        }
        sitios_salto_.clear();
        return true;
    }

    // ------------------------------------------------------- 1 byte: registro
    bool inc(uint8_t rd)  { return emitir_reg1(0x0, rd); }
    bool dec(uint8_t rd)  { return emitir_reg1(0x1, rd); }
    bool bit_not(uint8_t rd) { return emitir_reg1(0x2, rd); }
    bool push(uint8_t rs) { return emitir_reg1(0x3, rs); }
    bool pop(uint8_t rd)  { return emitir_reg1(0x4, rd); }
    bool inc_ar(uint8_t ar) {
        if (!es_valida()) return false;
        if (ar > 1) return fallar("address register out of range");
        return emitir_1(0x8, ar);
    }

    // ------------------------------------------------------- 1 byte: control
    bool retorno()  { return emitir_1(0x5, 0); }
    bool nop()  { return emitir_1(0x6, 0); }
    bool halt() { return emitir_1(0x7, 0); }

    // ------------------------------------------------------- 2 bytes: ALU
    bool operacion_alu(OperacionAlu op, uint8_t rd, uint8_t rs) {
        if (!es_valida()) return false;
        if (rd > 3 || rs > 3) return fallar("GPR out of range");
        const uint8_t codigo = (uint8_t)op;
        if (codigo > 5) return fallar("reserved ALU operation");
        const uint8_t retroescritura = (codigo == 5) ? 0u : 1u; // CMP no escribe registro
        const uint16_t p = (uint16_t)(((uint16_t)codigo << 7) |
                                      ((uint16_t)rd << 5) |
                                      ((uint16_t)rs << 3) |
                                      ((uint16_t)retroescritura << 2));
        return emitir_2(0x0, p);
    }

    // ------------------------------------------------------- 2 bytes: datos
    bool mov(uint8_t rd, uint8_t rs) {
        if (!es_valida()) return false;
        if (rd > 3 || rs > 3) return fallar("GPR out of range");
        return emitir_2(0x1, (uint16_t)(((uint16_t)rd << 8) | ((uint16_t)rs << 6)));
    }

    bool ldi(uint8_t rd, uint8_t inm8) {
        if (!es_valida()) return false;
        if (rd > 3) return fallar("GPR out of range");
        return emitir_2(0x2, (uint16_t)(((uint16_t)rd << 8) | inm8));
    }

    bool ldi10(uint8_t ar, uint16_t dir10) {
        if (!es_valida()) return false;
        if (ar > 1) return fallar("address register out of range");
        if (dir10 > 0x03FFu) return fallar("address out of 10-bit range");
        return emitir_2((ar == 0) ? 0x3 : 0x4, dir10);
    }

    bool load_ind(uint8_t rd, uint8_t ar) {
        if (!es_valida()) return false;
        if (rd > 3) return fallar("GPR out of range");
        if (ar > 1) return fallar("address register out of range");
        return emitir_2(0xB, (uint16_t)(((uint16_t)rd << 8) | ((uint16_t)ar << 7)));
    }

    bool store_ind(uint8_t rs, uint8_t ar) {
        if (!es_valida()) return false;
        if (rs > 3) return fallar("GPR out of range");
        if (ar > 1) return fallar("address register out of range");
        return emitir_2(0xC, (uint16_t)(((uint16_t)rs << 8) | ((uint16_t)ar << 7)));
    }

    bool in_port(uint8_t rd, uint8_t puerto8) {
        if (!es_valida()) return false;
        if (rd > 3) return fallar("GPR out of range");
        return emitir_2(0xD, (uint16_t)(((uint16_t)rd << 8) | puerto8));
    }

    bool out_port(uint8_t puerto8, uint8_t rs) {
        if (!es_valida()) return false;
        if (rs > 3) return fallar("GPR out of range");
        return emitir_2(0xE, (uint16_t)(((uint16_t)rs << 8) | puerto8));
    }

    // ------------------------------------------------------- 3 bytes: memoria
    bool load_dir(uint8_t rd, uint16_t dir10) {
        if (!es_valida()) return false;
        if (rd > 3) return fallar("GPR out of range");
        if (dir10 > 0x03FFu) return fallar("address out of 10-bit range");
        const uint32_t p = ((uint32_t)rd << 16) | ((uint32_t)dir10 << 6);
        return emitir_3(0x0, p);
    }

    bool store_dir(uint8_t rs, uint16_t dir10) {
        if (!es_valida()) return false;
        if (rs > 3) return fallar("GPR out of range");
        if (dir10 > 0x03FFu) return fallar("address out of 10-bit range");
        const uint32_t p = ((uint32_t)rs << 16) | ((uint32_t)dir10 << 6);
        return emitir_3(0x1, p);
    }

    // ------------------------------------------------------- 2 bytes: control
    bool jmp(uint16_t destino) { return emitir_salto(Operacion::JMP, destino); }
    bool jz(uint16_t destino)  { return emitir_salto(Operacion::JZ,  destino); }
    bool jnz(uint16_t destino) { return emitir_salto(Operacion::JNZ, destino); }
    bool jc(uint16_t destino)  { return emitir_salto(Operacion::JC,  destino); }
    bool jnc(uint16_t destino) { return emitir_salto(Operacion::JNC, destino); }
    bool call(uint16_t destino) { return emitir_salto(Operacion::CALL, destino); }

    bool jmp_etiqueta(const std::string& nombre) { return emitir_salto_etiqueta(Operacion::JMP, nombre); }
    bool jz_etiqueta(const std::string& nombre)  { return emitir_salto_etiqueta(Operacion::JZ,  nombre); }
    bool jnz_etiqueta(const std::string& nombre) { return emitir_salto_etiqueta(Operacion::JNZ, nombre); }
    bool jc_etiqueta(const std::string& nombre)  { return emitir_salto_etiqueta(Operacion::JC,  nombre); }
    bool jnc_etiqueta(const std::string& nombre) { return emitir_salto_etiqueta(Operacion::JNC, nombre); }
    bool call_etiqueta(const std::string& nombre) { return emitir_salto_etiqueta(Operacion::CALL, nombre); }

private:
    struct Correccion {
        std::size_t desplazamiento; // Offset del primer byte del payload de 10 bits.
        std::string etiqueta;
    };

    bool fallar(const std::string& mensaje) {
        if (error_.empty()) error_ = mensaje;
        return false;
    }

    bool asegurar_espacio(std::size_t longitud) {
        if (!es_valida()) return false;
        const std::size_t fin = imagen_.size() + longitud; // primer byte siguiente
        if (fin > MAX_BYTES_IMAGEN) {
            return fallar("instruction does not fit before sentinel 0x3FF");
        }
        return true;
    }

    bool emitir_1(uint8_t opcode, uint8_t r) {
        if (!asegurar_espacio(1)) return false;
        marcar_inicio(imagen_.size());
        imagen_.push_back((uint8_t)(((opcode & 0x0Fu) << 2) | (r & 0x03u)));
        return true;
    }

    bool emitir_reg1(uint8_t opcode, uint8_t r) {
        if (!es_valida()) return false;
        if (r > 3) return fallar("GPR out of range");
        return emitir_1(opcode, r);
    }

    bool emitir_2(uint8_t opcode, uint16_t carga10) {
        if (!asegurar_espacio(2)) return false;
        marcar_inicio(imagen_.size());
        imagen_.push_back((uint8_t)(0x40u | ((opcode & 0x0Fu) << 2) |
                                   ((carga10 >> 8) & 0x03u)));
        imagen_.push_back((uint8_t)(carga10 & 0x00FFu));
        return true;
    }

    bool emitir_3(uint8_t opcode, uint32_t carga18) {
        if (!asegurar_espacio(3)) return false;
        marcar_inicio(imagen_.size());
        imagen_.push_back((uint8_t)(0x80u | ((opcode & 0x0Fu) << 2) |
                                   ((carga18 >> 16) & 0x03u)));
        imagen_.push_back((uint8_t)((carga18 >> 8) & 0x00FFu));
        imagen_.push_back((uint8_t)(carga18 & 0x00FFu));
        return true;
    }

    bool emitir_salto(Operacion op, uint16_t destino) {
        if (!es_valida()) return false;
        const uint8_t opcode = codigo_salto(op);
        if (opcode == 0xFFu) return fallar("invalid jump operation");
        if (destino > ULTIMO_BYTE_INSTRUCCION) return fallar("control target out of range");
        if (op == Operacion::CALL &&
            (uint32_t)imagen_.size() + 2u > (uint32_t)ULTIMO_BYTE_INSTRUCCION) {
            return fallar("CALL return address out of range");
        }
        const std::size_t sitio = imagen_.size();
        if (!emitir_2(opcode, destino)) return false;
        sitios_salto_.push_back(sitio);
        return true;
    }

    bool emitir_salto_etiqueta(Operacion op, const std::string& nombre) {
        if (!es_valida()) return false;
        if (nombre.empty()) return fallar("empty label name");
        if (!emitir_salto(op, 0)) return false;
        correcciones_.push_back(Correccion{imagen_.size() - 2u, nombre});
        return true;
    }

    static uint8_t codigo_salto(Operacion op) {
        switch (op) {
            case Operacion::JMP:  return 0x5;
            case Operacion::JZ:   return 0x6;
            case Operacion::JNZ:  return 0x7;
            case Operacion::JC:   return 0x8;
            case Operacion::JNC:  return 0x9;
            case Operacion::CALL: return 0xA;
            default:       return 0xFF;
        }
    }

    void marcar_inicio(std::size_t at) {
        if (at < inicios_.size()) inicios_[at] = true;
    }

    void parchear_dir10(std::size_t desplazamiento, uint16_t dir10) {
        imagen_[desplazamiento] = (uint8_t)((imagen_[desplazamiento] & 0xFCu) |
                                   ((dir10 >> 8) & 0x03u));
        imagen_[desplazamiento + 1] = (uint8_t)(dir10 & 0x00FFu);
    }

    uint16_t leer_dir10(std::size_t desplazamiento) const {
        return (uint16_t)(((uint16_t)(imagen_[desplazamiento] & 0x03u) << 8) |
                          (uint16_t)imagen_[desplazamiento + 1]);
    }

    std::vector<uint8_t> imagen_;
    std::unordered_map<std::string, uint16_t> etiquetas_;
    std::vector<Correccion> correcciones_;
    std::vector<std::size_t> sitios_salto_;
    std::array<bool, 1024> inicios_;
    std::string error_;
};

} // namespace isa
} // namespace bc8

#endif // BYTECOMPRESS8_ASSEMBLER_H
