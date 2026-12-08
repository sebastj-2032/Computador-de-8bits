# GUÍA DE COMPILACIÓN Y PRUEBAS - BYTECOMPRESS-8

Guía de compilación, ejecución y pruebas para ByteCompress-8.
Última actualización: 19 de noviembre de 2026.

---

## 1. Requisitos del Sistema y Dependencias

Para compilar y ejecutar ByteCompress-8 se requiere:
1. **Compilador C++**: GCC / G++ compatible con C++17 en Linux/WSL y C++20 en Windows MinGW.
2. **SystemC**: Versión 3.0.2 instalada con sus headers y biblioteca (estática o compartida según el entorno).
3. **Sistema de Construcción**: CMake 3.20 o superior, y Ninja o GNU Make.
4. **Shell / Terminal**: PowerShell 7+ en Windows y/o bash en WSL 2 Ubuntu.

---

## 2. Entorno Dual y el Problema de Windows Smart App Control (SAC)

> [!IMPORTANT]
> **Advertencia sobre ejecución en Windows 11:**
> En este equipo, Smart App Control (SAC) bloqueó la ejecución de los `.exe`
> compilados localmente (`0xC0E90002` / `STATUS_IMAGE_BLOCKED_BY_POLICY`).
> Es una restricción de este entorno de Windows, no una garantía de que todos
> los equipos Windows bloqueen los binarios.
> 
> **Solución implementada:**
> El proyecto está preparado para trabajar en un **entorno dual**:
> - En **Windows nativo**: Se puede compilar perfectamente con MSYS2 MinGW-w64 (`C:\msys64\mingw64\bin\g++.exe`), verificando la ausencia total de errores de sintaxis y tipado.
> - En **WSL 2 (Ubuntu)**: Se compilan y ejecutan los binarios ELF sin ninguna restricción de políticas de Windows.

---

## 3. Instrucciones Paso a Paso para Compilar y Probar

### Opción A: Automatizada mediante Scripts de PowerShell (Recomendada)

#### 1. Ejecución de toda la suite de pruebas CTest:
Abre PowerShell en la raíz del proyecto (`c:\Users\herna\c++ projects\Arquitectura\Computador_Rafael_Mejorado\Computador_Rafael_Mejorado`) y ejecuta:
```powershell
.\run_tests.ps1
```
*Comportamiento del script:*
- El script detecta automáticamente WSL 2 Ubuntu y corre la suite de pruebas mediante CTest en Linux para garantizar ejecución 100% libre del bloqueo SAC de Windows.
- Si deseas forzar la ejecución en WSL específicamente:
  ```powershell
  .\run_tests.ps1 -Wsl
  ```

#### 2. Ejecución del simulador principal:
```powershell
.\run_sim.ps1
```
*Comportamiento del script:*
- Compila `simulacion_bc8` y lo ejecuta mostrando en pantalla la inicialización del hardware, estado de registros y acceso a memoria.

---

### Opción B: Ejecución Manual en WSL 2 Ubuntu (Bash)

**Esta es la opción recomendada para ejecutar `bc8`.** En VS Code abre
Terminal → New Terminal y selecciona el perfil **Ubuntu (WSL)**. También
puedes abrir PowerShell y escribir `wsl.exe`; cuando aparezca un prompt Linux
(por ejemplo, `usuario@equipo:~$`), ya estás en Bash de WSL.
La auditoría [`AUDIT_04_TERMINAL_USAGE.md`](../audits/AUDIT_04_TERMINAL_USAGE.md)
incluye ejemplos completos de cada comando en PowerShell y Bash, además de
las diferencias de rutas y solución de “comando no reconocido”.

No escribas simplemente `bc8`: el ejecutable no se instala globalmente ni se
agrega al `PATH`. El target de compilación de CMake y el archivo ejecutable
generado se llaman `bc8`. Desde la raíz del proyecto se ejecuta con
`./build-linux/bc8`, o desde `build-linux` con `./bc8`.

