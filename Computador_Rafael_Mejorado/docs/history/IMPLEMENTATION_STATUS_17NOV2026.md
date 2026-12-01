# Matriz histórica de implementación (17 de noviembre de 2026)

> **Documento histórico**: conserva la matriz y las pruebas registradas el 17 de
> noviembre de 2026, antes de incorporar la CLI segura y su prueba de archivos.
> Algunas rutas y conteos reflejan el estado de ese día. Para el estado actual
> consulta [`IMPLEMENTATION_STATUS.md`](../status/IMPLEMENTATION_STATUS.md) y
> [`FINAL_VALIDATION.md`](../guides/FINAL_VALIDATION.md).

---

## 1. Resumen Ejecutivo del Estado del Proyecto

| Fase | Título | Estado | Cobertura de Pruebas | Entorno Verificado |
| :--- | :--- | :---: | :---: | :---: |
| **Fase 1** | Preparación del entorno y estructura | **COMPLETO** | 100% (2/2 suites) | MSYS2 MinGW-w64 & WSL 2 Ubuntu |
| **Fase 2** | Componentes digitales básicos | **COMPLETO** | 100% (3/3 suites, 262k vectores) | MinGW-w64 & WSL 2 Ubuntu |
| **Fase 3** | Memorias y banco de registros | **COMPLETO** | 100% (2/2 suites) | MinGW-w64 & WSL 2 Ubuntu |
| **Fase 4** | Unidad Aritmético-Lógica (ALU) | **COMPLETO** | 100% (1/1 suite, 395,776 vectores + 32 casos SystemC) | WSL 2 Ubuntu |
| **Fase 5** | ISA y decodificador | **COMPLETA** | DecoderTest: 60.618 comprobaciones, 0 fallos | WSL 2 Ubuntu |
| **Fase 6** | CPU multiciclo funcional | **COMPLETA** | CpuTest de ejecución integral | WSL 2 Ubuntu |
| **Fase 7** | Pipeline de CPU de dos etapas | **COMPLETA** | CpuPipelineTest; suite completa 17/17 | WSL 2 Ubuntu |
| **Fase 8** | ByteStreamIO e integración de E/S aislada | **COMPLETA** | ByteStreamIOTest y CPU-periférico; suite completa 17/17 | WSL 2 Ubuntu |
| **Fase 9** | Software de Compresión/Descompresión .bc8 | **COMPLETA** | CPU compresora y descompresora; round-trip byte por byte | WSL 2 Ubuntu |
| **Fase 10** | Integración, validación y demostración | **COMPLETA** | 17/17 CTest; ejecuciones reales con métricas y VCD | WSL 2 Ubuntu |

---

## 2. Detalle de Componentes Implementados y Verificados

### 2.1 Fase 1: Entorno y Tipos Base
- **`hardware/common/types.h`**:
  - `data_t` (8 bits), `addr_t` (10 bits), `reg_idx_t` (2 bits), `areg_idx_t` (1 bit), `flags_t` (4 bits).
  - Constantes de mapa de memoria de datos completas y verificadas.
- **Sistema de compilación CMake**:
  - `CMakeLists.txt` configurado para compatibilidad dual: MinGW-w64 (C++20) y Linux/WSL (C++17).
  - Módulo `cmake/FindSystemC.cmake` operativo, resolviendo `libsystemc.a` e inclusión de headers.
  - Flags de resolución de conflictos de símbolos añadidos (`-Wl,--allow-multiple-definition` en MinGW).
- **Scripts de automatización**:
  - `run_sim.ps1`: Compilación y lanzamiento del simulador.
  - `run_tests.ps1`: Automatización de CTest en Windows y en WSL 2.
- **Pruebas asociadas**:
  - `SanityTest`: Pasa al 100%.
  - `SystemCEnvIntegrationTest`: Pasa al 100%.

### 2.2 Fase 2: Componentes Digitales Básicos
- **`hardware/cpu/full_adder.h`**:
  - Sumador completo de 1 bit con compuertas lógicas (`sum = a ^ b ^ cin`, `cout = (a & b) | (cin & (a ^ b))`).
  - Verificado en `tests/unit/test_full_adder.cpp` con los 8 vectores de la tabla de verdad (100% éxito).
