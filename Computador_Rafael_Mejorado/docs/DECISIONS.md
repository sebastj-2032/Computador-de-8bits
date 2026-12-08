# Registro de Decisiones y Diagnóstico Técnico (ADR)

Este documento registra formalmente el estado, la justificación y las limitaciones de las decisiones técnicas y arquitectónicas tomadas durante el desarrollo de **ByteCompress-8**.

---

## 1. Decisiones Arquitectónicas Aprobadas

### ADR-001: Procesador Mononúcleo Estricto
- **Estado**: Aprobado (Fase 1).
- **Contexto**: El computador ByteCompress-8 se concibe como un procesador virtual de propósito específico para compresión/descompresión.
- **Decisión**: El diseño cuenta con exactamente **una sola CPU**. No se implementan núcleos secundarios ni mecanismos multiprocesador.
- **Justificación**: Cumplimiento directo de la Regla de Oro (Sección 1), evitando sobreingeniería y complejidad innecesaria.

### ADR-002: Organización Harvard con 1 KiB de Instrucciones y 1 KiB de Datos
- **Estado**: Aprobado (Fase 1).
- **Contexto**: Separación física entre código y datos.
- **Decisión**: Se implementan dos memorias independientes de 1024 bytes (1 KiB) cada una, ambas direccionadas mediante un espacio de 10 bits (`0x000` a `0x3FF`).
- **Justificación**: Elimina la contienda de bus entre la fase de búsqueda de instrucción (*fetch*) y el acceso a datos en memoria de datos (*memory access*), optimizando el ciclo de ejecución en SystemC.

### ADR-003: Arquitectura RISC Load-Store con 4 Registros Generales
- **Estado**: Aprobado (Fase 1).
- **Contexto**: Definición de la interacción entre ALU, registros y memoria.
- **Decisión**: La ALU opera exclusivamente sobre el banco de 4 registros de 8 bits (`R0`, `R1`, `R2`, `R3`). El acceso a la RAM de 1 KiB se realiza únicamente mediante instrucciones explícitas `LOAD` y `STORE`.
- **Justificación**: Mantiene una lógica de control predecible, ortogonal y fácilmente verificable mediante pruebas unitarias modulares.

### ADR-004: Entrada/Salida Aislada y Periférico `ByteStreamIO`
- **Estado**: Aprobado (Fase 1).
- **Contexto**: Comunicación de flujos de datos sin invadir el espacio de memoria RAM de 1 KiB.
- **Decisión**: Utilizar instrucciones `IN` y `OUT` con direccionamiento de puertos dedicado para comunicarse con el periférico `ByteStreamIO`.
- **Justificación**: Preserva los 1024 bytes de RAM exclusivamente para búferes de compresión, diccionarios y la pila del procesador.

### ADR-007: Modelado Dual de la Aritmética de 8 Bits (`FullAdder`, `RippleCarryAdder8` y `Adder8`)
- **Estado**: Aprobado (Fase 2).
- **Contexto**: El programa académico requiere estudiar circuitos combinacionales elementales (sumador completo de 1 bit), su interconexión estructural en cascada de acarreo (Ripple-Carry) y su integración en la unidad funcional de la CPU.
- **Decisión**:
  1. Se implementó `FullAdder` (`hardware/alu/sumador_completo.h`) como celda combinacional fundamental de 1 bit con compuertas booleanas básicas.
  2. Se implementó `RippleCarryAdder8` (`hardware/alu/sumador_acarreo.h`) como modelo estructural que instancia 8 celdas `FullAdder` interconectadas por señales internas `sc_signal<bool>`.
  3. Se implementó `Adder8` (`hardware/alu/sumador_8bits.h`) como módulo funcional de alto rendimiento y evaluación inmediata para la ALU.
- **Justificación**: Proporciona el máximo rigor pedagógico sin sacrificar rendimiento en simulación ni pruebas masivas.

