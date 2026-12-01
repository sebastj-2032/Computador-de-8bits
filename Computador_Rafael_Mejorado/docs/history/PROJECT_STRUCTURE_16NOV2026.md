# Estructura histórica del proyecto (16 de noviembre de 2026)

> **Documento histórico**: este inventario describe la estructura del 16 de
> noviembre de 2026 y no refleja las carpetas de documentación reorganizadas
> después. La estructura vigente está en
> [`PROJECT_STRUCTURE.md`](../reference/PROJECT_STRUCTURE.md).

---

## 1. Árbol de Directorios y Archivos

```
Computador Inicial/
├── .gitignore                          # Patrones de exclusión para Git (build, temporales, vcd)
├── CMakeLists.txt                      # Script raíz de CMake (configuración C++, SystemC, targets)
├── HANDOFF_REPORT.md                   # Informe maestro exhaustivo de transferencia técnica
├── PROJECT_STRUCTURE.md                # Este documento: desglose de la estructura física
├── IMPLEMENTATION_STATUS.md            # Matriz de estado de implementación de componentes y fases
├── BUILD_AND_TEST_GUIDE.md             # Guía paso a paso para compilar y ejecutar pruebas
├── OPENCODE_START_HERE.md              # Guía rápida de incorporación para el agente OpenCode
├── README.md                           # Visión general y descripción del computador
├── run_sim.ps1                         # Script automatizado PowerShell para compilar y correr simulación
├── run_tests.ps1                       # Script automatizado PowerShell para compilar y correr suite CTest
│
├── cmake/
│   └── FindSystemC.cmake               # Módulo de detección de SystemC para CMake (MSYS2 y Linux)
│
├── docs/
│   ├── ARCHITECTURE.md                 # Especificación arquitectónica de referencia
│   ├── BC8_FORMAT.md                   # Especificación del formato de compresión .bc8
│   ├── DECISIONS.md                    # Registro de Decisiones de Arquitectura (ADR)
│   ├── ISA.md                          # Definición del Instruction Set Architecture (opcodes y formatos)
│   ├── ISA_PHASE5_VARIABLE.md          # Especificación normativa ISA v2.0 de 1/2/3 bytes
│   ├── CPU_PHASE6.md                   # Diseño serial multiciclo inicial (referencia histórica)
│   ├── CPU_PHASE7_PIPELINE.md          # Etapas, sincronización y riesgos del pipeline
│   ├── BYTESTREAMIO_PHASE8.md          # Mapa de puertos y contrato del periférico
│   ├── FINAL_VALIDATION.md             # Resultados de Fase 10, métricas y demo reproducible
│   └── ISA_FIXED_16BIT_SUPERSEDED.md   # Formato histórico de ADR-005, supersedido por ADR-013
│
├── hardware/
│   ├── common/
│   │   └── types.h                     # Definiciones de tipos fundamentales (data_t, addr_t, etc.)
│   ├── cpu/
│   │   ├── full_adder.h                # Sumador completo de 1 bit (SC_MODULE)
│   │   ├── ripple_carry_adder8.h       # Sumador con acarreo propagado de 8 bits
│   │   ├── adder8.h                    # Sumador/restador de 8 bits con detección de overflow
│   │   ├── alu8.h                      # ALU de 8 bits (ADD, SUB, INC, DEC, AND, OR, XOR, NOT, CMP)
│   │   ├── register_bank.h             # Banco de registros (R0-R3, AR0-AR1, SP, PC, Flags)
│   │   ├── decoder.h                   # Decodificador puro ISA v2.1 (1/2/3 bytes)
│   │   ├── assembler.h                 # Ensamblador de referencia ISA v2.1 con etiquetas
│   │   └── cpu.h                       # CPU con pipeline F/D–EX y FSM multiciclo en Execute
│   ├── peripherals/
│   │   └── byte_stream_io.h            # FIFO RX/TX y estados de E/S aislada
│   └── memory/
│       ├── instruction_memory.h        # Memoria ROM/RAM de instrucciones Harvard (1 KiB)
│       └── data_memory.h               # Memoria RAM de datos Harvard (1 KiB) con mapa de 5 regiones
│
├── sim/
│   ├── minimal_smoke_module.h          # Módulo SystemC mínimo para smoke-testing del runtime
│   └── sim_main.cpp                    # Demo SystemC que ejecuta un programa en la CPU
│
├── software/
│   ├── firmware/
│   │   ├── compress_program.h          # Generador de imagen ISA de compresión RLE/.bc8
│   │   └── decompress_program.h        # Generador de imagen ISA de descompresión .bc8
│   └── host/
│       └── bc8_container.h             # Validador estructural de contenedores
│
├── tools/
│   ├── bc8_run.cpp                     # Runner de archivos, CPU/SystemC, métricas y VCD
│   └── bc8_validate.cpp                # Validador CLI del formato
│
└── tests/
    ├── CMakeLists.txt                  # Configuración de pruebas para CTest / CMake
    ├── integration/
    │   └── test_systemc_env.cpp        # Prueba de integración con el runtime y scheduler de SystemC
    └── unit/
        ├── test_sanity.cpp             # Prueba básica de sanidad C++
        ├── test_full_adder.cpp         # Prueba unitaria exhaustiva para full_adder (8 vectores)
        ├── test_ripple_carry_adder8.cpp# Prueba unitaria para ripple_carry_adder8 (vectores dirigidos)
        ├── test_adder8.cpp             # Prueba exhaustiva de adder8 (262,144 vectores suma/resta)
        ├── test_alu8.cpp               # ALU: 395,776 vectores y 32 casos SystemC (9 operaciones, Z/C/N)
        ├── test_register_bank.cpp      # Prueba unitaria del banco de registros (R, AR, SP, PC, flags)
        ├── test_memories.cpp           # Prueba unitaria de memorias de datos e instrucciones
        ├── test_decoder.cpp            # Decodificador + ensamblador ISA 1/2/3 (60.618 comprobaciones)
        ├── test_cpu.cpp                # Programas de prueba SystemC para la CPU
        ├── test_cpu_inc_ar.cpp         # Recorrido de RAM y wrap del AR mediante INC ARx
        ├── test_bc8_format.cpp         # Validación estructural y límites de BC8 v1.0
        ├── test_compressor_firmware.cpp# Compresión real en CPU y validación de casos límite
        ├── test_decompressor_firmware.cpp # Descompresión real en CPU y entradas malformadas
        ├── test_cpu_pipeline.cpp       # Comparación segmentada/serial y hazards
        ├── test_byte_stream_io.cpp     # FIFO, polling, EOF, errores y backpressure
        └── test_byte_stream_cpu.cpp    # Integración de IN/OUT con la CPU
```

