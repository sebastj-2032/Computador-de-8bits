#ifndef BYTECOMPRESS8_CLI_FILES_H
#define BYTECOMPRESS8_CLI_FILES_H

#include <algorithm>
#include <cerrno>
#include <chrono>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <ostream>
#include <string>
#include <system_error>
#include <vector>

#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#include <sys/stat.h>
#include <windows.h>
#else
#include <fcntl.h>
#include <unistd.h>
#endif

namespace bc8 {
namespace cli {

#ifndef BYTECOMPRESS8_VERSION
#define BYTECOMPRESS8_VERSION "0.1.0"
#endif

namespace fs = std::filesystem;

struct Options {
    enum class Command { Compress, Decompress, Validate };

    Command command = Command::Compress;
    fs::path input;
    fs::path output;
    fs::path trace;
    bool input_provided = false;
    bool output_provided = false;
    bool trace_provided = false;
    bool replace = false;
};

inline void print_help(std::ostream& out) {
    out << "ByteCompress-8 " << BYTECOMPRESS8_VERSION << "\n"
        << "Uso:\n"
        << "  bc8 compress --input <archivo> [--output <archivo.bc8>] "
           "[--trace <archivo.vcd>] [--replace]\n"
        << "  bc8 decompress --input <archivo.bc8> [--output <archivo>] "
           "[--trace <archivo.vcd>] [--replace]\n"
        << "  bc8 validate <archivo.bc8>\n"
        << "  bc8 --help\n"
        << "  bc8 --version\n\n"
        << "Que hace cada comando:\n"
        << "  compress    Comprime el archivo ejecutando el firmware en la CPU "
           "SystemC.\n"
        << "  decompress  Descomprime el contenedor ejecutando el firmware en "
           "la CPU SystemC.\n"
        << "  validate    Comprueba la estructura del contenedor en el "
           "anfitrion; no lo descomprime en la CPU.\n"
        << "  --help      Muestra esta ayuda.\n"
        << "  --version   Muestra la version de ByteCompress-8.\n\n"
        << "Opciones:\n"
        << "  --input <archivo>   Archivo de entrada (obligatorio en "
           "compress/decompress).\n"
        << "  --output <archivo>  Archivo de salida. Si se omite, se deduce "
           "a partir de la entrada.\n"
        << "  --trace <archivo>   Guarda una traza VCD; la ruta debe ser "
           "nueva.\n"
        << "  --replace           Autoriza reemplazar el destino y elimina la "
           "entrada solo tras el exito.\n\n"
        << "Comportamiento y seguridad:\n"
        << "  Sin --output, compress anade .bc8 al nombre completo; "
           "decompress quita el sufijo final .bc8.\n"
        << "  Sin --replace, se rechaza un destino existente y se conserva la "
           "entrada.\n"
        << "  Con --replace, la entrada se elimina solo despues de que la CPU "
           "termine y el resultado se publique correctamente.\n"
        << "  Entrada y salida deben ser archivos distintos, incluso con "
           "--replace.\n"
        << "  Los directorios de salida deben existir. La traza no se "
           "sobrescribe.\n"
        << "  Si el original aun existe, la descompresion normal puede "
           "necesitar un --output diferente.\n"
        << "  Las rutas con espacios deben ir entre comillas segun la "
           "terminal.\n";
}

inline bool parse_options(int argc, char* argv[], Options& options,
                          bool& show_help, bool& show_version,
                          std::string& error) {
    show_help = false;
    show_version = false;
    error.clear();

    if (argc == 2 && std::string(argv[1]) == "--help") {
        show_help = true;
        return true;
    }
    if (argc == 2 && std::string(argv[1]) == "--version") {
        show_version = true;
        return true;
    }
    if (argc < 2) {
        error = "Missing command.";
        return false;
    }

    const std::string command = argv[1];
    if (command == "compress") {
        options.command = Options::Command::Compress;
    } else if (command == "decompress") {
        options.command = Options::Command::Decompress;
    } else if (command == "validate") {
        options.command = Options::Command::Validate;
        if (argc != 3 || argv[2][0] == '-') {
            error = "Uso: bc8 validate <archivo.bc8>";
            return false;
        }
        options.input = fs::u8path(argv[2]);
        return true;
    } else {
        error = "Unknown command: " + command;
        return false;
    }

    for (int i = 2; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "--replace") {
            if (options.replace) {
                error = "Option --replace was specified more than once.";
                return false;
            }
            options.replace = true;
            continue;
        }

        fs::path* value = nullptr;
        bool* provided = nullptr;
        if (arg == "--input") {
            value = &options.input;
            provided = &options.input_provided;
        } else if (arg == "--output") {
            value = &options.output;
            provided = &options.output_provided;
        } else if (arg == "--trace") {
            value = &options.trace;
            provided = &options.trace_provided;
        } else {
            error = "Unknown option: " + arg;
            return false;
        }

        if (provided != nullptr && *provided) {
            error = "Option " + arg + " was specified more than once.";
            return false;
        }
        if (i + 1 >= argc || std::string(argv[i + 1]).rfind("--", 0) == 0) {
            error = "Option " + arg + " requires a value.";
            return false;
        }
        *value = fs::u8path(argv[++i]);
        if (arg == "--input") {
            options.input_provided = true;
        } else if (provided != nullptr) {
            *provided = true;
        }
    }

