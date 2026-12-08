# Auditoría 2: Arquitectura y funcionamiento interno

> **Corte de verificación histórico**: las pruebas, el conteo 17/17 y las
> métricas de pipeline son resultados obtenidos durante esta auditoría. La
> implementación descrita sigue siendo la referencia de arquitectura, pero la
> regresión vigente es 18/18; consulta el
> [estado actual](../status/IMPLEMENTATION_STATUS.md).

Fecha: 19 de noviembre de 2026  
Alcance: inspección estática de conexiones y ejecución de pruebas existentes.
No se modificaron módulos de hardware, ISA ni pruebas.

## 1. Resumen ejecutivo

ByteCompress-8 tiene una instancia integrada de `bc8::Cpu`, con banco de
registros y ALU internos, memorias Harvard externas y un bus aislado de E/S.
La CPU contiene control por FSM multiciclo y, además, un pipeline real de dos
etapas lógicas F/D–EX con una entrada interetapa. El pipeline no es solo una
FSM: el front-end puede buscar/decodificar la instrucción siguiente durante la
ejecución de la actual. `CpuPipelineTest` observó menor tiempo de terminación
en el modo segmentado y estado arquitectónico equivalente al modo serial.

La integración se comprobó mediante los 17 tests CTest existentes. Las pruebas
de CPU comprueban datos, control, pila y errores; la prueba de pipeline compara
ambos modos; la prueba CPU–ByteStreamIO verifica transferencia real por
`IN`/`OUT`.

**Distinción importante del datapath:** `Cpu` instancia `Alu8`, y `Alu8`
reutiliza `Adder8::evaluate_logic` para operaciones aritméticas. Sin embargo,
el módulo SystemC `Adder8` y el módulo estructural `RippleCarryAdder8` no están
instanciados en la ruta temporal de la CPU. Sus pruebas demuestran su
funcionamiento como componentes, no una conexión física/temporal de esas
instancias con `bc8::Cpu`.

## 2. Flujo de instrucción

```mermaid
flowchart LR
    PC["PC arquitectónico / PC de fetch"] --> IM["InstructionMemory"]
    IM --> FD["Fetch/Decode: 1–3 bytes"]
    FD --> IR["PipelineEntry: PC, longitud, bytes, decoded"]
    IR --> EX["Execute: FSM multiciclo"]
    EX --> RB["RegisterBank"]
    RB <--> ALU["Alu8"]
    ALU -. "Aritmética" .-> ADD["Adder8::evaluate_logic"]
    ADD -. "operaciones de bit" .-> FA["FullAdder::compute_logic"]
    EX <--> DM["DataMemory"]
    EX <--> IO["Bus IN/OUT"]
    IO <--> BS["ByteStreamIO"]
    EX -->|"PC secuencial"| PC
    EX -->|"branch/call/ret; flush"| FD
```

### 2.1 Fetch y decodificación

1. `Cpu::tick()` se activa en el flanco positivo del reloj (y también maneja
   reset). La etapa F/D mantiene un PC de búsqueda privado, distinto del PC
   arquitectónico almacenado en el banco.
2. `Cpu::drive_outputs()` presenta ese PC en `instruction_address`. La memoria
   de instrucciones es reactiva a la dirección y entrega `instruction_data`
   combinacionalmente.
3. `Cpu::progress_fetch_stage()` toma el primer byte, deriva longitud de 1, 2
   o 3 bytes mediante `isa::instruction_length`, y obtiene los bytes restantes
   en ciclos posteriores.
4. `Cpu::queue_fetch_entry()` decodifica y conserva `{PC, longitud, bytes,
   DecodedInstruction}` en `PipelineEntry`. La entrada queda válida y F/D se
   detiene si está ocupada.
5. `Cpu::issue_fetch_entry()` transfiere el paquete a EX. Si el decodificador
   reportó error, la CPU se detiene con `instruction_error` o
   `instruction_address_error`, según la clase del error.

Referencias: [`cpu.h`](../../hardware/cpu/cpu.h), funciones `tick`,
`drive_outputs`, `progress_fetch_stage`, `queue_fetch_entry` e
`issue_fetch_entry`; [`decoder.h`](../../hardware/isa/decodificador.h), funciones
`instruction_length` y `decode`; [`instruction_memory.h`](../../hardware/memoria/memoria_instrucciones.h),
función `read_process`.

### 2.2 Ejecución y commit

- `Cpu::drive_execute()` configura selectores, valores de escritura y
  operaciones de ALU en función de `decoded_.op`.
- `RegisterBank::comb_read()` proporciona lecturas combinacionales; su método
  `sync_update()` compromete escrituras de GPR, AR, SP, PC y banderas en el
  reloj.
- `Alu8::compute()` es combinacional. Recibe los datos leídos del banco y
  actualiza resultado y Z/C/N; la CPU usa esas salidas para writeback y
  actualización de flags.
- Las instrucciones simples comprometen estado y PC secuencial. `LOAD`,
  `STORE`, pila, llamadas, retornos y E/S recorren estados EX dedicados.

