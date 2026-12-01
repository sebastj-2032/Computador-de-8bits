#include <systemc.h>
#include <algorithm>
#include <chrono>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <iterator>
#include <limits>
#include <string>
#include <vector>
#include "tools/bc8_cli_files.h"
#include "hardware/cpu/cpu.h"
#include "hardware/memory/data_memory.h"
#include "hardware/memory/instruction_memory.h"
#include "hardware/peripherals/byte_stream_io.h"
#include "software/firmware/compress_program.h"
#include "software/firmware/decompress_program.h"
#include "software/host/bc8_container.h"

namespace {

class DisposicionEntrada {
public:
    DisposicionEntrada(const std::filesystem::path& entrada, bool reemplazar)
        : entrada_(entrada), reemplazar_(reemplazar), eliminado_(false) {}

    ~DisposicionEntrada() {
        if (reemplazar_ && !eliminado_) {
            std::cerr << "Input was not removed by bc8: "
                      << entrada_.string() << '\n';
        }
    }

    void marcar_eliminado() { eliminado_ = true; }

private:
    std::filesystem::path entrada_;
    bool reemplazar_;
    bool eliminado_;
};

bool leer_archivo(const std::string& ruta, std::vector<uint8_t>& bytes) {
    std::ifstream entrada(ruta, std::ios::binary);
    if (!entrada) {
        std::cerr << "Cannot open input file: " << ruta << '\n';
        return false;
    }
    bytes.assign(std::istreambuf_iterator<char>(entrada),
                 std::istreambuf_iterator<char>());
    if (entrada.bad()) {
        std::cerr << "Failed while reading input file: " << ruta << '\n';
        return false;
    }
    return true;
}

std::vector<uint8_t> enmarcar_entrada_compresor(
    const std::vector<uint8_t>& original) {
    std::vector<uint8_t> enmarcado;
    enmarcado.reserve(original.size() + 4 + original.size() / 128 + 1);
    const uint32_t tamano = static_cast<uint32_t>(original.size());
    for (unsigned int desplazamiento_bits = 0; desplazamiento_bits < 32; desplazamiento_bits += 8) {
        enmarcado.push_back(static_cast<uint8_t>(tamano >> desplazamiento_bits));
    }
    for (std::size_t desplazamiento = 0; desplazamiento < original.size();) {
        const std::size_t longitud =
            std::min<std::size_t>(128, original.size() - desplazamiento);
        enmarcado.push_back(static_cast<uint8_t>(longitud));
        enmarcado.insert(enmarcado.end(), original.begin() + desplazamiento,
                      original.begin() + desplazamiento + longitud);
        desplazamiento += longitud;
    }
    enmarcado.push_back(0);
    return enmarcado;
}

std::string nombre_base_traza(std::string path) {
    if (path.size() >= 4 && path.substr(path.size() - 4) == ".vcd") {
        path.resize(path.size() - 4);
    }
    return path;
}

void agregar_senales_traza(sc_trace_file* traza, sc_clock& clk,
                       sc_signal<bool>& reset,
                       sc_signal<bc8::direccion_t>& direccion_instruccion,
                       sc_signal<bc8::dato_t>& dato_instruccion,
                       sc_signal<bc8::direccion_t>& direccion_datos,
                       sc_signal<bc8::dato_t>& dato_escritura_datos,
                       sc_signal<bool>& habilitar_lectura_datos,
                       sc_signal<bool>& habilitar_escritura_datos,
                       sc_signal<bc8::dato_t>& dato_lectura_datos,
                       sc_signal<sc_dt::sc_uint<8>>& puerto_io,
                       sc_signal<bc8::dato_t>& dato_escritura_io,
                       sc_signal<bool>& habilitar_lectura_io,
                       sc_signal<bool>& habilitar_escritura_io,
                       sc_signal<bc8::dato_t>& dato_lectura_io,
                       bc8::Cpu& cpu) {
    sc_trace(traza, clk, "clock");
    sc_trace(traza, reset, "reset");
    sc_trace(traza, direccion_instruccion, "imem_address");
    sc_trace(traza, dato_instruccion, "imem_data");
    sc_trace(traza, cpu.estado_busqueda, "pipeline_fetch_state");
    sc_trace(traza, cpu.senal_pc_busqueda, "pipeline_fetch_pc");
    sc_trace(traza, cpu.estado, "cpu_execute_state");
    sc_trace(traza, cpu.pc_senal, "cpu_pc");
    sc_trace(traza, cpu.r_indice_lectura1_senal, "register_read_index");
    sc_trace(traza, cpu.r_dato_lectura1_senal, "register_read_data");
    sc_trace(traza, cpu.r_indice_escritura_senal, "register_write_index");
    sc_trace(traza, cpu.r_dato_escritura_senal, "register_write_data");
    sc_trace(traza, cpu.r_habilitar_escritura_senal, "register_write_enable");
    sc_trace(traza, cpu.op_alu_senal, "alu_operation");
    sc_trace(traza, cpu.resultado_alu_senal, "alu_result");
    sc_trace(traza, direccion_datos, "data_address");
    sc_trace(traza, habilitar_lectura_datos, "data_read_enable");
    sc_trace(traza, habilitar_escritura_datos, "data_write_enable");
    sc_trace(traza, dato_lectura_datos, "data_read_data");
    sc_trace(traza, dato_escritura_datos, "data_write_data");
    sc_trace(traza, puerto_io, "io_port");
    sc_trace(traza, habilitar_lectura_io, "io_read_enable");
    sc_trace(traza, habilitar_escritura_io, "io_write_enable");
    sc_trace(traza, dato_lectura_io, "io_read_data");
    sc_trace(traza, dato_escritura_io, "io_write_data");
}

} // namespace

