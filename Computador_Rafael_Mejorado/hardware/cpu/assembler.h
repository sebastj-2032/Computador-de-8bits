#ifndef BYTECOMPRESS8_ASSEMBLER_H
#define BYTECOMPRESS8_ASSEMBLER_H

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>
#include "hardware/cpu/decoder.h"

namespace bc8 {
namespace isa {

// ============================================================================
// Ensamblador de referencia para la ISA v2.1 de 1/2/3 bytes (ADR-013/014)
//
// Emite una imagen de bytes coherente con hardware/cpu/decoder.h, resuelve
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
class Assembler {
public:
    Assembler() : starts_() { starts_.fill(false); }

    bool ok() const { return error_.empty(); }
    const std::string& error() const { return error_; }
    const std::vector<uint8_t>& image() const { return image_; }
    std::size_t size() const { return image_.size(); }
    uint16_t address() const { return (uint16_t)image_.size(); }

    // ------------------------------------------------------------------ etiquetas
    bool label(const std::string& name) {
        if (!ok()) return false;
        if (name.empty()) return fail("empty label name");
        if (labels_.find(name) != labels_.end()) {
            return fail("duplicate label: " + name);
        }
        if (image_.size() > (std::size_t)INSTR_LAST_BYTE) {
            return fail("label address out of range: " + name);
        }
        labels_[name] = (uint16_t)image_.size();
        return true;
    }

    // Resuelve etiquetas y valida que todo destino de control sea el inicio
    // real de una instruccion. Debe llamarse al terminar de emitir.
    bool finalize() {
        if (!ok()) return false;

        for (const Fixup& f : fixups_) {
            const auto it = labels_.find(f.label);
            if (it == labels_.end()) {
                return fail("undefined label: " + f.label);
            }
            const uint16_t target = it->second;
            if (target > INSTR_LAST_BYTE) {
                return fail("label out of range: " + f.label);
            }
            patch_addr10(f.offset, target);
        }
        fixups_.clear();

        for (std::size_t site : jump_sites_) {
            const uint16_t target = read_addr10(site);
            if (target > INSTR_LAST_BYTE) {
                return fail("control target out of range");
            }
            if (!starts_[target]) {
                return fail("control target is not an instruction start");
            }
        }
        jump_sites_.clear();
        return true;
    }

    // ------------------------------------------------------- 1 byte: registro
    bool inc(uint8_t rd)  { return emit_reg1(0x0, rd); }
    bool dec(uint8_t rd)  { return emit_reg1(0x1, rd); }
    bool bit_not(uint8_t rd) { return emit_reg1(0x2, rd); }
    bool push(uint8_t rs) { return emit_reg1(0x3, rs); }
    bool pop(uint8_t rd)  { return emit_reg1(0x4, rd); }
    bool inc_ar(uint8_t ar) {
        if (!ok()) return false;
        if (ar > 1) return fail("address register out of range");
        return emit_1(0x8, ar);
    }

    // ------------------------------------------------------- 1 byte: control
    bool ret()  { return emit_1(0x5, 0); }
    bool nop()  { return emit_1(0x6, 0); }
    bool halt() { return emit_1(0x7, 0); }

    // ------------------------------------------------------- 2 bytes: ALU
    bool alu(AluOp8 op, uint8_t rd, uint8_t rs) {
        if (!ok()) return false;
        if (rd > 3 || rs > 3) return fail("GPR out of range");
        const uint8_t code = (uint8_t)op;
        if (code > 5) return fail("reserved ALU operation");
        const uint8_t wb = (code == 5) ? 0u : 1u; // CMP no escribe registro
        const uint16_t p = (uint16_t)(((uint16_t)code << 7) |
                                      ((uint16_t)rd << 5) |
                                      ((uint16_t)rs << 3) |
                                      ((uint16_t)wb << 2));
        return emit_2(0x0, p);
    }