---

## 2. Responsabilidad y Contenido de Cada Archivo

### Archivos Raíz y Scripts de Automatización
- `CMakeLists.txt`: Configura CMake 3.20+, localiza SystemC, define `bytecompress8_sim`, `bc8_run` y `bc8_validate`, y habilita CTest.
- `run_sim.ps1`: Script PowerShell para compilar y ejecutar la simulación `bytecompress8_sim`. Detecta automáticamente si está corriendo bajo Windows nativo o si requiere derivar la ejecución a WSL 2 Ubuntu para eludir las restricciones de Smart App Control (SAC) de Windows 11.
- `run_tests.ps1`: Script PowerShell que compila y ejecuta toda la suite de pruebas mediante CTest (`ctest --output-on-failure`). Soporta el flag `-Linux` para ejecución forzada en WSL 2.
- `README.md`: Documento introductorio general con resumen del objetivo de ByteCompress-8 y componentes del sistema.

### Documentación Teórica y Arquitectónica (`docs/`)
- `docs/ARCHITECTURE.md`: Describe los parámetros globales: 8 bits de datos, 10 bits de direccionamiento, 1 KiB memoria de instrucciones, 1 KiB memoria de datos, arquitectura Harvard, entrada/salida aislada, un solo procesador.
- `docs/BC8_FORMAT.md`: Detalla la cabecera `.bc8`, el algoritmo variante RLE, longitud de chunks y metadatos.
- `docs/DECISIONS.md`: Decisiones arquitectónicas registradas (ADRs), incluyendo anchos de bus, selección de C++, política mononúcleo y resolución de problemas de simulación.
- `docs/ISA.md`: Catálogo de instrucciones de la máquina (Load, Store, Aritmética, Saltos, I/O).
- `docs/ISA.md` y `docs/ISA_PHASE5_VARIABLE.md`: Fuente normativa de ISA v2.0 de 1/2/3 bytes, aprobada por ADR-013. Incluye mapas de opcodes, semántica, pila, errores, vectores y análisis de trade-offs.
- `docs/CPU_PHASE6.md`: Diseño serial multiciclo original de la Fase 6, conservado como referencia histórica.
- `docs/CPU_PHASE7_PIPELINE.md`: Etapas F/D–EX, interlock, flush de control, riesgos y resultados comparativos.
- `docs/BYTESTREAMIO_PHASE8.md`: Interfaz de ByteStreamIO, mapa de puertos, EOF y coordinación con el anfitrión.
- `docs/FINAL_VALIDATION.md`: Procedimiento de round-trip, métricas medidas, resultados de CTest, trazas VCD y limitaciones.
- `docs/ISA_FIXED_16BIT_SUPERSEDED.md`: Archivo histórico de la codificación de 16 bits fijos aprobada originalmente por ADR-005 y supersedida por ADR-013.

