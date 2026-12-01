#include <cstdint>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>
#include <vector>
#include "software/host/bc8_container.h"

int main(int argc, char* argv[]) {
    if (argc < 2 || argc > 3) {
        std::cerr << "Usage: bc8_validate input.bc8 [decoded-output]\n";
        return 2;
    }

    std::ifstream entrada(argv[1], std::ios::binary);
    if (!entrada) {
        std::cerr << "Unable to open input file: " << argv[1] << '\n';
        return 1;
    }

    const std::vector<char> crudo((std::istreambuf_iterator<char>(entrada)),
                                std::istreambuf_iterator<char>());
    if (entrada.bad()) {
        std::cerr << "Failed while reading input file: " << argv[1] << '\n';
        return 1;
    }
    const std::vector<uint8_t> bytes(crudo.begin(), crudo.end());

    std::vector<uint8_t> decodificado;
    const bool salida_decodificada = argc == 3;
    const bc8::formato::ResultadoValidacion resultado =
        bc8::formato::validar_contenedor(
            bytes, salida_decodificada ? &decodificado : nullptr);
    if (!resultado.valida) {
        std::cerr << "Invalid BC8 at byte " << resultado.desplazamiento_error
                  << ": " << resultado.error << '\n';
        return 1;
    }

    if (salida_decodificada) {
        std::ofstream salida(argv[2], std::ios::binary | std::ios::trunc);
        if (!salida) {
            std::cerr << "Unable to open output file: " << argv[2] << '\n';
            return 1;
        }
        if (!decodificado.empty()) {
            salida.write(reinterpret_cast<const char*>(decodificado.data()),
                         static_cast<std::streamsize>(decodificado.size()));
        }
        if (!salida) {
            std::cerr << "Failed while writing output file: " << argv[2] << '\n';
            return 1;
        }
    }

    std::cout << "Valid BC8 v1.0: original_size=" << resultado.tamano_original
              << " blocks=" << resultado.cuenta_bloques << '\n';
    return 0;
}
