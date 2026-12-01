# Auditoría 1: Inventario y estado real de ByteCompress-8

> **Corte histórico**: inventario inicial anterior a la CLI segura y a la
> reorganización documental. Los conteos de 17 pruebas y los nombres/rutas de
> ejecutables reflejan esa auditoría, no la regresión vigente de 18 pruebas.
> Para el estado actual consulta
> [`IMPLEMENTATION_STATUS.md`](../status/IMPLEMENTATION_STATUS.md).

Fecha: 19 de noviembre de 2026

## 1. Alcance y método

Esta auditoría determina qué existe físicamente en el proyecto y qué fue
verificado mediante compilación y ejecución. No se modificó código, ISA,
arquitectura ni documentación de diseño durante las comprobaciones.

La única modificación creada para esta auditoría es este informe y el directorio
de compilación temporal `build-audit-01`. Las fuentes no fueron editadas.

## 2. Estructura principal

### Raíz

- `CMakeLists.txt`: configuración CMake principal; localiza SystemC, define los
  ejecutables principales y registra las pruebas CTest.
- `README.md`: visión general y procedimiento resumido de compilación.
- `BUILD_AND_TEST_GUIDE.md`: requisitos, entorno dual Windows/WSL y comandos.
- `run_sim.ps1`, `run_tests.ps1`: scripts PowerShell para simulador y CTest,
  con conmutación a WSL.
- `PROJECT_STRUCTURE.md`: descripción física de archivos y módulos.
- `IMPLEMENTATION_STATUS.md`: matriz histórica y actualizada de fases.
- `HANDOFF_REPORT.md`, `OPENCODE_START_HERE.md`: documentos de transferencia.
- `build/`: artefactos existentes de una compilación nativa Windows/Ninja.
- `build-linux/`: artefactos existentes de compilación WSL/Linux.
- `build-audit-01/`: artefactos creados por esta auditoría mediante compilación
  limpia en WSL.

### `hardware/common/`

- `types.h`: tipos de datos de 8 bits, direcciones de 10 bits, registros,
  banderas, constantes Harvard, mapa conceptual de memoria y período de reloj.

### `hardware/cpu/`

- `full_adder.h`: sumador completo combinacional de 1 bit.
- `ripple_carry_addder8.h`: sumador/ripple-carry de 8 celdas estructurales.
- `adder8.h`: suma/resta funcional de 8 bits y cálculo interno de banderas.
- `alu8.h`: ALU combinacional de 8 bits con ADD, SUB, INC, DEC, AND, OR,
  XOR, NOT y CMP.
- `register_bank.h`: R0-R3, AR0-AR1, SP, PC y Z/C/N; contiene también el estado
  reservado de V.
- `decoder.h`: decodificador puro de instrucciones de 1, 2 y 3 bytes.
- `assembler.h`: ensamblador de referencia con etiquetas y validación de
  destinos/inicios de instrucción.
- `cpu.h`: único módulo `bc8::Cpu`; integra banco, ALU, FSM multiciclo y
  pipeline F/D–EX.

Nota: el nombre físico en el árbol es `ripple_carry_adder8.h`, no
`ripple_carry_addder8.h`.

### `hardware/memory/`

- `instruction_memory.h`: memoria Harvard de instrucciones de 1 KiB y métodos
  de carga externa `load_byte`/`load_program`.
- `data_memory.h`: RAM Harvard de datos de 1 KiB, lectura asíncrona y escritura
  síncrona, inspección directa y mapa de cinco regiones.

### `hardware/peripherals/`

- `byte_stream_io.h`: periférico aislado con FIFO RX/TX independientes de
  16 bytes, estados, EOF sticky y registro de errores.

### `software/`

- `firmware/compress_program.h`: genera una imagen ensamblada que ejecuta
  compresión RLE y selección RAW/RLE por bloque en la CPU.
- `firmware/decompress_program.h`: genera una imagen ensamblada que consume
  `.bc8`, valida datos básicos y reconstruye la salida mediante la CPU.
- `host/bc8_container.h`: validador/decodificador estructural de referencia.
  Es una herramienta auxiliar, no reemplaza la ejecución de la CPU.

### `tools/`

- `bc8_run.cpp`: ejecutable anfitrión que abre archivos, carga firmware,
  alimenta ByteStreamIO, recoge TX y genera VCD opcional.
- `bc8_validate.cpp`: CLI que valida un contenedor `.bc8` y puede escribir el
  contenido decodificado.

### `sim/`

- `sim_main.cpp`: punto de entrada principal de la simulación demostrativa.
- `minimal_smoke_module.h`: módulo adicional de infraestructura SystemC.