### ADR-008: Manejo Integrado de Suma/Resta en Complemento a Dos y Banderas Z, C, N, V
- **Estado**: Aprobado (Fase 2).
- **Contexto**: La ALU necesita ejecutar sumas (`ADD`, `ADC`) y restas/comparaciones (`SUB`, `SBC`, `CMP`), calculando banderas.
- **Decisión**: Unificación de la lógica mediante inversión del operando $B$ y conmutación del acarreo inicial ($C_{\text{in\_eff}} = \text{sub} \ ? \ !\text{cin} \ : \ \text{cin}$). Cálculo canónico de banderas ($Z, C, N$ y $V = C_6 \oplus C_7$).
- **Justificación**: Reutilización óptima de hardware con 262,144 vectores de prueba exhaustivos 100% aprobados.
- **Nota (Fase 4)**: el alcance efectivamente implementado en la ALU se define en ADR-011. `ADC`, `SBC` y la bandera `V` quedan pendientes de incorporación; `Adder8` conserva internamente la capacidad de calcularlas.

### ADR-009: Banco de Registros Heterogéneo y Manejo Estricto de 8 vs 10 Bits
- **Estado**: Aprobado (Fase 3). **Enmendado por ADR-012 / D-8 (16-nov-2026)**.
- **Contexto**: ByteCompress-8 manipula datos de 8 bits y direcciones de 10 bits.
- **Decisión**:
  - GPRs (`R0-R3`): 8 bits estrictos (`bc8::data_t`). Todo valor $> 255$ se trunca a 8 bits.
  - Registros de Dirección (`AR0, AR1`): 10 bits estrictos (`bc8::addr_t`, rango `0x000 - 0x3FF`).
  - Punteros Especiales (`SP, PC`): 10 bits estrictos. `SP` inicia en **`0x200`** (pila vacía; centinela un byte por encima de `STACK_END = 0x1FF`) y soporta decremento (`sp_dec` para PUSH) e incremento (`sp_inc` para POP). `PC` inicia en `0x000` y soporta incremento secuencial (`pc_inc`) y saltos arbitrarios (`pc_write_en`).
  - Banderas: `Z, C, N` (y `V`).
  - Desacoplamiento de procesos SystemC: `sync_update` maneja escrituras síncronas y salidas de estado sin compartir puertos con `comb_read`, evitando colisiones de *multiple drivers* (E115).
- **Justificación**: Garantiza que registros de 8 y 10 bits no sean intercambiables por error en el hardware simulado.
- **Enmienda (ADR-012 / D-8, 16-nov-2026)**: el valor original era `0x1FF`. Se cambia a **`0x200`** para que la pila descendente llena con pre-decremento use los 128 bytes (`0x180–0x1FF`) y `SP=0x200` sea el centinela inequívoco de pila vacía. La sincronización de `hardware/comun/tipos.h`, el reset de `RegisterBank` y su prueba se completó durante la Fase 6.

### ADR-010: Memorias Harvard Independientes con Segmentación y Eventos de Notificación
- **Estado**: Aprobado (Fase 3).
- **Contexto**: La arquitectura requiere 1 KiB de Instrucciones y 1 KiB de Datos físicamente independientes, con mapa de datos predeterminado y mecanismo de carga de programas.
- **Decisión**:
  - `InstructionMemory`: 1 KiB de almacenamiento protegido. Cuenta con métodos de carga `load_program` y evento `mem_update_event` que refresca lecturas sin retardos espurios.
  - `DataMemory`: 1 KiB de RAM síncrona. Implementa la segmentación formal en 5 regiones contiguas:
    - `0x000 - 0x080`: Buffer de Entrada (129 bytes).
    - `0x081 - 0x101`: Buffer de Salida (129 bytes).
    - `0x102 - 0x17F`: Metadatos y Variables (126 bytes).
    - `0x180 - 0x1FF`: Pila (128 bytes; `SP=0x200` vacía, `SP=0x180` llena; el centinela `0x200` pertenece a `FREE_SPACE` y no se accede en operaciones válidas).
    - `0x200 - 0x3FF`: Espacio Libre (512 bytes).
    - Total: 1024 bytes.
  - Rechazo estricto y reporte de error para cualquier dirección $\ge 1024$.
- **Justificación**: Aislamiento físico absoluto verificado experimentalmente. Permite a la CPU realizar búsquedas de instrucción y accesos a RAM en el mismo ciclo de reloj.

