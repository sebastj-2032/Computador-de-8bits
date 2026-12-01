# ByteCompress-8

ByteCompress-8 es un computador virtual de 8 bits modelado a nivel de ciclo en **SystemC** y C++, diseñado específicamente para la compresión y descompresión de archivos en formato binario **`.bc8`**.

La CPU con pipeline de dos etapas, la ISA de longitud variable, el periférico `ByteStreamIO` y los firmware de compresión/descompresión están implementados. La CLI `bc8` (target CMake `bc8_run`) carga y ejecuta esos programas en la CPU SystemC; el anfitrión gestiona archivos y transporte. El índice de documentación está en [docs/README.md](./docs/README.md); el estado verificado está en [IMPLEMENTATION_STATUS.md](./docs/status/IMPLEMENTATION_STATUS.md) y los resultados detallados en [FINAL_VALIDATION.md](./docs/guides/FINAL_VALIDATION.md).

---

## Estructura del Proyecto

```
.
├── CMakeLists.txt             # Configuracion principal de compilacion
├── cmake/
│   └── FindSystemC.cmake      # Modulo local de localizacion robusta de SystemC
├── docs/                      # Documentacion, auditorias y referencias
│   ├── README.md              # Índice y clasificación por vigencia
│   ├── audits/                # AUDIT_01 a AUDIT_04
│   ├── guides/                # Compilación, pruebas y validación final
│   ├── status/                # Estado actual verificado
│   ├── reference/             # Estructura actual del proyecto
│   ├── development/           # Incorporación y flujo de trabajo
│   └── history/               # Informes de fases y estados anteriores
├── hardware/                  # Componentes y modelos de hardware en SystemC
│   ├── common/                # Tipos de datos (8 bits), buses (10 bits), constantes
│   │   └── types.h
│   ├── cpu/                   # CPU y unidades funcionales (ALU, registros)
│   ├── memory/                # Memorias Harvard (1 KiB Instr / 1 KiB Datos)
│   └── peripherals/           # Periferico ByteStreamIO y E/S aislada
├── sim/                       # Punto de entrada y arnes de simulacion
│   ├── minimal_smoke_module.h # Modulo de prueba de infraestructura SystemC
│   └── sim_main.cpp           # sc_main y generacion de reloj/reset
├── software/                  # Programas a ser ejecutados por la CPU
│   ├── firmware/              # Generadores de imágenes ISA compresora y descompresora
│   └── host/                  # Validador estructural BC8 para verificación
├── tests/                     # Suite de pruebas automatizadas (CTest)
│   ├── CMakeLists.txt
│   ├── unit/                  # Pruebas unitarias de tipos y constantes
│   └── integration/           # Pruebas de integracion del kernel SystemC
├── tools/                     # CLI bc8: archivos, validación, métricas y VCD
├── run_sim.ps1                # Script rapido para ejecutar la simulacion
└── run_tests.ps1              # Script rapido para ejecutar las pruebas CTest
```

---

## Requisitos y Entorno

- **Compilador C++**: GCC 15/16 o Clang con soporte para C++20 / C++17.
- **SystemC**: Versión 3.0.2 instalada en el sistema (MSYS2 MinGW-w64 o Linux/WSL).
- **Sistema de compilación**: CMake (>= 3.20) y Ninja / GNU Make.

---

## Compilación y Ejecución

### 1. Pruebas Automatizadas
Para ejecutar la suite completa de pruebas unitarias y de integración:
```powershell
.\run_tests.ps1
```

O manualmente con CMake y CTest:
```bash
cmake -B build
cmake --build build
ctest --test-dir build --output-on-failure
```

### 2. Ejecución de la Simulación
Para lanzar la simulación principal:
```powershell
.\run_sim.ps1
```

### 3. Demostración de compresión y round-trip en la CPU
**Usa una terminal Ubuntu/WSL** (en VS Code, Terminal → New Terminal y elige
Ubuntu; o desde PowerShell escribe `wsl.exe` para entrar). En esa terminal,
ve a la carpeta del proyecto y compila:
```bash
cd "/mnt/c/Users/herna/c++ projects/Arquitectura/Computador Inicial"
cmake -S . -B build-linux
cmake --build build-linux --target bc8_run
```

El ejecutable está dentro del directorio de compilación; no se instala como
comando global. Desde la raíz del proyecto se invoca como `./build-linux/bc8`
(no como `bc8` ni como `bc8_run`):
```bash
./build-linux/bc8 --help
./build-linux/bc8 compress --input "entrada con espacios.bin" \
  --trace build-linux/compress.vcd
./build-linux/bc8 validate "entrada con espacios.bin.bc8"
./build-linux/bc8 decompress --input "entrada con espacios.bin.bc8" \
  --output reconstruido.bin --trace build-linux/decompress.vcd
cmp "entrada con espacios.bin" reconstruido.bin
```
El target CMake se llama `bc8_run`, pero el archivo generado se llama `bc8`.
No ejecutes estos comandos Linux en PowerShell; el ejecutable Windows
`build\bc8.exe` puede ser bloqueado por Smart App Control.

Sin `--output`, la compresión crea `entrada con espacios.bin.bc8` y la
descompresión quita el sufijo `.bc8` para deducir el destino. Como el archivo
original aún existe después de una compresión normal, la descompresión normal
debe especificar otro nombre con `--output`, o se debe usar `--replace`.
Los destinos existentes se rechazan;
`--replace` autoriza reemplazar el destino y retirar el archivo de entrada
solo después de que la CPU complete la operación y el resultado se publique.
La entrada y salida equivalentes siempre se rechazan. El runner informa los
ciclos, el tiempo simulado, los tamaños y, al comprimir, la relación
almacenado/original. Las trazas VCD registran reloj, PC, etapas, señales de
registros/ALU, buses de memoria y ByteStreamIO.
