#include <systemc.h>
#include <cassert>
#include <cstdint>
#include <iostream>
#include <vector>
#include "hardware/cpu/assembler.h"
#include "hardware/cpu/cpu.h"
#include "hardware/memory/data_memory.h"
#include "hardware/memory/instruction_memory.h"

SC_MODULE(PortMonitor) {
    sc_in<bool> clk;
    sc_in<bool> write_enable;
    sc_in<sc_dt::sc_uint<8>> port;
    sc_in<bc8::data_t> data;

    uint8_t last_port;
    uint8_t last_data;
    unsigned int write_count;

    void capture_write() {
        if (write_enable.read()) {
            last_port = (uint8_t)port.read();
            last_data = (uint8_t)data.read();
            ++write_count;
        }
    }

    SC_CTOR(PortMonitor)
        : last_port(0), last_data(0), write_count(0) {
        SC_METHOD(capture_write);
        sensitive << clk.pos();
    }
};

int sc_main(int argc, char* argv[]) {
    (void)argc;
    (void)argv;

    sc_clock clk("clk", sc_time(10, SC_NS));
    sc_signal<bool> reset("reset");

    sc_signal<bc8::addr_t> instruction_address("instruction_address");
    sc_signal<bc8::data_t> instruction_data("instruction_data");
    sc_signal<bool> instruction_range_error("instruction_range_error");

    sc_signal<bc8::addr_t> data_address("data_address");
    sc_signal<bc8::data_t> data_write_data("data_write_data");
    sc_signal<bool> data_read_enable("data_read_enable");
    sc_signal<bool> data_write_enable("data_write_enable");
    sc_signal<bc8::data_t> data_read_data("data_read_data");
    sc_signal<bool> data_range_error("data_range_error");

    sc_signal<sc_dt::sc_uint<8>> io_port("io_port");
    sc_signal<bc8::data_t> io_write_data("io_write_data");
    sc_signal<bool> io_read_enable("io_read_enable");
    sc_signal<bool> io_write_enable("io_write_enable");
    sc_signal<bc8::data_t> io_read_data("io_read_data");

    sc_signal<bool> halted("halted");
    sc_signal<bool> instruction_error("instruction_error");
    sc_signal<bool> instruction_address_error("instruction_address_error");
    sc_signal<bool> stack_error("stack_error");

    bc8::InstructionMemory instruction_memory("instruction_memory");
    instruction_memory.addr(instruction_address);
    instruction_memory.data_out(instruction_data);
    instruction_memory.error_out_of_range(instruction_range_error);

    bc8::DataMemory data_memory("data_memory");
    data_memory.clk(clk);
    data_memory.reset(reset);
    data_memory.addr(data_address);
    data_memory.data_in(data_write_data);
    data_memory.write_en(data_write_enable);
    data_memory.read_en(data_read_enable);
    data_memory.data_out(data_read_data);
    data_memory.error_out_of_range(data_range_error);

    bc8::Cpu cpu("cpu");
    cpu.clk(clk);
    cpu.reset(reset);
    cpu.instruction_address(instruction_address);
    cpu.instruction_data(instruction_data);
    cpu.data_address(data_address);
    cpu.data_write_data(data_write_data);
    cpu.data_read_enable(data_read_enable);
    cpu.data_write_enable(data_write_enable);
    cpu.data_read_data(data_read_data);
    cpu.io_port(io_port);
    cpu.io_write_data(io_write_data);
    cpu.io_read_enable(io_read_enable);
    cpu.io_write_enable(io_write_enable);
    cpu.io_read_data(io_read_data);
    cpu.halted(halted);
    cpu.instruction_error(instruction_error);
    cpu.instruction_address_error(instruction_address_error);
    cpu.stack_error(stack_error);

    PortMonitor port_monitor("port_monitor");
    port_monitor.clk(clk);
    port_monitor.write_enable(io_write_enable);
    port_monitor.port(io_port);
    port_monitor.data(io_write_data);

    reset.write(true);
    io_read_data.write(0);
    sc_start(25, SC_NS);
    reset.write(false);
    sc_start(1, SC_NS);

    const auto load_image = [&](const std::vector<uint8_t>& image) {
        reset.write(true);
        sc_start(20, SC_NS);
        instruction_memory.clear();
        assert(instruction_memory.load_program(image));
        reset.write(false);
        sc_start(1, SC_NS);
        assert(!halted.read());
        assert(!instruction_error.read());
        assert(!instruction_address_error.read());
        assert(!stack_error.read());
        assert(cpu.read_program_counter() == 0);
        assert(cpu.read_stack_pointer() == 0x200);
    };

    const auto expect_pc = [&](uint16_t expected, unsigned int max_cycles = 12) {
        for (unsigned int cycle = 0;
             cycle < max_cycles && cpu.read_program_counter() != expected;
             ++cycle) {
            sc_start(10, SC_NS);
        }
        assert(cpu.read_program_counter() == expected);
    };

    const auto run_until_halt = [&](unsigned int max_cycles) {
        for (unsigned int cycle = 0; cycle < max_cycles && !halted.read(); ++cycle) {
            sc_start(10, SC_NS);
        }
        assert(halted.read());
    };

    std::cout << "[1] Secuencia, ALU, transferencias, PC y HALT\n";
    {
        bc8::isa::Assembler assembler;
        assert(assembler.ldi(0, 0xFE));
        assert(assembler.ldi(1, 0x02));
        assert(assembler.alu(bc8::isa::AluOp8::ADD, 0, 1));
        assert(assembler.mov(2, 0));
        assert(assembler.inc(2));
        assert(assembler.dec(2));
        assert(assembler.bit_not(2));
        assert(assembler.nop());
        assert(assembler.halt());
        assert(assembler.finalize());
        load_image(assembler.image());

        expect_pc(2);
        assert(cpu.read_register(0) == 0xFE);
        expect_pc(4);
        assert(cpu.read_register(1) == 0x02);
        expect_pc(6);
        assert(cpu.read_register(0) == 0x00);
        assert(cpu.read_status_flags().zero && cpu.read_status_flags().carry);
        expect_pc(8);
        assert(cpu.read_register(2) == 0x00);
        expect_pc(9);
        assert(cpu.read_register(2) == 0x01);
        expect_pc(10);
        assert(cpu.read_register(2) == 0x00);
        expect_pc(11);
        assert(cpu.read_register(2) == 0xFF);
        assert(cpu.read_status_flags().negative);
        expect_pc(12);
        run_until_halt(8);
        assert(cpu.read_program_counter() == 12);
    }

    std::cout << "[2] Operaciones ALU restantes y CMP sin writeback\n";
    {
        bc8::isa::Assembler assembler;
        assert(assembler.ldi(0, 0xF0));
        assert(assembler.ldi(1, 0x0F));
        assert(assembler.alu(bc8::isa::AluOp8::AND, 0, 1));
        assert(assembler.alu(bc8::isa::AluOp8::OR, 0, 1));
        assert(assembler.alu(bc8::isa::AluOp8::XOR, 0, 1));
        assert(assembler.alu(bc8::isa::AluOp8::CMP, 0, 1));
        assert(assembler.alu(bc8::isa::AluOp8::SUB, 1, 0));
        assert(assembler.alu(bc8::isa::AluOp8::ADD, 1, 1));
        assert(assembler.halt());
        assert(assembler.finalize());
        load_image(assembler.image());

        expect_pc(2);
        expect_pc(4);
        expect_pc(6);
        assert(cpu.read_register(0) == 0x00);
        assert(cpu.read_status_flags().zero);
        expect_pc(8);
        assert(cpu.read_register(0) == 0x0F);
        expect_pc(10);
        assert(cpu.read_register(0) == 0x00);
        expect_pc(12);
        assert(cpu.read_register(0) == 0x00);
        assert(cpu.read_status_flags().carry);
        expect_pc(14);
        assert(cpu.read_register(1) == 0x0F);
        expect_pc(16);
        assert(cpu.read_register(1) == 0x1E);
        run_until_halt(8);
        assert(cpu.read_program_counter() == 16);
    }

    std::cout << "[3] LOAD/STORE directos e indirectos\n";
    {
        bc8::isa::Assembler assembler;
        assert(assembler.ldi10(0, 0x300));
        assert(assembler.ldi10(1, 0x301));
        assert(assembler.ldi(0, 0xA5));
        assert(assembler.store_ind(0, 0));
        assert(assembler.ldi(1, 0x5A));
        assert(assembler.store_dir(1, 0x2FF));
        assert(assembler.store_ind(1, 1));
        assert(assembler.load_ind(2, 0));
        assert(assembler.load_dir(3, 0x2FF));
        assert(assembler.load_ind(0, 1));
        assert(assembler.halt());
        assert(assembler.finalize());
        load_image(assembler.image());

        expect_pc(2);
        assert(cpu.read_address_register(0) == 0x300);
        expect_pc(4);
        assert(cpu.read_address_register(1) == 0x301);
        expect_pc(6);
        expect_pc(8);
        bool ok = false;
        assert(data_memory.read_byte(0x300, ok) == 0xA5 && ok);
        expect_pc(10);
        expect_pc(13);
        assert(data_memory.read_byte(0x2FF, ok) == 0x5A && ok);
        expect_pc(15);
        assert(data_memory.read_byte(0x301, ok) == 0x5A && ok);
        expect_pc(17);
        assert(cpu.read_register(2) == 0xA5);
        expect_pc(20);
        assert(cpu.read_register(3) == 0x5A);
        expect_pc(22);
        assert(cpu.read_register(0) == 0x5A);
        run_until_halt(8);
        assert(cpu.read_program_counter() == 22);
    }

    std::cout << "[4] Saltos condicionales tomados/no tomados\n";
    {
        bc8::isa::Assembler assembler;
        assert(assembler.ldi(0, 0xFF));
        assert(assembler.inc(0));
        assert(assembler.jz_label("zero"));
        assert(assembler.ldi(2, 0xEE));
        assert(assembler.label("zero"));
        assert(assembler.jnz_label("nonzero"));
        assert(assembler.label("nonzero"));
        assert(assembler.jnc_label("no_carry"));
        assert(assembler.label("no_carry"));
        assert(assembler.jc_label("carry"));
        assert(assembler.ldi(3, 0xEE));
        assert(assembler.label("carry"));
        assert(assembler.halt());
        assert(assembler.finalize());
        load_image(assembler.image());

        expect_pc(2);
        expect_pc(3);
        assert(cpu.read_register(0) == 0);
        assert(cpu.read_status_flags().zero && cpu.read_status_flags().carry);
        expect_pc(7);
        expect_pc(9);
        expect_pc(11);
        expect_pc(15);
        assert(cpu.read_register(2) == 0);
        assert(cpu.read_register(3) == 0);
        run_until_halt(8);
        assert(cpu.read_program_counter() == 15);

        bc8::isa::Assembler inverse_conditions;
        assert(inverse_conditions.ldi(0, 1));
        assert(inverse_conditions.ldi(1, 1));
        assert(inverse_conditions.alu(bc8::isa::AluOp8::ADD, 0, 1));
        assert(inverse_conditions.jz_label("after_zero"));
        assert(inverse_conditions.ldi(2, 0x22));
        assert(inverse_conditions.label("after_zero"));
        assert(inverse_conditions.jnz_label("after_nonzero"));
        assert(inverse_conditions.ldi(3, 0xEE));
        assert(inverse_conditions.label("after_nonzero"));
        assert(inverse_conditions.jnc_label("after_no_carry"));
        assert(inverse_conditions.ldi(2, 0x33));
        assert(inverse_conditions.label("after_no_carry"));
        assert(inverse_conditions.jc_label("after_carry"));
        assert(inverse_conditions.ldi(3, 0x44));
        assert(inverse_conditions.label("after_carry"));
        assert(inverse_conditions.halt());
        assert(inverse_conditions.finalize());
        load_image(inverse_conditions.image());
        run_until_halt(80);
        assert(cpu.read_register(2) == 0x22);
        assert(cpu.read_register(3) == 0x44);
    }

    std::cout << "[5] JMP, CALL/RET, PUSH/POP y retorno little-endian\n";
    {
        bc8::isa::Assembler assembler;
        assert(assembler.ldi(0, 0x5A));
        assert(assembler.push(0));
        assert(assembler.ldi(0, 0x00));
        assert(assembler.pop(1));
        assert(assembler.call_label("subroutine"));
        assert(assembler.halt());
        assert(assembler.label("subroutine"));
        assert(assembler.inc(1));
        assert(assembler.ret());
        assert(assembler.finalize());
        load_image(assembler.image());

        expect_pc(2);
        expect_pc(3);
        assert(cpu.read_stack_pointer() == 0x1FF);
        expect_pc(5);
        expect_pc(6);
        assert(cpu.read_register(1) == 0x5A);
        assert(cpu.read_stack_pointer() == 0x200);
        expect_pc(9);
        assert(cpu.read_stack_pointer() == 0x1FE);
        bool return_byte_ok = false;
        assert(data_memory.read_byte(0x1FE, return_byte_ok) == 8 && return_byte_ok);
        assert(data_memory.read_byte(0x1FF, return_byte_ok) == 0 && return_byte_ok);
        expect_pc(10);
        assert(cpu.read_register(1) == 0x5B);
        expect_pc(8);
        assert(cpu.read_stack_pointer() == 0x200);
        run_until_halt(8);
        assert(cpu.read_program_counter() == 8);

        bc8::isa::Assembler jump;
        assert(jump.jmp_label("done"));
        assert(jump.ldi(2, 0xEE));
        assert(jump.label("done"));
        assert(jump.halt());
        assert(jump.finalize());
        load_image(jump.image());
        expect_pc(4);
        assert(cpu.read_register(2) == 0);
        run_until_halt(8);
        assert(cpu.read_program_counter() == 4);
    }

    std::cout << "[6] Instrucciones IN/OUT aisladas\n";
    {
        bc8::isa::Assembler assembler;
        assert(assembler.in_port(0, 0x42));
        assert(assembler.out_port(0x43, 0));
        assert(assembler.halt());
        assert(assembler.finalize());
        load_image(assembler.image());
        io_read_data.write(0xA7);

        expect_pc(2);
        assert(cpu.read_register(0) == 0xA7);
        expect_pc(4);
        assert(port_monitor.write_count == 1);
        assert(port_monitor.last_port == 0x43);
        assert(port_monitor.last_data == 0xA7);
        run_until_halt(8);
    }

    std::cout << "[7] Instrucciones inválidas, errores de pila y límites de fetch\n";
    {
        load_image(std::vector<uint8_t>{0xC0});
        run_until_halt(8);
        assert(instruction_error.read());
        assert(!instruction_address_error.read());
        assert(cpu.read_program_counter() == 0);
        assert(cpu.read_register(0) == 0);

        load_image(std::vector<uint8_t>{0x22});
        run_until_halt(8);
        assert(instruction_error.read());
        assert(cpu.read_program_counter() == 0);

        load_image(std::vector<uint8_t>{0x44, 0x01});
        run_until_halt(8);
        assert(instruction_error.read());
        assert(cpu.read_program_counter() == 0);

        load_image(std::vector<uint8_t>{0x57, 0xFF});
        run_until_halt(8);
        assert(instruction_address_error.read());
        assert(!instruction_error.read());
        assert(cpu.read_program_counter() == 0);

        bc8::isa::Assembler underflow;
        assert(underflow.pop(0));
        assert(underflow.halt());
        assert(underflow.finalize());
        load_image(underflow.image());
        run_until_halt(8);
        assert(stack_error.read());
        assert(cpu.read_stack_pointer() == 0x200);
        assert(cpu.read_program_counter() == 0);

        bc8::isa::Assembler bad_return;
        assert(bad_return.ldi(0, 0x04));
        assert(bad_return.push(0));
        assert(bad_return.ldi(0, 0x00));
        assert(bad_return.push(0));
        assert(bad_return.ret());
        assert(bad_return.finalize());
        load_image(bad_return.image());
        expect_pc(2);
        expect_pc(3);
        expect_pc(5);
        expect_pc(6);
        run_until_halt(8);
        assert(stack_error.read());
        assert(cpu.read_stack_pointer() == 0x1FE);
        assert(cpu.read_program_counter() == 6);

        bc8::isa::Assembler bad_range_return;
        assert(bad_range_return.ldi(0, 0x03));
        assert(bad_range_return.push(0));
        assert(bad_range_return.ldi(0, 0xFF));
        assert(bad_range_return.push(0));
        assert(bad_range_return.ret());
        assert(bad_range_return.finalize());
        load_image(bad_range_return.image());
        expect_pc(2);
        expect_pc(3);
        expect_pc(5);
        expect_pc(6);
        run_until_halt(8);
        assert(instruction_address_error.read());
        assert(cpu.read_stack_pointer() == 0x1FE);
        assert(cpu.read_program_counter() == 6);

        bc8::isa::Assembler overflow;
        for (unsigned int i = 0; i < 129; ++i) {
            assert(overflow.push(0));
        }
        assert(overflow.halt());
        assert(overflow.finalize());
        load_image(overflow.image());
        run_until_halt(500);
        assert(stack_error.read());
        assert(cpu.read_stack_pointer() == 0x180);
        assert(cpu.read_program_counter() == 128);

        bc8::isa::Assembler call_overflow;
        for (unsigned int i = 0; i < 127; ++i) {
            assert(call_overflow.push(0));
        }
        assert(call_overflow.call_label("callee"));
        assert(call_overflow.halt());
        assert(call_overflow.label("callee"));
        assert(call_overflow.ret());
        assert(call_overflow.finalize());
        load_image(call_overflow.image());
        run_until_halt(450);
        assert(stack_error.read());
        assert(cpu.read_stack_pointer() == 0x181);
        assert(cpu.read_program_counter() == 127);
        bool memory_ok = false;
        assert(data_memory.read_byte(0x180, memory_ok) == 0 && memory_ok);

        std::vector<uint8_t> boundary_image(1024, 0x00);
        boundary_image[0] = 0x57; // JMP 0x3FE
        boundary_image[1] = 0xFE;
        boundary_image[0x3FE] = 0x40; // Prefijo de 2 bytes en el centinela
        load_image(boundary_image);
        run_until_halt(8);
        assert(instruction_address_error.read());
        assert(cpu.read_program_counter() == 0x3FE);
    }

    std::cout << "CPU: todas las pruebas de programa pasaron.\n";
    return 0;
}
