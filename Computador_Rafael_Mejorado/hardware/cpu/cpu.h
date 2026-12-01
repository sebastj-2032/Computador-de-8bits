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

enum class CpuState : uint8_t {
    IDLE = 0,
    EXECUTE,
    MEMORY_READ,
    MEMORY_COMMIT,
    MEMORY_WRITE,
    PUSH_WRITE,
    POP_READ,
    POP_COMMIT,
    CALL_HIGH,
    CALL_LOW,
    CALL_COMMIT,
    RETURN_LOW,
    RETURN_HIGH,
    RETURN_COMMIT,
    IO_READ,
    IO_READ_COMMIT,
    IO_WRITE,
    HALTED
};

enum class FetchState : uint8_t {
    WAIT_SLOT = 0,
    FETCH_FIRST,
    FETCH_SECOND,
    FETCH_THIRD
};

SC_MODULE(Cpu) {
    sc_in<bool> clk;
    sc_in<bool> reset;

    sc_out<addr_t> instruction_address;
    sc_in<data_t> instruction_data;

    sc_out<addr_t> data_address;
    sc_out<data_t> data_write_data;
    sc_out<bool> data_read_enable;
    sc_out<bool> data_write_enable;
    sc_in<data_t> data_read_data;

    sc_out<sc_dt::sc_uint<8>> io_port;
    sc_out<data_t> io_write_data;
    sc_out<bool> io_read_enable;
    sc_out<bool> io_write_enable;
    sc_in<data_t> io_read_data;

    sc_out<bool> halted;
    sc_out<bool> instruction_error;
    sc_out<bool> instruction_address_error;
    sc_out<bool> stack_error;

    // Puertos opcionales para integracion binucleo (bus compartido, MMU e IRQ).
    // Si no se conectan, before_end_of_elaboration() los enlaza a valores por defecto.
    static constexpr uint16_t INT_VECTOR = 0x002;
    sc_in<bool>  bus_grant{"bus_grant"};
    sc_in<bool>  bus_fault{"bus_fault"};
    sc_in<bool>  irq{"irq"};
    sc_out<bool> iack{"iack"};

    sc_signal<bool> default_bus_grant_{"default_bus_grant"};
    sc_signal<bool> default_bus_fault_{"default_bus_fault"};
    sc_signal<bool> default_irq_{"default_irq"};
    sc_signal<bool> default_iack_{"default_iack"};

    uint64_t bus_stalls = 0;
    uint64_t bus_accesses = 0;
    uint64_t instructions_retired = 0;

    RegisterBank registers;
    Alu8 alu;

    sc_signal<sc_dt::sc_uint<5>> state;
    sc_signal<sc_dt::sc_uint<2>> fetch_state;
    sc_signal<addr_t> fetch_pc_signal;
    sc_signal<bool> execute_packet_toggle_signal;

    sc_signal<reg_id_t> r_read1_idx_sig;
    sc_signal<data_t> r_read1_data_sig;
    sc_signal<reg_id_t> r_read2_idx_sig;
    sc_signal<data_t> r_read2_data_sig;
    sc_signal<reg_id_t> r_write_idx_sig;
    sc_signal<data_t> r_write_data_sig;
    sc_signal<bool> r_write_enable_sig;

    sc_signal<bool> ar_read_idx_sig;
    sc_signal<addr_t> ar_read_data_sig;
    sc_signal<bool> ar_write_idx_sig;
    sc_signal<addr_t> ar_write_data_sig;
    sc_signal<bool> ar_write_enable_sig;

    sc_signal<addr_t> sp_sig;
    sc_signal<addr_t> sp_write_data_sig;
    sc_signal<bool> sp_write_enable_sig;
    sc_signal<bool> sp_inc_sig;
    sc_signal<bool> sp_dec_sig;

    sc_signal<addr_t> pc_sig;
    sc_signal<addr_t> pc_write_data_sig;
    sc_signal<bool> pc_write_enable_sig;
    sc_signal<bool> pc_inc_sig;

    sc_signal<bool> flag_z_sig;
    sc_signal<bool> flag_c_sig;
    sc_signal<bool> flag_n_sig;
    sc_signal<bool> flag_v_sig;
    sc_signal<bool> flag_z_in_sig;
    sc_signal<bool> flag_c_in_sig;
    sc_signal<bool> flag_n_in_sig;
    sc_signal<bool> flag_v_in_sig;
    sc_signal<bool> flags_write_enable_sig;

    sc_signal<alu_op_t> alu_op_sig;
    sc_signal<data_t> alu_result_sig;
    sc_signal<bool> alu_flag_z_sig;
    sc_signal<bool> alu_flag_c_sig;
    sc_signal<bool> alu_flag_n_sig;

    std::array<uint8_t, 3> instruction_bytes_;
    uint8_t instruction_length_;
    uint16_t instruction_pc_;
    uint16_t return_address_;
    uint16_t return_target_;
    uint8_t saved_data_;
    uint8_t return_low_;
    uint8_t return_high_;
    isa::DecodedInstruction decoded_;
    struct PipelineEntry {
        bool valid;
        uint16_t pc;
        uint8_t length;
        std::array<uint8_t, 3> bytes;
        isa::DecodedInstruction instruction;

        PipelineEntry()
            : valid(false), pc(0), length(0), bytes{{0, 0, 0}},
              instruction() {}
    };
    std::array<uint8_t, 3> fetch_bytes_;
    uint8_t fetch_length_;
    uint16_t fetch_instruction_pc_;
    PipelineEntry fetch_decode_entry_;
    bool execute_packet_toggle_;
    bool pipeline_enabled_;
    bool instruction_error_;
    bool instruction_address_error_;
    bool stack_error_;
    bool memory_fault_;

    void before_end_of_elaboration() override {
        default_bus_grant_.write(true);
        default_bus_fault_.write(false);
        default_irq_.write(false);
        if (bus_grant.bind_count() == 0) bus_grant(default_bus_grant_);
        if (bus_fault.bind_count() == 0) bus_fault(default_bus_fault_);
        if (irq.bind_count() == 0)       irq(default_irq_);
        if (iack.bind_count() == 0)      iack(default_iack_);
    }

    SC_HAS_PROCESS(Cpu);

    // Disabling overlap provides the serialized reference mode used by tests.
    explicit Cpu(sc_module_name name, bool pipeline_enabled = true)
        : sc_module(name),
          registers("registers"),
          alu("alu"),
          instruction_bytes_{{0, 0, 0}},
          instruction_length_(0),
          instruction_pc_(0),
          return_address_(0),
          return_target_(0),
          saved_data_(0),
          return_low_(0),
          return_high_(0),
          decoded_(),
          fetch_bytes_{{0, 0, 0}},
          fetch_length_(0),
          fetch_instruction_pc_(0),
          fetch_decode_entry_(),
          execute_packet_toggle_(false),
          pipeline_enabled_(pipeline_enabled),
          instruction_error_(false),
          instruction_address_error_(false),
          stack_error_(false),
          memory_fault_(false) {
        bind_registers();
        bind_alu();

        SC_METHOD(tick);
        sensitive << clk.pos() << reset.pos();
        dont_initialize();

        SC_METHOD(drive_outputs);
        sensitive << state << fetch_state << fetch_pc_signal
                  << execute_packet_toggle_signal << reset << pc_sig << sp_sig
                  << r_read1_data_sig << r_read2_data_sig << ar_read_data_sig
                  << flag_z_sig << flag_c_sig
                  << alu_result_sig << alu_flag_z_sig << alu_flag_c_sig << alu_flag_n_sig
                  << data_read_data << io_read_data
                  << bus_grant << bus_fault;
    }

    bool memory_fault() const { return memory_fault_; }

    uint8_t read_register(uint8_t index) const {
        return registers.read_r(index);
    }

    uint16_t read_address_register(uint8_t index) const {
        return registers.read_ar(index);
    }

    uint16_t read_stack_pointer() const {
        return registers.read_sp();
    }

    uint16_t read_program_counter() const {
        return registers.read_pc();
    }

    Flags read_status_flags() const {
        return registers.read_flags();
    }

private:
    static CpuState current_state(const sc_signal<sc_dt::sc_uint<5>>& signal) {
        return static_cast<CpuState>(signal.read().to_uint());
    }

    void set_state(CpuState next) {
        state.write(static_cast<uint8_t>(next));
    }

    static FetchState current_fetch_state(
        const sc_signal<sc_dt::sc_uint<2>>& signal) {
        return static_cast<FetchState>(signal.read().to_uint());
    }

    void set_fetch_state(FetchState next) {
        fetch_state.write(static_cast<uint8_t>(next));
    }

    void set_fetch_pc(uint16_t value) {
        fetch_pc_signal.write((addr_t)(value & ADDR_MASK));
    }

    void bind_registers() {
        registers.clk(clk);
        registers.reset(reset);

        registers.r_read1_idx(r_read1_idx_sig);
        registers.r_read1_data(r_read1_data_sig);
        registers.r_read2_idx(r_read2_idx_sig);
        registers.r_read2_data(r_read2_data_sig);
        registers.r_write_idx(r_write_idx_sig);
        registers.r_write_data(r_write_data_sig);
        registers.r_write_en(r_write_enable_sig);

        registers.ar_read_idx(ar_read_idx_sig);
        registers.ar_read_data(ar_read_data_sig);
        registers.ar_write_idx(ar_write_idx_sig);
        registers.ar_write_data(ar_write_data_sig);
        registers.ar_write_en(ar_write_enable_sig);

        registers.sp_out(sp_sig);
        registers.sp_in(sp_write_data_sig);
        registers.sp_write_en(sp_write_enable_sig);
        registers.sp_inc(sp_inc_sig);
        registers.sp_dec(sp_dec_sig);

        registers.pc_out(pc_sig);
        registers.pc_in(pc_write_data_sig);
        registers.pc_write_en(pc_write_enable_sig);
        registers.pc_inc(pc_inc_sig);

        registers.flag_z_out(flag_z_sig);
        registers.flag_c_out(flag_c_sig);
        registers.flag_n_out(flag_n_sig);
        registers.flag_v_out(flag_v_sig);
        registers.flag_z_in(flag_z_in_sig);
        registers.flag_c_in(flag_c_in_sig);
        registers.flag_n_in(flag_n_in_sig);
        registers.flag_v_in(flag_v_in_sig);
        registers.flags_write_en(flags_write_enable_sig);
    }

    void bind_alu() {
        alu.operand_a(r_read1_data_sig);
        alu.operand_b(r_read2_data_sig);
        alu.alu_op(alu_op_sig);
        alu.result(alu_result_sig);
        alu.flag_z(alu_flag_z_sig);
        alu.flag_c(alu_flag_c_sig);
        alu.flag_n(alu_flag_n_sig);
    }

    void set_defaults() {
        instruction_address.write(0);

        r_read1_idx_sig.write(0);
        r_read2_idx_sig.write(0);
        r_write_idx_sig.write(0);
        r_write_data_sig.write(0);
        r_write_enable_sig.write(false);

        ar_read_idx_sig.write(false);
        ar_write_idx_sig.write(false);
        ar_write_data_sig.write(0);
        ar_write_enable_sig.write(false);

        sp_write_data_sig.write(0);
        sp_write_enable_sig.write(false);
        sp_inc_sig.write(false);
        sp_dec_sig.write(false);

        pc_write_data_sig.write(0);
        pc_write_enable_sig.write(false);
        pc_inc_sig.write(false);

        flag_z_in_sig.write(false);
        flag_c_in_sig.write(false);
        flag_n_in_sig.write(false);
        flag_v_in_sig.write(false);
        flags_write_enable_sig.write(false);

        alu_op_sig.write(ALU_ADD);

        data_address.write(0);
        data_write_data.write(0);
        data_read_enable.write(false);
        data_write_enable.write(false);

        io_port.write(0);
        io_write_data.write(0);
        io_read_enable.write(false);
        io_write_enable.write(false);
    }

    void write_next_pc(uint16_t value) {
        pc_write_data_sig.write((addr_t)(value & ADDR_MASK));
        pc_write_enable_sig.write(true);
    }

    void set_alu_operation(isa::AluOp8 operation) {
        AluOp hardware_operation = ALU_ADD;
        if (isa::to_hardware_alu_op(operation, hardware_operation)) {
            alu_op_sig.write(hardware_operation);
        }
    }

    bool branch_taken(isa::Op op) const {
        switch (op) {
            case isa::Op::JMP: return true;
            case isa::Op::JZ:  return flag_z_sig.read();
            case isa::Op::JNZ: return !flag_z_sig.read();
            case isa::Op::JC:  return flag_c_sig.read();
            case isa::Op::JNC: return !flag_c_sig.read();
            default:           return false;
        }
    }

    void drive_execute() {
        const uint16_t sequential_pc =
            static_cast<uint16_t>(instruction_pc_ + decoded_.length);

        switch (decoded_.op) {
            case isa::Op::ALU:
                r_read1_idx_sig.write(decoded_.rd);
                r_read2_idx_sig.write(decoded_.rs);
                set_alu_operation(decoded_.alu);
                r_write_idx_sig.write(decoded_.rd);
                r_write_data_sig.write(alu_result_sig.read());
                r_write_enable_sig.write(decoded_.writeback);
                flag_z_in_sig.write(alu_flag_z_sig.read());
                flag_c_in_sig.write(alu_flag_c_sig.read());
                flag_n_in_sig.write(alu_flag_n_sig.read());
                flags_write_enable_sig.write(true);
                write_next_pc(sequential_pc);
                break;

            case isa::Op::INC:
            case isa::Op::DEC:
            case isa::Op::NOT:
                r_read1_idx_sig.write(decoded_.rd);
                r_write_idx_sig.write(decoded_.rd);
                r_write_data_sig.write(alu_result_sig.read());
                r_write_enable_sig.write(true);
                if (decoded_.op == isa::Op::INC || decoded_.op == isa::Op::DEC) {
                    r_read2_idx_sig.write(0);
                    alu_op_sig.write(decoded_.op == isa::Op::INC ? ALU_INC : ALU_DEC);
                } else {
                    alu_op_sig.write(ALU_NOT);
                }
                flag_z_in_sig.write(alu_flag_z_sig.read());
                flag_c_in_sig.write(alu_flag_c_sig.read());
                flag_n_in_sig.write(alu_flag_n_sig.read());
                flags_write_enable_sig.write(true);
                write_next_pc(sequential_pc);
                break;

            case isa::Op::MOV:
                r_read1_idx_sig.write(decoded_.rs);
                r_write_idx_sig.write(decoded_.rd);
                r_write_data_sig.write(r_read1_data_sig.read());
                r_write_enable_sig.write(true);
                write_next_pc(sequential_pc);
                break;

            case isa::Op::LDI:
                r_write_idx_sig.write(decoded_.rd);
                r_write_data_sig.write(decoded_.imm8);
                r_write_enable_sig.write(true);
                write_next_pc(sequential_pc);
                break;

            case isa::Op::LDI10_AR0:
            case isa::Op::LDI10_AR1:
                ar_write_idx_sig.write(decoded_.op == isa::Op::LDI10_AR1);
                ar_write_data_sig.write(decoded_.addr10);
                ar_write_enable_sig.write(true);
                write_next_pc(sequential_pc);
                break;

            case isa::Op::INC_AR:
                ar_read_idx_sig.write(decoded_.ar != 0);
                ar_write_idx_sig.write(decoded_.ar != 0);
                ar_write_data_sig.write(
                    (addr_t)((ar_read_data_sig.read() + 1u) & ADDR_MASK));
                ar_write_enable_sig.write(true);
                write_next_pc(sequential_pc);
                break;

            case isa::Op::JMP:
            case isa::Op::JZ:
            case isa::Op::JNZ:
            case isa::Op::JC:
            case isa::Op::JNC:
                write_next_pc(branch_taken(decoded_.op) ? decoded_.addr10 : sequential_pc);
                break;

            case isa::Op::NOP:
                write_next_pc(sequential_pc);
                break;

            case isa::Op::LOAD_IND:
                ar_read_idx_sig.write(decoded_.ar != 0);
                break;

            case isa::Op::LOAD_DIR:
            case isa::Op::STORE_IND:
            case isa::Op::STORE_DIR:
            case isa::Op::POP:
            case isa::Op::RET:
            case isa::Op::CALL:
            case isa::Op::IN_PORT:
            case isa::Op::OUT_PORT:
            case isa::Op::HALT:
            case isa::Op::INVALID:
                break;

            case isa::Op::PUSH:
                r_read1_idx_sig.write(decoded_.rs);
                break;
        }
    }

    void drive_outputs() {
        set_defaults();
        halted.write(false);
        instruction_error.write(instruction_error_);
        instruction_address_error.write(instruction_address_error_);
        stack_error.write(stack_error_);

        if (reset.read()) {
            instruction_address.write(0);
            return;
        }

        const uint16_t fetch_pc =
            static_cast<uint16_t>(fetch_pc_signal.read());
        switch (current_fetch_state(fetch_state)) {
            case FetchState::FETCH_FIRST:
                instruction_address.write(
                    fetch_pc <= isa::INSTR_LAST_BYTE ? (addr_t)fetch_pc
                                                     : (addr_t)0);
                break;
            case FetchState::FETCH_SECOND:
                instruction_address.write((addr_t)(fetch_instruction_pc_ + 1u));
                break;
            case FetchState::FETCH_THIRD:
                instruction_address.write((addr_t)(fetch_instruction_pc_ + 2u));
                break;
            case FetchState::WAIT_SLOT:
                break;
        }

        const CpuState current = current_state(state);
        switch (current) {
            case CpuState::IDLE:
                break;

            case CpuState::EXECUTE:
                drive_execute();
                break;

            case CpuState::MEMORY_READ:
                if (decoded_.op == isa::Op::LOAD_IND) {
                    ar_read_idx_sig.write(decoded_.ar != 0);
                }
                data_address.write(decoded_.op == isa::Op::LOAD_IND
                                       ? ar_read_data_sig.read()
                                       : (addr_t)decoded_.addr10);
                data_read_enable.write(true);
                break;

            case CpuState::MEMORY_COMMIT:
                r_write_idx_sig.write(decoded_.rd);
                r_write_data_sig.write(saved_data_);
                r_write_enable_sig.write(true);
                write_next_pc((uint16_t)(instruction_pc_ + decoded_.length));
                break;

            case CpuState::MEMORY_WRITE:
                r_read1_idx_sig.write(decoded_.op == isa::Op::STORE_IND ||
                                      decoded_.op == isa::Op::STORE_DIR
                                          ? decoded_.rs : 0);
                if (decoded_.op == isa::Op::STORE_IND) {
                    ar_read_idx_sig.write(decoded_.ar != 0);
                }
                data_address.write(decoded_.op == isa::Op::STORE_IND
                                       ? ar_read_data_sig.read()
                                       : (addr_t)decoded_.addr10);
                data_write_data.write(r_read1_data_sig.read());
                data_write_enable.write(true);
                if (bus_grant.read() && !bus_fault.read()) {
                    write_next_pc((uint16_t)(instruction_pc_ + decoded_.length));
                }
                break;

            case CpuState::PUSH_WRITE:
                data_address.write((addr_t)(static_cast<uint16_t>(sp_sig.read()) - 1u));
                data_write_data.write(saved_data_);
                data_write_enable.write(true);
                if (bus_grant.read() && !bus_fault.read()) {
                    sp_write_data_sig.write((addr_t)(static_cast<uint16_t>(sp_sig.read()) - 1u));
                    sp_write_enable_sig.write(true);
                    write_next_pc((uint16_t)(instruction_pc_ + decoded_.length));
                }
                break;

            case CpuState::POP_READ:
                data_address.write(sp_sig.read());
                data_read_enable.write(true);
                break;

            case CpuState::POP_COMMIT:
                r_write_idx_sig.write(decoded_.rd);
                r_write_data_sig.write(saved_data_);
                r_write_enable_sig.write(true);
                sp_write_data_sig.write((addr_t)(static_cast<uint16_t>(sp_sig.read()) + 1u));
                sp_write_enable_sig.write(true);
                write_next_pc((uint16_t)(instruction_pc_ + decoded_.length));
                break;

            case CpuState::CALL_HIGH:
                data_address.write((addr_t)(static_cast<uint16_t>(sp_sig.read()) - 1u));
                data_write_data.write((uint8_t)((return_address_ >> 8) & 0x03u));
                data_write_enable.write(true);
                break;

            case CpuState::CALL_LOW:
                data_address.write((addr_t)(static_cast<uint16_t>(sp_sig.read()) - 2u));
                data_write_data.write((uint8_t)(return_address_ & 0xFFu));
                data_write_enable.write(true);
                break;

            case CpuState::CALL_COMMIT:
                sp_write_data_sig.write((addr_t)(static_cast<uint16_t>(sp_sig.read()) - 2u));
                sp_write_enable_sig.write(true);
                write_next_pc(return_target_);
                break;

            case CpuState::RETURN_LOW:
                data_address.write(sp_sig.read());
                data_read_enable.write(true);
                break;

            case CpuState::RETURN_HIGH:
                data_address.write((addr_t)(static_cast<uint16_t>(sp_sig.read()) + 1u));
                data_read_enable.write(true);
                break;

            case CpuState::RETURN_COMMIT:
                sp_write_data_sig.write((addr_t)(static_cast<uint16_t>(sp_sig.read()) + 2u));
                sp_write_enable_sig.write(true);
                write_next_pc(return_target_);
                break;

            case CpuState::IO_READ:
                io_port.write(decoded_.port8);
                io_read_enable.write(true);
                break;

            case CpuState::IO_READ_COMMIT:
                r_write_idx_sig.write(decoded_.rd);
                r_write_data_sig.write(saved_data_);
                r_write_enable_sig.write(true);
                write_next_pc((uint16_t)(instruction_pc_ + decoded_.length));
                break;

            case CpuState::IO_WRITE:
                r_read1_idx_sig.write(decoded_.rs);
                io_port.write(decoded_.port8);
                io_write_data.write(r_read1_data_sig.read());
                io_write_enable.write(true);
                write_next_pc((uint16_t)(instruction_pc_ + decoded_.length));
                break;

            case CpuState::HALTED:
                halted.write(true);
                break;
        }
    }

    void clear_errors() {
        instruction_error_ = false;
        instruction_address_error_ = false;
        stack_error_ = false;
        memory_fault_ = false;
    }

    bool has_fatal_error() const {
        return instruction_error_ || instruction_address_error_ ||
               stack_error_ || memory_fault_;
    }

    void stop_with_instruction_error(bool address_error) {
        if (address_error) {
            instruction_address_error_ = true;
        } else {
            instruction_error_ = true;
        }
        set_state(CpuState::HALTED);
    }

    void stop_with_stack_error() {
        stack_error_ = true;
        set_state(CpuState::HALTED);
    }

    void queue_fetch_entry(isa::DecodeError forced_error =
                               isa::DecodeError::NONE) {
        fetch_decode_entry_.valid = true;
        fetch_decode_entry_.pc = fetch_instruction_pc_;
        fetch_decode_entry_.length = fetch_length_;
        fetch_decode_entry_.bytes = fetch_bytes_;
        if (forced_error == isa::DecodeError::NONE) {
            fetch_decode_entry_.instruction =
                isa::decode(fetch_bytes_.data(),
                            fetch_length_ == 0 ? 1 : fetch_length_,
                            fetch_instruction_pc_);
        } else {
            fetch_decode_entry_.instruction = isa::DecodedInstruction{};
            fetch_decode_entry_.instruction.length = fetch_length_;
            fetch_decode_entry_.instruction.error = forced_error;
        }
        if (fetch_length_ != 0) {
            set_fetch_pc((uint16_t)(fetch_instruction_pc_ + fetch_length_));
        }
        set_fetch_state(FetchState::WAIT_SLOT);
    }

    void progress_fetch_stage() {
        if (fetch_decode_entry_.valid) {
            set_fetch_state(FetchState::WAIT_SLOT);
            return;
        }

        const FetchState current = current_fetch_state(fetch_state);
        if (current == FetchState::WAIT_SLOT) {
            set_fetch_state(FetchState::FETCH_FIRST);
            return;
        }

        switch (current) {
            case FetchState::FETCH_FIRST: {
                fetch_instruction_pc_ =
                    static_cast<uint16_t>(fetch_pc_signal.read());
                if (fetch_instruction_pc_ > isa::INSTR_LAST_BYTE) {
                    fetch_length_ = 0;
                    queue_fetch_entry(isa::DecodeError::OUT_OF_RANGE);
                    return;
                }

                fetch_bytes_ = {{0, 0, 0}};
                fetch_bytes_[0] = (uint8_t)instruction_data.read();
                fetch_length_ = isa::instruction_length(fetch_bytes_[0]);
                if (fetch_length_ == 0) {
                    queue_fetch_entry();
                    return;
                }

                const uint32_t last_byte =
                    (uint32_t)fetch_instruction_pc_ + fetch_length_ - 1u;
                if (last_byte > isa::INSTR_LAST_BYTE) {
                    queue_fetch_entry(isa::DecodeError::OUT_OF_RANGE);
                    return;
                }
                if (fetch_length_ == 1) {
                    queue_fetch_entry();
                } else {
                    set_fetch_state(FetchState::FETCH_SECOND);
                }
                break;
            }

            case FetchState::FETCH_SECOND:
                fetch_bytes_[1] = (uint8_t)instruction_data.read();
                if (fetch_length_ == 2) {
                    queue_fetch_entry();
                } else {
                    set_fetch_state(FetchState::FETCH_THIRD);
                }
                break;

            case FetchState::FETCH_THIRD:
                fetch_bytes_[2] = (uint8_t)instruction_data.read();
                queue_fetch_entry();
                break;

            case FetchState::WAIT_SLOT:
                break;
        }
    }

    bool issue_fetch_entry() {
        if (!fetch_decode_entry_.valid) return false;

        fetch_decode_entry_.valid = false;
        instruction_pc_ = fetch_decode_entry_.pc;
        instruction_length_ = fetch_decode_entry_.length;
        instruction_bytes_ = fetch_decode_entry_.bytes;
        decoded_ = fetch_decode_entry_.instruction;

        if (!decoded_.ok()) {
            const bool address_error =
                decoded_.error == isa::DecodeError::INVALID_TARGET ||
                decoded_.error == isa::DecodeError::OUT_OF_RANGE;
            stop_with_instruction_error(address_error);
            return false;
        }

        set_state(CpuState::EXECUTE);
        execute_packet_toggle_ = !execute_packet_toggle_;
        execute_packet_toggle_signal.write(execute_packet_toggle_);
        return true;
    }

    void flush_fetch_stage(uint16_t target) {
        fetch_decode_entry_ = PipelineEntry{};
        fetch_bytes_ = {{0, 0, 0}};
        fetch_length_ = 0;
        fetch_instruction_pc_ = target;
        set_fetch_pc(target);
        set_fetch_state(FetchState::FETCH_FIRST);
    }

    void stop_fetch_stage() {
        fetch_decode_entry_ = PipelineEntry{};
        set_fetch_state(FetchState::WAIT_SLOT);
    }

    void advance_execute_stage(bool& completed, bool& redirect,
                               uint16_t& redirect_target, bool& stopped) {
        const CpuState current = current_state(state);
        switch (current) {
            case CpuState::IDLE:
                completed = true;
                break;

            case CpuState::EXECUTE:
                switch (decoded_.op) {
                    case isa::Op::LOAD_IND:
                    case isa::Op::LOAD_DIR:
                        set_state(CpuState::MEMORY_READ);
                        break;

                    case isa::Op::STORE_IND:
                    case isa::Op::STORE_DIR:
                        set_state(CpuState::MEMORY_WRITE);
                        break;

                    case isa::Op::PUSH: {
                        const uint16_t sp = static_cast<uint16_t>(sp_sig.read());
                        if (sp < 0x181u || sp > 0x200u) {
                            stop_with_stack_error();
                            stopped = true;
                            break;
                        }
                        saved_data_ = (uint8_t)r_read1_data_sig.read();
                        set_state(CpuState::PUSH_WRITE);
                        break;
                    }

                    case isa::Op::POP: {
                        const uint16_t sp = static_cast<uint16_t>(sp_sig.read());
                        if (sp < 0x180u || sp > 0x1FFu) {
                            stop_with_stack_error();
                            stopped = true;
                            break;
                        }
                        set_state(CpuState::POP_READ);
                        break;
                    }

                    case isa::Op::CALL: {
                        const uint16_t sp = static_cast<uint16_t>(sp_sig.read());
                        const uint16_t ret =
                            static_cast<uint16_t>(instruction_pc_ + decoded_.length);
                        if (sp < 0x182u || sp > 0x200u) {
                            stop_with_stack_error();
                            stopped = true;
                            break;
                        }
                        if (decoded_.addr10 > isa::INSTR_LAST_BYTE ||
                            ret > isa::INSTR_LAST_BYTE) {
                            stop_with_instruction_error(true);
                            stopped = true;
                            break;
                        }
                        return_address_ = ret;
                        return_target_ = decoded_.addr10;
                        set_state(CpuState::CALL_HIGH);
                        break;
                    }

                    case isa::Op::RET: {
                        const uint16_t sp = static_cast<uint16_t>(sp_sig.read());
                        if (sp < 0x180u || sp > 0x1FEu) {
                            stop_with_stack_error();
                            stopped = true;
                            break;
                        }
                        set_state(CpuState::RETURN_LOW);
                        break;
                    }

                    case isa::Op::IN_PORT:
                        set_state(CpuState::IO_READ);
                        break;

                    case isa::Op::OUT_PORT:
                        set_state(CpuState::IO_WRITE);
                        break;

                    case isa::Op::HALT:
                        set_state(CpuState::HALTED);
                        stopped = true;
                        break;

                    default:
                        if (decoded_.op == isa::Op::JMP ||
                            decoded_.op == isa::Op::JZ ||
                            decoded_.op == isa::Op::JNZ ||
                            decoded_.op == isa::Op::JC ||
                            decoded_.op == isa::Op::JNC) {
                            if (branch_taken(decoded_.op)) {
                                redirect = true;
                                redirect_target = decoded_.addr10;
                            }
                        }
                        set_state(CpuState::IDLE);
                        completed = true;
                        break;
                }
                break;

            case CpuState::MEMORY_READ:
                if (bus_fault.read()) { memory_fault_ = true; set_state(CpuState::HALTED); stopped = true; break; }
                if (!bus_grant.read()) { ++bus_stalls; break; }
                ++bus_accesses;
                saved_data_ = (uint8_t)data_read_data.read();
                set_state(CpuState::MEMORY_COMMIT);
                break;

            case CpuState::MEMORY_WRITE:
            case CpuState::PUSH_WRITE:
                if (bus_fault.read()) { memory_fault_ = true; set_state(CpuState::HALTED); stopped = true; break; }
                if (!bus_grant.read()) { ++bus_stalls; break; }
                ++bus_accesses;
                set_state(CpuState::IDLE);
                completed = true;
                break;

            case CpuState::MEMORY_COMMIT:
            case CpuState::POP_COMMIT:
            case CpuState::IO_READ_COMMIT:
            case CpuState::IO_WRITE:
                set_state(CpuState::IDLE);
                completed = true;
                break;

            case CpuState::POP_READ:
                if (bus_fault.read()) { memory_fault_ = true; set_state(CpuState::HALTED); stopped = true; break; }
                if (!bus_grant.read()) { ++bus_stalls; break; }
                ++bus_accesses;
                saved_data_ = (uint8_t)data_read_data.read();
                set_state(CpuState::POP_COMMIT);
                break;

            case CpuState::CALL_HIGH:
                if (bus_fault.read()) { memory_fault_ = true; set_state(CpuState::HALTED); stopped = true; break; }
                if (!bus_grant.read()) { ++bus_stalls; break; }
                ++bus_accesses;
                set_state(CpuState::CALL_LOW);
                break;

            case CpuState::CALL_LOW:
                if (bus_fault.read()) { memory_fault_ = true; set_state(CpuState::HALTED); stopped = true; break; }
                if (!bus_grant.read()) { ++bus_stalls; break; }
                ++bus_accesses;
                set_state(CpuState::CALL_COMMIT);
                break;

            case CpuState::CALL_COMMIT:
                set_state(CpuState::IDLE);
                completed = true;
                redirect = true;
                redirect_target = return_target_;
                break;

            case CpuState::RETURN_LOW:
                if (bus_fault.read()) { memory_fault_ = true; set_state(CpuState::HALTED); stopped = true; break; }
                if (!bus_grant.read()) { ++bus_stalls; break; }
                ++bus_accesses;
                return_low_ = (uint8_t)data_read_data.read();
                set_state(CpuState::RETURN_HIGH);
                break;

            case CpuState::RETURN_HIGH: {
                if (bus_fault.read()) { memory_fault_ = true; set_state(CpuState::HALTED); stopped = true; break; }
                if (!bus_grant.read()) { ++bus_stalls; break; }
                ++bus_accesses;
                return_high_ = (uint8_t)data_read_data.read();
                const uint16_t target =
                    (uint16_t)(((uint16_t)(return_high_ & 0x03u) << 8) |
                               return_low_);
                if ((return_high_ & 0xFCu) != 0) {
                    stop_with_stack_error();
                    stopped = true;
                    break;
                }
                if (target > isa::INSTR_LAST_BYTE) {
                    stop_with_instruction_error(true);
                    stopped = true;
                    break;
                }
                return_target_ = target;
                set_state(CpuState::RETURN_COMMIT);
                break;
            }

            case CpuState::RETURN_COMMIT:
                set_state(CpuState::IDLE);
                completed = true;
                redirect = true;
                redirect_target = return_target_;
                break;

            case CpuState::IO_READ:
                saved_data_ = (uint8_t)io_read_data.read();
                set_state(CpuState::IO_READ_COMMIT);
                break;

            case CpuState::HALTED:
                stopped = true;
                break;
        }
    }

    void tick() {
        if (reset.read()) {
            instruction_bytes_ = {{0, 0, 0}};
            instruction_length_ = 0;
            instruction_pc_ = 0;
            return_address_ = 0;
            return_target_ = 0;
            saved_data_ = 0;
            return_low_ = 0;
            return_high_ = 0;
            decoded_ = isa::DecodedInstruction{};
            fetch_bytes_ = {{0, 0, 0}};
            fetch_length_ = 0;
            fetch_instruction_pc_ = 0;
            fetch_decode_entry_ = PipelineEntry{};
            execute_packet_toggle_ = false;
            execute_packet_toggle_signal.write(false);
            set_fetch_pc(0);
            set_fetch_state(FetchState::FETCH_FIRST);
            clear_errors();
            iack.write(false);
            set_state(CpuState::IDLE);
            return;
        }

        if (!clk.event() || !clk.read()) return;

        iack.write(false);

        const CpuState current = current_state(state);
        if (current == CpuState::HALTED && irq.read() && !has_fatal_error()) {
            iack.write(true);
            set_state(CpuState::IDLE);
            flush_fetch_stage(INT_VECTOR);
            return;
        }

        bool completed = false;
        bool redirect = false;
        bool stopped = false;
        uint16_t redirect_target = 0;
        advance_execute_stage(completed, redirect, redirect_target, stopped);
        if (completed && current != CpuState::IDLE) {
            ++instructions_retired;
        }

        if (redirect) {
            flush_fetch_stage(redirect_target);
            return;
        }
        if (stopped || current_state(state) == CpuState::HALTED) {
            stop_fetch_stage();
            return;
        }

        if (completed && fetch_decode_entry_.valid) {
            issue_fetch_entry();
            if (current_state(state) == CpuState::HALTED) {
                stop_fetch_stage();
                return;
            }
        }

        if (!pipeline_enabled_ && current != CpuState::IDLE) {
            set_fetch_state(FetchState::WAIT_SLOT);
            return;
        }
        progress_fetch_stage();
    }
};

} // namespace bc8

#endif // BYTECOMPRESS8_CPU_H