```bash
# 1. Navegar a la carpeta del proyecto en WSL
cd "/mnt/c/Users/herna/c++ projects/Arquitectura/Computador_Rafael_Mejorado/Computador_Rafael_Mejorado"
pwd

# 2. Crear el directorio de build si todavía no existe
mkdir -p build-linux
cd build-linux

# 3. Configurar el proyecto con CMake (utiliza C++17 y libsystemc de Ubuntu)
cmake ..

# 4. Compilar todos los objetivos (simulador y pruebas)
make -j$(nproc)

# 5. Ejecutar la suite de pruebas completa
ctest --output-on-failure

# 6. (Opcional) Ejecutar una prueba individual
./tests/prueba_sumador_8bits
./tests/prueba_alu
./tests/prueba_banco_registros
./tests/prueba_memorias

# 7. (Opcional) Ejecutar el simulador
./simulacion_bc8

# 8. (Opcional) Consultar la CLI
./bc8 --help
./bc8 --version

# 9. (Opcional) Compresión/descompresión real en la CPU
#    Sin --output, compress añade .bc8 y decompress lo quita.
./bc8 compress --input ../entrada.bin --trace compress.vcd
./bc8 validate ../entrada.bin.bc8
./bc8 decompress --input ../entrada.bin.bc8 \
  --output ../reconstruido.bin --trace decompress.vcd
cmp ../entrada.bin ../reconstruido.bin

# Para transformar y retirar la entrada solo después del éxito:
# ./bc8 compress --input ../entrada.bin --replace
# ./bc8 decompress --input ../entrada.bin.bc8 --replace
```

La salida existente se rechaza por defecto; `--replace` autoriza reemplazar el
destino. El archivo de entrada se elimina únicamente después de validar y
publicar satisfactoriamente el resultado. La entrada y la salida equivalentes
se rechazan. Los directorios de salida deben existir y los nombres con espacios
deben citarse según el shell.

`bc8` informa ciclos, tiempo simulado, tamaños y ratio de almacenamiento; las
trazas VCD muestran señales del pipeline, ALU, memorias y ByteStreamIO.
`bc8 validate` valida el contenedor en el anfitrión; para descompresión
ejecutada por la CPU se debe usar `bc8 decompress`.

Si prefieres quedarte en la raíz del proyecto en vez de entrar en
`build-linux`, usa el prefijo completo, por ejemplo:
`./build-linux/bc8 --help`. En PowerShell el prefijo `./` y el binario ELF de
Linux no se ejecutan directamente; entra primero en WSL. El binario Windows
`build\bc8.exe` compiló, pero en este equipo su ejecución fue bloqueada por
Smart App Control (SAC).

---

### Opción C: Compilación Manual en Windows (MSYS2 MinGW-w64)

Si se desea validar la compilación nativa en Windows con GCC 16 / MinGW-w64:

```powershell
# En PowerShell:
$env:PATH = "C:\msys64\mingw64\bin;C:\msys64\usr\bin;" + $env:PATH

# Crear directorio de build para Windows
if (!(Test-Path build)) { New-Item -ItemType Directory -Path build }
cd build

# Configurar con Ninja y g++ de MinGW
cmake -G "Ninja" -DCMAKE_CXX_COMPILER="C:/msys64/mingw64/bin/g++.exe" -DCMAKE_SYSTEMC_ROOT="C:/msys64/mingw64" ..

# Compilar
ninja
```

---

## 4. Estándares C++ y Manejo del Símbolo de Versión de SystemC

- **SystemC en MinGW-w64** fue precompilado con la bandera C++20 (`sc_api_version_3_0_2_cxx202002L`).
- **SystemC en Ubuntu WSL** fue precompilado con la bandera C++17 (`sc_api_version_3_0_2_cxx201703L`).
- El archivo `CMakeLists.txt` raíz resuelve esto automáticamente inspeccionando el entorno:
  ```cmake
  if(WIN32 AND CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
      set(CMAKE_CXX_STANDARD 20)
  else()
      set(CMAKE_CXX_STANDARD 17)
  endif()
  ```
- No modificar estas versiones a menos que se recompilen las librerías base de SystemC.

---

## 5. Solución de Problemas Frecuentes

1. **Error: `undefined reference to sc_main`**:
   - Cada ejecutable que enlace con SystemC debe implementar `int sc_main(int argc, char* argv[])`, no `int main()`. SystemC provee su propia función `main()` interna que invoca a `sc_main()`.
2. **Error: `(E115) sc_signal<T> cannot have more than one driver`**:
   - Ocurre cuando dos procesos `SC_METHOD` o `SC_THREAD` asignan valor a la misma señal `sc_signal` o puerto de salida `sc_out`.
   - Solución: Garantizar un solo proceso conductor por señal, o coordinar mediante eventos `sc_event::notify(SC_ZERO_TIME)`.
3. **Error: `multiple definition of sc_dt::sc_uint_base::...` al enlazar en MinGW**:
   - Está mitigado en `cmake/FindSystemC.cmake` agregando `-Wl,--allow-multiple-definition`. No remover ese flag en Windows.