### `tests/`

- `CMakeLists.txt`: 17 pruebas CTest.
- `integration/test_systemc_env.cpp`: integración del entorno SystemC.
- `unit/`: pruebas de componentes, CPU, pipeline, ByteStreamIO, firmware,
  ISA, formato `.bc8` y sus casos límite.

### `docs/`

- Arquitectura general, decisiones y fases: `ARCHITECTURE.md`,
  `DECISIONS.md`, `ARCHITECTURE_DECISIONS_PHASE5.md`,
  `CPU_PHASE6.md`, `CPU_PHASE7_PIPELINE.md`.
- ISA: `ISA.md`, `ISA_PHASE5_VARIABLE.md`,
  `ISA_FIXED_16BIT_SUPERSEDED.md`.
- Periférico y formato: `BYTESTREAMIO_PHASE8.md`, `BC8_FORMAT.md`.
- Resultado final: `FINAL_VALIDATION.md`.
- La documentación histórica contiene referencias a fases anteriores y debe
  contrastarse con el estado actual.

## 3. Puntos de entrada y ejecutables

### Puntos de entrada

- SistemaC: `sim/sim_main.cpp`, con `int sc_main(...)`.
- Runner: `tools/bc8_run.cpp`, con `int sc_main(...)`.
- Validador: `tools/bc8_validate.cpp`, con `int main(...)`.
- Pruebas: ejecutables individuales de `tests/`, registrados por CTest.

### Ejecutables principales

La compilación limpia produjo:

- `bytecompress8_sim`
- `bc8_validate`
- `bc8_run`
- 17 ejecutables de prueba CTest, uno por entrada registrada.

Los ejecutables individuales no son servicios ni programas independientes:
cada uno usa SystemC o valida un archivo de entrada.

## 4. Estado por componente

| Componente | Estado real | Evidencia |
|---|---|---|
| CPU `bc8::Cpu` | Implementado y funcional | Ejecución `CpuTest`, demo y firmware |
| Un solo núcleo/CPU | Implementado y funcional | Solo existe un módulo `bc8::Cpu` en los ensamblajes |
| R0-R3 | Implementado y funcional | `RegisterBankTest` y ejecución de CPU |
| AR0-AR1 | Implementado y funcional | `INC ARx`, LOAD/STORE indirecto y prueba dedicada |
| SP y PC | Implementado y funcional | Pruebas de banco, pila, saltos y CPU |
| Banderas Z/C/N | Implementado y funcional | ALU, banco y CPU verifican Z/C/N |
| Bandera V | Implementado internamente como reserva, no generado por la arquitectura efectiva | `Adder8` calcula internamente V; `Alu8` no expone ni actualiza V |
| ALU de 8 bits | Implementado y funcional | 395,776 vectores en modelo independiente más pruebas SystemC |
| Sumadores FullAdder/RippleCarry/Adder8 | Implementado y funcional | Pruebas unitarias existentes |
| Memoria Harvard de instrucciones | Implementado y funcional | 1 KiB, carga previa y pruebas de memoria |
| Memoria Harvard de datos | Implementado y funcional | 1 KiB, escritura/lectura y pruebas de rango |
| Mapa de 5 regiones | Implementado como modelo/documentación | Helpers existentes y banco de memoria; no hay protección MMU |
| ISA v2.1 | Implementado y funcional | Decodificador, ensamblador y CPU |
| Ensamblador de referencia | Implementado y funcional | Produce imágenes, fija etiquetas y valida destinos |
| Cargador independiente | Parcialmente implementado | `load_program` carga imágenes antes de la simulación; no existe CLI general independiente, pero `bc8_run` carga firmware en `InstructionMemory` |
| Unidad de control/decodificación | Implementado y funcional | Decodificación, FSM multiciclo y ejecución probadas |
| Pipeline F/D–EX | Implementado y funcional | `CpuPipelineTest` comparó pipeline y modo serial |
| ByteStreamIO | Implementado y funcional | FIFO RX/TX, estado, EOF, errores y pruebas CPU-periférico |
| Puertos IN/OUT | Implementado y funcional | Integración probada con ByteStreamIO |
| Operaciones no bloqueantes | Implementado y funcional | RX/TX usan estado, polling y backpressure |
| EOF | Implementado y funcional | API anfitrión y pruebas existentes |
| Firmware de compresión RLE/.bc8 | Implementado y funcional | Ejecutado por CPU en prueba dedicada y runner |
| Firmware de descompresión | Implementado y funcional | Ejecutado por CPU en prueba dedicada y runner |
| Formato `.bc8` v1.0 | Implementado y verificado estructuralmente | Validador, prueba de formato y salida del runner |
| Runner de archivos `bc8_run` | Implementado y funcional | Ejecutado con compresión, descompresión y `cmp` |
| Traces VCD | Implementado y demostrado | `bc8_run` puede generar VCD; existen trazas generadas |
| Benchmarks/ciclos | Implementado en medición básica | El runner reporta ciclos, tiempo simulado y relación |
| Interrupciones | Ausente | No existe puerto, instrucción, vector ni ISR |
| Excepciones estructuradas | Parcialmente implementadas como errores de CPU/periférico | Existen errores de instrucción, rango y pila; no sistema de excepciones |
| MMU | Ausente | Dirección física directa de 10 bits |
| Protección de memoria | Ausente | DataMemory rechaza rango pero no hay tabla, privilegio ni traducción |
| Caché | Ausente | No hay caché ni jerarquía |
| Arbitraje de buses | Ausente; no aplica al diseño actual | Memorias Harvard separadas, sin múltiples maestros |
| DMA | Ausente | Solo flujo mediante CPU, puertos y FIFO |
| Multiprocesador/multinúcleo | Ausente por diseño | Regla de arquitectura preservada |