Referencias: [`cpu.h`](../../hardware/cpu/cpu.h), `bind_registers`,
`bind_alu`, `drive_execute`, `advance_execute_stage` y `drive_outputs`;
[`register_bank.h`](../../hardware/registros/banco_registros.h),
`comb_read`/`sync_update`; [`alu8.h`](../../hardware/alu/alu.h),
`compute`/`evaluate_logic`.

### 2.3 Saltos, llamadas y errores

- `JMP`, `JZ`, `JNZ`, `JC` y `JNC` evalúan el destino o las banderas en EX.
  Cuando el salto se toma, `tick()` invalida el paquete prefetched y reinicia
  F/D en el destino.
- `CALL` valida espacio de pila y retorno; almacena los dos bytes de retorno
  en estados `CALL_HIGH` y `CALL_LOW`, actualiza SP en `CALL_COMMIT` y
  redirige el fetch.
- `RET` lee primero bytes de la pila, valida bits altos y rango de destino,
  actualiza SP/PC en `RETURN_COMMIT` y vacía el estado prefetched.
- POP/PUSH, CALL/RET validan límites antes de comprometer cambios. Los errores
  se exponen como `stack_error`.
- Los errores del decodificador se publican en orden cuando la entrada llega a
  EX. Codificación inválida/truncada/reservada produce `instruction_error`;
  destino o fetch fuera de rango produce `instruction_address_error`. La CPU
  entra en HALT y descarta el paquete prefetched.

La prueba [`prueba_cpu.cpp`](../../tests/unit/prueba_cpu.cpp) ejecuta saltos
tomados/no tomados, `JMP`, `CALL`/`RET`, PUSH/POP y retorno little-endian;
también verifica instrucciones inválidas, fetch fuera de rango, underflow y
overflow de pila, PC y SP sin efectos parciales.

## 3. Conexión de componentes

| Componente | Conexión / rol en ejecución | Verificación |
|---|---|---|
| `RegisterBank` | Instancia miembro de `Cpu`; GPR/AR/SP/PC/flags conectados mediante señales internas. | `RegisterBankTest`, `CpuTest`, `CpuPipelineTest` |
| `Alu8` | Instancia miembro de `Cpu`; operandos salen de los puertos de lectura del banco. | `Alu8Test`, secuencias ALU de `CpuTest` |
| `Adder8` | Su método estático `evaluate_logic` se invoca desde `Alu8` para aritmética. No es una instancia conectada en `Cpu`. | `Adder8Test`; usos funcionales integrados vía ALU |
| `FullAdder` | `Adder8::evaluate_logic` usa `FullAdder::compute_logic`; llamadas a función pura, no una instancia SystemC en la CPU. | `FullAdderTest`, `Adder8Test` |
| `RippleCarryAdder8` | Módulo estructural independiente; no está ligado a la ruta de CPU ni a `Alu8`. | `RippleCarryAdder8Test` |
| `InstructionMemory` | Salida conectada a entrada de CPU; dirección de CPU conectada al puerto de memoria. Lectura reactiva/combinacional. | `MemoriesTest`, `CpuTest`, `CpuPipelineTest` |
| `DataMemory` | Bus de datos, dirección, lectura y escritura conectados a CPU; lectura combinacional, escritura en flanco de reloj. | `MemoriesTest`, `CpuTest`, `CpuPipelineTest` |
| Unidad de control | No es un módulo SystemC independiente; la decodificación, FSM y control de writeback están dentro de `Cpu`. | `CpuTest`, pipeline, pruebas de errores |
| `ByteStreamIO` | Conectado a señales de puertos `io_port`, datos y enables de CPU. | `ByteStreamIOCpuIntegrationTest` |

El arnés de [`simulacion.cpp`](../../sim/simulacion.cpp) instancia y conecta
memorias, CPU y periférico. Los arneses de pruebas repiten las conexiones con
programas y aserciones propias.

La salida `error_out_of_range` de memorias se conecta a señales en los arneses,
pero no forma parte de los puertos de `Cpu`. Para fetch, la CPU valida por sí
misma el límite arquitectónico `0x3FE`; los buses de dirección tienen 10 bits,
por lo que toda dirección entregada a RAM ya está en `0x000–0x3FF`.

## 4. Pipeline: evidencia y límites

### Etapas realmente implementadas

1. **Fetch/Decode (F/D):** subestados `WAIT_SLOT`, `FETCH_FIRST`,
   `FETCH_SECOND`, `FETCH_THIRD`; obtiene instrucciones variables y las
   decodifica.
2. **Execute (EX):** FSM de ejecución que incluye `EXECUTE`, estados de
   memoria, pila, CALL/RET, E/S y HALT.

El inter-stage packet `PipelineEntry` guarda `valid`, PC, longitud, bytes e
instrucción decodificada. Se mantiene como estado C++ interno del módulo y se
actualiza desde `tick()`; no es un `sc_signal<PipelineEntry>` ni un módulo
registro separado. Aun así, es una frontera de estado con control de ocupación
y existe solapamiento temporal de F/D y EX. El pipeline es de dos etapas
lógicas; EX puede tardar varios ciclos y no existe retiro simultáneo de dos
instrucciones.

