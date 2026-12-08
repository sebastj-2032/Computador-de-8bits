# CPU, pipeline y Program Counter de ByteCompress-8

> **Fuente principal:** el comportamiento descrito aquí se contrastó con
> `hardware/cpu/cpu.h`, `hardware/registros/banco_registros.h` y las memorias que se
> conectan a la CPU. El antecedente
> [CPU_PHASE7_PIPELINE.md](../docs/CPU_PHASE7_PIPELINE.md) sirve como contexto,
> no reemplaza la lectura del código actual.
>
> Para el formato de instrucciones y la función del decoder, véase
> [01_ISA.md](./01_ISA.md).

## 1. Concepto y finalidad

La **CPU** dirige la ejecución de instrucciones: solicita bytes de instrucción,
los interpreta, selecciona las operaciones de la ALU, controla lecturas y
escrituras de registros y memoria, y actualiza el flujo del programa. En este
proyecto, la CPU es un módulo SystemC; las memorias de instrucciones y datos
son módulos separados conectados mediante señales.

Un **pipeline** divide el trabajo de instrucciones en etapas que pueden
progresar de forma solapada. Mientras una etapa ejecuta una instrucción, otra
puede preparar la siguiente. Esto puede reducir ciclos ociosos, pero requiere
guardar el trabajo intermedio y atender redirecciones, dependencias y esperas.

ByteCompress-8 no tiene el pipeline clásico de cinco etapas. El código
implementa dos etapas lógicas:

1. **Fetch/Decode (F/D):** obtiene una instrucción de longitud variable y la
   decodifica.
2. **Execute (EX):** ejecuta una instrucción a la vez. EX puede durar varios
   ciclos para memoria, pila, llamadas, retornos y E/S.

F/D puede avanzar mientras EX está ocupado, pero existe solo una entrada
intermedia y no se ejecutan dos instrucciones a la vez en EX. No se debe
confundir el solapamiento de F/D–EX con ejecución fuera de orden.

## 2. Ubicación y organización de la CPU