- **`hardware/cpu/ripple_carry_adder8.h`**:
  - Sumador de 8 bits con propagación de acarreo estructurado modularmente con 8 instancias de `full_adder`.
  - Verificado en `tests/unit/test_ripple_carry_adder8.cpp` con patrones extremos de propagación y ceros.
- **`hardware/cpu/adder8.h`**:
  - Sumador/restador binario de 8 bits con selector `sub`.
  - Mecanismo de complemento a 2 verificado.
  - Detección de `cout` y flag de desbordamiento en complemento a 2 (`overflow`).
  - Verificado en `tests/unit/test_adder8.cpp` con 262,144 vectores exhaustivos ($2^8 \times 2^8 \times 2$ modos suma/resta). 100% superado sin fallos.

### 2.3 Fase 3: Memorias y Banco de Registros
- **`hardware/cpu/register_bank.h`**:
  - 4 registros de datos de 8 bits (`R0`, `R1`, `R2`, `R3`).
  - 2 registros de direcciones de 10 bits (`AR0`, `AR1`).
  - 1 puntero de pila de 10 bits (`SP`), inicializado en `0x200` (pila vacía) según la decisión aprobada D-8 y sincronizado durante la Fase 6.
  - 1 contador de programa de 10 bits (`PC`), inicializado en `0x000`.
  - 4 flags de estado: `Z` (Zero), `C` (Carry), `N` (Negative), `V` (Overflow).
  - Dos puertos de lectura independientes para registros generales (`r_read0_data`, `r_read1_data`).
  - Puerto de lectura para registros de direcciones (`ar_read_data`).
  - Puertos dedicados de salida directa para `sp_out`, `pc_out` y `flags_out`.
  - Protección de concurrencia y prevención de error SystemC E115 mediante separación de drivers y uso de `reg_updated_event.notify(SC_ZERO_TIME)`.
  - Verificado en `tests/unit/test_register_bank.cpp` (100% de aserciones aprobadas).
- **`hardware/memory/instruction_memory.h`**:
  - Capacidad: 1024 bytes (1 KiB).
  - Direccionamiento: 10 bits (`0x000` a `0x3FF`).
  - Lectura asíncrona reactiva a `addr` y `mem_update_event`.
  - Métodos utilitarios: `load_byte`, `load_program`, `clear`.
  - Verificado en `tests/unit/test_memories.cpp`.
- **`hardware/memory/data_memory.h`**:
  - Capacidad: 1024 bytes (1 KiB) RAM.
  - Direccionamiento: 10 bits (`0x000` a `0x3FF`).
  - Escritura síncrona en flanco de reloj (`clk.pos()`), reset activo en alto.
  - Lectura asíncrona habilitada mediante `mem_read`.
  - Mapa de 5 regiones modelado: Input Buffer, Output Buffer, Metadata, Stack, Free Space.
  - Verificado en `tests/unit/test_memories.cpp` (100% de aserciones aprobadas).

### 2.4 Fase 4: Unidad Aritmético-Lógica (ALU)
- **`hardware/cpu/alu8.h`**:
  - Módulo SystemC `bc8::Alu8`, estrictamente combinacional.
  - Entradas: `operand_a` (8 bits), `operand_b` (8 bits), `alu_op` (4 bits).
  - Salidas: `result` (8 bits), `flag_z`, `flag_c`, `flag_n`.
  - Operaciones: `ADD`, `SUB`, `INC`, `DEC`, `AND`, `OR`, `XOR`, `NOT`, `CMP`.
  - Reutiliza `Adder8::evaluate_logic` para las cinco operaciones aritméticas/de comparación.
  - Convención de `C`: acarreo sin signo en `ADD`/`INC`; préstamo sin signo en `SUB`/`DEC`/`CMP` (`A < B` o `A = 0`). Las operaciones lógicas fijan `C=0`.
  - `Z=1` si el resultado es `0x00`; `N` es el bit 7 del resultado.
  - `CMP` produce el mismo resultado que `SUB`; la CPU deberá inhibir la escritura del destino.
  - Códigos `0x9` a `0xF` reservados con comportamiento NOP determinista.
  - No genera `V`; el desbordamiento con signo queda fuera del alcance de esta fase.
  - Un único `SC_METHOD(compute)` asigna todas las salidas en cada ejecución (sin latches ni E115).