## 5. Compilación y ejecución

### Sistemas de compilación

- CMake 3.20 o posterior.
- C++17 en Linux/WSL y C++20 configurado para Windows MinGW.
- SystemC 3.0.2.
- Make/Ninja, según plataforma.
- Scripts PowerShell `run_sim.ps1` y `run_tests.ps1`.

El módulo `cmake/FindSystemC.cmake` detecta headers y librería SystemC.

### Compilación limpia desde cero

Se realizó una configuración nueva en `build-audit-01`:

```bash
cmake -S . -B build-audit-01 -G "Unix Makefiles"
cmake --build build-audit-01 -j2
```

Resultado:

- Compilador detectado: GCC 15.2.0.
- SystemC encontrado en `/usr/include` y `/usr/lib/x86_64-linux-gnu/libsystemc.so`.
- Los tres ejecutables principales y los 17 objetivos de prueba compilaron.
- No hubo errores de compilación ni linker.

### Suite CTest

Comando:

```bash
ctest --test-dir build-audit-01 --output-on-failure
```

Resultado: **17/17 pruebas aprobadas**, sin fallos.

Pruebas:

1. `SanityTest`
2. `SystemCEnvIntegrationTest`
3. `FullAdderTest`
4. `RippleCarryAdder8Test`
5. `Adder8Test`
6. `RegisterBankTest`
7. `MemoriesTest`
8. `Alu8Test`
9. `DecoderTest`
10. `CpuTest`
11. `CpuAddressRegisterIncrementTest`
12. `Bc8FormatTest`
13. `CompressorFirmwareTest`
14. `DecompressorFirmwareTest`
15. `CpuPipelineTest`
16. `ByteStreamIOTest`
17. `ByteStreamIOCpuIntegrationTest`

### Ejecutables ejecutados

```bash
./build-audit-01/bytecompress8_sim
./build-audit-01/bc8_validate build-linux/phase10-validation/repetitive.bc8
./build-audit-01/bc8_run compress build-linux/phase10-validation/repetitive.bin \
  build-audit-01/repetitive-audit.bc8
./build-audit-01/bc8_run decompress build-audit-01/repetitive-audit.bc8 \
  build-audit-01/repetitive-audit.bin
cmp build-linux/phase10-validation/repetitive.bin \
  build-audit-01/repetitive-audit.bin
```

Resultados:

- `bytecompress8_sim`: terminó con HALT, 12 ciclos, `PC=0x6`, `R0=0x3c`,
  `R1=0x14`.
- `bc8_validate`: confirmó `original_size=260`, `blocks=3`.
- `bc8_run compress`: produjo 29 bytes desde 260 bytes originales.
- `bc8_run decompress`: reconstruyó 260 bytes.
- `cmp`: pasó, sin diferencias.

Por lo tanto, el runner compresión/descompresión y el round-trip fueron
demostrados en esta auditoría para el caso repetitivo ejecutado. Esto no
sustituye auditorías posteriores de amplitud, cobertura o robustez.

## 6. Problemas encontrados

### Documentación desactualizada

- `HANDOFF_REPORT.md`, `OPENCODE_START_HERE.md`,
  `PROJECT_STRUCTURE.md`, `docs/ISA.md`, `IMPLEMENTATION_STATUS.md` y
  `docs/CPU_PHASE7_PIPELINE.md` contienen referencias históricas o antiguas
  sobre funcionalidades pendientes, suite de 13 pruebas o ISA v2.0.