int sc_main(int argc, char* argv[]) {
    bc8::cli::Opciones opciones;
    bool mostrar_ayuda = false;
    bool mostrar_version = false;
    std::string error;
    if (!bc8::cli::analizar_opciones(argc, argv, opciones, mostrar_ayuda, mostrar_version,
                                 error)) {
        std::cerr << error << "\nUse 'bc8 --help' for usage.\n";
        return 2;
    }
    if (mostrar_ayuda) {
        bc8::cli::imprimir_ayuda(std::cout);
        return 0;
    }
    if (mostrar_version) {
        std::cout << "ByteCompress-8 " << BYTECOMPRESS8_VERSION << '\n';
        return 0;
    }
    if (opciones.comando == bc8::cli::Opciones::Comando::Validar) {
        std::vector<uint8_t> bytes;
        if (!leer_archivo(opciones.entrada.string(), bytes)) return 1;
        const auto resultado = bc8::formato::validar_contenedor(bytes);
        if (!resultado.valida) {
            std::cerr << "Invalid BC8 at byte " << resultado.desplazamiento_error
                      << ": " << resultado.error << '\n';
            return 1;
        }
        std::cout << "Valid BC8 v1.0: original_size=" << resultado.tamano_original
                  << " blocks=" << resultado.cuenta_bloques << '\n';
        return 0;
    }

    const bool comprimir =
        opciones.comando == bc8::cli::Opciones::Comando::Comprimir;
    const std::string modo = comprimir ? "compress" : "decompress";
    DisposicionEntrada disposicion_entrada(opciones.entrada, opciones.reemplazar);
    std::filesystem::path ruta_entrada;
    std::filesystem::path ruta_salida;
    std::filesystem::path ruta_traza;
    bool traza_proporcionada = false;
    if (!bc8::cli::preparar_rutas(opciones, ruta_entrada, ruta_salida, ruta_traza,
                                 traza_proporcionada, error)) {
        std::cerr << error << '\n';
        return 1;
    }

    std::vector<uint8_t> entrada_archivo;
    if (!leer_archivo(ruta_entrada.string(), entrada_archivo)) return 1;
    if (comprimir &&
        entrada_archivo.size() > std::numeric_limits<uint32_t>::max()) {
        std::cerr << "Input exceeds the .bc8 v1.0 32-bit size limit.\n";
        return 1;
    }
    const std::vector<uint8_t> entrada_anfitrion =
        comprimir ? enmarcar_entrada_compresor(entrada_archivo) : entrada_archivo;

    std::vector<uint8_t> programa;
    std::string error_ensamblado;
    const bool ensamblado =
        comprimir
            ? bc8::firmware::ensamblar_compresor(programa, error_ensamblado)
            : bc8::firmware::ensamblar_descompresor(programa, error_ensamblado);
    if (!ensamblado) {
        std::cerr << "Firmware assembly failed: " << error_ensamblado << '\n';
        return 1;
    }

    bc8::cli::ArchivoTemporal temporal_salida;
    if (!temporal_salida.crear_junto_a(ruta_salida, ".tmp", error)) {
        std::cerr << error << '\n';
        return 1;
    }
    bc8::cli::ArchivoTemporal temporal_traza;
    if (traza_proporcionada &&
        (!temporal_traza.crear_junto_a(ruta_traza, ".vcd", error) ||
         !temporal_traza.cerrar_para_escritor_externo(error))) {
        std::cerr << error << '\n';
        return 1;
    }

    sc_clock clk("system_clk", sc_time(bc8::PERIODO_RELOJ_PREDETERMINADO_NS, SC_NS));
    sc_signal<bool> reset("system_reset");
    sc_signal<bc8::direccion_t> direccion_instruccion("instruction_address");
    sc_signal<bc8::dato_t> dato_instruccion("instruction_data");
    sc_signal<bool> error_rango_instruccion("instruction_range_error");
    sc_signal<bc8::direccion_t> direccion_datos("data_address");
    sc_signal<bc8::dato_t> dato_escritura_datos("data_write_data");
    sc_signal<bool> habilitar_lectura_datos("data_read_enable");
    sc_signal<bool> habilitar_escritura_datos("data_write_enable");
    sc_signal<bc8::dato_t> dato_lectura_datos("data_read_data");
    sc_signal<bool> error_rango_datos("data_range_error");
    sc_signal<sc_dt::sc_uint<8>> puerto_io("io_port");
    sc_signal<bc8::dato_t> dato_escritura_io("io_write_data");
    sc_signal<bool> habilitar_lectura_io("io_read_enable");
    sc_signal<bool> habilitar_escritura_io("io_write_enable");
    sc_signal<bc8::dato_t> dato_lectura_io("io_read_data");
    sc_signal<bool> detenida("halted");
    sc_signal<bool> error_instruccion("instruction_error");
    sc_signal<bool> error_direccion_instruccion("instruction_address_error");
    sc_signal<bool> error_pila("stack_error");

    bc8::MemoriaInstrucciones memoria_instrucciones("instruction_memory");
    memoria_instrucciones.direccion(direccion_instruccion);
    memoria_instrucciones.dato_salida(dato_instruccion);
    memoria_instrucciones.error_fuera_rango(error_rango_instruccion);

    bc8::MemoriaDatos memoria_datos("data_memory");
    memoria_datos.clk(clk);
    memoria_datos.reset(reset);
    memoria_datos.direccion(direccion_datos);
    memoria_datos.dato_entrada(dato_escritura_datos);
    memoria_datos.habilitar_escritura(habilitar_escritura_datos);
    memoria_datos.habilitar_lectura(habilitar_lectura_datos);
    memoria_datos.dato_salida(dato_lectura_datos);
    memoria_datos.error_fuera_rango(error_rango_datos);

    bc8::Cpu cpu("cpu");
    cpu.clk(clk);
    cpu.reset(reset);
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

    bc8::ByteStreamIO flujo_bytes_io("byte_stream_io");
    flujo_bytes_io.clk(clk);
    flujo_bytes_io.reset(reset);
    flujo_bytes_io.puerto(puerto_io);
    flujo_bytes_io.dato_escritura_cpu(dato_escritura_io);
    flujo_bytes_io.habilitar_lectura_cpu(habilitar_lectura_io);
    flujo_bytes_io.habilitar_escritura_cpu(habilitar_escritura_io);
    flujo_bytes_io.dato_lectura_cpu(dato_lectura_io);

    memoria_instrucciones.clear();
    if (!memoria_instrucciones.cargar_programa(programa)) {
        std::cerr << "Firmware exceeds instruction memory capacity.\n";
        return 1;
    }

    sc_trace_file* traza = nullptr;
    if (traza_proporcionada) {
        const std::string base = nombre_base_traza(temporal_traza.path().string());
        traza = sc_create_vcd_trace_file(base.c_str());
        if (traza == nullptr) {
            std::cerr << "Cannot create VCD trace beside: "
                      << ruta_traza.string() << '\n';
            return 1;
        }
        agregar_senales_traza(traza, clk, reset, direccion_instruccion,
                          dato_instruccion, direccion_datos, dato_escritura_datos,
                          habilitar_lectura_datos, habilitar_escritura_datos, dato_lectura_datos,
                          puerto_io, dato_escritura_io, habilitar_lectura_io,
                          habilitar_escritura_io, dato_lectura_io, cpu);
    }

    reset.write(true);
    sc_start(20, SC_NS);
    reset.write(false);
    sc_start(1, SC_NS);

    std::vector<uint8_t> salida;
    salida.reserve(modo == "compress" ? entrada_archivo.size() : 0);
    std::size_t desplazamiento_anfitrion = 0;
    bool eof_enviado = false;
    uint64_t ciclos = 0;
    uint64_t salida_esperada = entrada_archivo.size();
    if (modo == "decompress" && entrada_archivo.size() >= bc8::formato::TAMANO_CABECERA) {
        salida_esperada =
            static_cast<uint64_t>(entrada_archivo[7]) |
            (static_cast<uint64_t>(entrada_archivo[8]) << 8) |
            (static_cast<uint64_t>(entrada_archivo[9]) << 16) |
            (static_cast<uint64_t>(entrada_archivo[10]) << 24);
    }
    const uint64_t maximo_ciclos = std::min<uint64_t>(
        1000000000ULL,
        std::max<uint64_t>(300000ULL,
                           (entrada_anfitrion.size() + salida_esperada + 1) * 1000ULL));
    const auto inicio_muro = std::chrono::steady_clock::now();
    while (!detenida.read() && ciclos < maximo_ciclos) {
        while (desplazamiento_anfitrion < entrada_anfitrion.size() &&
               flujo_bytes_io.anfitrion_encolar_rx(entrada_anfitrion[desplazamiento_anfitrion])) {
            ++desplazamiento_anfitrion;
        }
        if (desplazamiento_anfitrion == entrada_anfitrion.size() && !eof_enviado) {
            flujo_bytes_io.anfitrion_fin_entrada();
            eof_enviado = true;
        }
        sc_start(bc8::PERIODO_RELOJ_PREDETERMINADO_NS, SC_NS);
        ++ciclos;
        uint8_t byte = 0;
        while (flujo_bytes_io.anfitrion_desencolar_tx(byte)) salida.push_back(byte);
    }
    uint8_t byte = 0;
    while (flujo_bytes_io.anfitrion_desencolar_tx(byte)) salida.push_back(byte);
    const auto fin_muro = std::chrono::steady_clock::now();
    if (traza != nullptr) sc_close_vcd_trace_file(traza);

    if (!detenida.read() || desplazamiento_anfitrion != entrada_anfitrion.size() ||
        error_instruccion.read() || error_direccion_instruccion.read() ||
        error_pila.read()) {
        std::cerr << "CPU did not complete successfully (halted="
                  << detenida.read() << ", cycles=" << ciclos
                  << ", input-fed=" << desplazamiento_anfitrion << '/' << entrada_anfitrion.size()
                  << ", output=" << salida.size() << ").\n";
        return 1;
    }
    if (cpu.leer_registro(0) != 0) {
        std::cerr << "Firmware rejected the input (status="
                  << static_cast<unsigned>(cpu.leer_registro(0)) << ").\n";
        return 1;
    }

    if (comprimir) {
        const auto validacion = bc8::formato::validar_contenedor(salida);
        if (!validacion.valida ||
            validacion.tamano_original != entrada_archivo.size()) {
            std::cerr << "CPU output is not a valid .bc8 container: "
                      << validacion.error << '\n';
            return 1;
        }
    } else {
        if (entrada_archivo.size() < bc8::formato::TAMANO_CABECERA ||
            salida.size() != salida_esperada) {
            std::cerr << "CPU output length does not match the container header.\n";
            return 1;
        }
    }
    if (!temporal_salida.escribir_todo(salida, error)) {
        std::cerr << error << '\n';
        return 1;
    }
    if (traza_proporcionada &&
        !temporal_traza.publicar(ruta_traza, false, error)) {
        std::cerr << error << '\n';
        return 1;
    }
    if (traza_proporcionada) {
        std::cout << "Created VCD trace: " << ruta_traza.string() << '\n';
    }
    if (!temporal_salida.publicar(ruta_salida, opciones.reemplazar, error)) {
        std::cerr << error << '\n';
        if (traza_proporcionada) {
            std::cerr << "The VCD trace was created: "
                      << ruta_traza.string() << '\n';
        }
        return 1;
    }
    if (opciones.reemplazar &&
        !bc8::cli::eliminar_entrada_tras_publicar(ruta_entrada, entrada_archivo, error)) {
        std::cerr << error << '\n';
        std::cerr << "Created output: " << ruta_salida.string() << '\n';
        return 1;
    }
    if (opciones.reemplazar) disposicion_entrada.marcar_eliminado();

    const double proporcion = entrada_archivo.empty()
                             ? 0.0
                             : static_cast<double>(salida.size()) /
                                   static_cast<double>(entrada_archivo.size());
    const auto ms_muro =
        std::chrono::duration_cast<std::chrono::milliseconds>(fin_muro -
                                                               inicio_muro)
            .count();
    std::cout << "ByteCompress-8 CPU " << modo << " completed\n"
              << "  firmware bytes: " << programa.size() << '\n'
              << "  cycles: " << ciclos << '\n'
              << "  simulated time: "
              << ciclos * bc8::PERIODO_RELOJ_PREDETERMINADO_NS << " ns\n"
              << "  simulation wall time: " << ms_muro << " ms\n"
              << "  input bytes: " << entrada_archivo.size() << '\n'
              << "  output bytes: " << salida.size() << '\n';
    if (modo == "compress") {
        std::cout << "  stored/original ratio: " << proporcion << '\n';
    }
    std::cout << "  output file: " << ruta_salida.string() << '\n';
    if (opciones.reemplazar) {
        std::cout << "  removed input: " << ruta_entrada.string() << '\n';
    } else {
        std::cout << "  preserved input: " << ruta_entrada.string() << '\n';
    }
    return 0;
}