- **`hardware/common/types.h`**:
  - Añadidos `alu_op_t` (`sc_uint<4>`) y el enum `AluOp` con los nueve códigos de operación.
- **`tests/unit/test_alu8.cpp`**:
  - Modelo de referencia independiente para aritmética y lógica.
  - 395,776 vectores puros: ADD/SUB/CMP/AND/OR/XOR (65,536 cada uno), INC/DEC/NOT (256 cada uno) y códigos reservados (1,792).
  - 32 casos dirigidos a través de los puertos SystemC reales.
  - Casos de acarreo, préstamo, cero, máximo/mínimo, bit 7 activo, patrones lógicos y comparaciones igual/mayor/menor sin signo.
- **`tests/CMakeLists.txt`**:
  - Registrada la prueba `Alu8Test`.

### 2.5 Fase 5: ISA de 1/2/3 bytes y decodificador — APROBADA
- **`docs/ISA_PHASE5_VARIABLE.md`**:
  - Especificación formal completa y aprobada de la ISA de instrucciones de 1, 2 y 3 bytes.
  - Codificación `LL=b0[7:6]`, `OPCODE=b0[5:2]`, payload big-endian; tablas de opcodes, semántica, modos, pila, errores, fin de memoria `0x3FE`/`0x3FF` y comparación con la ISA de 16 bits.
  - Estado: ISA base normativa v2.0 con extensión aditiva v2.1 `INC ARx` (ADR-014). ADR-013 enmienda ADR-005; la decisión histórica de 16 bits fijos está archivada en `docs/ISA_FIXED_16BIT_SUPERSEDED.md`.
- **`hardware/cpu/decoder.h`**:
  - Decodificador puro `bc8::isa::decode(bytes, available, pc)` con `Op`, `AluOp8`, `DecodeError` y `DecodedInstruction`.
  - Longitudes 1/2/3, extracción de `Rd`, `Rs`, `ARx`, `addr10`, `imm8`, `port8`, `alu_op` y `wb`.
  - Validación de códigos reservados, canonicidad, truncamiento, fin de memoria y destinos/retornos de control; incluye la traducción explícita de los subopcodes ALU a `bc8::AluOp`.
- **`hardware/cpu/assembler.h`**:
  - Ensamblador de referencia con etiquetas, fixups de 10 bits y validación de límites e inicios reales de instrucción.
- **`tests/unit/test_decoder.cpp`**:
  - 60.618 comprobaciones, 0 fallos en la última ejecución verificada.
  - Barridos exhaustivos: 23 palabras válidas de 1 byte, 11.386 de 2 bytes, 8.192 de 3 bytes; total 19.601.
  - Extracción exhaustiva de inmediatos, puertos y direcciones de 10 bits; ida y vuelta ensamblador -> decodificador con etiquetas.
- **Alcance pendiente después de la Fase 5**: CPU/FSM y cargador ejecutable. La CPU se implementó en la Fase 6; el cargador independiente y los periféricos siguen pendientes.

### 2.6 Fase 6: CPU multiciclo — COMPLETADA
- **`hardware/cpu/cpu.h`**:
  - Un unico modulo `bc8::Cpu`, con una instancia de `RegisterBank` y una de `Alu8`; las memorias Harvard se conectan por puertos externos.
  - En la Fase 6 se integraron fetch variable (1/2/3 bytes), decodificacion y ejecucion multiciclo; la Fase 7 anadio el front-end F/D concurrente descrito en §2.7.
  - Implementa el repertorio de ISA v2.1, comprobaciones de rango, estado HALT y salidas diferenciadas para `instruction_error`, `instruction_address_error` y `stack_error`.
  - El PC se compromete al terminar cada instruccion; CALL/RET validan la pila antes de cambiar SP/PC, y los errores no avanzan PC.