### ADR-011: ALU de 8 bits con Convención C = Préstamo y Banderas Z, C, N
- **Estado**: Aprobado (Fase 4).
- **Contexto**: La CPU requiere una unidad aritmético-lógica de 8 bits que ejecute las operaciones aritméticas, lógicas y de comparación de la fase, reutilizando la aritmética ya validada y definiendo una semántica de banderas única para todo el procesador.
- **Decisión**:
  - Implementar `bc8::Alu8` en `hardware/alu/alu.h` como módulo combinacional puro.
  - Interfaz: entradas `operand_a`, `operand_b` (`data_t`, 8 bits) y `alu_op` (`alu_op_t`, 4 bits); salidas `result` (`data_t`) y `flag_z`, `flag_c`, `flag_n` (`bool`).
  - Definir `alu_op_t` y el enum `AluOp` en `hardware/comun/tipos.h`, con los códigos `0x0` a `0x8` para ADD, SUB, INC, DEC, AND, OR, XOR, NOT y CMP. Los códigos `0x9` a `0xF` quedan reservados y producen un NOP determinista (`result = 0x00`, `Z=1`, `C=0`, `N=0`).
  - Reutilizar `Adder8::evaluate_logic` para ADD, SUB, INC, DEC y CMP, evitando duplicar la aritmética de complemento a dos ya validada con 262,144 vectores.
  - Convención de Carry/Borrow, única para todo el procesador:
    - `ADD` e `INC`: `C=1` si hay acarreo sin signo fuera del bit 7 (`ADD`: $A+B>255$; `INC`: $A=255$).
    - `SUB`, `DEC` y `CMP`: `C=1` si hay préstamo sin signo. En `SUB`/`CMP`, esto equivale a $A<B$; en `DEC`, a $A=0$.
    - `AND`, `OR`, `XOR` y `NOT`: `C=0`.
    - Esta convención coincide con la salida `cout` de `Adder8` en modo resta y con la definición de `C` de `docs/ISA.md`.
  - `Z=1` si el resultado es `0x00`; `N` es el bit 7 del resultado. Ambas se calculan para las nueve operaciones.
  - `CMP` realiza la misma operación que `SUB` y produce el resultado de la resta, pero la CPU debe inhibir la escritura del registro destino.
  - `INC`, `DEC` y `NOT` ignoran `operand_b`.
  - No se implementa `V` en esta fase. El desbordamiento con signo no se expone; por tanto, el ordenamiento con signo no puede resolverse solo con `Z`, `C` y `N`. `CMP` queda definido para comparaciones sin signo: $A<B \Leftrightarrow C=1$; $A=B \Leftrightarrow Z=1$; $A>B \Leftrightarrow C=0 \land Z=0$.
  - No se implementan `ADC`, `SBC`, `SHL` ni `SHR` en la Fase 4. El selector de 4 bits deja espacio para incorporarlas cuando la ISA y la CPU las requieran.
  - Implementar un único `SC_METHOD(compute)`, sensible a las tres entradas, asignando todas las salidas en cada ejecución para evitar latches y colisiones de drivers.
- **Verificación**: `Alu8Test` (`tests/unit/prueba_alu.cpp`) con **395,776 vectores** contra un modelo de referencia C++ independiente, más **32 casos dirigidos** a través de los puertos SystemC reales.
- **Justificación**: Reutiliza el sumador validado, fija una semántica de banderas coherente y documentada, y mantiene la ALU como un bloque independiente y verificable listo para integrarse en la Fase 5.

---

## 2. Decisiones Arquitectónicas Aprobadas para la Fase 5

