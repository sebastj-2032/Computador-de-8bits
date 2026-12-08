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

struct Opciones {
    enum class Comando { Comprimir, Descomprimir, Validar };

    Comando comando = Comando::Comprimir;
    fs::path entrada;
    fs::path salida;
    fs::path traza;
    bool entrada_proporcionada = false;
    bool salida_proporcionada = false;
    bool traza_proporcionada = false;
    bool reemplazar = false;
};

inline void imprimir_ayuda(std::ostream& out) {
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

inline bool analizar_opciones(int argc, char* argv[], Opciones& opciones,
                          bool& mostrar_ayuda, bool& mostrar_version,
                          std::string& error) {
    mostrar_ayuda = false;
    mostrar_version = false;
    error.clear();

    if (argc == 2 && std::string(argv[1]) == "--help") {
        mostrar_ayuda = true;
        return true;
    }
    if (argc == 2 && std::string(argv[1]) == "--version") {
        mostrar_version = true;
        return true;
    }
    if (argc < 2) {
        error = "Missing command.";
        return false;
    }

    const std::string comando = argv[1];
    if (comando == "compress") {
        opciones.comando = Opciones::Comando::Comprimir;
    } else if (comando == "decompress") {
        opciones.comando = Opciones::Comando::Descomprimir;
    } else if (comando == "validate") {
        opciones.comando = Opciones::Comando::Validar;
        if (argc != 3 || argv[2][0] == '-') {
            error = "Uso: bc8 validate <archivo.bc8>";
            return false;
        }
        opciones.entrada = fs::u8path(argv[2]);
        return true;
    } else {
        error = "Unknown command: " + comando;
        return false;
    }

    for (int i = 2; i < argc; ++i) {
        const std::string argumento = argv[i];
        if (argumento == "--replace") {
            if (opciones.reemplazar) {
                error = "Option --replace was specified more than once.";
                return false;
            }
            opciones.reemplazar = true;
            continue;
        }

        fs::path* valor = nullptr;
        bool* proporcionada = nullptr;
        if (argumento == "--input") {
            valor = &opciones.entrada;
            proporcionada = &opciones.entrada_proporcionada;
        } else if (argumento == "--output") {
            valor = &opciones.salida;
            proporcionada = &opciones.salida_proporcionada;
        } else if (argumento == "--trace") {
            valor = &opciones.traza;
            proporcionada = &opciones.traza_proporcionada;
        } else {
            error = "Unknown option: " + argumento;
            return false;
        }

        if (proporcionada != nullptr && *proporcionada) {
            error = "Option " + argumento + " was specified more than once.";
            return false;
        }
        if (i + 1 >= argc || std::string(argv[i + 1]).rfind("--", 0) == 0) {
            error = "Option " + argumento + " requires a value.";
            return false;
        }
        *valor = fs::u8path(argv[++i]);
        if (argumento == "--input") {
            opciones.entrada_proporcionada = true;
        } else if (proporcionada != nullptr) {
            *proporcionada = true;
        }
    }

    if (!opciones.entrada_proporcionada) {
        error = "Option --input is required.";
        return false;
    }
    return true;
}

inline std::string mensaje_error_sistema(const std::string& operacion,
                                        int numero_error) {
    return operacion + ": " + std::error_code(numero_error,
                                                std::generic_category())
                                  .message();
}

inline std::string mensaje_error_sistema(const std::string& operacion,
                                        unsigned long numero_error) {
#ifdef _WIN32
    return operacion + ": " +
           std::system_category().message(
               static_cast<int>(numero_error));
#else
    return mensaje_error_sistema(operacion,
                                static_cast<int>(numero_error));
#endif
}

inline bool normalizar_ruta(const fs::path& path, fs::path& normalizada,
                           std::string& error) {
    std::error_code ec;
    const fs::path absolute = fs::absolute(path, ec);
    if (ec) {
        error = "Cannot resolve path " + path.string() + ": " + ec.message();
        return false;
    }
    normalizada = absolute.lexically_normal();
    return true;
}

inline bool rutas_equivalentes(const fs::path& izquierda, const fs::path& derecha,
                             bool& equivalente, std::string& error) {
    std::error_code ec;
    const bool izquierda_existe = fs::exists(fs::symlink_status(izquierda, ec));
    if (ec && ec != std::errc::no_such_file_or_directory) {
        error = "Cannot inspect path " + izquierda.string() + ": " + ec.message();
        return false;
    }
    ec.clear();
    const bool derecha_existe = fs::exists(fs::symlink_status(derecha, ec));
    if (ec && ec != std::errc::no_such_file_or_directory) {
        error = "Cannot inspect path " + derecha.string() + ": " + ec.message();
        return false;
    }
    if (izquierda_existe && derecha_existe) {
        ec.clear();
        equivalente = fs::equivalent(izquierda, derecha, ec);
        if (!ec) return true;
        error = "Cannot compare paths: " + ec.message();
        return false;
    }

    std::error_code error_izquierda;
    std::error_code error_derecha;
    const fs::path izquierda_normalizada = fs::weakly_canonical(izquierda, error_izquierda);
    const fs::path derecha_normalizada = fs::weakly_canonical(derecha, error_derecha);
    if (error_izquierda || error_derecha) {
        error = "Cannot normalize paths for comparison: " +
                (error_izquierda ? error_izquierda.message() : error_derecha.message());
        return false;
    }
    equivalente = izquierda_normalizada == derecha_normalizada;
    return true;
}

inline bool preparar_rutas(const Opciones& opciones, fs::path& entrada,
                          fs::path& salida, fs::path& traza,
                          bool& traza_proporcionada, std::string& error) {
    std::error_code ec;
    if (opciones.reemplazar &&
        fs::is_symlink(fs::symlink_status(opciones.entrada, ec))) {
        error = "--replace does not operate on a symbolic-link input.";
        return false;
    }
    if (ec && ec != std::errc::no_such_file_or_directory) {
        error = "Cannot inspect input path " + opciones.entrada.string() + ": " +
                ec.message();
        return false;
    }
    ec.clear();
    if (!normalizar_ruta(opciones.entrada, entrada, error)) return false;

    if (!fs::is_regular_file(entrada, ec) || ec) {
        error = "Input is not a readable regular file: " +
                opciones.entrada.string();
        return false;
    }

    if (opciones.salida_proporcionada) {
        salida = opciones.salida;
    } else if (opciones.comando == Opciones::Comando::Comprimir) {
        salida = opciones.entrada;
        salida += ".bc8";
    } else {
        salida = opciones.entrada;
        std::string extension = salida.extension().string();
        std::transform(extension.begin(), extension.end(), extension.begin(),
                       [](unsigned char ch) {
                           return static_cast<char>(std::tolower(ch));
                       });
        if (extension != ".bc8") {
            error = "Cannot infer decompression output: input must end in "
                    ".bc8 or --output must be specified.";
            return false;
        }
        salida.replace_extension();
    }
    if (!normalizar_ruta(salida, salida, error)) return false;

    const fs::file_status estado_salida = fs::symlink_status(salida, ec);
    if (ec && ec != std::errc::no_such_file_or_directory) {
        error = "Cannot inspect output path " + salida.string() + ": " +
                ec.message();
        return false;
    }
    ec.clear();
    if (fs::is_symlink(estado_salida)) {
        error = "Refusing to use a symbolic link as the output destination.";
        return false;
    }
    if (fs::is_directory(estado_salida)) {
        error = "Output destination is a directory: " + salida.string();
        return false;
    }

    const fs::path parent = salida.parent_path();
    if (!fs::is_directory(parent, ec) || ec) {
        error = "Output directory does not exist or is not accessible: " +
                parent.string();
        return false;
    }

    bool iguales = false;
    if (!rutas_equivalentes(entrada, salida, iguales, error)) return false;
    if (iguales) {
        error = "Input and output refer to the same file.";
        return false;
    }
    if (fs::exists(estado_salida) && !opciones.reemplazar) {
        error = "Output already exists; choose another path or use --replace: " +
                salida.string();
        return false;
    }

    traza_proporcionada = opciones.traza_proporcionada;
    if (traza_proporcionada) {
        fs::path traza_solicitada = opciones.traza;
        if (traza_solicitada.extension() != ".vcd") traza_solicitada += ".vcd";
        if (!normalizar_ruta(traza_solicitada, traza, error)) return false;
        const fs::file_status estado_traza = fs::symlink_status(traza, ec);
        if (ec && ec != std::errc::no_such_file_or_directory) {
            error = "Cannot inspect trace path " + traza.string() + ": " +
                    ec.message();
            return false;
        }
        ec.clear();
        if (fs::exists(estado_traza)) {
            error = "Trace destination already exists; choose another path: " +
                    traza.string();
            return false;
        }
        if (fs::is_symlink(estado_traza) || fs::is_directory(estado_traza)) {
            error = "Trace destination must be a regular, non-existing file.";
            return false;
        }
        if (!fs::is_directory(traza.parent_path(), ec) || ec) {
            error = "Trace directory does not exist or is not accessible: " +
                    traza.parent_path().string();
            return false;
        }
        if (!rutas_equivalentes(entrada, traza, iguales, error)) return false;
        if (iguales) {
            error = "Trace path refers to the input file.";
            return false;
        }
        if (!rutas_equivalentes(salida, traza, iguales, error)) return false;
        if (iguales) {
            error = "Trace and output paths refer to the same file.";
            return false;
        }
    }
    return true;
}

class ArchivoTemporal {
public:
    ArchivoTemporal() : descriptor_(-1), activo_(false) {}
    ArchivoTemporal(const ArchivoTemporal&) = delete;
    ArchivoTemporal& operator=(const ArchivoTemporal&) = delete;

    ~ArchivoTemporal() {
        cerrar_descriptor();
        if (activo_) {
            std::error_code error_limpieza;
            const bool eliminado = fs::remove(ruta_, error_limpieza);
            if (!eliminado || error_limpieza) {
                std::cerr << "Warning: unable to clean temporary file "
                          << ruta_.string();
                if (error_limpieza) {
                    std::cerr << ": " << error_limpieza.message();
                }
                std::cerr << '\n';
            }
        }
    }

    bool crear_junto_a(const fs::path& destino, const std::string& sufijo,
                        std::string& error) {
        static unsigned long long contador = 0;
        const fs::path directorio = destino.parent_path();
        const std::string prefijo = "." + destino.filename().string() +
                                   ".bc8-tmp.";
        for (unsigned int intento = 0; intento < 128; ++intento) {
            const auto serie = ++contador;
            const auto tics =
                std::chrono::steady_clock::now().time_since_epoch().count();
            ruta_ = directorio /
                    (prefijo + std::to_string(tics) + "." +
                     std::to_string(serie) + "." + std::to_string(intento) +
                     sufijo);
#ifdef _WIN32
            descriptor_ =
                _wopen(ruta_.c_str(), _O_CREAT | _O_EXCL | _O_BINARY | _O_WRONLY,
                       _S_IREAD | _S_IWRITE);
#else
            descriptor_ = ::open(ruta_.c_str(), O_CREAT | O_EXCL | O_WRONLY,
                                 0666);
#endif
            if (descriptor_ >= 0) {
                activo_ = true;
                return true;
            }
            if (errno != EEXIST) {
                error = mensaje_error_sistema("Cannot create temporary file",
                                             errno);
                return false;
            }
        }
        error = "Unable to allocate a unique temporary file beside " +
                destino.string();
        return false;
    }

    const fs::path& path() const { return ruta_; }

    bool escribir_todo(const std::vector<uint8_t>& bytes, std::string& error) {
        std::size_t desplazamiento = 0;
        while (desplazamiento < bytes.size()) {
#ifdef _WIN32
            const unsigned int cantidad = static_cast<unsigned int>(
                std::min<std::size_t>(bytes.size() - desplazamiento, 0x7fffffffu));
            const int escrito =
                _write(descriptor_, bytes.data() + desplazamiento, cantidad);
#else
            const ssize_t escrito =
                ::write(descriptor_, bytes.data() + desplazamiento, bytes.size() - desplazamiento);
#endif
            if (escrito < 0) {
                if (errno == EINTR) continue;
                error = mensaje_error_sistema("Cannot write temporary file",
                                             errno);
                return false;
            }
            if (escrito == 0) {
                error = "Writing the temporary file made no progress.";
                return false;
            }
            desplazamiento += static_cast<std::size_t>(escrito);
        }
#ifdef _WIN32
        if (_commit(descriptor_) != 0) {
#else
        if (::fsync(descriptor_) != 0) {
#endif
            error = mensaje_error_sistema("Cannot flush temporary file", errno);
            return false;
        }
        return cerrar_descriptor_verificado(error);
    }

    bool cerrar_para_escritor_externo(std::string& error) {
        return cerrar_descriptor_verificado(error);
    }

    bool publicar(const fs::path& destino, bool reemplazar,
                 std::string& error) {
        if (!cerrar_descriptor_verificado(error)) return false;
#ifdef _WIN32
        BOOL movido = FALSE;
        if (reemplazar) {
            movido = MoveFileExW(ruta_.c_str(), destino.c_str(),
                                MOVEFILE_REPLACE_EXISTING |
                                    MOVEFILE_WRITE_THROUGH);
        } else {
            movido = MoveFileExW(ruta_.c_str(), destino.c_str(),
                                MOVEFILE_WRITE_THROUGH);
        }
        if (!movido) {
            error = mensaje_error_sistema("Cannot publish output",
                                         GetLastError());
            return false;
        }
#else
        if (reemplazar) {
            if (::rename(ruta_.c_str(), destino.c_str()) != 0) {
                error = mensaje_error_sistema("Cannot atomically replace output",
                                             errno);
                return false;
            }
        } else {
            if (::link(ruta_.c_str(), destino.c_str()) != 0) {
                error = mensaje_error_sistema("Cannot publish output without "
                                             "overwriting an existing file",
                                             errno);
                return false;
            }
            if (::unlink(ruta_.c_str()) != 0) {
                error = mensaje_error_sistema(
                    "Output was published but temporary-link cleanup failed",
                    errno);
                return false;
            }
        }
#endif
        activo_ = false;
        return true;
    }

private:
    bool cerrar_descriptor_verificado(std::string& error) {
        if (descriptor_ < 0) return true;
#ifdef _WIN32
        const int resultado = _close(descriptor_);
#else
        const int resultado = ::close(descriptor_);
#endif
        descriptor_ = -1;
        if (resultado != 0) {
            error = mensaje_error_sistema("Cannot close temporary file", errno);
            return false;
        }
        return true;
    }

    void cerrar_descriptor() {
        if (descriptor_ < 0) return;
#ifdef _WIN32
        _close(descriptor_);
#else
        ::close(descriptor_);
#endif
        descriptor_ = -1;
    }

    fs::path ruta_;
    int descriptor_;
    bool activo_;
};

inline bool eliminar_entrada_tras_publicar(
    const fs::path& entrada, const std::vector<uint8_t>& contenido_esperado,
    std::string& error) {
    std::error_code error_estado;
    if (fs::is_symlink(fs::symlink_status(entrada, error_estado)) ||
        error_estado) {
        error = "The result was published, but the input path changed or "
                "cannot be checked, so it was not removed: " +
                entrada.string();
        return false;
    }

    std::ifstream archivo_actual(entrada, std::ios::binary);
    if (!archivo_actual) {
        error = "The result was published, but the input could not be "
                "re-read and was not removed: " +
                entrada.string();
        return false;
    }
    const std::istreambuf_iterator<char> inicio_actual(archivo_actual);
    const std::istreambuf_iterator<char> fin_actual;
    const std::vector<uint8_t> contenido_actual(inicio_actual, fin_actual);
    if (archivo_actual.bad() || contenido_actual != contenido_esperado) {
        error = "The result was published, but the input changed during the "
                "operation and was not removed: " +
                entrada.string();
        return false;
    }

    std::error_code ec;
    if (!fs::remove(entrada, ec) || ec) {
        error = "The result was published, but the input could not be removed: " +
                entrada.string() + (ec ? " (" + ec.message() + ")" : "");
        return false;
    }
    return true;
}

} // namespace cli
} // namespace bc8

#endif // BYTECOMPRESS8_CLI_FILES_H