- **`hardware/common/types.h`, `hardware/cpu/register_bank.h` y `tests/unit/test_register_bank.cpp`**:
  - Sincronizado el reset de SP a `0x200`, valor aprobado de pila vacia.
- **`tests/unit/test_cpu.cpp`**:
  - Pruebas SystemC de todas las familias ISA, PC por instruccion, buses Harvard, I/O, errores, limites de pila y retorno.
- **`sim/sim_main.cpp`**:
  - Demo ejecutable que carga y ejecuta en la CPU un programa real ensamblado (`LDI`, `ADD`, `HALT`).
- La segmentación F/D–EX y sus riesgos se detallan en `docs/CPU_PHASE7_PIPELINE.md`; `docs/CPU_PHASE6.md` conserva el diseño serial anterior como referencia histórica.

### 2.7 Fase 7: Pipeline de dos etapas — COMPLETADA
- `Cpu` mantiene una sola etapa Execute con la FSM multiciclo existente y añade Fetch/Decode concurrente, un PC de fetch privado y un registro interetapa de una instrucción.
- El front-end detiene la búsqueda si el búfer está ocupado. Los operandos se leen en Execute después de que la instrucción anterior compromete sus escrituras, por lo que las dependencias se resuelven en orden sin forwarding.
- Los saltos tomados, CALL y RET invalidan instrucciones prefetched y bytes parciales; no hay predicción de saltos.
- `tests/unit/test_cpu_pipeline.cpp` compara registros, registros de dirección, SP, PC, banderas y RAM con el modo serial de referencia. Para el programa medido: 38 ciclos segmentado y 62 ciclos serial.

### 2.8 Fase 8: ByteStreamIO — COMPLETADA
- `hardware/peripherals/byte_stream_io.h` implementa FIFO RX y TX independientes de 16 bytes, estado RX/TX, EOF sticky y errores limpiables por software.
- Mapa de puertos: `0x00` RX_DATA, `0x01` TX_DATA, `0x02` STATUS; es compatible con el campo inmediato `port8` de las instrucciones `IN`/`OUT`.
- La interfaz de CPU es no bloqueante. RX_DATA se presenta combinacionalmente y se consume en el flanco de confirmación; TX_DATA se encola en el flanco de subida. El programa puede consultar RX_READY/TX_READY mediante polling.
- El anfitrión alimenta RX con `host_push_rx`, marca EOF con `host_end_input` y recoge TX con `host_pop_tx`. La aceptación falla sin descartar datos cuando RX está llena; el anfitrión conserva y reintenta el byte.
- `sim/sim_main.cpp` conecta el periférico al bus de E/S. La demo conserva su programa aritmético y no constituye una aplicación de flujo/archivo.
- `tests/unit/test_byte_stream_io.cpp` prueba FIFO vacías/llenas, FIFO mayores a capacidad, backpressure, EOF y errores. `tests/unit/test_byte_stream_cpu.cpp` verifica IN, OUT, estado y datos transmitidos.
- El mapa, estado, contrato temporal y límites de la API están en `docs/BYTESTREAMIO_PHASE8.md`.

### 2.9 Fases 9–10: firmware .bc8 y demostración integral — COMPLETADAS
- `software/firmware/compress_program.h` ensambla una imagen ISA que se ejecuta en `bc8::Cpu`: crea cabecera/registro BC8, codifica RLE por bloques y elige RLE solo cuando su payload es estrictamente menor; conserva RAW como alternativa.
- `software/firmware/decompress_program.h` ensambla el decodificador ISA. La CPU valida cabecera, modos, tamaños, metadatos, tokens, límites de bloque, tamaño original, truncamientos y bytes sobrantes, y transmite los bytes reconstruidos.
- `software/host/bc8_container.h` es un validador estructural independiente para inspeccionar la salida de la CPU; no sustituye la compresión ni la descompresión.
- `tools/bc8_run.cpp` abre archivos anfitriones, transfiere los bytes con backpressure por `ByteStreamIO`, carga el firmware, recopila salida y reporta ciclos, tiempo simulado, tamaños y ratio. Puede escribir una traza VCD.
- El protocolo de entrada de compresión antepone el tamaño uint32 LE y encuadra los datos en bloques de 1–128 bytes; el anfitrión no calcula RLE ni selecciona el modo. Está especificado en `docs/BC8_FORMAT.md`.
- `tests/unit/test_compressor_firmware.cpp` y `tests/unit/test_decompressor_firmware.cpp` ejecutan firmware real en CPU/SystemC. Cubren bloques vacíos, RAW/RLE, límites y secuencias de varios bloques, errores de longitud, truncamiento y datos sobrantes.
- `docs/FINAL_VALIDATION.md` registra los comandos de demostración, las mediciones efectivamente obtenidas, los VCD producidos y las limitaciones restantes.