### Módulos de Hardware (`hardware/`)
- `hardware/common/types.h`:
  - Espacio de nombres: `bc8`
  - Tipos base: `data_t` (`sc_uint<8>`), `addr_t` (`sc_uint<10>`), `reg_idx_t` (`sc_uint<2>`), `areg_idx_t` (`sc_uint<1>`), `opcode_t` (`sc_uint<8>`), `flags_t` (`sc_uint<4>`), `alu_op_t` (`sc_uint<4>`).
  - Enum `AluOp` con los códigos de operación de la ALU (`ALU_ADD` a `ALU_CMP`).
  - Constantes de límites y tamaños: `DATA_WIDTH = 8`, `ADDR_WIDTH = 10`, `MEM_SIZE_BYTES = 1024`.
  - Constantes del mapa de memoria de datos: `INPUT_BUFFER_START = 0x000`, `INPUT_BUFFER_SIZE = 129`, `OUTPUT_BUFFER_START = 0x081`, `OUTPUT_BUFFER_SIZE = 129`, `METADATA_START = 0x102`, `METADATA_SIZE = 126`, `STACK_START = 0x180`, `STACK_SIZE = 128`, `STACK_INIT_SP = 0x200` (pila vacía), `FREE_SPACE_START = 0x200`, `FREE_SPACE_SIZE = 512`.
- `hardware/cpu/full_adder.h`:
  - `SC_MODULE(full_adder)`
  - Entradas: `sc_in<bool> a`, `b`, `cin`
  - Salidas: `sc_out<bool> sum`, `cout`
  - Proceso: `SC_METHOD(compute)`, sensible a `a, b, cin`. Implementación a nivel de compuertas lógicas booleanas.
- `hardware/cpu/ripple_carry_adder8.h`:
  - `SC_MODULE(ripple_carry_adder8)`
  - Entradas: `sc_in<sc_uint<8>> a`, `b`, `sc_in<bool> cin`
  - Salidas: `sc_out<sc_uint<8>> sum`, `sc_out<bool> cout`
  - Instancia 8 submódulos `full_adder` encadenados mediante señales booleanas internas `c[7]`.
