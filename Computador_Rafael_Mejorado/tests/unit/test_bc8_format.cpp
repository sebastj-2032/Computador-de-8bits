#include <cassert>
#include <cstdint>
#include <vector>
#include "software/host/bc8_container.h"

namespace {

std::vector<uint8_t> header(uint32_t original_size) {
    return {
        0x42, 0x43, 0x38, 0x01, 0x01, 0x00, 0x80,
        static_cast<uint8_t>(original_size),
        static_cast<uint8_t>(original_size >> 8),
        static_cast<uint8_t>(original_size >> 16),
        static_cast<uint8_t>(original_size >> 24)
    };
}

void append_record(std::vector<uint8_t>& file, uint8_t mode,
                   uint8_t original_length, const std::vector<uint8_t>& payload) {
    file.push_back(mode);
    file.push_back(original_length);
    file.push_back(0);
    file.push_back(static_cast<uint8_t>(payload.size()));
    file.insert(file.end(), payload.begin(), payload.end());
}

bool valid(const std::vector<uint8_t>& bytes) {
    return bc8::format::validate_container(bytes).valid;
}

void test_empty_and_raw() {
    const std::vector<uint8_t> empty = header(0);
    const auto empty_result = bc8::format::validate_container(empty);
    assert(empty_result.valid);
    assert(empty_result.original_size == 0);
    assert(empty_result.block_count == 0);

    std::vector<uint8_t> file = header(1);
    append_record(file, bc8::format::MODE_RAW, 1, {0xA5});
    std::vector<uint8_t> decoded;
    const auto result = bc8::format::validate_container(file, &decoded);
    assert(result.valid);
    assert(result.block_count == 1);
    assert(decoded == std::vector<uint8_t>{0xA5});
}

void test_rle_runs_literals_and_blocks() {
    std::vector<uint8_t> mixed = header(8);
    append_record(mixed, bc8::format::MODE_RLE, 8,
                  {0x03, 'A', 'B', 'C', 'D', 0x83, 'C'});
    std::vector<uint8_t> decoded;
    auto result = bc8::format::validate_container(mixed, &decoded);
    assert(result.valid);
    assert((decoded == std::vector<uint8_t>{
        'A', 'B', 'C', 'D', 'C', 'C', 'C', 'C'
    }));

    std::vector<uint8_t> max_run = header(128);
    append_record(max_run, bc8::format::MODE_RLE, 128, {0xFF, 0x7E});
    result = bc8::format::validate_container(max_run, &decoded);
    assert(result.valid);
    assert(decoded.size() == 128);
    for (uint8_t value : decoded) assert(value == 0x7E);

    std::vector<uint8_t> blocks = header(129);
    std::vector<uint8_t> first(128, 0x31);
    append_record(blocks, bc8::format::MODE_RAW, 128, first);
    append_record(blocks, bc8::format::MODE_RAW, 1, {0x32});
    result = bc8::format::validate_container(blocks, &decoded);
    assert(result.valid);
    assert(result.block_count == 2);
    assert(decoded.size() == 129);
    for (std::size_t i = 0; i < 128; ++i) assert(decoded[i] == 0x31);
    assert(decoded[128] == 0x32);
}

void test_rejects_malformed_containers() {
    std::vector<uint8_t> file = header(1);
    file[0] = 0;
    assert(!valid(file));

    file = header(1);
    file[3] = 2;
    assert(!valid(file));

    file = header(1);
    file[4] = 2;
    assert(!valid(file));

    file = header(1);
    file[5] = 1;
    assert(!valid(file));

    file = header(1);
    file[6] = 0x40;
    assert(!valid(file));

    file = header(1);
    file.resize(13);
    assert(!valid(file));

    file = header(1);
    append_record(file, 0, 1, {0x11});
    file[13] = 2;
    assert(!valid(file));

    file = header(1);
    append_record(file, bc8::format::MODE_RAW, 1, {0x11});
    file[14] = 0;
    assert(!valid(file));

    file = header(4);
    append_record(file, bc8::format::MODE_RLE, 4, {0x81, 0x55});
    assert(!valid(file));

    file = header(4);
    append_record(file, bc8::format::MODE_RLE, 4,
                  {0x02, 0x41, 0x42});
    assert(!valid(file));

    file = header(3);
    append_record(file, bc8::format::MODE_RLE, 3,
                  {0x83, 0x41});
    assert(!valid(file));

    file = header(1);
    append_record(file, bc8::format::MODE_RAW, 1, {0x11});
    file.push_back(0xFF);
    assert(!valid(file));

    file = header(2);
    append_record(file, bc8::format::MODE_RAW, 1, {0x11});
    assert(!valid(file));
}

} // namespace

int main() {
    test_empty_and_raw();
    test_rle_runs_literals_and_blocks();
    test_rejects_malformed_containers();
    return 0;
}