---

## 3. Estado de la Suite de Pruebas (CTest)

Resultados de la última ejecución en WSL 2 Ubuntu (entorno de pruebas nativo):

```
1/17 Test #1: SanityTest ........................... Passed
2/17 Test #2: SystemCEnvIntegrationTest ............ Passed
3/17 Test #3: FullAdderTest ........................ Passed
4/17 Test #4: RippleCarryAdder8Test ................ Passed
5/17 Test #5: Adder8Test ........................... Passed
6/17 Test #6: RegisterBankTest ...................... Passed
7/17 Test #7: MemoriesTest .......................... Passed
8/17 Test #8: Alu8Test .............................. Passed
9/17 Test #9: DecoderTest ........................... Passed
10/17 Test #10: CpuTest ............................. Passed
11/17 Test #11: CpuAddressRegisterIncrementTest ..... Passed
12/17 Test #12: Bc8FormatTest ........................ Passed
13/17 Test #13: CompressorFirmwareTest .............. Passed
14/17 Test #14: DecompressorFirmwareTest ............ Passed
15/17 Test #15: CpuPipelineTest ..................... Passed
16/17 Test #16: ByteStreamIOTest .................... Passed
17/17 Test #17: ByteStreamIOCpuIntegrationTest ...... Passed

100% tests passed, 0 tests failed out of 17
```

En la misma verificación se ejecutó `bytecompress8_sim`: terminó con `halted=1`, `cycles=12`, `PC=0x6`, `R0=0x3C` y `R1=0x14`.

---

## 4. Estado de fases y siguientes pasos

### Fase 4: ALU - [COMPLETADA]
- Implementada y verificada `Alu8` con ADD, SUB, INC, DEC, AND, OR, XOR, NOT y CMP.
- Convención de banderas documentada en `docs/DECISIONS.md` (ADR-011) y `docs/ISA.md` (sección 2.4).
- Limitaciones conscientes: no se implementan `V`, `ADC`, `SBC`, `SHL` ni `SHR`. No bloquean la Fase 5 si la CPU utiliza únicamente las nueve operaciones actuales.

### Fase 5: Definición formal de la ISA y decodificador — [COMPLETADA]
- **ADR-013** aprueba la ISA variable y enmienda el ADR-005 de longitud fija; la especificación normativa está en `docs/ISA.md`.
- Decodificador y ensamblador de referencia implementados y validados por `DecoderTest`.
- **No implementado en esta fase**: CPU/FSM y ejecución de programas; ambos se incorporaron en la Fase 6. El cargador ejecutable independiente sigue pendiente.
- La organización serial inicial está en `docs/CPU_PHASE6.md`; las etapas actuales y los riesgos se documentan en `docs/CPU_PHASE7_PIPELINE.md`.
- El ensamblador debe seguir siendo la autoridad para validar que los destinos de control sean inicios reales de instrucción; cualquier cargador futuro debe conservar esa validación.
- **Nota**: `ADC`, `SBC`, `SHL`, `SHR` y `V` quedan fuera de la ISA v2.0. No se añaden sin una nueva decisión.

### Fase 9 — [COMPLETADA]
- Los programas de compresión y descompresión se ensamblan con la ISA y se ejecutan en la CPU SystemC; el anfitrión solo gestiona archivos, framing/transporte, validación estructural y persistencia de salida.
- La selección RAW/RLE es estricta por bloque. Un round-trip real de CPU comprobó identidad byte a byte.

