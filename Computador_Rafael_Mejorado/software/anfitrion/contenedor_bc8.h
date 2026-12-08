#ifndef BYTECOMPRESS8_BC8_CONTAINER_H
#define BYTECOMPRESS8_BC8_CONTAINER_H

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace bc8 {
namespace formato {

constexpr std::size_t TAMANO_CABECERA = 11;
constexpr std::size_t TAMANO_CABECERA_BLOQUE = 4;
constexpr uint8_t MODO_RAW = 0x00;
constexpr uint8_t MODO_RLE = 0x01;
constexpr uint8_t BIT_RLE_RUN = 0x80;
constexpr uint8_t MASCARA_LONGITUD_RLE = 0x7F;
constexpr uint8_t TAMANO_BLOQUE_MAX = 128;

struct ResultadoValidacion {
    bool valida = false;
    std::string error;
    std::size_t desplazamiento_error = 0;
    uint32_t tamano_original = 0;
    std::size_t cuenta_bloques = 0;
};

inline ResultadoValidacion validar_contenedor(
    const std::vector<uint8_t>& bytes,
    std::vector<uint8_t>* salida_decodificada = nullptr) {
    ResultadoValidacion resultado;
    if (salida_decodificada != nullptr) salida_decodificada->clear();

    const auto fallar = [&](const char* mensaje, std::size_t desplazamiento) {
        resultado.valida = false;
        resultado.error = mensaje;
        resultado.desplazamiento_error = desplazamiento;
        if (salida_decodificada != nullptr) salida_decodificada->clear();
        return resultado;
    };

    if (bytes.size() < TAMANO_CABECERA) {
        return fallar("truncated header", bytes.size());
    }
    if (bytes[0] != 0x42 || bytes[1] != 0x43 || bytes[2] != 0x38) {
        return fallar("invalid magic", 0);
    }
    if (bytes[3] != 0x01) return fallar("unsupported format version", 3);
    if (bytes[4] != 0x01) return fallar("unsupported algorithm id", 4);
    if (bytes[5] != 0x00) return fallar("unsupported flags", 5);
    if (bytes[6] != TAMANO_BLOQUE_MAX) return fallar("invalid block size", 6);

    resultado.tamano_original =
        static_cast<uint32_t>(bytes[7]) |
        (static_cast<uint32_t>(bytes[8]) << 8) |
        (static_cast<uint32_t>(bytes[9]) << 16) |
        (static_cast<uint32_t>(bytes[10]) << 24);

    std::size_t cursor = TAMANO_CABECERA;
    uint64_t total_producido = 0;
    while (total_producido < resultado.tamano_original) {
        if (bytes.size() - cursor < TAMANO_CABECERA_BLOQUE) {
            return fallar("truncated block header", cursor);
        }

        const std::size_t desplazamiento_registro = cursor;
        const uint8_t modo = bytes[cursor++];
        const uint8_t longitud_original = bytes[cursor++];
        const uint8_t longitud_metadatos = bytes[cursor++];
        const uint8_t longitud_almacenada = bytes[cursor++];

        if (modo != MODO_RAW && modo != MODO_RLE) {
            return fallar("invalid block mode", desplazamiento_registro);
        }
        if (longitud_original == 0 || longitud_original > TAMANO_BLOQUE_MAX) {
            return fallar("invalid original block length", desplazamiento_registro + 1);
        }
        if (longitud_metadatos != 0) {
            return fallar("metadata is reserved in format v1.0", desplazamiento_registro + 2);
        }
        if (total_producido + longitud_original > resultado.tamano_original) {
            return fallar("block lengths exceed original size", desplazamiento_registro + 1);
        }
        if (longitud_almacenada > bytes.size() - cursor) {
            return fallar("truncated block payload", cursor);
        }

        const std::size_t fin_carga = cursor + longitud_almacenada;
        uint16_t salida_bloque = 0;
        if (modo == MODO_RAW) {
            if (longitud_almacenada != longitud_original) {
                return fallar("RAW stored length must equal original length",
                            desplazamiento_registro + 3);
            }
            if (salida_decodificada != nullptr) {
                salida_decodificada->insert(salida_decodificada->end(),
                                       bytes.begin() + cursor,
                                       bytes.begin() + fin_carga);
            }
            salida_bloque = longitud_original;
        } else {
            if (longitud_almacenada >= longitud_original) {
                return fallar("RLE payload is not strictly smaller than RAW",
                            desplazamiento_registro + 3);
            }

            while (cursor < fin_carga) {
                const std::size_t desplazamiento_token = cursor;
                const uint8_t control = bytes[cursor++];
                const uint16_t longitud_token =
                    static_cast<uint16_t>((control & MASCARA_LONGITUD_RLE) + 1u);
                if (salida_bloque + longitud_token > longitud_original) {
                    return fallar("RLE token exceeds original block length",
                                desplazamiento_token);
                }

                if ((control & BIT_RLE_RUN) != 0) {
                    if (longitud_token < 3) {
                        return fallar("RLE run length must be at least three",
                                    desplazamiento_token);
                    }
                    if (cursor >= fin_carga) {
                        return fallar("truncated RLE run value", desplazamiento_token);
                    }
                    const uint8_t valor = bytes[cursor++];
                    if (salida_decodificada != nullptr) {
                        salida_decodificada->insert(salida_decodificada->end(),
                                               longitud_token, valor);
                    }
                } else {
                    if (longitud_token > fin_carga - cursor) {
                        return fallar("truncated RLE literal", desplazamiento_token);
                    }
                    if (salida_decodificada != nullptr) {
                        salida_decodificada->insert(salida_decodificada->end(),
                                               bytes.begin() + cursor,
                                               bytes.begin() + cursor + longitud_token);
                    }
                    cursor += longitud_token;
                }
                salida_bloque = static_cast<uint16_t>(salida_bloque + longitud_token);
            }

            if (salida_bloque != longitud_original) {
                return fallar("RLE output length does not match block length",
                            desplazamiento_registro + 1);
            }
        }

        cursor = fin_carga;
        total_producido += longitud_original;
        ++resultado.cuenta_bloques;
    }

    if (cursor != bytes.size()) return fallar("trailing bytes after final block", cursor);
    resultado.valida = true;
    resultado.error.clear();
    resultado.desplazamiento_error = 0;
    return resultado;
}

} // namespace format
} // namespace bc8

#endif // BYTECOMPRESS8_BC8_CONTAINER_H