    if (!options.input_provided) {
        error = "Option --input is required.";
        return false;
    }
    return true;
}

inline std::string system_error_message(const std::string& operation,
                                        int error_number) {
    return operation + ": " + std::error_code(error_number,
                                                std::generic_category())
                                  .message();
}

inline std::string system_error_message(const std::string& operation,
                                        unsigned long error_number) {
#ifdef _WIN32
    return operation + ": " +
           std::system_category().message(
               static_cast<int>(error_number));
#else
    return system_error_message(operation,
                                static_cast<int>(error_number));
#endif
}

inline bool normalize_path(const fs::path& path, fs::path& normalized,
                           std::string& error) {
    std::error_code ec;
    const fs::path absolute = fs::absolute(path, ec);
    if (ec) {
        error = "Cannot resolve path " + path.string() + ": " + ec.message();
        return false;
    }
    normalized = absolute.lexically_normal();
    return true;
}

inline bool paths_equivalent(const fs::path& left, const fs::path& right,
                             bool& equivalent, std::string& error) {
    std::error_code ec;
    const bool left_exists = fs::exists(fs::symlink_status(left, ec));
    if (ec && ec != std::errc::no_such_file_or_directory) {
        error = "Cannot inspect path " + left.string() + ": " + ec.message();
        return false;
    }
    ec.clear();
    const bool right_exists = fs::exists(fs::symlink_status(right, ec));
    if (ec && ec != std::errc::no_such_file_or_directory) {
        error = "Cannot inspect path " + right.string() + ": " + ec.message();
        return false;
    }
    if (left_exists && right_exists) {
        ec.clear();
        equivalent = fs::equivalent(left, right, ec);
        if (!ec) return true;
        error = "Cannot compare paths: " + ec.message();
        return false;
    }

    std::error_code left_ec;
    std::error_code right_ec;
    const fs::path normalized_left = fs::weakly_canonical(left, left_ec);
    const fs::path normalized_right = fs::weakly_canonical(right, right_ec);
    if (left_ec || right_ec) {
        error = "Cannot normalize paths for comparison: " +
                (left_ec ? left_ec.message() : right_ec.message());
        return false;
    }
    equivalent = normalized_left == normalized_right;
    return true;
}

inline bool prepare_paths(const Options& options, fs::path& input,
                          fs::path& output, fs::path& trace,
                          bool& trace_provided, std::string& error) {
    std::error_code ec;
    if (options.replace &&
        fs::is_symlink(fs::symlink_status(options.input, ec))) {
        error = "--replace does not operate on a symbolic-link input.";
        return false;
    }
    if (ec && ec != std::errc::no_such_file_or_directory) {
        error = "Cannot inspect input path " + options.input.string() + ": " +
                ec.message();
        return false;
    }
    ec.clear();
    if (!normalize_path(options.input, input, error)) return false;

    if (!fs::is_regular_file(input, ec) || ec) {
        error = "Input is not a readable regular file: " +
                options.input.string();
        return false;
    }

    if (options.output_provided) {
        output = options.output;
    } else if (options.command == Options::Command::Compress) {
        output = options.input;
        output += ".bc8";
    } else {
        output = options.input;
        std::string extension = output.extension().string();
        std::transform(extension.begin(), extension.end(), extension.begin(),
                       [](unsigned char ch) {
                           return static_cast<char>(std::tolower(ch));
                       });
        if (extension != ".bc8") {
            error = "Cannot infer decompression output: input must end in "
                    ".bc8 or --output must be specified.";
            return false;
        }
        output.replace_extension();
    }
    if (!normalize_path(output, output, error)) return false;

    const fs::file_status output_status = fs::symlink_status(output, ec);
    if (ec && ec != std::errc::no_such_file_or_directory) {
        error = "Cannot inspect output path " + output.string() + ": " +
                ec.message();
        return false;
    }
    ec.clear();
    if (fs::is_symlink(output_status)) {
        error = "Refusing to use a symbolic link as the output destination.";
        return false;
    }
    if (fs::is_directory(output_status)) {
        error = "Output destination is a directory: " + output.string();
        return false;
    }

    const fs::path parent = output.parent_path();
    if (!fs::is_directory(parent, ec) || ec) {
        error = "Output directory does not exist or is not accessible: " +
                parent.string();
        return false;
    }

    bool same = false;
    if (!paths_equivalent(input, output, same, error)) return false;
    if (same) {
        error = "Input and output refer to the same file.";
        return false;
    }
    if (fs::exists(output_status) && !options.replace) {
        error = "Output already exists; choose another path or use --replace: " +
                output.string();
        return false;
    }

    trace_provided = options.trace_provided;
    if (trace_provided) {
        fs::path requested_trace = options.trace;
        if (requested_trace.extension() != ".vcd") requested_trace += ".vcd";
        if (!normalize_path(requested_trace, trace, error)) return false;
        const fs::file_status trace_status = fs::symlink_status(trace, ec);
        if (ec && ec != std::errc::no_such_file_or_directory) {
            error = "Cannot inspect trace path " + trace.string() + ": " +
                    ec.message();
            return false;
        }
        ec.clear();
        if (fs::exists(trace_status)) {
            error = "Trace destination already exists; choose another path: " +
                    trace.string();
            return false;
        }
        if (fs::is_symlink(trace_status) || fs::is_directory(trace_status)) {
            error = "Trace destination must be a regular, non-existing file.";
            return false;
        }
        if (!fs::is_directory(trace.parent_path(), ec) || ec) {
            error = "Trace directory does not exist or is not accessible: " +
                    trace.parent_path().string();
            return false;
        }
        if (!paths_equivalent(input, trace, same, error)) return false;
        if (same) {
            error = "Trace path refers to the input file.";
            return false;
        }
        if (!paths_equivalent(output, trace, same, error)) return false;
        if (same) {
            error = "Trace and output paths refer to the same file.";
            return false;
        }
    }
    return true;
}

class TemporaryFile {
public:
    TemporaryFile() : descriptor_(-1), active_(false) {}
    TemporaryFile(const TemporaryFile&) = delete;
    TemporaryFile& operator=(const TemporaryFile&) = delete;