### Fase 10 — [COMPLETADA]
- Integración de CPU, memorias Harvard, pipeline, ByteStreamIO y firmware con `tools/bc8_run.cpp`.
- Se ejecutó CTest completo (17/17), pruebas funcionales con archivos vacíos, aleatorios, repetitivos y mixtos, y se generaron trazas VCD para compresión/descompresión.
- Métricas observadas y procedimiento reproducible: `docs/FINAL_VALIDATION.md`.

---

## 5. Limitaciones y Decisiones Abiertas

1. **Bandera V**: el `RegisterBank` conserva `V`, pero `Alu8` no la genera. El desbordamiento con signo no es detectable por hardware en esta fase.
2. **Operaciones fuera de ISA v2.0**: `ADC`, `SBC`, `SHL` y `SHR` no forman parte del repertorio normativo ni están implementadas en la ALU de la Fase 4.
3. **Comparaciones con signo**: `CMP` está definido para comparaciones sin signo mediante `C` y `Z`. Sin `V`, el ordenamiento con signo requerirá lógica adicional o una secuencia de instrucciones.
4. **ADR-005**: decisión histórica de longitud fija, supersedida por ADR-013. La ISA normativa es de 1/2/3 bytes; ver `docs/ISA.md`.
5. **Convención de pila**: aprobada en ADR-012 y sincronizada en código (SP reset `0x200`); la CPU verifica límites y atomicidad.
6. **Límite de instrucciones**: instrucciones entre `0x000–0x3FE`, siempre contenidas en ese rango; `0x3FF` es centinela; sin envoltura del PC. Cargador máximo de 1023 bytes.
7. **Validez e integridad**: BC8 v1.0 no incluye checksum; la validación detecta estructura corrupta, longitudes incoherentes y truncamientos, pero no todos los cambios de bits.

---

## 6. Revisión de Consistencia Previa a la Fase 5

Informe completo: `docs/REVIEW_BEFORE_PHASE5.md`.

- **Veredicto**: **APTO**.
- **Hallazgos de hardware**: ninguno. La ALU, el sumador, las memorias y el banco de registros funcionan según lo documentado.
- **Correcciones aplicadas**: 4 ajustes documentales en `docs/ISA.md` (SP, `AR0`/`AR1`, avance del PC y alcance de `V` en ADD/SUB). Sin cambios de código.
- **Decisiones bloqueantes de ISA**: ADR-013 y ADR-012 aprobadas; la sincronización de `SP=0x200` se completó en la Fase 6.
- **No bloqueantes**: `V`, `ADC`, `SBC`, `SHL` y `SHR` están fuera de la ISA v2.0 y documentados como limitación.
- **Pruebas históricas de Fases 1–4**: 8/8 suites; la suite actual tiene 17 pruebas CTest, incluidas las integraciones CPU de compresión y descompresión.

---

## 7. Diseño Aprobado Antes de la Fase 5 (contexto histórico)

Informe completo: `docs/ARCHITECTURE_DECISIONS_PHASE5.md`; especificación: `docs/ISA.md`.

- **Estado histórico**: el diseño de 16 bits fijos ha sido supersedido por ADR-013. La revisión de hardware previa sigue aplicando a las Fases 1–4.
- **Formato vigente**: instrucciones de 1/2/3 bytes; detalles y límites en `docs/ISA.md`.
- **Pila**: descendente llena, `SP=0x200` vacía, `PUSH`/`CALL` con pre-decremento, retorno de 2 bytes little-endian, profundidad máxima de 64 llamadas, atomicidad y límites en la CU.
- **Decisiones cerradas**: D-1…D-8. La sincronización del SP prevista en D-8 se realizó al construir la CPU.
- **Límites de la CPU actual**: el hardware valida rangos, pero la herramienta de ensamblado debe garantizar que los destinos sean inicios de instrucción. El firmware `.bc8` y el runner de archivos se describen en `docs/FINAL_VALIDATION.md`.
