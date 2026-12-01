# Estructura actual del proyecto

El punto de entrada para usuarios es [README.md](../../README.md). El catálogo
de documentos está en [`../README.md`](../README.md); los artefactos `build*`
son directorios generados y no forman parte de la documentación fuente.

```text
ByteCompress-8/
├── CMakeLists.txt                  # Configura C++, SystemC, binarios y CTest
├── README.md                       # Descripción y primeros comandos
├── run_sim.ps1                     # Ejecuta la demo SystemC
├── run_tests.ps1                   # Ejecuta CTest, con opción WSL
├── cmake/
│   └── FindSystemC.cmake           # Descubrimiento de SystemC
├── hardware/
│   ├── common/types.h              # Tipos, constantes y mapa de memoria
│   ├── cpu/
│   │   ├── full_adder.h            # Sumador completo de 1 bit
│   │   ├── ripple_carry_adder8.h   # Sumador estructural de 8 bits
│   │   ├── adder8.h                # Suma/resta funcional
│   │   ├── alu8.h                  # ALU de 8 bits
│   │   ├── register_bank.h         # GPR, AR, SP, PC y banderas
│   │   ├── decoder.h               # Decodificador ISA v2.1
│   │   ├── assembler.h             # Ensamblador de referencia
│   │   └── cpu.h                   # CPU, F/D–EX y unidad de control
│   ├── memory/
│   │   ├── instruction_memory.h    # Memoria de instrucciones de 1 KiB
│   │   └── data_memory.h           # RAM de datos de 1 KiB
│   └── peripherals/
│       └── byte_stream_io.h        # Periférico aislado FIFO RX/TX
├── software/
│   ├── firmware/
│   │   ├── compress_program.h      # Imagen ISA compresora
│   │   └── decompress_program.h    # Imagen ISA descompresora
│   └── host/
│       └── bc8_container.h         # Validador estructural del formato
├── tools/
│   ├── bc8_run.cpp                 # CLI y entorno anfitrión de simulación
│   ├── bc8_cli_files.h             # Parsing y publicación segura de archivos
│   └── bc8_validate.cpp            # Herramienta independiente de validación
├── sim/
│   ├── sim_main.cpp                # Demo de hardware (sc_main)
│   └── minimal_smoke_module.h      # Smoke test de SystemC
├── tests/
│   ├── CMakeLists.txt              # Registro de 18 pruebas CTest
│   ├── unit/                       # Componentes, CPU, ISA y firmware
│   └── integration/                # SystemC y seguridad de archivos CLI
└── docs/
    ├── README.md                   # Índice de documentación
    ├── ARCHITECTURE.md             # Diseño general
    ├── ISA.md                      # ISA vigente
    ├── ISA_PHASE5_VARIABLE.md      # Codificación normativa completa
    ├── DECISIONS.md                # Registro de decisiones
    ├── BC8_FORMAT.md               # Contenedor BC8 v1.0
    ├── CPU_PHASE7_PIPELINE.md      # Pipeline vigente
    ├── BYTESTREAMIO_PHASE8.md      # Periférico
    ├── audits/                     # Informes de auditoría
    ├── guides/                     # Compilación, ejecución y validación
    ├── status/                     # Estado actual
    ├── reference/                  # Inventarios vigentes
    ├── development/                # Incorporación y flujo de trabajo
    └── history/                    # Informes de fases y estados anteriores
```

## Entradas ejecutables

- `bytecompress8_sim`: demo de SystemC definida en `sim/sim_main.cpp`.
- `bc8` (`bc8_run` como target CMake): CLI de compresión/descompresión por CPU,
  validación, trazas y métricas.
- `bc8_validate`: validador independiente de desarrollo.
- Pruebas unitarias e integración: targets registrados en CTest.

Para distinguir capacidades implementadas de las ausentes, consulta
[`../status/IMPLEMENTATION_STATUS.md`](../status/IMPLEMENTATION_STATUS.md).