### Reloj, riesgos y resolución

- `SC_METHOD(tick)` es sensible a `clk.pos()` y `reset.pos()`. F/D y avance
  de EX se actualizan desde este método.
- `SC_METHOD(drive_outputs)` reacciona al estado, fetch, PC y señales internas
  y conduce buses/control.
- **RAW de datos:** se resuelve serializando EX. La instrucción siguiente no
  se acepta hasta que la actual completa su writeback. Sus operandos se leen
  después del commit; no hay forwarding ni scoreboard.
- **Control:** ramas tomadas, CALL y RET hacen flush y redirigen F/D. No hay
  branch prediction ni ejecución especulativa comprometida.
- **Estructural:** las memorias de instrucción y datos son Harvard separadas.
  EX serializa los accesos de datos.
- **Penalización:** instrucciones de memoria, pila, E/S y control toman varios
  ciclos en EX; un redirect reinicia fetch y descarta lo prefetched.

### Evidencia medida

`CpuPipelineTest` ejecuta la misma imagen con `Cpu(..., true)` y
`Cpu(..., false)`, y compara R0-R3, AR0-AR1, SP, PC, flags y RAM. Resultado
reproducido en WSL:

```text
CPU pipeline equivalence passed: pipelined=38 cycles, sequential=62 cycles.
```

La reducción observada es 24 ciclos para ese programa de 13 instrucciones;
no representa un IPC general ni un benchmark de todas las cargas. La igualdad
de estado final junto con la medición temporal demuestra que no es solo una FSM
multiciclo renombrada.

## 5. Pruebas ejecutadas

### Regresión completa

Comando:

```bash
ctest --test-dir build-audit-01 --output-on-failure
```

Resultado: **17/17 aprobadas**.

### Pruebas directas adicionales

Comando:

```bash
cd build-audit-01
./tests/prueba_cpu_pipeline
./tests/prueba_cpu
./tests/prueba_flujo_bytes_cpu
./tests/prueba_cpu_inc_ar
```

Resultados observados:

- Pipeline: equivalencia; 38 ciclos segmentado, 62 serial.
- CPU: pasaron siete grupos de pruebas, incluyendo ALU, LOAD/STORE, saltos,
  CALL/RET, pila, IN/OUT, instrucción inválida y límites.
- CPU–ByteStreamIO: pasó en 12 ciclos; el byte RX fue leído, enviado por TX
  y se comprobó estado/EOF.
- `INC ARx`: terminó sin aserciones; recorrió dos ubicaciones y comprobó wrap
  modular.

No se agregaron pruebas durante esta auditoría: la suite existente ejecuta
programas de máquina ensamblados y proporciona los casos solicitados.

## 6. Clasificación de hallazgos

### Demostrado funcional

- Flujo conectado desde InstructionMemory → F/D → paquete interetapa → EX.
- Actualización de GPR, AR, SP, PC y flags para programas cubiertos.
- ALU integrada con CPU y accesos a DataMemory.
- Saltos, llamadas, retornos y pila en casos dirigidos.
- Errores de instrucción, dirección y pila en casos dirigidos.
- Solapamiento F/D–EX y beneficio temporal en el programa de comparación.
- `IN`/`OUT` conectados a ByteStreamIO.

### Parcial o no exhaustivo

- El pipeline se valida con un programa de comparación y casos dirigidos, no
  con análisis formal de todas las combinaciones de hazards.
- No se demuestran propiedades formales de reset durante cada estado, de
  concurrencia SystemC ni de todas las intercalaciones de señales.
- `DataMemory` puede reportar `error_out_of_range`, pero CPU no consume esa
  señal; la dirección arquitectónica de 10 bits acota las direcciones normales
  a 1 KiB.
- El nombre “pipeline” corresponde a dos etapas lógicas; no hay pipeline
  profundo ni throughput de una instrucción completada por ciclo.
- El sumador RippleCarry está verificado como bloque independiente, no
  conectado como submódulo del datapath de CPU.

### Fuera del diseño implementado

No se encontraron módulos de interrupciones, MMU, traducción/protección de
memoria, caché, DMA ni arbitraje multi-maestro. El control de errores existente
detiene la CPU; no es un sistema de excepciones con vectores y handlers.

## 7. Conclusión

La integración interna de CPU, banco de registros, ALU, memorias, unidad de
control, pipeline y ByteStreamIO está demostrada por conexiones de módulos y
ejecuciones reales de programas SystemC. Existe solapamiento F/D–EX verificable
y se observa mejora de ciclos en la prueba diferencial.

La conclusión se limita a comportamiento funcional y cargas cubiertas. No
certifica cobertura exhaustiva, temporización física, síntesis RTL ni la
conexión de `RippleCarryAdder8` como parte de la CPU.
