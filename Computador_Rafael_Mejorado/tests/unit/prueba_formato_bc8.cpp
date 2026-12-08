#include <cassert>
#include <cstdint>
#include <vector>
#include "software/anfitrion/contenedor_bc8.h"

namespace {

std::vector<uint8_t> cabecera(uint32_t tamano_original) {
    return {
        0x42, 0x43, 0x38, 0x01, 0x01, 0x00, 0x80,
        static_cast<uint8_t>(tamano_original),
        static_cast<uint8_t>(tamano_original >> 8),
        static_cast<uint8_t>(tamano_original >> 16),
        static_cast<uint8_t>(tamano_original >> 24)
    };
}

void agregar_registro(std::vector<uint8_t>& archivo, uint8_t modo,
                   uint8_t longitud_original, const std::vector<uint8_t>& carga) {
    archivo.push_back(modo);
    archivo.push_back(longitud_original);
    archivo.push_back(0);
    archivo.push_back(static_cast<uint8_t>(carga.size()));
    archivo.insert(archivo.end(), carga.begin(), carga.end());
}

bool valida(const std::vector<uint8_t>& bytes) {
    return bc8::formato::validar_contenedor(bytes).valida;
}

void probar_vacio_y_crudo() {
    const std::vector<uint8_t> vacio = cabecera(0);
    const auto resultado_vacio = bc8::formato::validar_contenedor(vacio);
    assert(resultado_vacio.valida);
    assert(resultado_vacio.tamano_original == 0);
    assert(resultado_vacio.cuenta_bloques == 0);

    std::vector<uint8_t> archivo = cabecera(1);
    agregar_registro(archivo, bc8::formato::MODO_RAW, 1, {0xA5});
    std::vector<uint8_t> decodificado;
    const auto resultado = bc8::formato::validar_contenedor(archivo, &decodificado);
    assert(resultado.valida);
    assert(resultado.cuenta_bloques == 1);
    assert(decodificado == std::vector<uint8_t>{0xA5});
}

void probar_rle_secuencias_literales_y_bloques() {
    std::vector<uint8_t> mixto = cabecera(8);
    agregar_registro(mixto, bc8::formato::MODO_RLE, 8,
                  {0x03, 'A', 'B', 'C', 'D', 0x83, 'C'});
    std::vector<uint8_t> decodificado;
    auto resultado = bc8::formato::validar_contenedor(mixto, &decodificado);
    assert(resultado.valida);
    assert((decodificado == std::vector<uint8_t>{
        'A', 'B', 'C', 'D', 'C', 'C', 'C', 'C'
    }));

    std::vector<uint8_t> secuencia_maxima = cabecera(128);
    agregar_registro(secuencia_maxima, bc8::formato::MODO_RLE, 128, {0xFF, 0x7E});
    resultado = bc8::formato::validar_contenedor(secuencia_maxima, &decodificado);
    assert(resultado.valida);
    assert(decodificado.size() == 128);
    for (uint8_t valor : decodificado) assert(valor == 0x7E);

    std::vector<uint8_t> bloques = cabecera(129);
    std::vector<uint8_t> primero(128, 0x31);
    agregar_registro(bloques, bc8::formato::MODO_RAW, 128, primero);
    agregar_registro(bloques, bc8::formato::MODO_RAW, 1, {0x32});
    resultado = bc8::formato::validar_contenedor(bloques, &decodificado);
    assert(resultado.valida);
    assert(resultado.cuenta_bloques == 2);
    assert(decodificado.size() == 129);
    for (std::size_t i = 0; i < 128; ++i) assert(decodificado[i] == 0x31);
    assert(decodificado[128] == 0x32);
}

void probar_rechaza_contenedores_malformados() {
    std::vector<uint8_t> archivo = cabecera(1);
    archivo[0] = 0;
    assert(!valida(archivo));

    archivo = cabecera(1);
    archivo[3] = 2;
    assert(!valida(archivo));

    archivo = cabecera(1);
    archivo[4] = 2;
    assert(!valida(archivo));

    archivo = cabecera(1);
    archivo[5] = 1;
    assert(!valida(archivo));

    archivo = cabecera(1);
    archivo[6] = 0x40;
    assert(!valida(archivo));

    archivo = cabecera(1);
    archivo.resize(13);
    assert(!valida(archivo));

    archivo = cabecera(1);
    agregar_registro(archivo, 0, 1, {0x11});
    archivo[13] = 2;
    assert(!valida(archivo));

    archivo = cabecera(1);
    agregar_registro(archivo, bc8::formato::MODO_RAW, 1, {0x11});
    archivo[14] = 0;
    assert(!valida(archivo));

    archivo = cabecera(4);
    agregar_registro(archivo, bc8::formato::MODO_RLE, 4, {0x81, 0x55});
    assert(!valida(archivo));

    archivo = cabecera(4);
    agregar_registro(archivo, bc8::formato::MODO_RLE, 4,
                  {0x02, 0x41, 0x42});
    assert(!valida(archivo));

    archivo = cabecera(3);
    agregar_registro(archivo, bc8::formato::MODO_RLE, 3,
                  {0x83, 0x41});
    assert(!valida(archivo));

    archivo = cabecera(1);
    agregar_registro(archivo, bc8::formato::MODO_RAW, 1, {0x11});
    archivo.push_back(0xFF);
    assert(!valida(archivo));

    archivo = cabecera(2);
    agregar_registro(archivo, bc8::formato::MODO_RAW, 1, {0x11});
    assert(!valida(archivo));
}

} // namespace

int main() {
    probar_vacio_y_crudo();
    probar_rle_secuencias_literales_y_bloques();
    probar_rechaza_contenedores_malformados();
    return 0;
}
