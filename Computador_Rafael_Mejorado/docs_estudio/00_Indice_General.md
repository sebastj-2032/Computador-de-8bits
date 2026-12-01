# ByteCompress-8: índice general

## Descripción

ByteCompress-8 es un computador virtual de 8 bits implementado con C++ y
SystemC. Su CPU ejecuta firmware de compresión y descompresión `.bc8`; la CLI
se encarga de archivos y transporte de bytes. Este índice localiza los
componentes que se estudiarán después; no describe todavía su teoría ni su
funcionamiento detallado.

## Estructura relevante

```text
hardware/       módulos SystemC, ISA, registros y memorias
  common/       tipos y constantes
  cpu/          CPU, pipeline, ALU, registros, decoder y assembler
  memory/       memorias de instrucciones y datos
  peripherals/  ByteStreamIO
software/       firmware y utilidades del formato
  firmware/     programas compresor y descompresor
  host/         validación del contenedor BC8
sim/            demo y arnés SystemC
tools/          CLI, runner y validador
tests/          pruebas unitarias y de integración
docs/           documentación anterior, auditorías e historial
cmake/          descubrimiento de SystemC
```

La configuración está en [CMakeLists.txt](../CMakeLists.txt): CMake 3.20 o
posterior, SystemC y C++20 en Windows / C++17 en otras plataformas.

## Componentes y archivos que se estudiarán

| Componente | Ubicación y funciones/símbolos principales |
|---|---|
| ISA e instrucciones | [decoder.h](../hardware/cpu/decoder.h): `isa::Op`, `DecodedInstruction`, `instruction_length()` y `decode()`. Especificaciones de referencia: [ISA.md](../docs/ISA.md) y [ISA_PHASE5_VARIABLE.md](../docs/ISA_PHASE5_VARIABLE.md). |
| CPU y pipeline | [cpu.h](../hardware/cpu/cpu.h): `Cpu`, `PipelineEntry`, `tick()`, `drive_outputs()`, `progress_fetch_stage()`, `queue_fetch_entry()`, `issue_fetch_entry()` y `advance_execute_stage()`. |
| Program Counter | [register_bank.h](../hardware/cpu/register_bank.h): puertos `pc_out`/`pc_in` y actualización en `sync_update()`; [cpu.h](../hardware/cpu/cpu.h): `read_program_counter()` y `write_next_pc()`. |
| Banco de registros | [register_bank.h](../hardware/cpu/register_bank.h): `RegisterBank`, `comb_read()` y `sync_update()`. |
| ALU y aritmética | [alu8.h](../hardware/cpu/alu8.h): `Alu8`, `prepare_adder()`, `compute()` y `evaluate_logic()`; [adder8.h](../hardware/cpu/adder8.h): `Adder8`; [ripple_carry_adder8.h](../hardware/cpu/ripple_carry_adder8.h): `RippleCarryAdder8`; [full_adder.h](../hardware/cpu/full_adder.h): `FullAdder`. |
| Ensamblador | [assembler.h](../hardware/cpu/assembler.h): `Assembler` y `finalize()`. El demo lo usa para formar su programa. |
| Memorias | [instruction_memory.h](../hardware/memory/instruction_memory.h): `InstructionMemory`, `read_process()` y `load_program()`; [data_memory.h](../hardware/memory/data_memory.h): `DataMemory`, `read_process()` y `write_process()`. Tipos y mapa declarativo: [types.h](../hardware/common/types.h). |
| Periférico | [byte_stream_io.h](../hardware/peripherals/byte_stream_io.h): `ByteStreamIO`, `tick()`, `host_push_rx()` y `host_pop_tx()`. |
| Firmware | [compress_program.h](../software/firmware/compress_program.h): `assemble_compressor()`; [decompress_program.h](../software/firmware/decompress_program.h): `assemble_decompressor()`. |
| Formato y herramientas host | [bc8_container.h](../software/host/bc8_container.h); [bc8_run.cpp](../tools/bc8_run.cpp); [bc8_validate.cpp](../tools/bc8_validate.cpp). |

## Relaciones y puntos de entrada

- `Cpu` instancia y conecta su `RegisterBank` y `Alu8`. La CPU usa el
  decodificador y se conecta a memorias y `ByteStreamIO`.
- La composición externa se realiza en dos arneses: [sim_main.cpp](../sim/sim_main.cpp)
  para la demostración y [bc8_run.cpp](../tools/bc8_run.cpp) para la CLI.
- El demo usa `sc_main()`, ensambla un programa con `Assembler`, lo carga con
  `InstructionMemory::load_program()` y lee el PC mediante
  `Cpu::read_program_counter()`.
- La CLI también tiene `sc_main()` en `bc8_run.cpp`; el validador separado
  tiene `main()` en [bc8_validate.cpp](../tools/bc8_validate.cpp).

## Pruebas y ejecución

- Pruebas: [tests/unit/](../tests/unit), [tests/integration/](../tests/integration)
  y registro CTest en [tests/CMakeLists.txt](../tests/CMakeLists.txt). Hay
  pruebas específicas de ISA, CPU/pipeline, registros, ALU, memorias,
  ByteStreamIO y firmware; CMake registra 18 casos.
- Demo rápida: `.\run_sim.ps1`.
- Suite: `.\run_tests.ps1`.
- Alternativa CMake/CTest: `cmake -S . -B build`, `cmake --build build` y
  `ctest --test-dir build --output-on-failure`.
- Los comandos de CLI y la demostración round-trip están en [README.md](../README.md)
  y [FINAL_VALIDATION.md](../docs/guides/FINAL_VALIDATION.md). No se ejecutaron
  en esta etapa.

## Modularización y antecedentes

Los módulos de registros, ALU, memorias y periférico tienen archivos propios.
La unidad de control y las etapas del pipeline están dentro de `Cpu`; no hay
un módulo superior `Computer`. Las conexiones se escriben en los dos arneses
mencionados arriba.

Como antecedentes útiles, consultar [ARCHITECTURE.md](../docs/ARCHITECTURE.md),
[CPU_PHASE7_PIPELINE.md](../docs/CPU_PHASE7_PIPELINE.md),
[BYTESTREAMIO_PHASE8.md](../docs/BYTESTREAMIO_PHASE8.md),
[PROJECT_STRUCTURE.md](../docs/reference/PROJECT_STRUCTURE.md) y el
[índice de auditorías](../docs/audits/README.md). Las auditorías 1–3 y los
documentos de `docs/history/` son cortes históricos: contrastar sus afirmaciones
con el código actual. La auditoría académica se encuentra en
[AUDIT_06_ACADEMIC_COMPLIANCE.md](../docs/audits/AUDIT_06_ACADEMIC_COMPLIANCE.md).

**Siguiente etapa:** estudiar la ISA únicamente cuando se autorice.
