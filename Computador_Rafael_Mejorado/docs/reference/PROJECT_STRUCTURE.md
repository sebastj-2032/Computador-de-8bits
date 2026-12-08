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
│   ├── computador.h                # Módulo superior: CPU + memorias + E/S
│   ├── comun/
│   │   ├── tipos.h                 # Tipos base, constantes y banderas
│   │   └── mapa_memoria.h          # Mapa descriptivo de la RAM de datos
│   ├── isa/
│   │   ├── isa.h                   # Repertorio, opcodes y longitudes
│   │   ├── decodificador.h         # Decodificación y validación
│   │   └── ensamblador.h           # Ensamblador de referencia
│   ├── alu/
│   │   ├── sumador_completo.h      # Sumador completo de 1 bit
│   │   ├── sumador_acarreo.h       # Sumador estructural de 8 bits
│   │   ├── sumador_8bits.h         # Suma/resta funcional
│   │   └── alu.h                   # ALU de 8 bits
│   ├── registros/
│   │   └── banco_registros.h       # GPR, AR, SP, PC y banderas
│   ├── cpu/
│   │   ├── estados.h               # Estados de ejecución y búsqueda
│   │   └── cpu.h                   # CPU, pipeline F/D-EX y control
│   ├── memoria/
│   │   ├── memoria_instrucciones.h # Memoria de instrucciones de 1 KiB
│   │   └── memoria_datos.h         # RAM de datos de 1 KiB
│   └── perifericos/
│       └── flujo_bytes.h           # Periférico aislado FIFO RX/TX
├── software/
│   ├── firmware/
│   │   ├── compresor.h             # Imagen ISA compresora
│   │   └── descompresor.h          # Imagen ISA descompresora
│   └── anfitrion/
│       └── contenedor_bc8.h        # Validador estructural del formato
├── tools/
│   ├── ejecutor_bc8.cpp            # CLI y entorno anfitrión de simulación
│   └── cli_archivos.h              # Parsing y publicación segura de archivos
├── sim/
│   └── simulacion.cpp              # Demo de hardware (sc_main)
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

- `simulacion_bc8`: demo de SystemC definida en `sim/simulacion.cpp`.
- `bc8`: CLI de compresión/descompresión por CPU, validación, trazas y
  métricas.
- `bc8 validate`: validación estructural sin ejecutar la CPU (sustituye al
  antiguo `bc8_validate`).
- Pruebas unitarias e integración: targets registrados en CTest.

Para distinguir capacidades implementadas de las ausentes, consulta
[`../status/IMPLEMENTATION_STATUS.md`](../status/IMPLEMENTATION_STATUS.md).