    ~TemporaryFile() {
        close_descriptor();
        if (active_) {
            std::error_code cleanup_error;
            const bool removed = fs::remove(path_, cleanup_error);
            if (!removed || cleanup_error) {
                std::cerr << "Warning: unable to clean temporary file "
                          << path_.string();
                if (cleanup_error) {
                    std::cerr << ": " << cleanup_error.message();
                }
                std::cerr << '\n';
            }
        }
    }

    bool create_next_to(const fs::path& destination, const std::string& suffix,
                        std::string& error) {
        static unsigned long long counter = 0;
        const fs::path directory = destination.parent_path();
        const std::string prefix = "." + destination.filename().string() +
                                   ".bc8-tmp.";
        for (unsigned int attempt = 0; attempt < 128; ++attempt) {
            const auto serial = ++counter;
            const auto ticks =
                std::chrono::steady_clock::now().time_since_epoch().count();
            path_ = directory /
                    (prefix + std::to_string(ticks) + "." +
                     std::to_string(serial) + "." + std::to_string(attempt) +
                     suffix);
#ifdef _WIN32
            descriptor_ =
                _wopen(path_.c_str(), _O_CREAT | _O_EXCL | _O_BINARY | _O_WRONLY,
                       _S_IREAD | _S_IWRITE);
#else
            descriptor_ = ::open(path_.c_str(), O_CREAT | O_EXCL | O_WRONLY,
                                 0666);
#endif
            if (descriptor_ >= 0) {
                active_ = true;
                return true;
            }
            if (errno != EEXIST) {
                error = system_error_message("Cannot create temporary file",
                                             errno);
                return false;
            }
        }
        error = "Unable to allocate a unique temporary file beside " +
                destination.string();
        return false;
    }