### ADR-005: Formato de Codificación de Instrucción de 16 Bits
- **Estado**: Aprobado históricamente el 16-nov-2026; **supersedido por ADR-013** el 16-nov-2026.
- **Contexto**: El direccionamiento de 10 bits exige al menos 10 bits para saltos (`JMP addr10`) o cargas de memoria directa (`LOAD Rd, [addr10]`). `InstructionMemory` es byte-addressed y su `read_word` ya es little-endian; `RegisterBank` solo implementa `pc_inc` (+1).
- **Decisión**:
  - Longitud **fija de 16 bits** (2 bytes), almacenada **little-endian**: `mem[A]=W[7:0]`, `mem[A+1]=W[15:8]`. Capacidad física: 512 palabras; **511 inicios válidos** (`0x000–0x3FC`).
  - **Clase de 4 bits** en `W[15:12]` y **payload de 12 bits** con formato por clase: `0x0` ALU, `0x1` `LDI`, `0x2` `LOAD` indirecto, `0x3` `LOAD` directo, `0x4` `STORE` indirecto, `0x5` `STORE` directo, `0x6` `SETAR`, `0x7` `MOV`, `0x8` `JMP`, `0x9` `Jcc`, `0xA` `CALL`, `0xB` `RET`, `0xC` `IN`, `0xD` `OUT`, `0xE` `PUSH`/`POP`, `0xF` `NOP`/`HALT`.
  - La dirección de 10 bits ocupa siempre `W[9:0]`; el inmediato/puerto de 8 bits, `W[7:0]`. El subopcode ALU es el valor nativo de `AluOp` (`ADD=0x0` … `CMP=0x8`); `0x9–0xF` quedan reservados e inválidos.
  - Búsqueda en **dos ciclos** con dos pulsos de `pc_inc` (un byte por ciclo); al terminar, `PC = dirección + 2`. No requiere modificar el hardware existente.
  - **Límite superior**: la última instrucción válida empieza en `0x3FC`; `0x3FE–0x3FF` quedan reservados y no ejecutables (relleno defensivo `HALT`); cualquier fetch con `PC > 0x3FC` produce `instruction_address_error` + `HALT` sin leer memoria ni envolver el PC; el cargador admite como máximo 1022 bytes (`0x000–0x3FD`); los destinos de salto son pares y `≤ 0x3FC`; `CALL` exige sitio `≤ 0x3FA`.
  - **Canonicidad**: los bits no asignados por el formato valen `0`; el subopcode ALU debe ser `0x0–0x8`; `INC`/`DEC`/`NOT` exigen `Rs=00`; sistema `0x0/0x1`; `PUSH`/`POP` `00/01`. Cualquier codificación no canónica produce `instruction_error` + `HALT` sin escribir registros, memoria, banderas, `SP` ni `PC`.
- **Mapa de opcodes**: 16 clases asignadas; ALU `0x0–0x8`; `Jcc` `00=JZ`, `01=JNZ`, `10=JC`, `11=JNC`; sistema `0x0=NOP`, `0x1=HALT`; `PUSH`/`POP` `00/01`. Vectores dorados en `docs/ISA.md` §5.5.
- **Alternativas descartadas**: 8 bits fijos (no cabe `addr10`), 32 bits fijos (duplica búsqueda y reduce a 256 instrucciones), 8/16 variable (exige estado de prefetch y PC no regular).
- **Impacto**: Define el decodificador y el mapa de opcodes de la Fase 5. Todas las clases quedan asignadas; el crecimiento futuro se hará por subopcodes (ALU `0x9–0xF`, sistema `0x2–0xF`, `PUSH`/`POP` con `W[11:10]=10` y `11`).
- **Verificación**: 25/25 codificaciones de referencia correctas; 19.607 palabras canónicas de 65.536; unicidad de decodificación demostrada en §3.6.1.

### ADR-013: ISA de Longitud Variable de 1, 2 y 3 Bytes
- **Estado**: **Aprobado** (Fase 5, 16-nov-2026). Enmienda y supersede el formato de ADR-005; no altera la arquitectura de datos, memorias, registros ni la convención de pila ADR-012.
- **Contexto**: El objetivo explícito de la Fase 5 requiere instrucciones de 1/2/3 bytes con longitud codificada en los dos bits superiores del primer byte. El prototipo existente ya cubría ese formato, pero no era la ISA normativa.
- **Decisión**:
  - `b0[7:6]`: `00`=1 byte, `01`=2 bytes, `10`=3 bytes, `11`=inválido. `b0[5:2]` selecciona un opcode dentro del espacio independiente de cada longitud.
  - Payload de 2 bytes: 10 bits `{b0[1:0], b1}`. Payload de 3 bytes: 18 bits `{b0[1:0], b1, b2}`. Las instrucciones no se alinean; el PC avanza según la longitud decodificada.
  - Los GPR mantienen ancho de 8 bits y se codifican con 2 bits; AR0/AR1 mantienen ancho de 10 bits y se seleccionan con 1 bit. `LDI10` tiene opcodes separados para cada AR. Los accesos directos `LOAD`/`STORE` son de 3 bytes; los indirectos son de 2.
  - La imagen ejecutable ocupa `0x000–0x3FE` (máximo 1023 bytes); `0x3FF` es centinela no ejecutable. Una instrucción debe caber íntegramente en el rango. Los destinos de control deben estar dentro del rango, y el ensamblador/cargador debe verificar que apunten a inicios reales de instrucción.
  - `CALL` sigue siendo de 2 bytes y guarda `PC+2`; la pila, el orden little-endian del retorno, sus límites y atomicidad siguen ADR-012.
  - Los bits reservados deben ser cero. Los opcodes/subopcodes no asignados y los campos no canónicos son inválidos; no se interpretan como NOP.
  - La tabla ALU de la ISA (ADD, SUB, AND, OR, XOR, CMP) no tiene los mismos valores que `bc8::AluOp`; la conversión explícita `bc8::isa::to_hardware_alu_op` evita usar por error el subopcode como selector hardware.
