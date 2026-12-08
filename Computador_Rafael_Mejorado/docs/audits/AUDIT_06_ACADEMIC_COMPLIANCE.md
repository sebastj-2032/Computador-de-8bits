# Auditoría 6: cumplimiento del programa académico

**Fecha de verificación:** 19 de noviembre de 2026  
**Entorno:** Ubuntu/WSL 2, GCC y SystemC 3.0.2  
**Alcance:** comparación técnica y documental del ByteCompress-8 presente en
este repositorio contra los 58 puntos del programa suministrado en el texto
adjunto por el usuario.

## 1. Objetivo y alcance

Esta auditoría determina qué partes del computador individual están
implementadas y demostradas, cuáles solo están parcialmente cubiertas, qué
elementos pertenecen a la integración binúcleo y qué temas no pueden
comprobarse con los artefactos disponibles. No intenta presentar el proyecto
como si cumpliera requisitos sin evidencia.

No se modificaron código, firmware, hardware, pruebas ni documentos
académicos. Se actualizaron únicamente este informe y el índice de auditorías.

## 2. Documentos académicos utilizados

El material académico evaluado es la transcripción del adjunto del usuario
“Pasted text #1”, en particular:

- Programa oficial y programa de 16 semanas: partes II, V y VII; semanas 0–15
  y unidades temáticas I–VI.
- “ComputerArchitecture hardware&software interface”: parte III, módulos
  Foundations, ISA, Digital Logic, Processor Design, Memory Hierarchy,
  Parallelism & Performance y Warehouse-Scale Computing.
- Cronograma de Discusiones Socráticas: parte IV, hitos I–III y criterios de
  evaluación.

Los documentos originales de la asignatura no están en el repositorio. Por
tanto, se audita la transcripción suministrada, no se certifica que sea una
copia completa o literal de los materiales institucionales. Tampoco se
proporcionaron grabaciones, rúbricas ya calificadas, entregas del estudiante
ni el repositorio del compañero.

Documentación vigente del proyecto consultada:

- [Estado de implementación](../status/IMPLEMENTATION_STATUS.md).
- [Arquitectura](../ARCHITECTURE.md), [ISA v2.1](../ISA.md),
  [decisiones arquitectónicas](../DECISIONS.md) y
  [pipeline](../CPU_PHASE7_PIPELINE.md).
- [ByteStreamIO](../BYTESTREAMIO_PHASE8.md) y
  [validación final](../guides/FINAL_VALIDATION.md).
- Auditorías [de arquitectura](AUDIT_02_COMPUTER_ARCHITECTURE.md),
  [de compresión](AUDIT_03_COMPRESSION_ENGINE.md) y
  [de robustez del formato](AUDIT_05_FORMAT_ROBUSTNESS.md).

## 3. Criterios de cumplimiento

Se usan exclusivamente las clasificaciones solicitadas:

- **Cumplido y demostrado:** implementación con pruebas, ejecución o evidencia
  observable suficiente.
- **Implementado, pero sin evidencia suficiente:** el código existe, pero no
  hay demostración adecuada.
- **Parcialmente cumplido:** hay implementación o evidencia, pero falta una
  parte significativa del requisito.
- **Pendiente:** requisito aplicable al proyecto que no está implementado.
- **No aplicable al computador individual:** corresponde a la integración
  colectiva u otra etapa, no a la CPU individual.
- **No verificable con la información disponible:** no se dispone de los
  artefactos necesarios para confirmar el cumplimiento.

En las filas teóricas y de discusión, “No verificable” se refiere al
aprendizaje o a la actividad académica: el código no demuestra que una persona
estudió un tema o participó en una discusión. La ausencia de una función de
hardware en esos casos no se convierte automáticamente en una tarea de
programación.

## 4. Arquitectura real encontrada