- `hardware/cpu/adder8.h`:
  - `SC_MODULE(adder8)`
  - Entradas: `sc_in<sc_uint<8>> a`, `b`, `sc_in<bool> sub`
  - Salidas: `sc_out<sc_uint<8>> result`, `sc_out<bool> cout`, `sc_out<bool> overflow`
  - Realiza complemento a 2 sobre el operando `b` cuando `sub == true` (`b_eff = b ^ 0xFF`, `cin_eff = sub`).
  - Calcula flags de acarreo y desbordamiento con signo `overflow = (a7 & b7 & ~r7) | (~a7 & ~b7 & r7)`.
- `hardware/cpu/alu8.h`:
  - `SC_MODULE(Alu8)`
  - Entradas: `sc_in<data_t> operand_a`, `operand_b`, `sc_in<alu_op_t> alu_op`.
  - Salidas: `sc_out<data_t> result`, `sc_out<bool> flag_z`, `flag_c`, `flag_n`.
  - Operaciones: `ADD`, `SUB`, `INC`, `DEC`, `AND`, `OR`, `XOR`, `NOT`, `CMP`.
  - Reutiliza `Adder8::evaluate_logic` para ADD, SUB, INC, DEC y CMP.
  - Convención de `C`: acarreo sin signo en ADD/INC; préstamo sin signo en SUB/DEC/CMP; `C=0` en operaciones lógicas.
  - `Z=1` si el resultado es `0x00`; `N` es el bit 7 del resultado.
  - Un único `SC_METHOD(compute)`, combinacional, que asigna todas las salidas en cada ejecución.
- `hardware/cpu/register_bank.h`:
  - `SC_MODULE(register_bank)`
  - Registros de datos: `R0`, `R1`, `R2`, `R3` (8 bits).
  - Registros de dirección: `AR0`, `AR1` (10 bits).
  - Puntero de pila: `SP` (10 bits, valor inicial `0x200`, pila vacía).
  - Contador de programa: `PC` (10 bits, valor inicial `0x000`).
  - Flags: `Z` (Zero), `C` (Carry), `N` (Negative), `V` (Overflow).
  - Puertos de lectura asíncronos y puertos de escritura síncronos en flanco de subida de reloj (`clk.pos()`), reset asíncrono activo en alto (`rst`).
  - Mecanismo libre de colisiones SystemC E115 mediante `reg_updated_event.notify(SC_ZERO_TIME)`.
- `hardware/cpu/decoder.h`:
  - `namespace bc8::isa`; decodificador puro (sin puertos SystemC) dependiente solo de `types.h`.
  - `instruction_length(b0)` deriva 1/2/3 bytes de `b0[7:6]`; `decode(bytes, available, pc)` extrae opcode, registros, `addr10`, inmediatos, puertos y `wb`.
  - Valida canonicidad, destinos/retornos `<= 0x3FE`, fin de memoria y truncamiento mediante `DecodeError`.
  - Decodificador de referencia de la ISA normativa 1/2/3 bytes; no implementa la CPU.
- `hardware/cpu/assembler.h`:
  - `class bc8::isa::Assembler`: emite imágenes de 1/2/3 bytes, resuelve etiquetas con fixups y valida límites, destinos e inicios reales de instrucción.
  - Herramienta de referencia para pruebas de ida y vuelta; no forma parte del hardware sintetizable.
- `hardware/cpu/cpu.h`:
  - `SC_MODULE(bc8::Cpu)`: una instancia de `RegisterBank` y una de `Alu8`; interfaces Harvard externas para memorias y bus aislado para `IN`/`OUT`.
  - Pipeline F/D–EX con paquete interetapa de una instrucción y FSM multiciclo de Execute para memoria, pila, subrutinas, E/S, errores y HALT.
  - Etapas, interlocks y flushes detallados en `docs/CPU_PHASE7_PIPELINE.md`.
- `hardware/peripherals/byte_stream_io.h`:
  - Periférico de E/S aislada con FIFO RX/TX independientes de 16 bytes.
  - Puertos RX_DATA, TX_DATA y STATUS; transferencias no bloqueantes, estado EOF y errores sticky.
  - API de anfitrión para encolar RX, marcar EOF, recoger TX y reportar errores; no realiza operaciones de archivo.
