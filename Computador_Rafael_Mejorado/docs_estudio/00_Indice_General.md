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
| ISA e instrucciones | [decoder.h](../hardware/isa/decodificador.h): `isa::Op`, `DecodedInstruction`, `instruction_length()` y `decode()`. Especificaciones de referencia: [ISA.md](../docs/ISA.md) y [ISA_PHASE5_VARIABLE.md](../docs/ISA_PHASE5_VARIABLE.md). |
| CPU y pipeline | [cpu.h](../hardware/cpu/cpu.h): `Cpu`, `PipelineEntry`, `tick()`, `drive_outputs()`, `progress_fetch_stage()`, `queue_fetch_entry()`, `issue_fetch_entry()` y `advance_execute_stage()`. |
| Program Counter | [register_bank.h](../hardware/registros/banco_registros.h): puertos `pc_out`/`pc_in` y actualización en `sync_update()`; [cpu.h](../hardware/cpu/cpu.h): `read_program_counter()` y `write_next_pc()`. |
| Banco de registros | [register_bank.h](../hardware/registros/banco_registros.h): `RegisterBank`, `comb_read()` y `sync_update()`. |
| ALU y aritmética | [alu8.h](../hardware/alu/alu.h): `Alu8`, `prepare_adder()`, `compute()` y `evaluate_logic()`; [adder8.h](../hardware/alu/sumador_8bits.h): `Adder8`; [ripple_carry_adder8.h](../hardware/alu/sumador_acarreo.h): `RippleCarryAdder8`; [full_adder.h](../hardware/alu/sumador_completo.h): `FullAdder`. |
| Ensamblador | [assembler.h](../hardware/isa/ensamblador.h): `Assembler` y `finalize()`. El demo lo usa para formar su programa. |
| Memorias | [instruction_memory.h](../hardware/memoria/memoria_instrucciones.h): `InstructionMemory`, `read_process()` y `load_program()`; [data_memory.h](../hardware/memoria/memoria_datos.h): `DataMemory`, `read_process()` y `write_process()`. Tipos y mapa declarativo: [types.h](../hardware/comun/tipos.h). |
| Periférico | [byte_stream_io.h](../hardware/perifericos/flujo_bytes.h): `ByteStreamIO`, `tick()`, `host_push_rx()` y `host_pop_tx()`. |
| Firmware | [compress_program.h](../software/firmware/compresor.h): `assemble_compressor()`; [decompress_program.h](../software/firmware/descompresor.h): `assemble_decompressor()`. |
| Formato y herramientas host | [contenedor_bc8.h](../software/anfitrion/contenedor_bc8.h); [ejecutor_bc8.cpp](../tools/ejecutor_bc8.cpp); validación estructural con `bc8 validate`. |

## Relaciones y puntos de entrada

- `Cpu` instancia y conecta su `BancoRegistros` y su ALU. La CPU usa el
  decodificador y se conecta a memorias y `ByteStreamIO` a través del módulo
  [Computador](../hardware/computador.h).
- La composición reutilizable está en [computador.h](../hardware/computador.h);
  la demo está en [simulacion.cpp](../sim/simulacion.cpp) y la CLI en
  [ejecutor_bc8.cpp](../tools/ejecutor_bc8.cpp).
- El demo usa `sc_main()`, ensambla un programa con `Ensamblador`, lo carga en
  la memoria de instrucciones y lee el resultado con `Computador`.
- La CLI también tiene `sc_main()` en `ejecutor_bc8.cpp`; la validación
  estructural es el subcomando `bc8 validate`.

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