ByteCompress-8 implementa **una CPU SystemC de 8 bits**, GPR de 8 bits,
direcciones de 10 bits, memoria Harvard de instrucciones y datos de 1 KiB cada
una, ISA v2.1 de instrucciones de 1, 2 o 3 bytes, banco de registros, ALU,
control por estados, pipeline lógico F/D–EX y periférico aislado
ByteStreamIO. La clase `Cpu` instancia el banco y la ALU; las memorias y el
periférico se conectan externamente en el arnés de simulación. El punto de
entrada de demostración es `sc_main` en
[simulacion.cpp](../../sim/simulacion.cpp#L9); allí no existe un módulo superior
`Computer` que encapsule todos los componentes.

La CPU tiene una etapa de Fetch/Decode con un paquete interetapa de una
entrada y una etapa Execute que conserva una FSM multiciclo. Fetch/Decode
puede avanzar mientras Execute procesa la instrucción anterior. No es solo
una FSM multiciclo renombrada: la prueba diferencial observó 38 ciclos con
solapamiento y 62 en modo serial, con estado final equivalente.

Las operaciones de la ALU participan en la ejecución de la CPU. Hay, sin
embargo, una distinción estructural: `Alu8` usa la función C++ pura
`Adder8::evaluate_logic`; los módulos SystemC `Adder8` y `RippleCarryAdder8`
se prueban como hardware independiente, pero no están instanciados en el
camino temporal de la CPU.

El runner ensambla firmware, conecta CPU, memorias y ByteStreamIO y avanza
SystemC ciclo a ciclo. La compresión y descompresión RLE/RAW se ejecutan en el
firmware de la CPU; el host abre archivos, transporta bytes, guarda resultados
y calcula métricas. La evidencia detallada está en
[AUDIT_03_COMPRESSION_ENGINE.md](AUDIT_03_COMPRESSION_ENGINE.md).

## 5. Matriz completa de cumplimiento

En “Pruebas” se indican pruebas existentes y su resultado en la regresión
actual ejecutada para esta auditoría. **Todas las pruebas CTest indicadas
pasaron como parte del resultado 18/18**, salvo que la fila diga
expresamente que no hay evidencia de aula o de integración externa.

### A. Computador individual y fundamentos (AC-01 a AC-26)

| ID | Requisito y fuente académica | Tipo | Clasificación | Evidencia, archivos, pruebas y límites |
|---|---|---|---|---|
| AC-01 | Componentes y fundamentos del computador. Programa oficial Unidad I; semanas 0–1. | Individual | **Cumplido y demostrado** | Hay CPU, registros, ALU, memorias, control y E/S conectados en [simulacion.cpp](../../sim/simulacion.cpp#L38). `CpuTest`, `MemoriesTest`, `Alu8Test` y pruebas de integración pasaron. Esto demuestra los componentes funcionales, no por sí solo todos los fundamentos teóricos de la unidad. |
| AC-02 | Propósito rector y pensamiento de arquitecto. Unidad I; semana 0 (propósito, mapa conceptual e impacto ético). | Teórico | **Parcialmente cumplido** | El propósito específico se declara en [ARCHITECTURE.md](../ARCHITECTURE.md) y decisiones como mononúcleo, Harvard y Load/Store se registran en [DECISIONS.md](../DECISIONS.md). No se encontró mapa conceptual inicial, reflexión ética/impacto ni evidencia de que se hayan presentado o debatido. No aplica una prueba de software. |
| AC-03 | Diseño modular en SystemC. Semana 1: módulos `Computer`, `Memory`, `Register` y `Bus`. | Individual | **Parcialmente cumplido** | `Cpu`, `RegisterBank`, memorias y ByteStreamIO son módulos separados con puertos SystemC; el arnés los conecta en [simulacion.cpp](../../sim/simulacion.cpp#L38). `SystemCEnvIntegrationTest` y las pruebas CPU/memoria pasaron. No existe un módulo contenedor `Computer` ni un módulo `Bus` general; la composición está en `sc_main`. |
| AC-04 | ISA formalmente definido. Unidad II; semana 5; ComputerArchitecture §3.2. | Individual | **Cumplido y demostrado** | [ISA.md](../ISA.md) y su especificación completa definen ISA v2.1, instrucciones, campos, semántica y errores; [decoder.h](../../hardware/isa/decodificador.h#L42) implementa las operaciones. `DecoderTest` y `CpuTest` pasaron. Las instrucciones miden 1–3 bytes, pero los datos/GPR son de 8 bits: no es una ISA de instrucciones de longitud fija de 8 bits. |
| AC-05 | Decodificador de instrucciones y extracción de campos. Semana 5. | Individual | **Cumplido y demostrado** | [instruction_length](../../hardware/isa/decodificador.h#L148) y [decode](../../hardware/isa/decodificador.h#L236) extraen longitud/opcode/campos y rechazan truncamiento, reservas y codificaciones no canónicas. `DecoderTest` recorre campos, límites, ensamblador/decodificador y codificaciones; pasó. |
| AC-06 | Filosofía RISC/Load-Store. Unidad II; ComputerArchitecture §3.2. | Individual | **Cumplido y demostrado** | ADR-003 en [DECISIONS.md](../DECISIONS.md) declara ALU registro-registro y memoria mediante `LOAD`/`STORE`; [ISA.md](../ISA.md#L23) enumera accesos directos e indirectos. `CpuTest` y `CpuPipelineTest` prueban operaciones y memoria. No es RISC-V literal ni se implementó su ISA. |
| AC-07 | Representación numérica. Unidades II–III; Foundations. | Teórico/individual | **Parcialmente cumplido** | [types.h](../../hardware/comun/tipos.h#L14) fija `sc_uint<8>` para datos y `sc_uint<10>` para direcciones; `Alu8Test` prueba el comportamiento de byte y wrap. La ruta de CPU define resultados modulares y comparaciones sin signo; `sbyte_t` es solo un alias y no demuestra semántica firmada general. No se halló conversión académica entre bases, BCD o punto flotante. |
| AC-08 | Aritmética con y sin signo. Unidad III; Foundations. | Teórico/individual | **Parcialmente cumplido** | [Adder8](../../hardware/alu/sumador_8bits.h#L17) calcula suma/resta y overflow V; `Alu8` expone Z/C/N, con C como carry/borrow y N como bit 7. `Adder8Test` pasó 262.144 vectores, pero la ISA/ALU efectiva no expone V ni operaciones/comparaciones firmadas; por ello no se demuestra soporte completo de ambas interpretaciones. |
| AC-09 | Sumador completo `FullAdder` de 1 bit. Semana 2. | Individual | **Cumplido y demostrado** | [FullAdder](../../hardware/alu/sumador_completo.h#L14) es un `SC_MODULE` combinacional sensible a sus tres entradas. `FullAdderTest` comprobó las ocho combinaciones de la tabla de verdad, tanto en la función lógica como mediante puertos SystemC; pasó. |
| AC-10 | Sumador estructural de 8 bits mediante ocho `FullAdder`. Semana 2. | Individual | **Cumplido y demostrado** | [RippleCarryAdder8](../../hardware/alu/sumador_acarreo.h#L14) crea e interconecta ocho módulos `FullAdder`. `RippleCarryAdder8Test` probó nueve casos, incluidos carry de entrada, propagación completa y extremos; pasó. Este módulo no está conectado al datapath de la CPU. |
| AC-11 | Propagación del acarreo. Semana 2; Unidad III. | Individual | **Cumplido y demostrado** | El vector `carry[0..8]` de [RippleCarryAdder8](../../hardware/alu/sumador_acarreo.h#L26) encadena las ocho etapas. La prueba estructural verificó propagación de nibble y de los ocho bits (`0xFF + 1`); `RippleCarryAdder8Test` y `Adder8Test` pasaron. La cadena estructural tampoco se instancia dentro de la CPU. |
| AC-12 | ALU de 8 bits. Semana 4. | Individual | **Cumplido y demostrado** | [Alu8](../../hardware/alu/alu.h#L51) recibe operandos y selector, calcula ADD/SUB/INC/DEC/AND/OR/XOR/NOT/CMP y está conectado desde [Cpu::bind_alu](../../hardware/cpu/cpu.h#L268). `Alu8Test` pasó 395.776 vectores puros y 32 casos SystemC; `CpuTest` demuestra integración con instrucciones. La ruta aritmética llama evaluación C++ funcional, no al módulo ripple estructural. |
| AC-13 | Banderas Zero, Carry y Negative. Semana 4. | Individual | **Cumplido y demostrado** | La ALU calcula Z/C/N en [alu8.h](../../hardware/alu/alu.h#L137), y el banco de registros retiene las banderas. `Alu8Test`, `RegisterBankTest` y `CpuTest` pasaron. V existe en el banco y en `Adder8`, pero la ALU de CPU no lo genera ni lo expone. |
| AC-14 | Banco de registros R0–R3 de 8 bits. Semana 3. | Individual | **Cumplido y demostrado** | [RegisterBank](../../hardware/registros/banco_registros.h#L18) implementa cuatro GPR, dos puertos de lectura combinacional y escritura sincronizada; la prueba verificó cada registro, anchura, reset y lecturas. `RegisterBankTest` y `CpuTest` pasaron. AR0/AR1, SP y PC son de 10 bits, no GPR. |
| AC-15 | Memoria RAM direccionable. Semana 3; Unidad V. | Individual | **Cumplido y demostrado** | [DataMemory](../../hardware/memoria/memoria_datos.h#L21) contiene 1 KiB de bytes, lectura combinacional, escritura en flanco de reloj y métodos de límites. `MemoriesTest`, `CpuTest` y `CpuPipelineTest` pasaron, con accesos en 0x000/0x3FF y rechazo de 0x400 a través de métodos de acceso. |
| AC-16 | Mapa de memoria. Semana 3; arquitectura del sistema. | Individual | **Parcialmente cumplido** | [DataMemoryMap](../../hardware/comun/tipos.h#L86) define cinco regiones contiguas y `get_region`; `MemoriesTest` comprueba límites y suma de 1.024 bytes. Es un mapa de referencia/clasificador, no protección de hardware: DataMemory permite acceder a cualquier dirección válida y no impone permisos por región. |
| AC-17 | Arquitectura y organización de memoria. Unidad V. | Individual | **Cumplido y demostrado** | [InstructionMemory](../../hardware/memoria/memoria_instrucciones.h#L21) y [DataMemory](../../hardware/memoria/memoria_datos.h#L21) son almacenes independientes de 1 KiB (Harvard). `MemoriesTest` escribe valores distintos en la misma dirección y verifica aislamiento, además de límites; pasó. No hay jerarquía, caché ni memoria entrelazada demostrada. |
| AC-18 | Unidad de Control/FSM. Semana 6. | Individual | **Cumplido y demostrado** | La lógica de control está dentro de [Cpu](../../hardware/cpu/cpu.h#L42), con estados de ejecución y `advance_execute_stage`; no existe un módulo `ControlUnit` separado. `CpuTest`, `DecoderTest` y `CpuPipelineTest` ejecutan instrucciones y control; pasaron. La ausencia de módulo independiente es una diferencia de organización, no evidencia de ausencia de control. |
| AC-19 | Reloj y sincronización. Semana 6; circuitos síncronos. | Individual | **Cumplido y demostrado** | [Cpu](../../hardware/cpu/cpu.h#L173), [RegisterBank](../../hardware/registros/banco_registros.h#L217) y [DataMemory](../../hardware/memoria/memoria_datos.h#L108) registran procesos sensibles al flanco positivo; `simulacion` crea `sc_clock`. `RegisterBankTest`, `MemoriesTest`, `CpuTest` y la integración SystemC pasaron. |
| AC-20 | Ciclo Fetch–Decode–Execute y conexión PC/memoria/control. Semana 6. | Individual | **Cumplido y demostrado** | [progress_fetch_stage](../../hardware/cpu/cpu.h#L644) busca bytes, [queue_fetch_entry](../../hardware/cpu/cpu.h#L622) decodifica y [issue_fetch_entry](../../hardware/cpu/cpu.h#L707) entrega a Execute. `CpuTest`, `DecoderTest` y `CpuPipelineTest` pasaron con programas ensamblados. El PC es de 10 bits y el fetch limita instrucciones a 0x3FE. |
| AC-21 | Modos de direccionamiento. Semana 7; Unidad II. | Individual | **Parcialmente cumplido** | [ISA.md](../ISA.md#L23) y `DecoderTest` cubren inmediato, registro, directo `addr10` e indirecto por AR. Existen `INC ARx` para incrementar punteros. No se encontraron direccionamiento indexado, desplazamiento, escalado ni autoincremento/autodecremento de memoria como modos generales. La actividad práctica inmediata/directo sí está cubierta. |
| AC-22 | Saltos condicionales y control de flujo. Semana 7. | Individual | **Cumplido y demostrado** | ISA v2.1 implementa JMP/JZ/JNZ/JC/JNC; [Cpu](../../hardware/cpu/cpu.h#L334) consulta flags y hace redirect/flush. `CpuTest` y `CpuPipelineTest` incluyen control tomado/no tomado y salto con instrucción prefetched; `DecoderTest` valida codificación y destino. Pasaron. |
| AC-23 | Pila, CALL y RET, cuando corresponda. Unidad II; ISA/procedimientos. | Individual | **Cumplido y demostrado** | [ISA.md](../ISA.md#L34) define pila descendente, retorno `PC+2` y límites; `Cpu` implementa estados CALL/RETURN y errores. `CpuTest` incluye CALL/RET, PUSH/POP, retorno little-endian, underflow/overflow y límites; pasó. |
| AC-24 | Pipeline real de al menos dos etapas. Semana 8; Unidad IV. | Individual | **Cumplido y demostrado** | [CPU_PHASE7_PIPELINE.md](../CPU_PHASE7_PIPELINE.md) describe F/D y EX solapados; [Cpu::tick](../../hardware/cpu/cpu.h#L927) avanza ambos mecanismos. `CpuPipelineTest` comparó estados y RAM equivalentes y midió 38 ciclos frente a 62 en modo serial; pasó. Es pipeline lógico de dos etapas, no pipeline profundo. |
| AC-25 | Registros inter-etapa y sincronización. Semana 8. | Individual | **Cumplido y demostrado** | `PipelineEntry` en [cpu.h](../../hardware/cpu/cpu.h#L124) conserva válido, PC, longitud, bytes e instrucción decodificada; se actualiza desde `tick` con reloj. Es estado interno C++, no `sc_signal<PipelineEntry>` ni un módulo de registro separado. La prueba comparativa y funcional del pipeline pasó. |
| AC-26 | Gestión de riesgos de datos/control y penalizaciones. Semana 8; Unidad IV. | Individual | **Cumplido y demostrado** | La CPU serializa la aceptación de Execute hasta commit (interlock RAW) y vacía Fetch ante redirect; [flush_fetch_stage](../../hardware/cpu/cpu.h#L731) implementa descarte. `CpuPipelineTest` cubre dependencias, LOAD seguido por CMP, salto tomado y STORE; pasó. No hay forwarding, scoreboard, predictor ni análisis exhaustivo de todos los hazards. |

### B. Integración binúcleo y protección (AC-27 a AC-38)

| ID | Requisito y fuente académica | Tipo | Clasificación | Evidencia, archivos, pruebas y límites |
|---|---|---|---|---|
| AC-27 | Integración con el computador del compañero. Semana 9. | Integración | **No verificable con la información disponible** | El repositorio actual declara una sola CPU en [IMPLEMENTATION_STATUS.md](../status/IMPLEMENTATION_STATUS.md); no se proporcionó el computador del compañero, su repositorio ni un módulo superior de dos CPUs. No existe prueba de interconexión. La integración no puede considerarse cumplida por la CPU individual. |
| AC-28 | Memoria compartida entre núcleos. Semana 9; Unidad V. | Integración | **No aplicable al computador individual** | ByteCompress-8 actual tiene memorias Harvard privadas de una CPU; no hay memoria compartida multi-maestro. `MemoriesTest` prueba independencia Harvard, no arbitraje/compartición. Corresponde a la etapa colectiva y sigue pendiente para el sistema de curso. |
| AC-29 | Bus compartido entre núcleos. Semana 9–10. | Integración | **No aplicable al computador individual** | Hay interfaces locales CPU–InstructionMemory, CPU–DataMemory y CPU–ByteStreamIO, pero no un bus común de dos núcleos. Se inspeccionaron [simulacion.cpp](../../sim/simulacion.cpp#L38) y el estado actual; no hay test multi-maestro. |
| AC-30 | `BusArbiter`, req/grant y política de arbitraje. Semana 10. | Integración | **No aplicable al computador individual** | No existe `BusArbiter`, señal req/grant ni política Round-Robin/prioridad. El estado actual declara ausente el arbitraje multi-maestro. No hay pruebas de solicitudes simultáneas; el interlock del pipeline no es arbitraje de bus. |
| AC-31 | Conflictos de acceso y stalls del núcleo denegado. Semana 10. | Integración | **No aplicable al computador individual** | Sin dos maestros no existe conflicto compartido que resolver. No hay evidencia de stalls por grant ni prueba de escrituras simultáneas. Los stalls de F/D–EX son riesgos internos de una CPU y no satisfacen este punto. |
| AC-32 | `MMU_Lite` para límites de dirección por núcleo. Semana 11. | Integración | **No aplicable al computador individual** | No se encontró módulo MMU ni comprobación por núcleo. `DataMemoryMap::get_region` clasifica direcciones, pero no es una MMU ni controla el acceso al bus. El requisito se sitúa en la integración/protección colectiva; sigue pendiente en ese nivel. |
| AC-33 | Protección de memoria y violaciones. Unidad V; semana 11. | Individual/integración | **Parcialmente cumplido** | Memorias comprueban tamaño físico en sus métodos y exponen `error_out_of_range`; `MemoriesTest` prueba direcciones externas fuera de rango. Sin embargo, la CPU usa direcciones `sc_uint<10>`, la señal de error de DataMemory no entra a sus puertos y no hay permisos ni aislamiento por región/proceso. No se demuestra una protección integrada tipo MMU. |
| AC-34 | Sistema de Entrada/Salida y periféricos. Semana 12; Unidad VI. | Individual | **Cumplido y demostrado** | [ByteStreamIO](../../hardware/perifericos/flujo_bytes.h#L12) es un periférico SystemC con FIFO RX/TX de 16 bytes y puertos aislados. CPU/runner lo conectan; `ByteStreamIOTest` y `ByteStreamIOCpuIntegrationTest` pasaron. |
| AC-35 | Polling y comunicación con periféricos/host. Semana 12. | Individual | **Cumplido y demostrado** | La CPU accede mediante IN/OUT y consulta STATUS; el host usa `host_push_rx`/`host_pop_tx` con backpressure. [BYTESTREAMIO_PHASE8.md](../BYTESTREAMIO_PHASE8.md) describe EOF/errores; la prueba CPU–ByteStreamIO transfirió un byte y estado en 12 ciclos; los tests de ByteStreamIO e integración pasaron. No es interrupción. |
| AC-36 | Controlador de interrupciones y selección de núcleo. Semana 12. | Integración | **No aplicable al computador individual** | No se encontró `InterruptController`, línea IRQ ni despacho a núcleo; [IMPLEMENTATION_STATUS.md](../status/IMPLEMENTATION_STATUS.md) lo declara ausente. No hay pruebas de interrupciones. El polling demostrado no equivale a un controlador. |
| AC-37 | Guardado/restauración de estado y rutina ISR. Semana 12. | Integración | **No aplicable al computador individual** | No existe mecanismo de interrupción, vector/ISR ni restauración automática del contexto. `PUSH`/`POP` y CALL/RET son instrucciones de subrutina, no prueba de contexto de interrupción. No hay tests ISR. |
| AC-38 | DMA, si corresponde. Unidad VI. | Teórico/condicional | **No verificable con la información disponible** | No se encontró controlador DMA; el runner alimenta/drena ByteStreamIO desde el host y la CPU mueve datos. La transcripción lo incluye como contenido de E/S, pero no especifica una actividad de implementación DMA para el computador individual ni se aportó evidencia de evaluación teórica. |

### C. Rendimiento y entrega final (AC-39 a AC-46)

| ID | Requisito y fuente académica | Tipo | Clasificación | Evidencia, archivos, pruebas y límites |
|---|---|---|---|---|
| AC-39 | Benchmarking y evaluación de rendimiento. Semana 13; Unidades I/IV/VI. | Entrega final | **Parcialmente cumplido** | El runner informa ciclos, bytes, ratio de compresión y tiempo de pared; [FINAL_VALIDATION.md](../guides/FINAL_VALIDATION.md) registra casos y métricas. La prueba de pipeline compara 38/62 ciclos. No hay benchmarking comparativo amplio de ambas CPUs, cargas académicas variadas, rendimiento de ambos núcleos ni coste de comunicación. |
| AC-40 | Medición de ciclos y `sc_time`. Semana 13. | Entrega final | **Parcialmente cumplido** | [ejecutor_bc8.cpp](../../tools/ejecutor_bc8.cpp#L304) cuenta ciclos y reporta tiempo simulado como ciclos × período de 10 ns; también mide tiempo de pared con `chrono`. La CPU y `sc_clock` usan avance por periodo; no se observó lectura independiente de `sc_time_stamp()` para la métrica. `CpuPipelineTest` midió 38/62 ciclos; suite 18/18. |
| AC-41 | Rendimiento de E/S, lecturas/escrituras y respuesta. Unidad VI; semana 13. | Entrega final | **Parcialmente cumplido** | El runner informa bytes y tiempos globales, y las pruebas ejercitan FIFO, backpressure y E/S CPU. No informa conteos de lecturas/escrituras, latencia por transferencia, throughput de E/S separado ni métricas de los dos núcleos. `ByteStreamIOTest` y su integración pasaron. |
| AC-42 | Refactorización modular del bi-procesador. Semana 14. | Entrega final/integración | **Parcialmente cumplido** | El código está separado en módulos y las decisiones técnicas se registran en [DECISIONS.md](../DECISIONS.md); build y suite completa pasaron. No hay evidencia independiente de la actividad académica de refactorización de un bi-procesador y el sistema binúcleo no existe en este repositorio. |
| AC-43 | Verificación del mapa de memoria mediante simulación. Semana 14. | Individual | **Parcialmente cumplido** | `MemoriesTest` usa SystemC/`sc_start`, prueba límites de memoria y clasifica las cinco regiones del mapa definidas en [types.h](../../hardware/comun/tipos.h#L86). No demuestra que la CPU imponga permisos/regiones durante cada acceso; el mapa es descriptivo y no una MMU. |
| AC-44 | Generación de trazas VCD útiles. Semana 14; defensa visual. | Entrega final | **Cumplido y demostrado** | El runner crea la traza con `sc_create_vcd_trace_file` y registra reloj, fetch/execute, PC, registros, ALU, memoria y E/S en [ejecutor_bc8.cpp](../../tools/ejecutor_bc8.cpp#L84). En esta auditoría se ejecutó una compresión con `--trace`: se generó temporalmente un VCD de 525.603 bytes con `$enddefinitions`, `cpu_pc`, `imem_data`, `alu_result` e `io_write_enable`. Se eliminó el temporal al terminar. |
| AC-45 | Demostración funcional final del computador. Semana 15. | Entrega final | **Parcialmente cumplido** | `bc8` y [simulacion.cpp](../../sim/simulacion.cpp#L9) ofrecen ejecuciones reproducibles; `CompressorFirmwareTest`, `DecompressorFirmwareTest` y `CliFileSafetyTest` prueban el flujo por CPU. [AUDIT_03_COMPRESSION_ENGINE.md](AUDIT_03_COMPRESSION_ENGINE.md) documenta round-trips byte por byte y la CPU ejecutando RLE/RAW. Es una demostración individual, no la demostración final binúcleo solicitada. |
| AC-46 | Autoevaluación y documentación final. Evaluación oficial; semanas 14–15. | Entrega final | **Parcialmente cumplido** | Existen arquitectura, especificaciones, guías, estado y seis auditorías, incluida esta; se documentan límites reales. No se encontró un reporte personal de autoevaluación de curso ni evidencia de asistencia, participación o calificaciones, y el producto colectivo no está demostrado. Esos resultados académicos no pueden inferirse del código. |

### D. Discusiones socráticas (AC-47 a AC-49)

| ID | Requisito y fuente académica | Tipo | Clasificación | Evidencia, archivos, pruebas y límites |
|---|---|---|---|---|
| AC-47 | Discusión socrática I: fundamentos, ISA y direccionamiento; hito I. | Discusión | **No verificable con la información disponible** | Se dispone del cronograma en el adjunto, pero no de grabación, transcripción, presentación ni rúbrica completada. Los ADR ayudan a explicar decisiones, pero no prueban una discusión de al menos 8 minutos ni participación del equipo. No hay prueba de software aplicable. |
| AC-48 | Discusión socrática II: aritmética, lógica y pipeline; hito II. | Discusión | **No verificable con la información disponible** | El código y [CPU_PHASE7_PIPELINE.md](../CPU_PHASE7_PIPELINE.md) documentan diseño y métricas, pero no acreditan interacción, comparación oral de alternativas ni criterios de evaluación. No se proporcionó evidencia de la discusión. |
| AC-49 | Discusión socrática III: jerarquía de memoria, E/S y comunicación; hito III. | Discusión | **No verificable con la información disponible** | ByteStreamIO y el pipeline están documentados, pero no existen en los artefactos disponibles grabación, transcripción o evaluación de la discusión sobre conflictos binúcleo. No debe inferirse su realización a partir del producto. |

### E. Contenidos complementarios (AC-50 a AC-58)

| ID | Requisito y fuente académica | Tipo | Clasificación | Evidencia, archivos, pruebas y límites |
|---|---|---|---|---|
| AC-50 | IEEE-754 y operaciones de punto flotante. Unidad III; Foundations. | Teórico | **No verificable con la información disponible** | No se encontró FPU, tipos flotantes en el datapath ni instrucciones IEEE-754. La CPU de datos byte usa enteros de 8 bits. No se proporcionó evidencia de evaluación o discusión teórica; no se considera un módulo obligatorio del computador individual. |
| AC-51 | Multiplicación y división. Unidad III; Foundations. | Teórico/individual | **No verificable con la información disponible** | La ALU e ISA v2.1 implementan suma/resta, operaciones lógicas y comparación, pero no MUL/DIV; [ISA.md](../ISA.md#L23) enumera el repertorio. No hay pruebas de esas operaciones ni evidencia de que el proyecto exija implementarlas en el ISA minimalista. |
| AC-52 | BCD y otras representaciones numéricas. Unidad III. | Teórico | **No verificable con la información disponible** | No se encontró codificación BCD ni conversiones de representaciones en ISA/ALU. Tampoco hay evidencia académica externa sobre su estudio. Su ausencia de hardware no se clasifica como incumplimiento del computador si solo era contenido teórico. |
| AC-53 | Cachés, jerarquía y localidad. Unidad V; ComputerArchitecture §3.5. | Teórico | **No verificable con la información disponible** | El diseño contiene memorias de instrucciones y datos de 1 KiB, sin cachés ni niveles jerárquicos. [ARCHITECTURE.md](../ARCHITECTURE.md) documenta Harvard; no se aportó material de clase o discusión que demuestre el análisis teórico. No se recomienda añadir caché sin requisito explícito. |
| AC-54 | Memoria virtual, paginación, segmentación y traducción. Unidad V. | Teórico/integración | **No verificable con la información disponible** | No hay espacio virtual ni traducción de direcciones. El mapa físico y `get_region` no son memoria virtual. La protección MMU de integración se trata por separado en AC-32; no hay evidencia de curso que permita evaluar el aprendizaje teórico. |
| AC-55 | SIMD, paralelismo a nivel de datos/hilos, OpenMP y multithreading. Unidad IV; Parallelism & Performance. | Teórico | **No verificable con la información disponible** | El diseño actual es una CPU escalar, sin SIMD ni multithreading; ejecutar el algoritmo RLE en firmware no constituye esos mecanismos. No se encontró evidencia de evaluación teórica. La integración de dos CPUs sería otro requisito colectivo, no SIMD. |
| AC-56 | C, memoria, punteros y arreglos. ComputerArchitecture §3.1. | Teórico | **Parcialmente cumplido** | El código C++ utiliza arrays, punteros e interfaces de memoria, por ejemplo [RippleCarryAdder8](../../hardware/alu/sumador_acarreo.h#L26) y memorias con `std::array`. Esto evidencia conceptos afines implementados en C++, no aprendizaje o uso de C ni una evaluación del módulo académico. |
| AC-57 | RISC-V y relación con el ISA propio. ComputerArchitecture §3.2. | Teórico | **Parcialmente cumplido** | ByteCompress-8 define un ISA propio, de estilo Load/Store; [ISA.md](../ISA.md) y ADR-013 describen codificación y alternativas. No se implementa RISC-V, lo cual no es requisito literal según la transcripción. No hay comparación académica explícita con formatos, ensamblador o flujo de herramientas RISC-V. |
| AC-58 | Warehouse-Scale Computing y centros de datos/nube. ComputerArchitecture §3.7. | Teórico | **No verificable con la información disponible** | No hay módulo, arquitectura distribuida ni actividad de nube en el producto. La transcripción lo presenta como contenido formativo, no como obligación de implementación; no se proporcionaron evidencias de que se haya cubierto en clase. |

### Resumen de las 58 clasificaciones

| Clasificación | Cantidad |
|---|---:|
| Cumplido y demostrado | 23 |
| Parcialmente cumplido | 16 |
| Implementado, pero sin evidencia suficiente | 0 |
| Pendiente | 0 |
| No aplicable al computador individual | 7 |
| No verificable con la información disponible | 12 |
| **Total** | **58** |

El cero en “Pendiente” no significa que la asignatura completa esté terminada:
las siete filas de integración están marcadas como no aplicables a la CPU
individual, pero permanecen pendientes para el producto colectivo. AC-27 se
marca no verificable porque falta el computador del compañero y cualquier
artefacto de integración externo.

## 6. Requisitos del computador individual

Para los puntos AC-01–AC-26, 20 están cumplidos y demostrados y 6 son
parciales. Este conteo agrupa requisitos de distinta importancia y no es una
nota ni un porcentaje.

El resultado más sólido corresponde al núcleo individual: módulos conectados,
ISA formal y decodificador, banco de registros, ALU, memorias, control
sincronizado, saltos, pila, pipeline y periférico. Los tests ejecutan
programas ensamblados en una CPU SystemC real, no solo funciones aisladas.

Las diferencias académicas/técnicas que deben exponerse en una defensa son:

1. **Semana 1:** arquitectura modular existente, pero sin un módulo SystemC
   superior llamado `Computer`; el testbench conecta los módulos desde
   `sc_main`.
2. **Semana 2:** `FullAdder` y `RippleCarryAdder8` son estructurales y están
   probados; no forman el datapath temporal de la CPU. La ALU integrada calcula
   mediante evaluación funcional C++.
3. **Semana 5:** el ISA usa datos de 8 bits y direcciones de 10 bits, pero
   instrucciones variables de 1–3 bytes. Esto debe distinguirse de “instrucción
   de 8 bits”; el decodificador sí extrae y valida los campos reales.
4. **Semana 6:** la unidad de control está incorporada en `Cpu`, no aislada en
   una clase `ControlUnit`.
5. **Semana 7:** se implementan direccionamientos inmediato, registro,
   directo e indirecto, además de ramas; no todos los modos de direccionamiento
   enumerados en el contenido general.
6. **Semana 8:** existe solapamiento F/D–EX demostrado, con estado interetapa
   de una entrada. Es un pipeline de dos etapas lógicas; Execute sigue siendo
   multiciclo, sin forwarding ni predicción.

## 7. Requisitos de integración binúcleo

No se encontró una segunda CPU, módulo superior de integración, RAM compartida,
bus multi-maestro, árbitro, MMU_Lite ni controlador de interrupciones. La
arquitectura documentada es intencionalmente mononúcleo. Por ello, no se deben
presentar como cumplidas por inferencia a partir de la CPU individual las
semanas 9–12.

Para verificar la integración se requiere como mínimo el código o repositorio
del computador del compañero, el top-level SystemC que instancia ambos,
pruebas de memoria/bus compartidos, solicitudes concurrentes, política de
arbitraje y evidencias de la protección/interrupciones planteadas. Ninguno de
esos artefactos fue suministrado para esta auditoría.

## 8. Contenidos teóricos y discusiones socráticas

En los puntos IEEE-754, BCD, memoria virtual, jerarquía/cachés, paralelismo y
Warehouse-Scale Computing, la revisión del código permite identificar que no
son componentes del computador actual, pero no permite probar si el contenido
se estudió o evaluó. No se recomienda añadir hardware por el solo hecho de que
aparezca en el temario.

La ISA documentada es propia y de estilo Load/Store; eso permite explicar su
relación con conceptos de ISA/RISC, pero no demuestra que ByteCompress-8 sea
RISC-V ni que se haya realizado la comparación académica. Del mismo modo, el
código C++ contiene arrays y punteros, pero no acredita aprendizaje de C.

No hay evidencia de los tres encuentros socráticos. ADRs y documentación
pueden ayudar a prepararlos, pero no prueban su duración, interacción, dominio
individual o calificación.

## 9. Requisitos de entrega final

Hay una ruta individual reproducible: compilar `bc8`, comprimir, validar,
descomprimir y comparar archivos; el firmware ejecuta los algoritmos RLE/RAW
en la CPU. En esta auditoría se construyeron los targets actuales y pasó la
regresión completa. También se generó una traza VCD real con señales de CPU,
memoria, ALU y E/S.

La documentación actual detalla la CLI, la arquitectura, las métricas y
limitaciones. Esto respalda la demostración del computador individual, pero
no satisface por sí solo la demostración binúcleo ni un reporte personal de
autoevaluación. La asistencia, participación y notas del curso quedan fuera
de lo verificable desde el repositorio.

## 10. Evidencias técnicas y pruebas

### Build y suite completa ejecutados

Desde Ubuntu/WSL y la raíz del proyecto:

```bash
cmake --build build-linux -j2
ctest --test-dir build-linux --output-on-failure
```

La compilación terminó correctamente y CTest aprobó **18/18**: `SanityTest`,
`SystemCEnvIntegrationTest`, `FullAdderTest`, `RippleCarryAdder8Test`,
`Adder8Test`, `RegisterBankTest`, `MemoriesTest`, `Alu8Test`, `DecoderTest`,
`CpuTest`, `CpuAddressRegisterIncrementTest`, `Bc8FormatTest`,
`CompressorFirmwareTest`, `DecompressorFirmwareTest`, `CpuPipelineTest`,
`ByteStreamIOTest`, `ByteStreamIOCpuIntegrationTest` y `CliFileSafetyTest`.

Pruebas detalladas adicionales, también ejecutadas:

- `ctest --test-dir build-linux -R Alu8Test -V`: 395.776 vectores puros y
  32 casos SystemC; cero discrepancias.
- `ctest --test-dir build-linux -R Adder8Test -V`: 262.144 vectores
  exhaustivos de suma/resta; todos correctos.
- `ctest --test-dir build-linux -R RippleCarryAdder8Test -V`: nueve casos
  estructurales; todos correctos.
- `ctest --test-dir build-linux -R CpuPipelineTest -V`: equivalencia final;
  38 ciclos segmentados frente a 62 seriales.
- CLI de compresión con `--trace`: VCD temporal de 525.603 bytes. Se comprobaron
  `$enddefinitions`, `cpu_pc`, `imem_data`, `alu_result` e `io_write_enable`;
  el archivo temporal se eliminó después.

Los tests pueden localizarse en [tests/CMakeLists.txt](../../tests/CMakeLists.txt)
y en [`tests/unit`](../../tests/unit). La suite completa acredita las pruebas
registradas, no cobertura exhaustiva de todas las señales, temporizaciones o
interacciones posibles.

### Verificación de responsabilidades host/CPU

El resultado funcional de compresión no se tomó aisladamente como prueba. El
runner ensambla y carga el firmware en InstructionMemory, conecta la CPU y
ByteStreamIO, avanza `sc_start` y drena/llena las FIFO. La
[auditoría del motor](AUDIT_03_COMPRESSION_ENGINE.md) aporta round-trips
byte por byte, modos RAW/RLE, ciclos y trazas; la
[auditoría de robustez](AUDIT_05_FORMAT_ROBUSTNESS.md) aporta casos de
contenedores inválidos y una limitación confirmada por ausencia de checksum.

## 11. Discrepancias entre programa e implementación

- **Top-level:** testbench de integración en `sc_main` frente al módulo
  `Computer` propuesto por la semana 1.
- **Aritmética estructural:** módulos `FullAdder`/ripple completos, pero
  separados de la ruta temporal de la ALU/CPU.
- **Granularidad ISA:** datos de 8 bits con codificación de instrucción
  variable de 1–3 bytes; no es una instrucción fija de 8 bits.
- **Unidad de control:** FSM embebida en `Cpu`, sin bloque independiente.
- **Alcance de direccionamiento:** cubre modos necesarios para el ISA
  minimalista, no toda la taxonomía general del programa.
- **Pipeline:** dos etapas lógicas con un paquete de una entrada y EX
  multiciclo; no equivale a throughput de una instrucción por ciclo.
- **Protección:** mapa y comprobación de límites, sin MMU, permisos ni
  aislamiento.
- **Integración:** sin segundo núcleo, arbitraje, memoria compartida ni
  interrupciones.
- **Métricas:** ciclos, tiempo simulado derivado del periodo, tiempo de pared y
  ratio de compresión disponibles; faltan métricas detalladas de E/S y
  comparación binúcleo.
- **Evidencia académica:** documentos de diseño no sustituyen grabaciones,
  evaluación de discusiones ni autoevaluación personal.

## 12. Requisitos pendientes y no demostrados

### Pendientes para el proyecto colectivo

- Obtener y conectar el computador del compañero en un top-level de dos
  núcleos.
- Implementar y probar memoria/bus compartidos y árbitro req/grant con
  conflictos y stalls reproducibles.
- Resolver el alcance académico de MMU_Lite/protección y del controlador de
  interrupciones, incluida selección del núcleo, ISR y contexto.
- Ejecutar la demostración final del sistema integrado.

La matriz marca estas áreas como no aplicables al computador individual o no
verificables porque ese fue el alcance solicitado por la clasificación; eso
**no** significa que el entregable binúcleo ya esté terminado.

### No verificable sin evidencia de curso/equipo

- Desarrollo y evaluación de las discusiones socráticas I–III.
- Reflexión ética, mapa conceptual y autoevaluación.
- Dominio de contenidos teóricos complementarios.
- Participación, asistencia y evaluación individual.
- Integración de código externo del compañero.

## 13. Limitaciones de esta auditoría

1. Los documentos académicos originales no están en el repositorio; se usó la
   transcripción del adjunto del usuario.
2. No se tuvo acceso al computador/repo del compañero, grabaciones de
   discusiones ni resultados de evaluación personal.
3. Las pruebas funcionales comprueban casos representativos y varios espacios
   exhaustivos de la ALU/decodificador; no constituyen una prueba formal del
   sistema entero.
4. No se sintetizó RTL ni se evaluó temporización física. Los ciclos son de
   simulación SystemC, no rendimiento de silicio.
5. El pipeline se comparó con un modo serial de referencia para un programa
   de prueba; 38/62 ciclos no es una medida general de IPC.
6. No se considera evidencia de memoria protegida la mera existencia del mapa
   de regiones o de una señal de fuera de rango no consumida por la CPU.

## 14. Recomendaciones priorizadas

### Prioridad crítica

- Antes de afirmar que el proyecto completo de la asignatura está listo,
  resolver con el equipo/docente el entregable de dos núcleos y aportar la
  integración reproducible. Una sola CPU funcional no lo reemplaza.
- Aclarar y documentar si la rúbrica espera que el `RippleCarryAdder8`
  estructural alimente la ALU. Si sí, falta conectar y probar esa ruta; si no,
  defender explícitamente la separación pedagógica entre sumador estructural
  y ALU funcional.

### Prioridad alta

- Para el sistema colectivo, implementar y verificar el árbitro, memoria
  compartida, conflictos/stalls y el alcance requerido de MMU/interrupciones;
  mantener separadas las pruebas de CPU individual y de integración.
- Preparar evidencia de las discusiones socráticas y la autoevaluación en el
  formato que exija el curso. No se puede reconstruir esa evidencia desde el
  código.
- Confirmar con el docente que instrucciones de longitud variable de 1–3
  bytes satisfacen la formulación “ISA minimalista de 8 bits” de la semana 5;
  la anchura de datos sí es de 8 bits.

### Prioridad media

- Añadir/registrar métricas reproducibles de transferencias y latencia de
  ByteStreamIO, y definir cargas comparables para rendimiento; no presentar el
  ratio de compresión como benchmark arquitectónico completo.
- Presentar el mapa de memoria como convención de software y no como
  protección; si se solicita protección, comprobarla desde las transacciones
  reales de CPU.
- Documentar el límite de `PipelineEntry` como estado interetapa y ampliar la
  comparación de hazards/cargas si la evaluación requiere más que el caso
  diferencial actual.

### Prioridad complementaria

- Preparar una explicación conceptual de bases numéricas, aritmética firmada,
  IEEE-754, BCD, jerarquía/localidad, memoria virtual, SIMD/multithreading,
  RISC-V y Warehouse-Scale Computing de acuerdo con el temario.
- Si se requiere reflexión de “mente de arquitecto”, preservar mapa
  conceptual, análisis ético, alternativas y justificaciones como productos
  académicos. No implica implementar esos temas como hardware.

## 15. Conclusión general

**ByteCompress-8 está sustancialmente implementado y demostrado como
computador individual, pero no se puede declarar completo respecto a todo el
programa académico transcrito.**

- **Computador individual:** 20 de los 26 puntos AC-01–AC-26 están cumplidos y
  demostrados; seis son parciales. La CPU SystemC, la ISA propia, el datapath
  funcional, memorias, E/S, pila y ejecución RLE/RAW cuentan con pruebas. La
  principal diferencia que debe aclararse es que el sumador ripple estructural
  no alimenta la ALU integrada.
- **Semanas 1–8:** se demuestran la mayor parte de los componentes y su
  ejecución sincronizada. Las salvedades concretas son el módulo superior
  `Computer`, la integración estructural del sumador, la diferencia entre
  anchura de datos e instrucciones, y el subconjunto de modos de
  direccionamiento. La semana 8 sí tiene un pipeline real de dos etapas
  lógicas F/D–EX y una comparación diferencial 38/62 ciclos.
- **Integración binúcleo:** no está demostrada ni presente en este repositorio.
  La CPU individual no satisface memoria compartida, bus/árbitro, stalls
  multi-maestro, MMU_Lite, interrupciones ni la demo de dos computadores. Falta
  el código del compañero para verificar la integración externa.
- **Teoría y discusiones:** IEEE-754, BCD, jerarquía/cachés, memoria virtual,
  SIMD/multithreading, RISC-V literal y computación a gran escala no deben
  convertirse automáticamente en módulos del computador. No hay, sin embargo,
  evidencia de aula suficiente para afirmar que se cubrieron las discusiones,
  reflexiones y evaluaciones personales.
- **Entrega individual:** están demostrados build, 18/18 tests, round-trips
  ejecutados por CPU, métricas básicas, CLI y una traza VCD real con señales
  útiles. No hay demostración binúcleo ni autoevaluación académica verificable.
- **Defendibilidad:** el computador individual es defendible con evidencia
  técnica sólida si se exponen sus límites sin exagerar. No es defendible
  afirmar que el proyecto colectivo completo está terminado hasta aportar y
  probar la integración binúcleo y las evidencias académicas faltantes.

El resumen cuantitativo de las 58 filas es **23 cumplidas y demostradas, 16
parciales, 7 no aplicables a la CPU individual y 12 no verificables**. No se
calcula un porcentaje global: las categorías mezclan hardware individual,
integración, teoría, discusiones y entrega final, que no son equivalentes.