- Parte de ese texto describe explícitamente que el cargador, anfitrión,
  firmware o compresión estaban pendientes, aunque estos componentes ya existen
  y fueron probados.
- `IMPLEMENTATION_STATUS.md` contiene secciones históricas que conviven con
  resúmenes posteriores y no debe tomarse como fuente única sin contraste con
  código y CMake.
- `HANDOFF_REPORT.md` conserva una actualización superior que distingue
  secciones históricas, pero el resto del documento aún contiene afirmaciones
  obsoletas.

### Discrepancias menores de nombres

- La estructura usa `ripple_carry_adder8.h`, mientras una inspección textual
  previa usó una variante mal escrita con `addder`.
- `OPENCODE_START_HERE.md` y otros documentos históricos siguen indicando
  que los componentes más nuevos no existen.

### Cobertura no demostrada por una sola suite

No significa que un componente falle: significa que esta auditoría no debe
presentar como exhaustiva una funcionalidad que solo tiene pruebas dirigidas.
Las pruebas existentes no constituyen exhaustividad formal de firmware,
protocolos binarios o tolerancia a todos los errores.

### Características futuras o ausentes

- No existen interrupciones, MMU, caché, DMA, arbitraje ni protección.
- La bandera V queda reservada y no se genera como parte del flujo efectivo
  de `Alu8`.
- `ADC`, `SBC`, `SHL` y `SHR` no aparecen implementados en la ISA efectiva.
- No existe un CLI independiente de carga de imágenes que sea distinto del
  `bc8_run`; el cargador real es `InstructionMemory::load_program` usado por
  los ensamblajes de prueba y el runner.

## 7. Funcionalidades cuya existencia no se ha demostrado exhaustivamente

- El pipeline no fue sometido a una auditoría formal de todas las dependencias,
  riesgos y secuencias de control.
- El firmware fue probado en casos dirigidos, pero no contra todo el espacio
  posible de patrones, tamaños ni entradas corruptas.
- La descompresión fue probada con contenedores dirigidos; no se demuestra
  formalmente tolerancia completa a cualquier payload corrupto.
- El runner fue probado con archivos pequeños y uno de 4 KiB en trabajo previo;
  esta auditoría ejecutó un caso de 260 bytes.
- El benchmark solo reporta ciclos y tiempo de simulación; no se demostró
  rendimiento real sobre CPU anfitriona ni métricas externas.
- Las trazas VCD existen como artefactos, pero no se realizó una inspección
  visual o semántica completa de todas sus señales en esta auditoría.
- No se demostró integración Windows nativa de toda la suite. La construcción
  limpia verificada fue WSL/Linux; existen artefactos previos de Windows.
- No existe evidencia de interrupciones, MMU o arbitraje porque esos módulos
  no están presentes.

## 8. Clasificación final resumida

- **Implementado y funcional:** CPU, registros, ALU, memorias, ISA v2.1,
  decodificador, ensamblador, pipeline, ByteStreamIO, IN/OUT, firmware RLE,
  descompresión, runner y validador.
- **Implementado, pero no exhaustivamente verificado:** tolerancia completa
  a entradas corruptas, todas las secuencias de pipeline y todos los tamaños
  de archivo.
- **Parcialmente implementado:** cargador independiente, pila/errores,
  validación de formato y métricas básicas.
- **Solamente documentado o planificado:** no se encontró una implementación
  funcional de MMU, caché, DMA, interrupciones o arbitraje.
- **Ausente:** interrupciones, MMU, protecciones complejas, caché, DMA,
  arbitraje multi-maestro y arquitectura multinúcleo.

## 9. Información necesaria antes de siguientes auditorías

Para continuar sin asumir alcances no aprobados, necesitamos conocer:

1. Qué auditoría sigue: código, seguridad, validación funcional, documentación,
   tiempos/pipeline, formato `.bc8`, E/S o dependencias.
2. Qué conjunto de requisitos se considera normativo si existen documentos
   incompatibles.
3. Qué versión de la ISA prevalece para auditorías posteriores: la v2.1 actual
   o una versión histórica.
4. Qué nivel de exhaustividad se exige: directed testing, vectores exhaustivos,
   fuzzing estructurado o inspección formal.
5. Qué plataforma de ejecución es definitiva para la aceptación: WSL/Linux,
   Windows MinGW o ambas.
6. Qué archivos se consideran evidencia válida: CTest, ejecuciones manuales,
   VCD, tiempos reportados o inspección estática.
7. Si las herramientas anfitriona deben comprobar integridad criptográfica
   o solo estructura, dado que `.bc8` v1.0 no incluye checksum.