| Responsabilidad | Ubicación actual |
|---|---|
| Módulo principal y puertos SystemC | [`Cpu`](../hardware/cpu/cpu.h#L42) en `hardware/cpu/cpu.h` |
| Estado de ejecución multiciclo | [`CpuState`](../hardware/cpu/cpu.h#L14) |
| Estado de lectura de bytes | [`FetchState`](../hardware/cpu/cpu.h#L35) |
| Paquete interetapa | [`PipelineEntry`](../hardware/cpu/cpu.h#L141) y `fetch_decode_entry_` |
| Banco de registros y ALU integrados | miembros `registers` y `alu` de `Cpu` ([cpu.h](../hardware/cpu/cpu.h#L83)) |
| Lectura y secuenciación de instrucciones | [`drive_outputs()`](../hardware/cpu/cpu.h#L480), [`progress_fetch_stage()`](../hardware/cpu/cpu.h#L686), [`queue_fetch_entry()`](../hardware/cpu/cpu.h#L664) |
| Transferencia F/D → EX | [`issue_fetch_entry()`](../hardware/cpu/cpu.h#L749) |
| Ejecución y estados multiciclo | [`drive_execute()`](../hardware/cpu/cpu.h#L375) y [`advance_execute_stage()`](../hardware/cpu/cpu.h#L786) |
| Almacenamiento del PC arquitectónico | [`RegisterBank::pc`](../hardware/registros/banco_registros.h#L76) en `hardware/registros/banco_registros.h` |
| Memoria de instrucciones externa | [`InstructionMemory`](../hardware/memoria/memoria_instrucciones.h#L21) en `hardware/memoria/memoria_instrucciones.h` |
| Ensamblado, carga y programa de demostración | [sim_main.cpp](../sim/simulacion.cpp#L82) |

`Cpu` mantiene señales de índices y datos para GPR, registros de dirección,
SP, PC, banderas y ALU. El constructor enlaza esas señales con `RegisterBank`
y `Alu8`; registra `tick()` como proceso sensible al flanco positivo del reloj
y al flanco positivo de `reset`, y `drive_outputs()` como proceso combinacional
sensible al estado y a las señales usadas por las salidas
([constructor](../hardware/cpu/cpu.h#L176)).

La unidad de control no es otro módulo: los estados de Fetch y Execute y sus
transiciones están dentro de `Cpu`. Las instrucciones de varios ciclos usan
valores de `CpuState`, por ejemplo `MEMORY_READ`, `MEMORY_COMMIT`,
`CALL_HIGH`, `RETURN_LOW` e `IO_READ_COMMIT`. Esa FSM de ejecución es interna
a EX; no añade etapas de pipeline.

Las conexiones internas de PC y ALU se realizan en `bind_registers()` y
`bind_alu()`:

```cpp
registers.pc_out(pc_sig);
registers.pc_in(pc_write_data_sig);
registers.pc_write_en(pc_write_enable_sig);
registers.pc_inc(pc_inc_sig);

alu.operand_a(r_read1_data_sig);
alu.operand_b(r_read2_data_sig);
alu.alu_op(alu_op_sig);
alu.result(alu_result_sig);
```

La CPU enlaza así sus señales de control con el estado del banco y la ruta
combinacional de la ALU ([cpu.h](../hardware/cpu/cpu.h#L260),
[`bind_alu()`](../hardware/cpu/cpu.h#L300)). Por fuera de `Cpu`, el programa de
simulación conecta la memoria de instrucciones a los puertos de dirección y
dato:

```cpp
bc8::InstructionMemory instruction_memory("instruction_memory");
instruction_memory.addr(instruction_address);
instruction_memory.data_out(instruction_data);
```

La instancia de CPU usa esas mismas señales:

```cpp
bc8::Cpu cpu("cpu");
cpu.instruction_address(instruction_address);
cpu.instruction_data(instruction_data);
```

Los extractos de integración están en [sim_main.cpp](../sim/simulacion.cpp#L38)
y [la instancia de CPU](../sim/simulacion.cpp#L53); muestran la conexión externa.
Los puertos de RAM de datos y E/S se enlazan de forma análoga en el mismo
`sc_main()`.

Las variables que conservan el estado relevante son:

| Variable | Contenido y función |
|---|---|
| `state` | `CpuState` actual de EX ([cpu.h](../hardware/cpu/cpu.h#L86)) |
| `fetch_state` | Subestado de la FSM F/D ([cpu.h](../hardware/cpu/cpu.h#L87)) |
| `fetch_pc_signal` | Cursor de lectura de bytes ([cpu.h](../hardware/cpu/cpu.h#L88)) |
| `fetch_bytes_`, `fetch_length_`, `fetch_instruction_pc_` | Bytes parciales, longitud detectada y comienzo de la instrucción actual de Fetch ([cpu.h](../hardware/cpu/cpu.h#L152)) |
| `fetch_decode_entry_` | Única instrucción lista para pasar a EX ([cpu.h](../hardware/cpu/cpu.h#L155)) |
| `instruction_pc_`, `instruction_length_`, `instruction_bytes_`, `decoded_` | Contexto de la instrucción emitida a EX ([cpu.h](../hardware/cpu/cpu.h#L133)) |
| `pipeline_enabled_` | Selecciona modo con solapamiento o modo serial de referencia ([cpu.h](../hardware/cpu/cpu.h#L157)) |
| `execute_packet_toggle_signal` | Despierta `drive_outputs()` ante la emisión de un paquete nuevo ([cpu.h](../hardware/cpu/cpu.h#L89)) |

## 3. Etapas reales y sus datos

| Etapa o transferencia | Qué recibe | Qué produce | Implementación |
|---|---|---|---|
| Fetch | `fetch_pc_signal`, `instruction_data` y `FetchState` | Bytes y longitud; solicitudes de dirección en la memoria de instrucciones | `drive_outputs()` presenta dirección; `progress_fetch_stage()` recoge bytes |
| Decode | Bytes completos, longitud y PC de inicio | `DecodedInstruction` o un error | `queue_fetch_entry()` llama a `isa::decode()` |
| Búfer / issue | Un `PipelineEntry` válido | Contexto de instrucción activo en `Cpu` | `issue_fetch_entry()` |
| Execute | Instrucción decodificada y valores de registros/flags | Señales de ALU, registros, memoria, E/S y próximo PC | `drive_execute()` |
| Commit / terminación | Resultados y control de estado | Escrituras sincronizadas y finalización o redirección | `RegisterBank::sync_update()`, `advance_execute_stage()` y `tick()` |

Decode no es un estado independiente de `CpuState`: sucede al completar el
paquete de Fetch. Tampoco hay una etapa de Writeback separada; la CPU prepara
las señales de escritura y el banco de registros compromete sus valores en el
flanco de reloj. Los estados de memoria, pila y E/S son subpasos multiciclo
dentro de EX.

### 3.1 La FSM de Fetch

`FetchState` contiene `WAIT_SLOT`, `FETCH_FIRST`, `FETCH_SECOND` y
`FETCH_THIRD`. El primer byte permite obtener la longitud; si la instrucción
es de dos o tres bytes, F/D solicita los bytes restantes en ciclos posteriores.
`drive_outputs()` elige la dirección que presenta a la memoria según el estado
de Fetch:

```cpp
const uint16_t fetch_pc =
    static_cast<uint16_t>(fetch_pc_signal.read());
switch (current_fetch_state(fetch_state)) {
    case FetchState::FETCH_FIRST:
        instruction_address.write(
            fetch_pc <= isa::INSTR_LAST_BYTE ? (addr_t)fetch_pc
                                             : (addr_t)0);
        break;
    case FetchState::FETCH_SECOND:
        instruction_address.write((addr_t)(fetch_instruction_pc_ + 1u));
        break;
    case FetchState::FETCH_THIRD:
        instruction_address.write((addr_t)(fetch_instruction_pc_ + 2u));
        break;
    case FetchState::WAIT_SLOT:
        break;
}
```

El fragmento corresponde a
[`Cpu::drive_outputs()`](../hardware/cpu/cpu.h#L480). En el primer byte se usa
el cursor de Fetch; para los bytes siguientes se usa el PC de inicio
conservado en `fetch_instruction_pc_`. El dato leído llega por
`instruction_data`, conectado a la salida combinacional de
[`InstructionMemory::read_process()`](../hardware/memoria/memoria_instrucciones.h#L34).

En [`progress_fetch_stage()`](../hardware/cpu/cpu.h#L686), `FETCH_FIRST`
guarda `instruction_data` en `fetch_bytes_[0]`, obtiene la longitud con
`isa::instruction_length()` y decide si la instrucción está completa o debe
pasar a `FETCH_SECOND`/`FETCH_THIRD`. Los bytes posteriores se guardan en los
índices 1 y 2. Antes de continuar, el código comprueba el límite ejecutable y
que la instrucción completa quepa en él.

### 3.2 Paquete interetapa y emisión

`PipelineEntry` conserva tanto los bytes como el resultado decodificado:

```cpp
struct PipelineEntry {
    bool valid;
    uint16_t pc;
    uint8_t length;
    std::array<uint8_t, 3> bytes;
    isa::DecodedInstruction instruction;

    PipelineEntry()
        : valid(false), pc(0), length(0), bytes{{0, 0, 0}},
          instruction() {}
};
```

El paquete incluye `valid` para indicar si hay trabajo pendiente, `pc` para
identificar la instrucción, `length` y `bytes` para retener la codificación, e
`instruction` para que EX no tenga que decodificar de nuevo. Se encuentra
dentro de `Cpu`, no es un módulo SystemC ni un `sc_signal<PipelineEntry>`
([cpu.h](../hardware/cpu/cpu.h#L141)).

Al completar Fetch, `queue_fetch_entry()` copia los valores y llama al
decoder:

```cpp
fetch_decode_entry_.valid = true;
fetch_decode_entry_.pc = fetch_instruction_pc_;
fetch_decode_entry_.length = fetch_length_;
fetch_decode_entry_.bytes = fetch_bytes_;
fetch_decode_entry_.instruction =
    isa::decode(fetch_bytes_.data(),
                fetch_length_ == 0 ? 1 : fetch_length_,
                fetch_instruction_pc_);
if (fetch_length_ != 0) {
    set_fetch_pc((uint16_t)(fetch_instruction_pc_ + fetch_length_));
}
set_fetch_state(FetchState::WAIT_SLOT);
```

El fragmento representa el caso normal de
[`queue_fetch_entry()`](../hardware/cpu/cpu.h#L664); el método también crea
una instrucción con error cuando recibe un error forzado de Fetch. Solo
después de copiar los bytes decodifica el paquete. El cursor privado de Fetch
avanza por la longitud total, y F/D se detiene en `WAIT_SLOT` mientras el
paquete ocupa la única entrada intermedia.

`issue_fetch_entry()` realiza la transferencia al contexto activo de Execute:

```cpp
fetch_decode_entry_.valid = false;
instruction_pc_ = fetch_decode_entry_.pc;
instruction_length_ = fetch_decode_entry_.length;
instruction_bytes_ = fetch_decode_entry_.bytes;
decoded_ = fetch_decode_entry_.instruction;

if (!decoded_.ok()) {
    const bool address_error =
        decoded_.error == isa::DecodeError::INVALID_TARGET ||
        decoded_.error == isa::DecodeError::OUT_OF_RANGE;
    stop_with_instruction_error(address_error);
    return false;
}

set_state(CpuState::EXECUTE);
execute_packet_toggle_ = !execute_packet_toggle_;
execute_packet_toggle_signal.write(execute_packet_toggle_);
return true;
```

La función real también calcula `address_error` antes de detenerse. Si el
paquete es válido, sus campos pasan a las variables que consume
`drive_execute()`. El toggle es una señal adicional en la sensibilidad de
`drive_outputs()`; así se vuelve a evaluar el control combinacional al emitir
un paquete nuevo, incluso si una transición rápida deja `state` con el mismo
valor observable. Véanse
[`issue_fetch_entry()`](../hardware/cpu/cpu.h#L749) y el constructor de
[`Cpu`](../hardware/cpu/cpu.h#L206).

### 3.3 Orden de trabajo dentro de `tick()`

`tick()` coordina ambos lados del pipeline. En el flanco positivo, primero
avanza la FSM de la instrucción activa; un redirect invalida la lectura
secuencial adelantada; si la instrucción terminó y hay un paquete válido, lo
emite; finalmente permite que F/D avance:

```cpp
advance_execute_stage(completed, redirect, redirect_target, stopped);

if (redirect) {
    flush_fetch_stage(redirect_target);
    return;
}
if (stopped || current_state(state) == CpuState::HALTED) {
    stop_fetch_stage();
    return;
}

if (completed && fetch_decode_entry_.valid) {
    issue_fetch_entry();
    if (current_state(state) == CpuState::HALTED) {
        stop_fetch_stage();
        return;
    }
}

if (!pipeline_enabled_ && current != CpuState::IDLE) {
    set_fetch_state(FetchState::WAIT_SLOT);
    return;
}
progress_fetch_stage();
```

Este es el orden relevante de
[`Cpu::tick()`](../hardware/cpu/cpu.h#L994). En el estado `IDLE`,
`advance_execute_stage()` marca `completed=true`, lo que permite emitir el
paquete listo. Con `pipeline_enabled_ == false`, la función detiene Fetch
durante la ejecución no ociosa: ese modo serial sirve como referencia
diferencial en pruebas. El constructor usa `true` por defecto.

```mermaid
flowchart LR
    IM["InstructionMemory externa"] -->|instruction_data| FD["Fetch/Decode<br/>FetchState"]
    FPC["fetch_pc_signal<br/>cursor privado"] --> FD
    FD -->|bytes completos| Q["PipelineEntry<br/>1 entrada"]
    Q -->|issue_fetch_entry| EX["Execute<br/>FSM multiciclo"]
    EX --> RB["RegisterBank<br/>GPR / AR / SP / PC / flags"]
    EX --> ALU["Alu8"]
    EX --> DM["DataMemory externa"]
    EX --> IO["ByteStreamIO / puertos"]
    EX -->|redirect| FL["flush_fetch_stage(target)"]
    FL --> FPC
    RB -->|pc_sig| APC["PC arquitectónico"]
    EX -->|write_next_pc| RB
```

El PC arquitectónico y el cursor de Fetch son estados distintos: el primero
se actualiza al ejecutar/terminar instrucciones; el segundo puede estar
adelantado porque F/D leyó bytes de una instrucción pendiente. En un redirect,
`flush_fetch_stage(target)` descarta el paquete y bytes parciales, y reinicia
el cursor en el destino.

## 4. Qué riesgos contempla esta organización

### Dependencias de datos

F/D guarda una instrucción decodificada, no una copia adelantada de sus
operandos. EX no acepta la siguiente instrucción hasta que la actual completa
sus escrituras. Por eso una operación consecutiva lee los valores ya
comprometidos en el banco; el diseño evita necesitar forwarding o un scoreboard
general. El interlock efectivo es la condición `completed` que controla
`issue_fetch_entry()` dentro de `tick()`.

### Control de flujo

La CPU resuelve los saltos en Execute. `branch_taken()` consulta `Z` o `C`;
para saltos tomados, `advance_execute_stage()` pide redirect y `tick()` ejecuta
`flush_fetch_stage(target)`. `CALL` y `RET` redirigen después de completar sus
estados de pila. No hay predictor: la CPU puede haber obtenido bytes
secuenciales que luego descarta, pero no los ejecuta como instrucciones de la
ruta incorrecta.

### Acceso a memoria y esperas

La separación Harvard conecta Fetch con `InstructionMemory` y los accesos de
datos con `DataMemory`; no compiten por un único puerto de memoria. Las
operaciones de datos siguen serializadas dentro de EX. Cuando un estado de
memoria no recibe `bus_grant`, EX no marca la instrucción como completada;
F/D puede seguir hasta llenar la entrada y luego espera. La CPU usa valores por
defecto para `bus_grant`, `bus_fault` e IRQ si no se enlazan esos puertos
opcionales ([`before_end_of_elaboration()`](../hardware/cpu/cpu.h#L163)).

### Límites del pipeline

- Solo existe una entrada interetapa y una instrucción activa en EX; no se
  busca sostener una instrucción por ciclo.
- Las instrucciones de longitud variable requieren uno, dos o tres accesos de
  Fetch; la longitud y los límites se verifican antes de publicar el paquete.
- Un redirect vacía el trabajo secuencial adelantado y vuelve a iniciar Fetch
  en el destino.
- El modo serial desactiva el solapamiento; es una opción de construcción de
  `Cpu`, no una segunda arquitectura de CPU.
- La unidad de control y la FSM multiciclo están agrupadas en `cpu.h`; el
  `RegisterBank`, la `Alu8` y las memorias sí están en módulos/archivos
  separados.

## 5. Program Counter: declaración e implementación

### No hay una clase `ProgramCounter` independiente

No existe un `program_counter.h` ni un `program_counter.cpp`. El PC
arquitectónico de 10 bits es el miembro `pc` de `RegisterBank`, declarado y
actualizado dentro de [register_bank.h](../hardware/registros/banco_registros.h). El
archivo es header-only: la declaración de puertos/estado y los métodos que
implementan reset, lectura y actualización están en el mismo `.h`; no hay una
implementación separada en `.cpp`.

La CPU enlaza el estado del banco a las señales `pc_sig`, `pc_write_data_sig`,
`pc_write_enable_sig` y `pc_inc_sig` mediante `bind_registers()`. Su método
público `read_program_counter()` devuelve `registers.read_pc()`; esa lectura
inspecciona el PC arquitectónico, no el cursor privado de Fetch. Véanse
[`bind_registers()`](../hardware/cpu/cpu.h#L260) y
[`read_program_counter()`](../hardware/cpu/cpu.h#L230).

| Operación | Código y efecto |
|---|---|
| Declaración | Miembro [`addr_t pc`](../hardware/registros/banco_registros.h#L76) y puertos `pc_out`, `pc_in`, `pc_write_en`, `pc_inc` ([register_bank.h](../hardware/registros/banco_registros.h#L53)) |
| Reset | `reset_state()` asigna `pc = 0x000` ([línea 161](../hardware/registros/banco_registros.h#L161)) |
| Actualización normal | `sync_update()` captura `pc_in` si `pc_write_en` está activo ([línea 125](../hardware/registros/banco_registros.h#L125)) |
| Incremento dedicado | Si no hay escritura explícita y `pc_inc` está activo, suma uno |
| Consulta | [`read_pc()`](../hardware/registros/banco_registros.h#L193) devuelve el valor; [`Cpu::read_program_counter()`](../hardware/cpu/cpu.h#L230) lo expone para inspección |
| Escritura directa | [`write_pc()`](../hardware/registros/banco_registros.h#L197) asigna el miembro; es una API de acceso directo, no la ruta normal de ejecución de CPU |

La ruta síncrona del banco es:

```cpp
// Modificación de PC (10 bits)
if (pc_write_en.read() == true) {
    pc = (addr_t)(pc_in.read() & ADDR_MASK);
} else if (pc_inc.read() == true) {
    pc = (addr_t)((pc + 1) & ADDR_MASK);
}
```

En [`RegisterBank::sync_update()`](../hardware/registros/banco_registros.h#L91), una
escritura explícita tiene prioridad sobre el incremento. Ambos caminos
recortan el valor a `ADDR_MASK`, y después `update_sync_outputs()` refleja el
PC en `pc_out`. El proceso se registra sensible al flanco positivo de `clk` y
al reset en el constructor del banco
([register_bank.h](../hardware/registros/banco_registros.h#L214)).

El reset inicializa PC y SP además del resto del banco:

```cpp
void reset_state() {
    for (auto& r : gpr) r = 0;
    for (auto& a : ar) a = 0;
    sp = DataMemoryMap::STACK_INIT_SP;
    pc = 0x000;
    flags = Flags{};
}
```

`sync_update()` llama a `reset_state()` cuando `reset` está activo. Además,
`Cpu::tick()` reinicia a cero su estado de Fetch (`fetch_pc_signal`,
`fetch_instruction_pc_`, bytes y paquete interetapa) y vuelve a `FETCH_FIRST`.
Ambos punteros comienzan alineados en cero, aunque luego tienen funciones
diferentes ([`tick()`](../hardware/cpu/cpu.h#L994)).

Los métodos de acceso directo del banco son:

```cpp
uint16_t read_pc() const {
    return (uint16_t)pc;
}

void write_pc(uint16_t val) {
    pc = (addr_t)(val & ADDR_MASK);
    pc_out.write(pc);
}
```

`read_pc()` devuelve el miembro almacenado; `write_pc()` lo enmascara a diez
bits y actualiza la salida. Son métodos inline de
[`RegisterBank`](../hardware/registros/banco_registros.h#L193). La CPU ofrece este
acceso de solo lectura:

```cpp
uint16_t read_program_counter() const {
    return registers.read_pc();
}
```

[`Cpu::read_program_counter()`](../hardware/cpu/cpu.h#L230) permite consultar
el PC desde el simulador y las pruebas. No es el camino por el que avanzan las
instrucciones; ese camino usa señales síncronas.

### Actualización del PC desde la CPU

La CPU no usa el puerto `pc_inc` para avanzar por instrucciones. `set_defaults()`
lo mantiene desactivado ([cpu.h](../hardware/cpu/cpu.h#L331)); la ruta de
ejecución calcula y presenta el valor siguiente explícitamente. La función de
escritura es:

```cpp
void write_next_pc(uint16_t value) {
    pc_write_data_sig.write((addr_t)(value & ADDR_MASK));
    pc_write_enable_sig.write(true);
}
```

[`write_next_pc()`](../hardware/cpu/cpu.h#L352) prepara las señales; no
modifica directamente el miembro `RegisterBank::pc`. En el siguiente flanco
de reloj, `sync_update()` ve `pc_write_en` y compromete el valor.
`drive_execute()` define la continuación secuencial con
`instruction_pc_ + decoded_.length`, por lo que un PC no avanza siempre una
posición.

En la ruta secuencial, `drive_execute()` calcula el avance según la longitud:

```cpp
const uint16_t sequential_pc =
    static_cast<uint16_t>(instruction_pc_ + decoded_.length);
```

Para `JMP`, `branch_taken()` retorna siempre verdadero; para `JZ`, `JNZ`,
`JC` y `JNC` consulta la bandera correspondiente. Luego `drive_execute()`
selecciona el destino o la continuación:

```cpp
case isa::Op::JMP:
case isa::Op::JZ:
case isa::Op::JNZ:
case isa::Op::JC:
case isa::Op::JNC:
    write_next_pc(branch_taken(decoded_.op) ? decoded_.addr10 : sequential_pc);
    break;
```

La expresión real pertenece a
[`drive_execute()`](../hardware/cpu/cpu.h#L451); la condición se calcula en
[`branch_taken()`](../hardware/cpu/cpu.h#L364). Si el salto se toma,
`advance_execute_stage()` solicita redirect y `tick()` llama a
[`flush_fetch_stage()`](../hardware/cpu/cpu.h#L772). Este limpia la entrada
pendiente y coloca el cursor en el destino. `CALL`/`RET` escriben el PC al
terminar su acceso a pila; `HALT` no solicita el PC secuencial. Para los
campos y la codificación de esas instrucciones, véase [01_ISA.md](./01_ISA.md).

En las operaciones multiciclo, la CPU prepara el PC secuencial en el estado
final de la operación: por ejemplo, `MEMORY_COMMIT`, `MEMORY_WRITE`,
`PUSH_WRITE`, `POP_COMMIT` e `IO_READ_COMMIT` solicitan `instruction_pc_ +
decoded_.length` mediante `write_next_pc()`. Las escrituras de memoria y pila
lo hacen cuando `bus_grant` está activo y no hay `bus_fault`.
`CALL_COMMIT` y
`RETURN_COMMIT` escriben `return_target_` en vez del PC secuencial. La
selección de estado y el compromiso síncrono del banco evitan adelantar el PC
arquitectónico mientras una transferencia todavía no ha terminado
([`MEMORY_COMMIT`](../hardware/cpu/cpu.h#L529),
[`MEMORY_WRITE`](../hardware/cpu/cpu.h#L536),
[`PUSH_WRITE`](../hardware/cpu/cpu.h#L553),
[`POP_COMMIT`](../hardware/cpu/cpu.h#L569),
[`CALL_COMMIT`](../hardware/cpu/cpu.h#L590),
[`RETURN_COMMIT`](../hardware/cpu/cpu.h#L606),
[`IO_READ_COMMIT`](../hardware/cpu/cpu.h#L617)).

### PC arquitectónico y cursor de Fetch

| Valor | Función | Quién lo actualiza |
|---|---|---|
| `RegisterBank::pc` / `pc_sig` | PC arquitectónico observable; representa el próximo PC comprometido por la instrucción ejecutada | `write_next_pc()` y `RegisterBank::sync_update()` |
| `fetch_pc_signal` | Cursor que usa F/D para pedir el siguiente byte de instrucción | `set_fetch_pc()` desde reset, al completar un paquete y al hacer flush |
| `instruction_pc_` | Dirección de inicio de la instrucción que está en EX | Se carga desde `PipelineEntry` en `issue_fetch_entry()` |
| `fetch_instruction_pc_` | Dirección de inicio de la instrucción que se está obteniendo | Se toma del cursor al entrar en `FETCH_FIRST` |

Durante el avance secuencial, Fetch puede adelantar al PC arquitectónico al
leer el siguiente paquete. No son dos copias redundantes del mismo registro:
uno sirve a EX y a la observación arquitectónica; el otro permite solapar la
lectura. `flush_fetch_stage()` vuelve a sincronizar el cursor con un destino
de control.

El cursor de Fetch se escribe mediante un helper separado:

```cpp
void set_fetch_pc(uint16_t value) {
    fetch_pc_signal.write((addr_t)(value & ADDR_MASK));
}
```

[`set_fetch_pc()`](../hardware/cpu/cpu.h#L256) no escribe
`RegisterBank::pc`: actualiza el cursor que consume `FETCH_FIRST`. `tick()` lo
reinicia durante reset, `queue_fetch_entry()` lo adelanta por la longitud
decodificada y `flush_fetch_stage()` lo sustituye por el destino de control.
Así se mantienen diferenciadas la lectura adelantada y la dirección
arquitectónica comprometida.

## 6. Recorrido de la PC y del pipeline en el programa de demostración

`sim/simulacion.cpp` ensambla y carga esta secuencia:

```cpp
bc8::isa::Assembler program;
program.ldi(0, 0x28);
program.ldi(1, 0x14);
program.alu(bc8::isa::AluOp8::ADD, 0, 1);
program.halt();
```

El fragmento está en [sim_main.cpp](../sim/simulacion.cpp#L82). La imagen
contiene `48 28`, `49 14`, `40 0C` y `1C`; la memoria de instrucciones
presenta el byte solicitado de manera combinacional. El resultado final que
la demo comprueba es `R0=0x3C`
([verificación](../sim/simulacion.cpp#L125)).

La siguiente traza didáctica enumera los flancos activos de `tick()` desde que
se desactiva reset, suponiendo la memoria de instrucciones normal, sin esperas
de bus ni redirects. Cada fila combina el trabajo de EX con el de F/D cuando
ambos pueden avanzar:

| Ciclo | Execute / estado CPU | Fetch/Decode | Resultado y PC arquitectónico |
|---:|---|---|---|
| 1 | `IDLE` | `FETCH_FIRST`: lee `0x48` en PC 0; determina longitud 2 | PC=0 |
| 2 | `IDLE` | `FETCH_SECOND`: lee `0x28`; decodifica y encola `LDI R0,0x28`; cursor Fetch=2 | PC=0 |
| 3 | `IDLE` completa; `issue_fetch_entry()` entrega `LDI R0` a `EXECUTE` | La entrada queda libre; Fetch vuelve a `FETCH_FIRST` | El banco aún no ha comprometido la carga |
| 4 | Ejecuta `LDI R0`; se comprometen R0=`0x28` y PC=2 | Obtiene `0x49`, primer byte de la segunda instrucción | R0=`0x28`, PC=2 |
| 5 | `IDLE` | Lee `0x14`; decodifica y encola `LDI R1,0x14`; cursor Fetch=4 | PC=2 |
| 6 | Emite `LDI R1` a `EXECUTE` | Fetch queda listo para comenzar en PC 4 | — |
| 7 | Ejecuta `LDI R1`; se comprometen R1=`0x14` y PC=4 | Obtiene `0x40`, primer byte de `ADD` | R1=`0x14`, PC=4 |
| 8 | `IDLE` | Lee `0x0C`; decodifica y encola `ADD R0,R1`; cursor Fetch=6 | PC=4 |
| 9 | Emite `ADD R0,R1` a `EXECUTE` | Fetch se prepara para PC 6 | — |
| 10 | Ejecuta `ADD`; se comprometen R0=`0x3C` y PC=6 | Obtiene y encola `HALT` (`0x1C`) | R0=`0x3C`, PC=6 |
| 11 | Emite `HALT` a `EXECUTE` | No llega a consumir otro byte antes de detenerse | R0=`0x3C`, PC=6 |
| 12 | EX reconoce `HALT`; la CPU pasa a `HALTED` | Se detiene Fetch | PC permanece en 6 |

La traza muestra el punto del solapamiento: en los ciclos 4, 7 y 10, EX
termina la instrucción actual mientras F/D obtiene el primer byte de la
siguiente. No implica que ambas etapas ejecuten dos instrucciones a la vez ni
que el PC arquitectónico se adelante al prefetchear.

## 7. Comprobación y límites de las conclusiones

`tests/unit/prueba_cpu_pipeline.cpp` construye dos instancias con la misma
imagen: una con `pipeline_enabled=true` y otra con `false`. Compara GPR, AR,
SP, PC, banderas y resultados de memoria, y exige
`pipelined_cycles < sequential_cycles`
([comparación de ciclos](../tests/unit/prueba_cpu_pipeline.cpp#L186)). Esto
respalda la equivalencia del caso de prueba y una reducción relativa de ciclos
para ese programa; no demuestra que cualquier firmware tenga la misma mejora.

El antecedente [CPU_PHASE7_PIPELINE.md](../docs/CPU_PHASE7_PIPELINE.md)
registra 38 ciclos segmentados y 62 seriales para su ejecución de prueba. Esos
números son una medición de ese programa y entorno, no una constante del
diseño: el test actual comprueba la desigualdad, no exige esos valores
exactos. El código fuente, no el resultado histórico, define la secuencia de
estados actual.

### Síntesis para explicar en una defensa

- `Cpu` combina una FSM de Fetch/Decode y una FSM multiciclo de Execute; son
  dos etapas lógicas, no cinco etapas clásicas.
- `PipelineEntry` es el búfer único que conserva PC, longitud, bytes y
  `DecodedInstruction`. `tick()` lo emite solo cuando Execute ha completado.
- F/D puede solaparse con EX; EX sigue ejecutando en orden y una instrucción a
  la vez. Los saltos tomados, `CALL` y `RET` vacían el paquete adelantado.
- El PC arquitectónico vive en `RegisterBank`; el cursor privado de Fetch se
  mueve al encolar instrucciones y se reinicia al redirigir.
- El PC secuencial se calcula sumando la longitud decodificada. La CPU usa
  escritura explícita; el puerto `pc_inc` existe en el banco, pero no es el
  mecanismo normal de avance de esta implementación.
- Las lecturas y escrituras síncronas del banco ocurren en `sync_update()`;
  la CPU prepara señales en Execute y el banco las compromete con el reloj.
- La prueba diferencial comprueba resultados equivalentes y una mejora de
  ciclos para el programa de prueba; no es una medición universal ni una
  demostración de pipeline profundo.