- **Alternativas consideradas**: conservar el formato fijo de 16 bits (más simple y con accesos directos menores, pero incumple la longitud variable solicitada); 8 bits fijos (no representa dirección de 10 bits); 32 bits fijos (innecesariamente grande). Se acepta la complejidad de fetch variable y el coste de 3 bytes para acceso directo como consecuencias explícitas.
- **Consecuencias/limitaciones**: al no haber alineación ni mapa arquitectónico de inicios, la CPU no puede detectar por sí sola un salto a un byte interno; el ensamblador y el cargador deben validar todos los destinos. El fetch debe comprobar el rango antes de leer e incrementar el PC exactamente 1, 2 o 3 veces, sin envolverlo.
- **Especificación normativa**: `docs/ISA.md` y `docs/ISA_PHASE5_VARIABLE.md`.
- **Verificación**: `DecoderTest` recorre las combinaciones de los tres espacios de codificación, direcciones/inmediatos/puertos, canonicidad y truncamiento; prueba además ensamblador→decodificador y límites de memoria. El ensamblador no es un cargador ni ejecuta instrucciones.

### ADR-014: Incremento de Registro de Dirección para Recorrer Buffers
- **Estado**: **Aprobado por el usuario** (Fase 9, 17-nov-2026).
- **Contexto**: la ISA v2.0 podía cargar una constante en AR0/AR1 y acceder indirectamente, pero no podía avanzar un puntero en tiempo de ejecución. Esto bloqueaba el recorrido de bloques de hasta 128 bytes requerido por RLE, sin modificar instrucciones ni memoria desde el host.
- **Decisión**: asignar el opcode de 1 byte `0x8` a `INC ARx`; `R[0]` selecciona AR0/AR1 y `R[1]` debe ser cero. La operación suma uno en 10 bits módulo 1024, no altera flags y usa el camino síncrono existente de escritura AR.
- **Alternativas consideradas**: `ADD10 ARx,imm8` sería más general, pero ocupa más bytes y lógica; mantener la ISA obliga a código desenrollado especializado o impide el direccionamiento dinámico. Se elige `INC ARx` como la menor extensión suficiente para los buffers secuenciales.
- **Impacto**: formato de instrucción, bancos, memoria y CPU siguen con sus anchos y organización; la ISA es ahora v2.1 aditiva. Los opcodes de 1 byte `0x9–0xF` siguen reservados. El código previo conserva sus codificaciones.
- **Verificación**: pruebas de decodificador/ensamblador y ejecución real que recorre dos bytes en RAM y comprueba el wrap `0x3FF→0x000`.

