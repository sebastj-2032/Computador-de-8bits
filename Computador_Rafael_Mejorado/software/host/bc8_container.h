#ifndef BYTECOMPRESS8_BC8_CONTAINER_H
#define BYTECOMPRESS8_BC8_CONTAINER_H

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace bc8 {
namespace format {

constexpr std::size_t HEADER_SIZE = 11;
constexpr std::size_t BLOCK_HEADER_SIZE = 4;
constexpr uint8_t MODE_RAW = 0x00;
constexpr uint8_t MODE_RLE = 0x01;
constexpr uint8_t RLE_RUN_BIT = 0x80;
constexpr uint8_t RLE_LENGTH_MASK = 0x7F;
constexpr uint8_t MAX_BLOCK_SIZE = 128;

struct ValidationResult {
    bool valid = false;
    std::string error;
    std::size_t error_offset = 0;
    uint32_t original_size = 0;
    std::size_t block_count = 0;
};

inline ValidationResult validate_container(
    const std::vector<uint8_t>& bytes,
    std::vector<uint8_t>* decoded_output = nullptr) {
    ValidationResult result;
    if (decoded_output != nullptr) decoded_output->clear();

    const auto fail = [&](const char* message, std::size_t offset) {
        result.valid = false;
        result.error = message;
        result.error_offset = offset;
        if (decoded_output != nullptr) decoded_output->clear();
        return result;
    };

    if (bytes.size() < HEADER_SIZE) {
        return fail("truncated header", bytes.size());
    }
    if (bytes[0] != 0x42 || bytes[1] != 0x43 || bytes[2] != 0x38) {
        return fail("invalid magic", 0);
    }
    if (bytes[3] != 0x01) return fail("unsupported format version", 3);
    if (bytes[4] != 0x01) return fail("unsupported algorithm id", 4);
    if (bytes[5] != 0x00) return fail("unsupported flags", 5);
    if (bytes[6] != MAX_BLOCK_SIZE) return fail("invalid block size", 6);

    result.original_size =
        static_cast<uint32_t>(bytes[7]) |
        (static_cast<uint32_t>(bytes[8]) << 8) |
        (static_cast<uint32_t>(bytes[9]) << 16) |
        (static_cast<uint32_t>(bytes[10]) << 24);

    std::size_t cursor = HEADER_SIZE;
    uint64_t produced_total = 0;
    while (produced_total < result.original_size) {
        if (bytes.size() - cursor < BLOCK_HEADER_SIZE) {
            return fail("truncated block header", cursor);
        }

        const std::size_t record_offset = cursor;
        const uint8_t mode = bytes[cursor++];
        const uint8_t original_length = bytes[cursor++];
        const uint8_t metadata_length = bytes[cursor++];
        const uint8_t stored_length = bytes[cursor++];

        if (mode != MODE_RAW && mode != MODE_RLE) {
            return fail("invalid block mode", record_offset);
        }
        if (original_length == 0 || original_length > MAX_BLOCK_SIZE) {
            return fail("invalid original block length", record_offset + 1);
        }
        if (metadata_length != 0) {
            return fail("metadata is reserved in format v1.0", record_offset + 2);
        }
        if (produced_total + original_length > result.original_size) {
            return fail("block lengths exceed original size", record_offset + 1);
        }
        if (stored_length > bytes.size() - cursor) {
            return fail("truncated block payload", cursor);
        }

        const std::size_t payload_end = cursor + stored_length;
        uint16_t block_output = 0;
        if (mode == MODE_RAW) {
            if (stored_length != original_length) {
                return fail("RAW stored length must equal original length",
                            record_offset + 3);
            }
            if (decoded_output != nullptr) {
                decoded_output->insert(decoded_output->end(),
                                       bytes.begin() + cursor,
                                       bytes.begin() + payload_end);
            }
            block_output = original_length;
        } else {
            if (stored_length >= original_length) {
                return fail("RLE payload is not strictly smaller than RAW",
                            record_offset + 3);
            }

            while (cursor < payload_end) {
                const std::size_t token_offset = cursor;
                const uint8_t control = bytes[cursor++];
                const uint16_t token_length =
                    static_cast<uint16_t>((control & RLE_LENGTH_MASK) + 1u);
                if (block_output + token_length > original_length) {
                    return fail("RLE token exceeds original block length",
                                token_offset);
                }

                if ((control & RLE_RUN_BIT) != 0) {
                    if (token_length < 3) {
                        return fail("RLE run length must be at least three",
                                    token_offset);
                    }
                    if (cursor >= payload_end) {
                        return fail("truncated RLE run value", token_offset);
                    }
                    const uint8_t value = bytes[cursor++];
                    if (decoded_output != nullptr) {
                        decoded_output->insert(decoded_output->end(),
                                               token_length, value);
                    }
                } else {
                    if (token_length > payload_end - cursor) {
                        return fail("truncated RLE literal", token_offset);
                    }
                    if (decoded_output != nullptr) {
                        decoded_output->insert(decoded_output->end(),
                                               bytes.begin() + cursor,
                                               bytes.begin() + cursor + token_length);
                    }
                    cursor += token_length;
                }
                block_output = static_cast<uint16_t>(block_output + token_length);
            }

            if (block_output != original_length) {
                return fail("RLE output length does not match block length",
                            record_offset + 1);
            }
        }

        cursor = payload_end;
        produced_total += original_length;
        ++result.block_count;
    }

    if (cursor != bytes.size()) return fail("trailing bytes after final block", cursor);
    result.valid = true;
    result.error.clear();
    result.error_offset = 0;
    return result;
}

} // namespace format
} // namespace bc8

#endif // BYTECOMPRESS8_BC8_CONTAINER_H