- `hardware/memory/instruction_memory.h`:
  - `SC_MODULE(instruction_memory)`
  - Capacidad: 1024 bytes (1 KiB).
  - Puertos: `sc_in<sc_uint<10>> addr`, `sc_out<sc_uint<8>> data_out`.
  - Proceso de lectura sensible a `addr` y `mem_update_event`.
  - Métodos auxiliares de carga externa: `load_byte(addr, val)`, `load_program(vector<uint8_t>)`, `clear()`.
  - Memoria direccionable por byte, 1 KiB. Para la ISA vigente, el rango ejecutable es `0x000–0x3FE` y `0x3FF` es centinela; el cargador que imponga esa política está pendiente.
- `hardware/memory/data_memory.h`:
  - `SC_MODULE(data_memory)`
  - Capacidad: 1024 bytes (1 KiB) RAM.
  - Puertos: `sc_in<bool> clk`, `sc_in<bool> rst`, `sc_in<bool> mem_read`, `sc_in<bool> mem_write`, `sc_in<sc_uint<10>> addr`, `sc_in<sc_uint<8>> data_in`, `sc_out<sc_uint<8>> data_out`.
  - Escritura síncrona en flanco de subida; lectura asíncrona controlada por `mem_read` y sincronizada con `mem_update_event.notify(SC_ZERO_TIME)`.
  - Métodos de inspección y prueba: `peek(addr)`, `poke(addr, val)`, `clear()`.

### Simulación y Pruebas (`sim/`, `tests/`)
- `sim/sim_main.cpp`: Ejecutable de demostración que carga una imagen ensamblada en InstructionMemory y verifica que la CPU ejecute LDI/ADD/HALT con el resultado esperado.
- `sim/minimal_smoke_module.h`: Módulo con proceso thread básico para verificar el scheduler SystemC.
- `tests/unit/test_sanity.cpp`: Verifica aserciones básicas C++.
- `tests/integration/test_systemc_env.cpp`: Verifica el entorno SystemC, señales y avance de tiempo simulado.
- `tests/unit/test_full_adder.cpp`: Comprobación exhaustiva de los 8 vectores de verdad del sumador de 1 bit.
- `tests/unit/test_ripple_carry_adder8.cpp`: Vectores de prueba dirigidos para propagación de acarreo.
- `tests/unit/test_adder8.cpp`: Verificación masiva de 262,144 vectores de prueba (todas las combinaciones de 8 bits para suma y resta).
- `tests/unit/test_alu8.cpp`: Verificación de las 9 operaciones de la ALU con 395,776 vectores contra un modelo independiente y 32 casos SystemC; incluye acarreo, préstamo, cero, extremos, bit 7 y comparaciones sin signo.
- `tests/unit/test_register_bank.cpp`: Comprobación exhaustiva de lecturas y escrituras en R0-R3, AR0-AR1, SP, PC y flags.
- `tests/unit/test_memories.cpp`: Comprobación de lectura/escritura, retención de datos, aislamiento de regiones de memoria y carga de programas.
- `tests/unit/test_decoder.cpp`: Decodificación de todo el repertorio 1/2/3, límites de 10 bits, códigos inválidos, truncamiento, destinos de control, barridos exhaustivos (23/11.386/8.192 palabras válidas), extracción exhaustiva de campos e ida y vuelta ensamblador/decodificador. 60.618 comprobaciones, 0 fallos en la última ejecución verificada.
- `tests/unit/test_cpu.cpp`: Ejecuta programas ensamblados contra Cpu, RegisterBank, Alu8 y las dos memorias. Cubre PC, ALU, LOAD/STORE directo e indirecto, pila, CALL/RET, E/S, HALT y errores.
- `tests/unit/test_cpu_pipeline.cpp`: Compara la CPU segmentada con el modo serial de referencia y verifica estado arquitectónico y reducción de ciclos.
- `tests/unit/test_byte_stream_io.cpp` y `tests/unit/test_byte_stream_cpu.cpp`: Verifican colas, estados, EOF, errores, backpressure e integración CPU-periférico.