    const fs::path& path() const { return path_; }

    bool write_all(const std::vector<uint8_t>& bytes, std::string& error) {
        std::size_t offset = 0;
        while (offset < bytes.size()) {
#ifdef _WIN32
            const unsigned int amount = static_cast<unsigned int>(
                std::min<std::size_t>(bytes.size() - offset, 0x7fffffffu));
            const int written =
                _write(descriptor_, bytes.data() + offset, amount);
#else
            const ssize_t written =
                ::write(descriptor_, bytes.data() + offset, bytes.size() - offset);
#endif
            if (written < 0) {
                if (errno == EINTR) continue;
                error = system_error_message("Cannot write temporary file",
                                             errno);
                return false;
            }
            if (written == 0) {
                error = "Writing the temporary file made no progress.";
                return false;
            }
            offset += static_cast<std::size_t>(written);
        }
#ifdef _WIN32
        if (_commit(descriptor_) != 0) {
#else
        if (::fsync(descriptor_) != 0) {
#endif
            error = system_error_message("Cannot flush temporary file", errno);
            return false;
        }
        return close_descriptor_checked(error);
    }

    bool close_for_external_writer(std::string& error) {
        return close_descriptor_checked(error);
    }

    bool publish(const fs::path& destination, bool replace,
                 std::string& error) {
        if (!close_descriptor_checked(error)) return false;
#ifdef _WIN32
        BOOL moved = FALSE;
        if (replace) {
            moved = MoveFileExW(path_.c_str(), destination.c_str(),
                                MOVEFILE_REPLACE_EXISTING |
                                    MOVEFILE_WRITE_THROUGH);
        } else {
            moved = MoveFileExW(path_.c_str(), destination.c_str(),
                                MOVEFILE_WRITE_THROUGH);
        }
        if (!moved) {
            error = system_error_message("Cannot publish output",
                                         GetLastError());
            return false;
        }
#else
        if (replace) {
            if (::rename(path_.c_str(), destination.c_str()) != 0) {
                error = system_error_message("Cannot atomically replace output",
                                             errno);
                return false;
            }
        } else {
            if (::link(path_.c_str(), destination.c_str()) != 0) {
                error = system_error_message("Cannot publish output without "
                                             "overwriting an existing file",
                                             errno);
                return false;
            }
            if (::unlink(path_.c_str()) != 0) {
                error = system_error_message(
                    "Output was published but temporary-link cleanup failed",
                    errno);
                return false;
            }
        }
#endif
        active_ = false;
        return true;
    }

private:
    bool close_descriptor_checked(std::string& error) {
        if (descriptor_ < 0) return true;
#ifdef _WIN32
        const int result = _close(descriptor_);
#else
        const int result = ::close(descriptor_);
#endif
        descriptor_ = -1;
        if (result != 0) {
            error = system_error_message("Cannot close temporary file", errno);
            return false;
        }
        return true;
    }

    void close_descriptor() {
        if (descriptor_ < 0) return;
#ifdef _WIN32
        _close(descriptor_);
#else
        ::close(descriptor_);
#endif
        descriptor_ = -1;
    }

    fs::path path_;
    int descriptor_;
    bool active_;
};

inline bool remove_input_after_publish(
    const fs::path& input, const std::vector<uint8_t>& expected_contents,
    std::string& error) {
    std::error_code status_error;
    if (fs::is_symlink(fs::symlink_status(input, status_error)) ||
        status_error) {
        error = "The result was published, but the input path changed or "
                "cannot be checked, so it was not removed: " +
                input.string();
        return false;
    }

    std::ifstream current_file(input, std::ios::binary);
    if (!current_file) {
        error = "The result was published, but the input could not be "
                "re-read and was not removed: " +
                input.string();
        return false;
    }
    const std::istreambuf_iterator<char> current_begin(current_file);
    const std::istreambuf_iterator<char> current_end;
    const std::vector<uint8_t> current_contents(current_begin, current_end);
    if (current_file.bad() || current_contents != expected_contents) {
        error = "The result was published, but the input changed during the "
                "operation and was not removed: " +
                input.string();
        return false;
    }

    std::error_code ec;
    if (!fs::remove(input, ec) || ec) {
        error = "The result was published, but the input could not be removed: " +
                input.string() + (ec ? " (" + ec.message() + ")" : "");
        return false;
    }
    return true;
}

} // namespace cli
} // namespace bc8

#endif // BYTECOMPRESS8_CLI_FILES_H
