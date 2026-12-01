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

    std::ifstream input(argv[1], std::ios::binary);
    if (!input) {
        std::cerr << "Unable to open input file: " << argv[1] << '\n';
        return 1;
    }

    const std::vector<char> raw((std::istreambuf_iterator<char>(input)),
                                std::istreambuf_iterator<char>());
    if (input.bad()) {
        std::cerr << "Failed while reading input file: " << argv[1] << '\n';
        return 1;
    }
    const std::vector<uint8_t> bytes(raw.begin(), raw.end());

    std::vector<uint8_t> decoded;
    const bool decode_output = argc == 3;
    const bc8::format::ValidationResult result =
        bc8::format::validate_container(
            bytes, decode_output ? &decoded : nullptr);
    if (!result.valid) {
        std::cerr << "Invalid BC8 at byte " << result.error_offset
                  << ": " << result.error << '\n';
        return 1;
    }

    if (decode_output) {
        std::ofstream output(argv[2], std::ios::binary | std::ios::trunc);
        if (!output) {
            std::cerr << "Unable to open output file: " << argv[2] << '\n';
            return 1;
        }
        if (!decoded.empty()) {
            output.write(reinterpret_cast<const char*>(decoded.data()),
                         static_cast<std::streamsize>(decoded.size()));
        }
        if (!output) {
            std::cerr << "Failed while writing output file: " << argv[2] << '\n';
            return 1;
        }
    }

    std::cout << "Valid BC8 v1.0: original_size=" << result.original_size
              << " blocks=" << result.block_count << '\n';
    return 0;
}