    // ------------------------------------------------------- 2 bytes: datos
    bool mov(uint8_t rd, uint8_t rs) {
        if (!ok()) return false;
        if (rd > 3 || rs > 3) return fail("GPR out of range");
        return emit_2(0x1, (uint16_t)(((uint16_t)rd << 8) | ((uint16_t)rs << 6)));
    }

    bool ldi(uint8_t rd, uint8_t imm8) {
        if (!ok()) return false;
        if (rd > 3) return fail("GPR out of range");
        return emit_2(0x2, (uint16_t)(((uint16_t)rd << 8) | imm8));
    }

    bool ldi10(uint8_t ar, uint16_t addr10) {
        if (!ok()) return false;
        if (ar > 1) return fail("address register out of range");
        if (addr10 > 0x03FFu) return fail("address out of 10-bit range");
        return emit_2((ar == 0) ? 0x3 : 0x4, addr10);
    }

    bool load_ind(uint8_t rd, uint8_t ar) {
        if (!ok()) return false;
        if (rd > 3) return fail("GPR out of range");
        if (ar > 1) return fail("address register out of range");
        return emit_2(0xB, (uint16_t)(((uint16_t)rd << 8) | ((uint16_t)ar << 7)));
    }

    bool store_ind(uint8_t rs, uint8_t ar) {
        if (!ok()) return false;
        if (rs > 3) return fail("GPR out of range");
        if (ar > 1) return fail("address register out of range");
        return emit_2(0xC, (uint16_t)(((uint16_t)rs << 8) | ((uint16_t)ar << 7)));
    }

    bool in_port(uint8_t rd, uint8_t port8) {
        if (!ok()) return false;
        if (rd > 3) return fail("GPR out of range");
        return emit_2(0xD, (uint16_t)(((uint16_t)rd << 8) | port8));
    }

    bool out_port(uint8_t port8, uint8_t rs) {
        if (!ok()) return false;
        if (rs > 3) return fail("GPR out of range");
        return emit_2(0xE, (uint16_t)(((uint16_t)rs << 8) | port8));
    }

    // ------------------------------------------------------- 3 bytes: memoria
    bool load_dir(uint8_t rd, uint16_t addr10) {
        if (!ok()) return false;
        if (rd > 3) return fail("GPR out of range");
        if (addr10 > 0x03FFu) return fail("address out of 10-bit range");
        const uint32_t p = ((uint32_t)rd << 16) | ((uint32_t)addr10 << 6);
        return emit_3(0x0, p);
    }

    bool store_dir(uint8_t rs, uint16_t addr10) {
        if (!ok()) return false;
        if (rs > 3) return fail("GPR out of range");
        if (addr10 > 0x03FFu) return fail("address out of 10-bit range");
        const uint32_t p = ((uint32_t)rs << 16) | ((uint32_t)addr10 << 6);
        return emit_3(0x1, p);
    }

    // ------------------------------------------------------- 2 bytes: control
    bool jmp(uint16_t target) { return emit_jump(Op::JMP, target); }
    bool jz(uint16_t target)  { return emit_jump(Op::JZ,  target); }
    bool jnz(uint16_t target) { return emit_jump(Op::JNZ, target); }
    bool jc(uint16_t target)  { return emit_jump(Op::JC,  target); }
    bool jnc(uint16_t target) { return emit_jump(Op::JNC, target); }
    bool call(uint16_t target) { return emit_jump(Op::CALL, target); }

    bool jmp_label(const std::string& name) { return emit_jump_label(Op::JMP, name); }
    bool jz_label(const std::string& name)  { return emit_jump_label(Op::JZ,  name); }
    bool jnz_label(const std::string& name) { return emit_jump_label(Op::JNZ, name); }
    bool jc_label(const std::string& name)  { return emit_jump_label(Op::JC,  name); }
    bool jnc_label(const std::string& name) { return emit_jump_label(Op::JNC, name); }
    bool call_label(const std::string& name) { return emit_jump_label(Op::CALL, name); }

private:
    struct Fixup {
        std::size_t offset; // Offset del primer byte del payload de 10 bits.
        std::string label;
    };