### ADR-012: Convención de Pila y CALL/RET
- **Estado**: **Aprobado (Fase 5, 16-nov-2026)**. Informe histórico completo: `docs/history/ARCHITECTURE_DECISIONS_PHASE5.md` §4–§5.
- **Vigencia tras ADR-013**: siguen vigentes la pila descendente, los rangos de `SP`, el orden little-endian, la atomicidad y los límites de memoria de pila. Se superseden las restricciones de alineación/paridad y los límites de código de la propuesta fija: la ISA actual admite destinos y retornos de byte `0x000–0x3FE`, y `CALL` guarda `PC+len` (para esta codificación, `len=2`). La especificación normativa es `docs/ISA_PHASE5_VARIABLE.md`.
- **Contexto**: El PC es de 10 bits y la memoria de datos de 8 bits. La pila ocupa `0x180–0x1FF` (128 bytes). `RegisterBank` solo ofrece `sp_inc`/`sp_dec`; `DataMemory` no valida la región de pila.
- **Decisión**:
  - Pila **descendente llena**: `SP` apunta a la cima. Pila vacía = `0x200` (un byte por encima de `STACK_END`); pila llena = `0x180` (128 bytes ocupados). `0x17F` queda fuera y solo se alcanzaría con un `PUSH` ilegal.
  - `PUSH`: `SP ← SP−1`; `mem[SP] ← Rs`. Válido si `SP ≥ 0x181`.
  - `POP`: `Rd ← mem[SP]`; `SP ← SP+1`. Válido si `SP ≤ 0x1FF`.
  - `CALL`: `ret = PC+2`; empuja `ret[9:8]` en `SP−1` y luego `ret[7:0]` en `SP−2`; `SP ← SP−2`; salta a `addr10`. Válido si `SP ≥ 0x182`, el destino y el retorno son `≤ 0x3FE` (sitio `≤ 0x3FC`).
  - `RET`: lee `lo` en `SP` y `hi` en `SP+1` **sin cambiar `SP`**; valida `hi[7:2]=0` y dirección `≤ 0x3FE`; entonces `SP ← SP+2` y `PC ← {hi[1:0], lo}`. Válido si `SP ≤ 0x1FE`.
  - **Atomicidad**: `CALL` valida espacio, destino y retorno antes de escribir; `RET` lee ambos bytes y valida antes de comprometer `SP`/`PC`. Un fallo no escribe memoria ni cambia `SP`/`PC`.
  - Violación → `stack_error` + `HALT`, sin acceso inválido ni recuperación automática.
  - Profundidad máxima: **64 llamadas** anidadas (128 bytes compartidos con `PUSH` de datos).
- **Enmienda**: `SP` inicial pasa de `0x1FF` a `0x200`, lo que modifica **ADR-009**, `DataMemoryMap::STACK_INIT_SP`, el reset de `RegisterBank` y una prueba. **Decisión aprobada y sincronizada durante la Fase 6**.
- **Casos límite vigentes tras ADR-013**: `CALL` en `0x3FD` produciría retorno `0x3FF` y se rechaza; `CALL` en `0x3FC` puede retornar a `0x3FE`; destinos y retornos no requieren alineación; `0x3FF` es centinela.
- **Verificación**: 19 escenarios de la matriz §5.6 (PUSH/POP, CALL/RET consecutivos, anidamiento hasta 64, límites exactos, errores y atomicidad) coinciden con el modelo de referencia.

---

## 3. Plan de Integración con la CPU (borrador histórico)

El sistema de almacenamiento y la ALU desarrollados en las Fases 3 y 4 se conectarán con la CPU de la siguiente manera:

> **Nota de vigencia**: el plan siguiente se redactó para el formato fijo de ADR-005 y no es una receta vigente. ADR-013 lo supersede con instrucciones de 1/2/3 bytes; use `docs/ISA_PHASE5_VARIABLE.md` para las reglas actuales.

1. **Ciclo de Búsqueda de Instrucción (Fetch)**:
   - El puerto `pc_out` del `RegisterBank` alimentará directamente el bus `addr` de `InstructionMemory`.
   - La instrucción leída en `InstructionMemory::data_out` se entregará al decodificador de la CPU.
   - En cada ciclo sin bifurcación, la CPU activará `pc_inc` para avanzar al siguiente byte/palabra.
2. **Ciclo de Acceso a Memoria de Datos (Memory Access)**:
   - Para instrucciones `LOAD Rd, [AR0]`: La CPU seleccionará `ar_read_idx = 0`, conectando `ar_read_data` a `DataMemory::addr` con `read_en = 1`, y cargará el byte leído en `r_write_data`.
   - Para instrucciones `STORE [AR1], Rs`: La CPU seleccionará `ar_read_idx = 1`, conectando `ar_read_data` a `DataMemory::addr`, el registro `Rs` a `data_in`, y activará `write_en = 1`.
   - Para `PUSH Rs`/`POP Rd`: la CU usará `sp_out` como dirección de datos y `sp_dec`/`sp_inc`. La secuencia exacta (pre-decremento en `PUSH`, lectura antes de incremento en `POP`) es la **aprobada** en ADR-012.