    bool fail(const std::string& msg) {
        if (error_.empty()) error_ = msg;
        return false;
    }

    bool ensure_space(std::size_t len) {
        if (!ok()) return false;
        const std::size_t end = image_.size() + len; // primer byte siguiente
        if (end > MAX_IMAGE_BYTES) {
            return fail("instruction does not fit before sentinel 0x3FF");
        }
        return true;
    }

    bool emit_1(uint8_t opcode, uint8_t r) {
        if (!ensure_space(1)) return false;
        mark_start(image_.size());
        image_.push_back((uint8_t)(((opcode & 0x0Fu) << 2) | (r & 0x03u)));
        return true;
    }

    bool emit_reg1(uint8_t opcode, uint8_t r) {
        if (!ok()) return false;
        if (r > 3) return fail("GPR out of range");
        return emit_1(opcode, r);
    }

    bool emit_2(uint8_t opcode, uint16_t payload10) {
        if (!ensure_space(2)) return false;
        mark_start(image_.size());
        image_.push_back((uint8_t)(0x40u | ((opcode & 0x0Fu) << 2) |
                                   ((payload10 >> 8) & 0x03u)));
        image_.push_back((uint8_t)(payload10 & 0x00FFu));
        return true;
    }

    bool emit_3(uint8_t opcode, uint32_t payload18) {
        if (!ensure_space(3)) return false;
        mark_start(image_.size());
        image_.push_back((uint8_t)(0x80u | ((opcode & 0x0Fu) << 2) |
                                   ((payload18 >> 16) & 0x03u)));
        image_.push_back((uint8_t)((payload18 >> 8) & 0x00FFu));
        image_.push_back((uint8_t)(payload18 & 0x00FFu));
        return true;
    }

    bool emit_jump(Op op, uint16_t target) {
        if (!ok()) return false;
        const uint8_t opcode = jump_opcode(op);
        if (opcode == 0xFFu) return fail("invalid jump operation");
        if (target > INSTR_LAST_BYTE) return fail("control target out of range");
        if (op == Op::CALL &&
            (uint32_t)image_.size() + 2u > (uint32_t)INSTR_LAST_BYTE) {
            return fail("CALL return address out of range");
        }
        const std::size_t site = image_.size();
        if (!emit_2(opcode, target)) return false;
        jump_sites_.push_back(site);
        return true;
    }

    bool emit_jump_label(Op op, const std::string& name) {
        if (!ok()) return false;
        if (name.empty()) return fail("empty label name");
        if (!emit_jump(op, 0)) return false;
        fixups_.push_back(Fixup{image_.size() - 2u, name});
        return true;
    }

    static uint8_t jump_opcode(Op op) {
        switch (op) {
            case Op::JMP:  return 0x5;
            case Op::JZ:   return 0x6;
            case Op::JNZ:  return 0x7;
            case Op::JC:   return 0x8;
            case Op::JNC:  return 0x9;
            case Op::CALL: return 0xA;
            default:       return 0xFF;
        }
    }

    void mark_start(std::size_t at) {
        if (at < starts_.size()) starts_[at] = true;
    }

    void patch_addr10(std::size_t offset, uint16_t addr10) {
        image_[offset] = (uint8_t)((image_[offset] & 0xFCu) |
                                   ((addr10 >> 8) & 0x03u));
        image_[offset + 1] = (uint8_t)(addr10 & 0x00FFu);
    }

    uint16_t read_addr10(std::size_t offset) const {
        return (uint16_t)(((uint16_t)(image_[offset] & 0x03u) << 8) |
                          (uint16_t)image_[offset + 1]);
    }

    std::vector<uint8_t> image_;
    std::unordered_map<std::string, uint16_t> labels_;
    std::vector<Fixup> fixups_;
    std::vector<std::size_t> jump_sites_;
    std::array<bool, 1024> starts_;
    std::string error_;
};

} // namespace isa
} // namespace bc8

#endif // BYTECOMPRESS8_ASSEMBLER_H