3. **Ciclo de Ejecución Aritmética (ALU)**:
   - Los operandos saldrán de `r_read1_data` y `r_read2_data`, entrarán a `Alu8`, y el resultado se escribirá de vuelta en `r_write_data` con `r_write_en = 1` en el flanco de reloj.
   - Las banderas `flag_z`, `flag_c` y `flag_n` de la ALU se conectarán a `flag_z_in`, `flag_c_in` y `flag_n_in` del `RegisterBank`, conmutadas por `flags_write_en` según la instrucción. `flag_v_in` deberá ligarse a `0` o a la futura lógica de desbordamiento con signo mientras `V` no esté implementada.

---

## 4. Limitaciones Técnicas Descubiertas

### LIM-001: Bloqueo de Ejecutables Nuevos por Windows Smart App Control (SAC)
- **Estado**: Descubierto y Diagnosticado.
- **Impacto y Solución**: Compilación 100% limpia en Windows nativo (MinGW-w64 con C++20). Ejecución y verificación 100% funcional en WSL 2 Ubuntu (C++17) y mediante scripts automatizados `run_tests.ps1` y `run_sim.ps1`.

### LIM-002: Inclusión de Objetos Estáticos e Import Stubs en `libsystemc.a` de MSYS2
- **Estado**: Resuelto mediante `-Wl,--allow-multiple-definition` en `cmake/FindSystemC.cmake`.

---

## 5. Estado de decisiones (el listado siguiente es histórico, previo a la Fase 5)
- **Revisión previa a la Fase 5**: `docs/history/REVIEW_BEFORE_PHASE5.md` emitió inicialmente **APTO CON CORRECCIONES**; las correcciones documentales se aplicaron. Este informe cubre el hardware de Fases 1–4, no la ISA v2.0.
- **Cierre pre-Fase 5**: `docs/history/ARCHITECTURE_DECISIONS_PHASE5.md` registra la aprobación de D-1…D-8 y ADR-005, ADR-009 (enmendado) y ADR-012.
- **Estado actual**: ADR-013 define el formato, mapa de opcodes, límites y errores; ISA, decodificador, CPU segmentada, `ByteStreamIO`, firmware y runner de archivos están implementados. `bc8` ensambla y carga los firmware integrados; no hay un cargador CLI general para imágenes arbitrarias. El [estado vigente](status/IMPLEMENTATION_STATUS.md) detalla las limitaciones.
- **Sincronización de pila**: `STACK_INIT_SP`, el reset de `RegisterBank` y su prueba usan `0x200`, conforme a ADR-012; se completó durante la Fase 6.
- **Fuera de ISA v2.0**: la ALU no genera `V` ni implementa `ADC`, `SBC`, `SHL` o `SHR`.
- **Limitación conocida**: en Windows nativo, Smart App Control puede bloquear la ejecución de binarios recién enlazados (LIM-001); la verificación funcional se realiza en WSL 2 Ubuntu.

---

## 6. Registro de Cambios

| Fecha | Cambio | Estado |
| :---: | :--- | :--- |
| 16-nov-2026 | ADR-005 aprobado: formato fijo de 16 bits, clase de 4 bits y mapa de opcodes | **Oficial históricamente; supersedido por ADR-013** |
| 16-nov-2026 | ADR-012 aprobado: pila descendente llena, `SP=0x200`, retorno little-endian, atomicidad y límites | **Oficial** |
| 16-nov-2026 | ADR-009 enmendado: `SP` inicial `0x1FF → 0x200` | **Oficial; código sincronizado en Fase 6** |
| 16-nov-2026 | ADR-010 actualizado: mapa de pila con `SP=0x200` vacía | **Oficial** |
| 16-nov-2026 | Límite de instrucciones del formato fijo: `0x3FC` última válida, `0x3FE–0x3FF` reservados | **Histórico; supersedido por ADR-013** |
| 16-nov-2026 | Política de inválidos: `instruction_error` / `instruction_address_error` / `stack_error` + `HALT` | **Oficial** |
| Fase 5 | ADR-013 aprueba ISA v2.0; se implementan y prueban decodificador y ensamblador de referencia | **Oficial** |
| Fase 6 | CPU multiciclo, integración de ISA v2.0 y sincronización de `SP=0x200` | **Implementado; diseño serial histórico en `docs/history/CPU_PHASE6.md`** |
| Fase 7 | Pipeline F/D–EX con interlock en orden y flush al cambiar el PC | **Implementado y comparado con modo serial; ver `docs/CPU_PHASE7_PIPELINE.md`** |

La revisión previa citada fue solo documental; la Fase 5 posterior sí modificó `hardware/` y `tests/`.
