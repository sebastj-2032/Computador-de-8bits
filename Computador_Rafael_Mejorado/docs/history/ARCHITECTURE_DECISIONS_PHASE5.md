# Decisiones Arquitectónicas Previas a la Fase 5: Formato de Instrucción y Convención de Pila

> **Documento histórico**: registra la revisión y aprobación del diseño de
> Fase 5. Las propuestas de 16 bits fijos y las tareas anotadas como futuras
> fueron supersedidas por decisiones y fases posteriores. La ISA vigente está
> descrita en [`../ISA.md`](../ISA.md) y el registro actual de decisiones en
> [`../DECISIONS.md`](../DECISIONS.md).

> **Registro histórico**: este documento registra la aprobación original de la ISA fija de 16 bits. Esa decisión fue enmendada por ADR-013 el 16-nov-2026 para adoptar la ISA normativa variable de 1/2/3 bytes especificada en `docs/ISA.md`. ADR-012 y la convención de pila siguen vigentes; las recomendaciones de formato de este informe ya no son normativas.

**Proyecto**: ByteCompress-8
**Fecha**: 16 de noviembre de 2026
**Estado**: **APROBADA — decisiones oficializadas el 16-nov-2026**
**Veredicto**: **APTO PARA INICIAR LA FASE 5: UNIDAD DE CONTROL Y CPU**
**Informe relacionado**: `docs/REVIEW_BEFORE_PHASE5.md` (hallazgos R-05, R-06, R-07, R-08, R-10)
**Alcance**: diseño y especificación. No se modifica hardware ni se implementa la Fase 5. La sincronización de `STACK_INIT_SP` y su prueba es la primera tarea de la Fase 5.

---

## 0. Resumen y decisiones aprobadas

| # | Decisión | Estado | Base de aprobación |
| :---: | :--- | :---: | :--- |
| **D-1** | Instrucciones de **16 bits fijos**, almacenadas **little-endian** (`mem[A]=W[7:0]`, `mem[A+1]=W[15:8]`) | **Aprobada** | ADR-005 |
| **D-2** | **Opcode de clase de 4 bits** en `W[15:12]` + payload de 12 bits con formato propio por clase | **Aprobada** | ADR-005 |
| **D-3** | Mapa de opcodes de la §3 (16 clases, subopcodes ALU y de sistema), validado en §3.6 | **Aprobada** | ADR-005 |
| **D-4** | Pila **descendente llena**: `SP` apunta a la cima; vacía = `0x200`; `PUSH` **decrementa antes** de escribir; `POP` **lee antes** de incrementar | **Aprobada** | ADR-012 |
| **D-5** | Retorno de **2 bytes little-endian**; `CALL` empuja **alto y luego bajo**; `RET` lee **bajo y luego alto** | **Aprobada** | ADR-012 |
| **D-6** | Desbordamiento/vaciado detectados por la CU con `stack_error` + `HALT`; la escritura/lectura inválida **no se ejecuta** | **Aprobada** | ADR-012 |
| **D-7** | Añadir `PUSH`/`POP` a la ISA (no figuran en `ISA.md` §4) y fijar `AR0`/`AR1` en la codificación indirecta (R-10) | **Aprobada** | ISA v1 + ADR-005 |
| **D-8** | Enmendar ADR-009: `STACK_INIT_SP` pasa de `0x1FF` a **`0x200`** | **Aprobada** | Enmienda ADR-009 + ADR-012 |

> **Las ocho decisiones están aprobadas y registradas.** El diseño queda cerrado y la Fase 5 está autorizada. `hardware/common/types.h` (`STACK_INIT_SP = 0x1FF`), `hardware/cpu/register_bank.h` y `tests/unit/test_register_bank.cpp` **siguen sin tocarse**: su sincronización a `0x200` es la **primera tarea obligatoria** de la Fase 5, no parte de esta revisión documental.

### 0.1 Criterio de la recomendación

Se ha inspeccionado el código real antes de proponer:

- `InstructionMemory` es **direccionable por byte**, 1 KiB (1024 bytes), con `read_word` **little-endian ya implementado y probado** (`hardware/memory/instruction_memory.h:95-103`, `tests/unit/test_memories.cpp:211`).
- `RegisterBank` expone `pc_inc` (**solo +1**) y `pc_write_en`; `sp_inc`, `sp_dec` y `sp_write_en`; R0–R3 de 8 bits y AR0/AR1 de 10 bits (`hardware/cpu/register_bank.h`).
- `Alu8` consume un `alu_op_t` de **4 bits** con 9 operaciones válidas (`ALU_ADD=0x0` … `ALU_CMP=0x8`) y códigos `0x9–0xF` reservados.
- `DataMemoryMap` reserva la pila en `0x180–0x1FF` (128 bytes) y **no** rechaza `0x200` (lo clasifica como `FREE_SPACE`).

---

## 1. Análisis de ADR-005 y alternativas

### 1.1 Requisitos que restringen el formato

| Requisito real | Consecuencia sobre el formato |
| :--- | :--- |
| Datos de 8 bits, direcciones de 10 bits | Toda instrucción con dirección directa o salto necesita **10 bits** de dirección |
| 4 GPR de 8 bits (R0–R3) | Se necesitan **2 bits** por registro |
| AR0/AR1 y SP de 10 bits | El acceso indirecto necesita **1 bit** de selección de AR; SP no se direcciona por instrucción |
| Memoria de instrucciones de 1 KiB, byte a byte | Es deseable que la instrucción ocupe un número entero de bytes y que la búsqueda sea regular |
| `pc_inc` solo suma 1 | El avance del PC debe expresarse como **N pulsos de +1**, no como `PC+2` |
| ALU con selector de 4 bits | El subopcode ALU puede reutilizar `alu_op_t` sin traducción |
| Load-store estricto | `LOAD`/`STORE` son las únicas instrucciones que tocan datos; el resto es registro-registro |
| Sin interrupciones ni MMU | No se necesita longitud variable para relocalización ni prefetch complejo |

### 1.2 Alternativas evaluadas

| Alternativa | ¿Cabe una dirección de 10 bits? | Coste de Unidad de Control | Densidad (1 KiB) | Impacto en hardware actual | Veredicto |
| :--- | :---: | :--- | :--- | :--- | :--- |
| **8 bits fijos** | **No** | Baja, pero incompleta | 1024 instrucciones | Ninguno | **Inviable**: no hay hueco para `addr10` ni para dos registros + opcode |
| **16 bits fijos** | **Sí** (10 bits + 2 de registro) | Media-baja: 2 búsquedas regulares por instrucción | 512 instrucciones | **Ninguno**: 2 × `pc_inc` | **Recomendada** |
| **32 bits fijos** | Sí, con mucho espacio | Media | 256 instrucciones | Ninguno | **Sobredimensionada**: duplica el coste de búsqueda y desperdicia bits |
| **8/16 variable** | Sí (las de 16) | **Alta**: estado de prefetch, longitud variable, PC no regular | 512–~700 instrucciones | Requiere lógica de secuenciación adicional | **No justificada** en 1 KiB |
| **16 bits + extensión** | Sí | Alta | Variable | Requiere palabra extra y estado | Reservada para el futuro, no para la Fase 5 |

### 1.3 Por qué se descarta la longitud variable

El ahorro teórico de la longitud variable está en las instrucciones registro-registro (1 byte en lugar de 2). Pero:

1. **El cuello de botella real es la memoria de datos (1 KiB) y el repertorio, no el código.** Un programa de 512 instrucciones es holgado para el algoritmo de compresión previsto; no hay evidencia de presión de código.
2. **Rompe la regularidad del PC.** Con longitud variable, el PC deja de tener una relación fija con la instrucción; el cálculo de la dirección de retorno de `CALL` y el alineamiento pasan a depender de la longitud decodificada. Es exactamente el tipo de complejidad que el proyecto quiere evitar.
3. **La CU necesitaría un estado de "fetch de segundo byte" condicional**, además de un decodificador de longitud. Con 16 bits fijos, el mismo estado sirve para *todas* las instrucciones y es trivialmente verificable.
4. **El ahorro no compensa el riesgo de bugs** en una arquitectura docente/verificable con SystemC.

### 1.4 Por qué 16 bits fijos y no 32

16 bits es el **mínimo** que contiene simultáneamente `opcode + registro + addr10`:

```
addr10 (10) + Rd (2) + opcode (4) = 16 bits exactos
```

Con 32 bits sobrarían 16 bits por instrucción: se duplicaría el número de ciclos de búsqueda y se reduciría el programa máximo a 256 instrucciones sin ninguna capacidad adicional que el proyecto necesite. La densidad importa más que el espacio sobrante.

### 1.5 Veredicto de la §1

**Se recomienda D-1 (16 bits fijos, little-endian) y D-2 (clase de 4 bits + payload de 12).** No es una aceptación por defecto: es la única alternativa que (a) representa todos los modos previstos sin ambigüedad, (b) no exige cambios en `RegisterBank` ni en `InstructionMemory`, y (c) mantiene la CU en una máquina de estados de dos fases de búsqueda idéntica para toda instrucción.

## 2. Formato definitivo de instrucciones

### 2.1 Palabra de instrucción y orden de bytes

La instrucción es una palabra `W[15:0]` de 16 bits. Se almacena en dos bytes consecutivos, **little-endian**, para coincidir con `InstructionMemory::read_word` (ya probado) y con el formato `.bc8`:

```
Dirección A (par):     mem[A]     = W[7:0]    (byte bajo)
Dirección A+1:         mem[A+1]   = W[15:8]   (byte alto)

W = mem[A] | (mem[A+1] << 8)
```

Ejemplo: `LDI R0, 0x41` = `0x1041` → `mem[A]=0x41`, `mem[A+1]=0x10`.

**Justificación del orden**: no es una elección libre. `read_word` y las pruebas de memoria ya fijan little-endian; cambiarlo obligaría a modificar y revalidar la Fase 3 y a divergir de `.bc8`. Little-endian además permite que el byte de clase (`W[15:12]`) quede en el **segundo** byte y que el primer byte contenga el dato útil (`imm8`/`port8`), lo que no aporta ventaja funcional pero mantiene la compatibilidad existente.

### 2.2 Distribución general de bits

```
 15 14 13 12 | 11 10  9  8 |  7  6  5  4 |  3  2  1  0
+------------+-------------------------------------------+
|   CLASE    |            PAYLOAD (12 bits)              |
+------------+-------------------------------------------+
    4 bits                    12 bits
```

- **`W[15:12]` — clase (4 bits)**: familia de instrucción. Es el primer nivel de decodificación.
- **`W[11:0]` — payload (12 bits)**: interpretado según la clase. No hay un formato único; hay un formato por clase, elegido para que los campos caros (dirección de 10 bits, inmediato de 8 bits) queden **contiguos y alineados a la base**.

### 2.3 Formatos por clase

| Clase | Instrucción | Campos del payload `W[11:0]` |
| :---: | :--- | :--- |
| `0x0` | ALU | `alu_op[3:0]` en `W[11:8]`; `Rd` en `W[7:6]`; `Rs` en `W[5:4]`; `W[3:0]=0000` |
| `0x1` | `LDI Rd, imm8` | `W[11:10]=00`; `Rd` en `W[9:8]`; `imm8[7:0]` en `W[7:0]` |
| `0x2` | `LOAD Rd, [ARx]` | `Rd` en `W[11:10]`; `ARx` en `W[9]`; `W[8:0]=0` |
| `0x3` | `LOAD Rd, [addr10]` | `Rd` en `W[11:10]`; `addr10[9:0]` en `W[9:0]` |
| `0x4` | `STORE [ARx], Rs` | `Rs` en `W[11:10]`; `ARx` en `W[9]`; `W[8:0]=0` |
| `0x5` | `STORE [addr10], Rs` | `Rs` en `W[11:10]`; `addr10[9:0]` en `W[9:0]` |
| `0x6` | `SETAR ARx, addr10` | `ARx` en `W[11]`; `W[10]=0`; `addr10[9:0]` en `W[9:0]` |
| `0x7` | `MOV Rd, Rs` | `W[11:8]=0000`; `Rd` en `W[7:6]`; `Rs` en `W[5:4]`; `W[3:0]=0000` |
| `0x8` | `JMP addr10` | `W[11:10]=00`; `addr10[9:0]` en `W[9:0]` |
| `0x9` | `Jcc addr10` | `cond[1:0]` en `W[11:10]`; `addr10[9:0]` en `W[9:0]` |
| `0xA` | `CALL addr10` | `W[11:10]=00`; `addr10[9:0]` en `W[9:0]` |
| `0xB` | `RET` | Todo el payload reservado a `0` |
| `0xC` | `IN Rd, port8` | `Rd` en `W[11:10]`; `W[9:8]=00`; `port8[7:0]` en `W[7:0]` |
| `0xD` | `OUT port8, Rs` | `Rs` en `W[11:10]`; `W[9:8]=00`; `port8[7:0]` en `W[7:0]` |
| `0xE` | `PUSH Rs` / `POP Rd` | `W[11:10]=00` (PUSH) o `01` (POP); `R` en `W[9:8]`; `W[7:0]=0` |
| `0xF` | Sistema | `subop[3:0]` en `W[11:8]`; `W[7:0]=0` |

Reglas de campo que se cumplen en **todas** las clases:

1. **La dirección de 10 bits, cuando existe, ocupa siempre `W[9:0]`**, contigua y alineada a la base del payload. El decodificador la extrae con un solo `range(9,0)`.
2. **El inmediato o puerto de 8 bits, cuando existe, ocupa siempre `W[7:0]`**, contiguo.
3. **El registro único de transferencia, cuando existe, ocupa `W[11:10]`** (el hueco alto que deja la dirección).
4. **Los pares de registros de ALU/MOV ocupan `W[7:6]=Rd` y `W[5:4]=Rs`**. Se elige esta posición porque el subopcode ALU ocupa `W[11:8]` y porque `{clase, alu_op}` forma un opcode extendido de 8 bits (`0x00`–`0x0F`) natural de decodificar.
5. Los campos no usados se escriben a **cero** por el ensamblador y la CU los ignora. Esto permite futuras extensiones sin romper binarios existentes.

### 2.4 Búsqueda de instrucción y avance del PC

`RegisterBank` solo ofrece `pc_inc` (+1). El formato fijo de 16 bits se adapta **sin tocar el hardware** mediante dos pulsos de búsqueda:

| Ciclo | Acción | Efecto en PC |
| :---: | :--- | :--- |
| `T0` | `addr ← PC`; `W[7:0] ← InstructionMemory.data_out` | `PC ← PC+1` |
| `T1` | `addr ← PC`; `W[15:8] ← InstructionMemory.data_out` | `PC ← PC+1` |
| `T2…` | Decodificación y ejecución (según instrucción) | sin avance secuencial |

Consecuencias:

- **Tras la búsqueda, `PC = dirección_de_la_instrucción + 2`**. Esa es la dirección de retorno que debe empujar `CALL`.
- **No se necesita `pc_inc2` ni un bus de 16 bits**: dos ciclos con el mismo `pc_inc` bastan. Es la razón principal por la que el formato fijo es compatible con el banco de registros actual.
- **Toda instrucción ocupa una dirección par** si el cargador y el ensamblador respetan la alineación. El PC de 10 bits direcciona 1024 bytes = 512 palabras.
- **La misma secuencia de dos búsquedas sirve para todas las instrucciones**, sin casos especiales ni longitudes variables.
- Los saltos (`JMP`, `Jcc`, `CALL`) escriben el PC con `pc_write_en`; la CU debe **inhibir el `pc_inc` secuencial** en el ciclo de ejecución para que no se sume un avance adicional tras el salto.
- `RET` es un salto indirecto: carga `PC` desde dos lecturas de pila y también inhibe el avance secuencial.

### 2.5 Alineación y destinos válidos

- Los destinos de `JMP`, `Jcc` y `CALL` deben ser **pares** (`addr[0]=0`) y **≤ `0x3FC`**. Un destino impar provocaría que la segunda búsqueda leyera el byte alto de la instrucción anterior; un destino `0x3FE` o `0x3FF` no puede alojar una instrucción completa.
- **`CALL` solo es válido si la instrucción que lo contiene empieza en `≤ 0x3FA`**, porque su retorno es `sitio + 2` y debe ser un inicio de instrucción válido (`≤ 0x3FC`). `CALL` en `0x3FC` es inválido: el retorno `0x3FE` no es un inicio válido.
- `JMP`/`Jcc` a `0x3FF` es además impar y por tanto inválido por alineación.
- La política completa del límite superior se fija en §2.6 y se valida en §3.6.

### 2.6 Límite superior de la memoria de instrucciones

#### 2.6.1 El problema

El PC es de 10 bits (`0x000–0x3FF`) y cada instrucción ocupa 2 bytes. Una instrucción que comenzara en `0x3FE` ocuparía `0x3FE–0x3FF`; tras la segunda búsqueda el PC debería valer `0x400`, que **no es representable** en 10 bits. Si el hardware simplemente incrementara, el PC envolvería a `0x000` y el procesador ejecutaría código arbitrario sin señalar el error. Prohibir solo `CALL` en `0x3FE` no resuelve el caso: cualquier instrucción en `0x3FE`, o un salto a `0x3FE`, reproduce el mismo desbordamiento.

#### 2.6.2 Decisión: última instrucción válida en `0x3FC`

| Dirección | Uso | ¿Inicio de instrucción? |
| :---: | :--- | :---: |
| `0x000–0x3FB` | Programa, instrucciones de 2 bytes alineadas | Sí (pares) |
| `0x3FC–0x3FD` | **Última instrucción válida** de 16 bits | Sí, solo en `0x3FC` (par) |
| `0x3FE–0x3FF` | **Reservado, no ejecutable**; relleno defensivo `HALT` (`00 F1`) | **No** |

- **Última dirección válida para iniciar una instrucción: `0x3FC`.**
- `0x3FE–0x3FF` quedan **reservados**: no forman parte de la imagen de programa, no son un destino de salto y no se ejecutan.
- **No se usa `0x3FE` como instrucción terminal de 1 byte.** Esa alternativa rompería la regularidad del formato fijo, exigiría un caso especial en la FSM de búsqueda y dejaría igualmente un PC final no representable. La instrucción terminal es `HALT`, que puede residir en cualquier dirección válida.
- El patrón `HALT` en `0x3FE–0x3FF` es **defensa en profundidad**, no una instrucción arquitectónicamente válida: si un fallo de la CU intentara buscar allí, leería una palabra que detendría la CPU en lugar de ejecutar basura. La comprobación de rango sigue siendo obligatoria.

#### 2.6.3 Comportamiento del PC y del fetch

La CU aplica esta secuencia **antes de cada búsqueda**:

```
si PC > 0x3FC:
    instruction_address_error ← 1
    HALT
    no se lee memoria, no se incrementa PC, no se escriben registros
```

- Con `PC ≤ 0x3FC`, la búsqueda lee `mem[PC]` y `mem[PC+1]`; como `PC+1 ≤ 0x3FD`, **nunca se accede a `0x3FE`/`0x3FF` durante un fetch válido**.
- Tras la segunda búsqueda, `PC = sitio + 2 ≤ 0x3FE`. **`PC=0x3FE` es el centinela de fin de memoria**: no es una dirección de instrucción, sino el valor que toma el PC al completar la última instrucción válida.
- Si la instrucción en `0x3FC` es `HALT` o un salto, el centinela se sobrescribe o se detiene la CPU. Si es una instrucción secuencial, la siguiente búsqueda con `PC=0x3FE` produce `instruction_address_error` + `HALT`. **No hay envoltura a `0x000`.**
- `pc_inc` se inhibe siempre que `pc_write_en` esté activo (`JMP`, `Jcc` tomado, `CALL`, `RET`). Así el PC no suma un avance espurio tras un salto.
- `PC=0x3FF` solo podría provenir de un `pc_write_en` ilegal; la misma comprobación `PC > 0x3FC` lo rechaza antes de leer.

#### 2.6.4 Destinos de salto y llamada

| Instrucción | Condición de destino válido | Último valor legal |
| :--- | :--- | :---: |
| `JMP` / `Jcc` | par y `≤ 0x3FC` | `0x3FC` |
| `CALL` | destino par y `≤ 0x3FC`; además `sitio + 2 ≤ 0x3FC` | destino `0x3FC`, sitio `≤ 0x3FA` |
| `RET` | dirección reconstruida par y `≤ 0x3FC`; `hi[7:2]=0` | `0x3FC` |

- Un destino impar, `0x3FE` o `0x3FF` → `instruction_address_error` + `HALT`, sin escribir `PC`.
- Un `CALL` cuyo retorno sería `0x3FE` (sitio `0x3FC`) → `instruction_address_error` + `HALT`, **antes** de escribir la pila.
- Un `RET` con byte alto corrupto (`hi[7:2] ≠ 0`) o dirección impar/fuera de rango → `stack_error` + `HALT`, sin cambiar `SP` ni `PC` (ver §4.8).

#### 2.6.5 Reglas del cargador

`InstructionMemory` tiene 1024 bytes físicos, pero la **imagen de programa ejecutable** es de **1022 bytes** (`0x000–0x3FD`):

1. **Longitud máxima: 1022 bytes** (`0x3FE` bytes), correspondiente a **511 instrucciones** de 16 bits (`0x000–0x3FC`).
2. El programa debe empezar en una dirección **par** y tener **longitud par**. Una longitud impar dejaría media instrucción y se rechaza.
3. El cargador **no escribe nunca** `0x3FE` ni `0x3FF`; si la imagen intentara cubrirlos, se rechaza el programa completo.
4. Las posiciones no escritas dentro de la zona de programa se rellenan con `HALT` (`00 F1`), no con `0x0000` (que decodifica como `ADD R0,R0`, §7.4).
5. `0x3FE–0x3FF` se inicializan al patrón `HALT` (`00 F1`) y permanecen fuera del espacio cargable.
6. El cargador/ensamblador debe rechazar además: instrucciones en dirección impar, `CALL` con sitio `> 0x3FA`, y destinos de salto impares o `> 0x3FC`.

#### 2.6.6 Coherencia con la memoria de 1 KiB y el PC de 10 bits

La capacidad física sigue siendo 1024 bytes y 512 posiciones de 16 bits, pero **solo 511 pueden ser inicio de instrucción**. Se pierde una palabra (2 bytes) y se gana una garantía: **ningún fetch válido puede desbordar el PC**. Es el mismo tipo de sacrificio que reservar la dirección `0x200` como centinela de pila vacía: un valor fuera del espacio útil que elimina una ambigüedad. La pérdida (0,2% de la memoria) es irrelevante para el alcance del proyecto y evita por completo la clase de fallo "PC envuelve y ejecuta datos".


---

## 3. Tabla de codificación y mapa de opcodes

### 3.1 Mapa de clases (`W[15:12]`)

| Clase | Mnemónico | Formato del payload | Estado |
| :---: | :--- | :--- | :--- |
| `0x0` | ALU (`ADD`…`CMP`) | `alu_op[3:0]` + `Rd` + `Rs` + `0000` | Definida |
| `0x1` | `LDI` | `00` + `Rd` + `imm8` | Definida |
| `0x2` | `LOAD` indirecto | `Rd` + `ARx` + `000000000` (9 ceros) | Definida |
| `0x3` | `LOAD` directo | `Rd` + `addr10` | Definida |
| `0x4` | `STORE` indirecto | `Rs` + `ARx` + `000000000` (9 ceros) | Definida |
| `0x5` | `STORE` directo | `Rs` + `addr10` | Definida |
| `0x6` | `SETAR` | `ARx` + `0` + `addr10` | Definida |
| `0x7` | `MOV` | `0000` + `Rd` + `Rs` + `0000` | Definida |
| `0x8` | `JMP` | `00` + `addr10` | Definida |
| `0x9` | `Jcc` | `cond` + `addr10` | Definida |
| `0xA` | `CALL` | `00` + `addr10` | Definida |
| `0xB` | `RET` | reservado (todo 0) | Definida |
| `0xC` | `IN` | `Rd` + `00` + `port8` | Definida |
| `0xD` | `OUT` | `Rs` + `00` + `port8` | Definida |
| `0xE` | `PUSH`/`POP` | `op` + `R` + `00000000` (8 ceros) | Definida |
| `0xF` | Sistema (`NOP`, `HALT`) | `subop` + `00000000` | Parcialmente definida |

**Las 16 clases quedan asignadas.** No hay una clase libre para una familia futura; el crecimiento debe hacerse por **subopcodes** dentro de las clases existentes (§7.3).

### 3.2 Subopcodes de la clase ALU (`0x0`, `W[11:8]`)

El subopcode es **exactamente** el valor de `AluOp` (`hardware/common/types.h:60-70`), sin traducción:

| `W[11:8]` | Operación | Efecto | Escribe registro | Escribe banderas |
| :---: | :--- | :--- | :---: | :---: |
| `0x0` | `ADD Rd, Rs` | `Rd ← Rd + Rs` | Sí | Sí |
| `0x1` | `SUB Rd, Rs` | `Rd ← Rd − Rs` | Sí | Sí |
| `0x2` | `INC Rd` | `Rd ← Rd + 1` (`Rs=00`) | Sí | Sí |
| `0x3` | `DEC Rd` | `Rd ← Rd − 1` (`Rs=00`) | Sí | Sí |
| `0x4` | `AND Rd, Rs` | `Rd ← Rd & Rs` | Sí | Sí |
| `0x5` | `OR Rd, Rs` | `Rd ← Rd \| Rs` | Sí | Sí |
| `0x6` | `XOR Rd, Rs` | `Rd ← Rd ^ Rs` | Sí | Sí |
| `0x7` | `NOT Rd` | `Rd ← ~Rd` (`Rs=00`) | Sí | Sí |
| `0x8` | `CMP Rd, Rs` | `Rd − Rs`, solo banderas | **No** | Sí |
| `0x9–0xF` | Reservado | **Inválido** (no es NOP arquitectónico) | No | No |

> **Nota crítica (R-08)**: la ALU implementa los códigos reservados como "NOP determinista" que produce `Z=1`. La CU **no debe** tratarlos como NOP: debe decodificarlos como instrucción inválida, inhibir `r_write_en` y `flags_write_en` y señalizar error. De lo contrario, un opcode corrupto alteraría banderas silenciosamente.

Para `CMP`, la CU activa la ALU pero **inhibe `r_write_en`**; el resultado se descarta y solo se capturan banderas.

### 3.3 Condiciones de `Jcc` (`0x9`, `W[11:10]`)

| `cond` | Mnemónico | Condición |
| :---: | :--- | :--- |
| `00` | `JZ` | `Z=1` |
| `01` | `JNZ` | `Z=0` |
| `10` | `JC` | `C=1` |
| `11` | `JNC` | `C=0` |

Solo hay cuatro condiciones porque `V` no se genera (ADR-011) y no hay comparación con signo. Es coherente con el alcance actual; añadir condiciones con signo exigiría `V` y una ALU nueva, fuera de la Fase 5.

### 3.4 Subopcodes de la clase Sistema (`0xF`, `W[11:8]`)

| `W[11:8]` | Instrucción | Efecto |
| :---: | :--- | :--- |
| `0x0` | `NOP` | No altera estado; consume ciclo |
| `0x1` | `HALT` | Detiene la CPU |
| `0x2–0xF` | Reservado | Inválido → `instruction_error` |

### 3.5 Codificaciones de referencia (vectores dorados)

Estas codificaciones deben convertirse en pruebas unitarias del ensamblador y del decodificador. El valor mostrado es la palabra `W`; los bytes en memoria se escriben en orden little-endian.

| Instrucción | `W` (hex) | `mem[A]` | `mem[A+1]` |
| :--- | :---: | :---: | :---: |
| `ADD R1, R2` | `0x0060` | `0x60` | `0x00` |
| `SUB R3, R0` | `0x01C0` | `0xC0` | `0x01` |
| `CMP R2, R1` | `0x0890` | `0x90` | `0x08` |
| `INC R0` | `0x0200` | `0x00` | `0x02` |
| `LDI R0, 0x41` | `0x1041` | `0x41` | `0x10` |
| `LDI R3, 0xFF` | `0x13FF` | `0xFF` | `0x13` |
| `LOAD R3, [AR1]` | `0x2E00` | `0x00` | `0x2E` |
| `LOAD R3, [0x123]` | `0x3D23` | `0x23` | `0x3D` |
| `STORE [AR0], R2` | `0x4800` | `0x00` | `0x48` |
| `STORE [0x123], R3` | `0x5D23` | `0x23` | `0x5D` |
| `SETAR AR1, 0x123` | `0x6923` | `0x23` | `0x69` |
| `MOV R1, R2` | `0x7060` | `0x60` | `0x70` |
| `JMP 0x000` | `0x8000` | `0x00` | `0x80` |
| `JZ 0x020` | `0x9020` | `0x20` | `0x90` |
| `JNZ 0x020` | `0x9420` | `0x20` | `0x94` |
| `JC 0x020` | `0x9820` | `0x20` | `0x98` |
| `JNC 0x020` | `0x9C20` | `0x20` | `0x9C` |
| `CALL 0x200` | `0xA200` | `0x00` | `0xA2` |
| `RET` | `0xB000` | `0x00` | `0xB0` |
| `IN R1, 0x05` | `0xC405` | `0x05` | `0xC4` |
| `OUT 0x05, R2` | `0xD805` | `0x05` | `0xD8` |
| `PUSH R2` | `0xE200` | `0x00` | `0xE2` |
| `POP R2` | `0xE600` | `0x00` | `0xE6` |
| `NOP` | `0xF000` | `0x00` | `0xF0` |
| `HALT` | `0xF100` | `0x00` | `0xF1` |

Comprobación de consistencia de los campos (ejemplos):

- `0x3D23` = `0011 11 01 0010 0011`: clase `3`, `Rd=11` (R3), `addr10=0x123`. ✓
- `0x6923` = `0110 1 0 01 0010 0011`: clase `6`, `ARx=1` (AR1), `addr10=0x123`. ✓
- `0x9C20` = `1001 11 00 0010 0000`: clase `9`, `cond=11` (JNC), `addr10=0x020`. ✓
- `0xE600` = `1110 01 10 0000 0000`: clase `E`, operación `01` (POP), `R=10` (R2). ✓

### 3.6 Validación definitiva de D-3

#### 3.6.1 Unicidad de decodificación

La clase `W[15:12]` **particiona** el espacio de 16 bits en 16 conjuntos disjuntos y las 16 clases están asignadas. Por tanto, ninguna palabra puede pertenecer a dos familias. Dentro de cada clase, los subcampos que seleccionan operación son disjuntos:

| Clase | Campo de selección | Valores válidos | Valores inválidos |
| :---: | :--- | :--- | :--- |
| `0x0` | `W[11:8]` | `0x0–0x8` (9 operaciones) | `0x9–0xF` |
| `0x9` | `W[11:10]` | `00, 01, 10, 11` (4 condiciones) | ninguno |
| `0xE` | `W[11:10]` | `00` (PUSH), `01` (POP) | `10, 11` |
| `0xF` | `W[11:8]` | `0x0` (NOP), `0x1` (HALT) | `0x2–0xF` |

**Conclusión**: toda palabra que supera la validación canónica de §3.6.2 decodifica a **exactamente una** instrucción. Ninguna palabra válida es ambigua y ninguna pertenece a dos instrucciones.

Recuento del espacio de codificación (solo palabras canónicas):

| Clase | Combinaciones válidas | Cálculo |
| :---: | ---: | :--- |
| ALU | 108 | 6 binarias × 4 × 4 + 3 unarias × 4 |
| `LDI` | 1.024 | 4 × 256 |
| `LOAD [ARx]` | 8 | 4 × 2 |
| `LOAD [addr]` | 4.096 | 4 × 1.024 |
| `STORE [ARx]` | 8 | 4 × 2 |
| `STORE [addr]` | 4.096 | 4 × 1.024 |
| `SETAR` | 2.048 | 2 × 1.024 |
| `MOV` | 16 | 4 × 4 |
| `JMP` | 1.024 | 1.024 direcciones (511 destinos ejecutables) |
| `Jcc` | 4.096 | 4 × 1.024 (511 destinos por condición) |
| `CALL` | 1.024 | 1.024 direcciones (511 destinos; sitio ≤ `0x3FA`) |
| `RET` | 1 | única |
| `IN` | 1.024 | 4 × 256 |
| `OUT` | 1.024 | 4 × 256 |
| `PUSH`/`POP` | 8 | 2 × 4 |
| `NOP`/`HALT` | 2 | 2 |
| **Total canónico** | **19.607** | de 65.536 palabras |

Las **45.929** palabras restantes no son canónicas y deben producir `instruction_error` + `HALT` (§3.6.7). Los recuentos de `JMP`/`Jcc`/`CALL` incluyen codificaciones con destinos no ejecutables; son válidas como *decodificación* pero se validan como *operando* antes de ejecutar (§3.6.5).

#### 3.6.2 Máscaras canónicas

Una palabra es canónica si `(W & máscara) == valor` y se cumplen las comprobaciones adicionales. Los bits no asignados por el formato valen **siempre 0**.

| Clase | Instrucción | Máscara | Valor | Comprobación adicional |
| :---: | :--- | :---: | :---: | :--- |
| `0x0` | ALU | `0xF00F` | `0x0000` | `alu_op ∈ 0x0–0x8`; INC/DEC/NOT exigen `Rs=00` |
| `0x1` | `LDI` | `0xFC00` | `0x1000` | — |
| `0x2` | `LOAD [ARx]` | `0xF1FF` | `0x2000` | — |
| `0x3` | `LOAD [addr10]` | `0xF000` | `0x3000` | — (dirección de **datos**, sin alineación) |
| `0x4` | `STORE [ARx]` | `0xF1FF` | `0x4000` | — |
| `0x5` | `STORE [addr10]` | `0xF000` | `0x5000` | — (dirección de **datos**, sin alineación) |
| `0x6` | `SETAR` | `0xF400` | `0x6000` | — |
| `0x7` | `MOV` | `0xFF0F` | `0x7000` | — |
| `0x8` | `JMP` | `0xFC00` | `0x8000` | destino par y `≤ 0x3FC` |
| `0x9` | `Jcc` | `0xF000` | `0x9000` | `cond ∈ 00–11`; destino par y `≤ 0x3FC` |
| `0xA` | `CALL` | `0xFC00` | `0xA000` | destino par y `≤ 0x3FC`; sitio `≤ 0x3FA` |
| `0xB` | `RET` | `0xFFFF` | `0xB000` | dirección de retorno válida (§4.8) |
| `0xC` | `IN` | `0xF300` | `0xC000` | — |
| `0xD` | `OUT` | `0xF300` | `0xD000` | — |
| `0xE` | `PUSH`/`POP` | `0xF0FF` | `0xE000` | `op ∈ {00, 01}` |
| `0xF` | Sistema | `0xF0FF` | `0xF000` | `subop ∈ {0x0, 0x1}` |

**Distinción importante**: la alineación y el límite `0x3FC` se aplican a **direcciones de instrucción** (destinos de `JMP`/`Jcc`/`CALL` y retorno de `RET`). Las direcciones de **datos** de `LOAD`/`STORE`/`SETAR` son de 10 bits y pueden ser pares o impares en todo `0x000–0x3FF`; no se alinean.

#### 3.6.3 Suficiencia de campos

| Campo | Bits | Rango representable | Clases que lo usan |
| :--- | :---: | :--- | :--- |
| `Rd` / `Rs` | 2 | `R0–R3` | `0x0`, `0x1`, `0x2`, `0x3`, `0x4`, `0x5`, `0x7`, `0xC`, `0xD`, `0xE` |
| `ARx` | 1 | `AR0`, `AR1` | `0x2`, `0x4`, `0x6` |
| `addr10` | 10 | `0x000–0x3FF` | `0x3`, `0x5`, `0x6`, `0x8`, `0x9`, `0xA` |
| `imm8` | 8 | `0x00–0xFF` | `0x1` |
| `port8` | 8 | `0x00–0xFF` (256 puertos) | `0xC`, `0xD` |
| `cond` | 2 | 4 condiciones (`JZ`, `JNZ`, `JC`, `JNC`) | `0x9` |
| `alu_op` | 4 | `0x0–0x8` | `0x0` |
| subop sistema | 4 | `0x0–0x1` | `0xF` |
| op PUSH/POP | 2 | `00`, `01` | `0xE` |

**Conclusión**: todos los registros (4 GPR + 2 AR), todos los inmediatos de 8 bits, todos los puertos de 8 bits y todas las direcciones de 10 bits son representables. Ninguna instrucción del repertorio carece de bits para sus operandos.

#### 3.6.4 Modos de direccionamiento representables

| Modo | Instrucciones | Codificación | Ejemplo |
| :--- | :--- | :--- | :--- |
| Inmediato | `LDI` | `imm8` en `W[7:0]` | `LDI R0,0x41` = `0x1041` |
| Registro a registro | ALU, `MOV` | `Rd`/`Rs` de 2 bits | `ADD R1,R2` = `0x0060` |
| Indirecto por registro | `LOAD`/`STORE [AR0/AR1]` | `ARx` de 1 bit | `LOAD R3,[AR1]` = `0x2E00` |
| Directo absoluto | `LOAD`/`STORE [addr10]`, `SETAR` | `addr10` en `W[9:0]` | `STORE [0x123],R3` = `0x5D23` |
| Absoluto de control | `JMP`, `Jcc`, `CALL` | `addr10` en `W[9:0]` | `CALL 0x200` = `0xA200` |
| Implícito (SP) | `PUSH`, `POP`, `CALL`, `RET` | sin campo de dirección | `PUSH R2` = `0xE200` |
| E/S aislada | `IN`, `OUT` | `port8` en `W[7:0]` | `OUT 0x05,R2` = `0xD805` |
| Sin operando | `NOP`, `HALT`, `RET` | payload reservado a 0 | `HALT` = `0xF100` |

No se define direccionamiento relativo al PC ni indexado con desplazamiento; **no son necesarios** para el repertorio previsto. Si se añadieran, requerirían una clase nueva o un escape, y hoy no hay clase libre (§7.3). No es una limitación para la Fase 5.

#### 3.6.5 Saltos y llamadas: direcciones válidas

- El campo `addr10` codifica `0x000–0x3FF`, pero un **destino ejecutable** debe ser **par** y **≤ `0x3FC`**: 511 destinos válidos (`0x000, 0x002, …, 0x3FC`).
- **`CALL`** añade la restricción de que el retorno `sitio+2` sea un inicio válido: el último sitio legal es `0x3FA` (retorno `0x3FC`). `CALL` en `0x3FC` se rechaza antes de escribir la pila.
- **`RET`** valida que `hi[7:2]=0`, que la dirección reconstruida sea par y `≤ 0x3FC`. Si no, `stack_error` + `HALT` sin modificar `SP` ni `PC`.
- No existe salto relativo ni envoltura del PC: la comprobación `PC > 0x3FC` antes del fetch (§2.6.3) cierra el espacio.

| Caso | Resultado |
| :--- | :--- |
| `JMP 0x3FC` | Válido |
| `JMP 0x3FE` / `JMP 0x3FF` | `instruction_address_error` + `HALT` |
| `JMP 0x021` | `instruction_address_error` + `HALT` (impar) |
| `CALL 0x3FC` desde `0x010` | Válido (destino y retorno válidos) |
| `CALL 0x200` desde `0x3FA` | Válido (retorno `0x3FC`) |
| `CALL 0x200` desde `0x3FC` | `instruction_address_error` + `HALT` (retorno `0x3FE`) |
| `RET` con retorno `0x3FC` | Válido |
| `RET` con retorno `0x3FE` o impar | `stack_error` + `HALT` |

#### 3.6.6 Códigos reservados: comportamiento definido

| Reserva | Valores | Comportamiento |
| :--- | :--- | :--- |
| Subopcodes ALU no implementados | `0x9–0xF` | **Inválidos** → `instruction_error` + `HALT` |
| Subopcodes de sistema no usados | `0x2–0xF` | **Inválidos** → `instruction_error` + `HALT` |
| Operaciones PUSH/POP no usadas | `10`, `11` | **Inválidos** → `instruction_error` + `HALT` |
| Bits fijos no canónicos | cualquiera distinto de §3.6.2 | **Inválidos** → `instruction_error` + `HALT` |

`ADC`, `SBC`, `SHL` y `SHR` **no forman parte de la ISA v1**. Sus códigos naturales (`0x9–0xC`) quedan **reservados e inválidos** hasta que se implementen; la CU no debe tratarlos como NOP ni la ALU como operación válida. Esto cierra R-08: el "NOP determinista" de la ALU es un comportamiento interno, no una instrucción arquitectónica.

#### 3.6.7 Política de instrucciones inválidas

La CU evalúa en este orden y **se detiene en la primera comprobación que falla**:

| Orden | Comprobación | Error | Efectos prohibidos |
| :---: | :--- | :--- | :--- |
| 1 | `PC ≤ 0x3FC` antes del fetch | `instruction_address_error` | Ninguna lectura, ningún `pc_inc` |
| 2 | Clase, máscara canónica y subop válidos | `instruction_error` | Ningún registro, memoria, bandera ni `PC` |
| 3 | Destino/retorno de control válido | `instruction_address_error` | Ningún `PC`, ninguna escritura de pila |
| 4 | Límites de pila de la operación | `stack_error` | Ningún `SP`, memoria o `PC` |
| 5 | Ejecución y commit | — | Efectos completos o ninguno |

Reglas adicionales:

- **Sin efectos parciales**: una instrucción inválida no escribe registros, memoria ni banderas, y no modifica `SP` ni `PC`. El estado arquitectónico queda exactamente como antes de la instrucción.
- **Parada determinista**: cualquier error fuerza `HALT` y deja la CPU detenida hasta `reset`. No hay traps, interrupciones ni recuperación automática.
- **Errores observables**: la CU expone `instruction_error`, `instruction_address_error` y `stack_error` (nuevas salidas de la CU, no del hardware actual) para que las pruebas puedan distinguir la causa. Un código agregado de 2–3 bits es suficiente.
- **Prioridad**: si varias condiciones fallan, se reporta la primera según la tabla. Esto hace los tests reproducibles.
- **`pc_inc` inhibido**: en cualquier error no se avanza el PC; en un salto válido se inhibe el incremento secuencial.

#### 3.6.8 Resultado de la validación

- **Unicidad**: 16 clases disjuntas + subopcodes disjuntos → sin ambigüedad.
- **Campos**: todos los registros, inmediatos, puertos y direcciones son representables.
- **Modos**: inmediato, registro, indirecto, directo, implícito y E/S aislada quedan cubiertos.
- **Saltos/llamadas**: direcciones válidas definidas; `CALL` y `RET` con restricciones explícitas.
- **Reservados**: todos tienen comportamiento definido (inválido + `HALT`).
- **Vectores dorados**: las 25 codificaciones de §3.5 se verificaron aritméticamente contra las definiciones de campo, **25/25 correctas**.

**D-3 queda aprobada sin modificaciones al mapa de §3.** No se ha encontrado ninguna limitación que exija cambiar la codificación.

---

## 4. Convención definitiva de la pila

### 4.1 Punto de partida y conflicto detectado

| Fuente | Valor de `SP` inicial | Consecuencia |
| :--- | :---: | :--- |
| Enunciado de esta revisión | **`0x200`** | Pila vacía = un byte por encima de `STACK_END` |
| `docs/ISA.md:23` | `0x1FF` | Afirma que es el "valor inicial adoptado" |
| ADR-009 (`docs/DECISIONS.md`) | `0x1FF` | Decisión previa registrada |
| `hardware/common/types.h:106` | `0x1FF` | `STACK_INIT_SP` |
| `hardware/cpu/register_bank.h:160` | `0x1FF` | `reset_state()` |
| `tests/unit/test_register_bank.cpp:121` | `0x1FF` | Prueba que lo verifica |

**Conflicto real, no cosmético.** Si se mantiene `0x1FF` con la convención de "decrementar antes de escribir" (D-4), el primer `PUSH` escribiría en `0x1FE` y **el byte `0x1FF` nunca se usaría**: la capacidad efectiva bajaría a 127 bytes y el tope de pila quedaría desaprovechado. Para conservar `0x1FF` habría que cambiar a "escribir antes de decrementar", lo que contradice D-4 y hace que `SP` no apunte a la cima. Por eso **el valor inicial y la convención deben aprobarse juntos** (D-4 + D-8).

> **Resolución (16-nov-2026)**: D-4 y D-8 quedaron aprobadas. La convención oficial es `SP=0x200` vacía con pre-decremento. Las referencias a `0x1FF` de esta tabla son el **estado histórico** que motivó la enmienda, no la convención vigente. La sincronización del código a `0x200` es la primera tarea de la Fase 5.

### 4.2 Convención aprobada: pila descendente llena

- La pila crece **hacia direcciones menores**, de `0x1FF` hacia `0x180`.
- **`SP` apunta a la cima ocupada** (último byte escrito). Por tanto, `SP=0x200` significa **pila vacía** (un byte por encima del tope).
- `SP` es de 10 bits, pero la pila solo es válida en `[0x180, 0x1FF]`; `0x200` es únicamente el centinela de vacío.
- La pila es **byte a byte**: `SP` puede ser par o impar. No se exige alineación.

```
Dirección    Contenido              SP
0x200        (centinela de vacío)   ← vacía
0x1FF        último byte empujado   ← SP tras un PUSH
0x1FE        penúltimo byte
 ...
0x180        fondo de la pila       ← SP con 128 bytes (llena)
0x17F        (fuera de la pila)     ← nunca alcanzado por una operación válida
```

> El estado "lleno" es `SP=0x180`, no `0x17F`: con 128 bytes ocupados la cima es `0x180`. El valor `0x17F` solo aparecería si se permitiera un byte 129, cosa que la CU rechaza. Así, los dos extremos se detectan comparando `SP` con `0x200` (vacío) y `0x180` (lleno), sin bits extra.

### 4.3 Operaciones elementales

| Operación | Secuencia exacta | `SP` antes → después | Acceso |
| :--- | :--- | :---: | :--- |
| `PUSH Rs` | `SP ← SP − 1`; `mem[SP] ← Rs` | `0x200 → 0x1FF` (primer push) | 1 escritura |
| `POP Rd` | `Rd ← mem[SP]`; `SP ← SP + 1` | `0x1FF → 0x200` (último pop) | 1 lectura |
| `CALL addr10` | `SP ← SP − 1`; `mem[SP] ← ret[9:8]`; `SP ← SP − 1`; `mem[SP] ← ret[7:0]`; `PC ← addr10` | `0x200 → 0x1FE` | 2 escrituras |
| `RET` | `lo ← mem[SP]`; `SP ← SP + 1`; `hi ← mem[SP]`; `SP ← SP + 1`; `PC ← {hi[1:0], lo}` | `0x1FE → 0x200` | 2 lecturas |

**`PUSH` decrementa antes de escribir** y **`POP` lee antes de incrementar**. Esto es lo que hace que `SP` apunte siempre a la cima y que `SP=0x200` sea inequívocamente "vacía".

> **Nota de temporización (importante para la CU)**: la tabla describe el efecto *lógico*, no ciclos exactos. `RegisterBank` actualiza `SP` en el flanco de reloj, por lo que la dirección `SP−1` no está disponible como `sp_out` en el mismo ciclo. Hay dos implementaciones compatibles con el hardware actual:
> - **(a) Decrementador combinacional en la CU**: la dirección de escritura es `sp_out − 1` (una resta de 10 bits en la lógica de la CU, no en el banco). Permite un ciclo por byte: `CALL` = 2 escrituras.
> - **(b) Separar decremento y escritura**: ciclo 1, activar `sp_dec`; ciclo 2, escribir en el nuevo `sp_out`. No añade lógica, pero `PUSH` pasa a 2 ciclos y `CALL` a 4 escrituras.
>
> Se recomienda **(a)** por simplicidad conceptual y por mantener el coste de `CALL` en 2 ciclos de escritura. `POP`/`RET` no tienen este problema: la lectura es combinacional desde `sp_out` y el incremento puede coincidir con la captura del dato.

### 4.4 Dirección de retorno de 10 bits en dos bytes

`ret` es el PC **después de la búsqueda completa**, es decir `dirección_de_CALL + 2`. Se descompone en:

```
ret[9:0] = { ret[9:8] (2 bits), ret[7:0] (8 bits) }
```

Almacenamiento **little-endian**, coherente con `read_word` y `.bc8`:

```
SP tras CALL = S
mem[S]     = ret[7:0]     (byte bajo)
mem[S + 1] = ret[9:8]     (byte alto, solo 2 bits significativos)
```

**Orden de empuje**: `CALL` empuja **primero el alto y luego el bajo**. Como `SP` decrece, el bajo queda en la dirección menor (`S`) y el alto en la mayor (`S+1`), reproduciendo el orden little-endian de una palabra de 16 bits. **`RET` lee primero el bajo y luego el alto**, en orden inverso exacto. Como consecuencia, una lectura de palabra en `S` con la convención little-endian del proyecto (`mem[S] | mem[S+1]<<8`) reconstruiría el mismo valor de 16 bits que la CPU compone en `RET`.

**Bits no significativos del byte alto**: `ret[9:8]` ocupa los bits 1:0; los bits 7:2 deben ser `0`. Se propone que `RET` los valide y, si no son cero, señale `stack_error` en lugar de cargar un PC corrupto. Es una comprobación barata (una OR de 6 bits) y convierte una corrupción silenciosa en un fallo detectable.

### 4.5 Límites, desbordamiento y vaciado

Constantes de referencia:

```
STACK_START = 0x180
STACK_END   = 0x1FF
SP_EMPTY    = 0x200   (pila vacía)
SP_FULL     = 0x180   (128 bytes ocupados: cima en el fondo)
```

| Operación | Condición de validez | Comprobación previa | Estado inválido |
| :--- | :--- | :--- | :--- |
| `PUSH` | quede al menos 1 byte libre | `SP ≥ 0x181` | `stack_error` (desbordamiento) |
| `POP` | haya al menos 1 byte ocupado | `SP ≤ 0x1FF` | `stack_error` (vaciado) |
| `CALL` | queden al menos 2 bytes libres | `SP ≥ 0x182` | `stack_error` (desbordamiento) |
| `RET` | haya al menos 2 bytes ocupados | `SP ≤ 0x1FE` | `stack_error` (vaciado) |

**Comportamiento aprobado ante error (`D-6`)**:

1. La operación **no se ejecuta**: no se escribe memoria, no se modifica `SP` y no se carga el `PC`.
2. La CU activa una salida `stack_error` (nueva, de la CU) y **fuerza `HALT`**.
3. No se implementan traps, interrupciones ni recuperación automática: no forman parte del alcance y añadirían complejidad a la CU.

**Profundidad máxima**:

- **64 llamadas anidadas** si la pila solo contiene direcciones de retorno (`128 bytes / 2`).
- **128 bytes** en total si se mezclan `PUSH` de datos y `CALL`; cada `PUSH` reduce en 1 byte la capacidad restante y cada `CALL` en 2.
- La profundidad en bytes usados es siempre `0x200 − SP`.

### 4.6 Verificación con el mapa de memoria existente

- La región `0x180–0x1FF` ya está reservada como `STACK` en `DataMemoryMap` (`types.h:102-106`) y no se solapa con entrada (`0x000–0x080`), salida (`0x081–0x101`) ni metadatos (`0x102–0x17F`).
- `0x200` pertenece a `FREE_SPACE` (`0x200–0x3FF`). Que `SP=0x200` sea el centinela de vacío **no reserva ni ocupa** `0x200`: ninguna operación válida lee o escribe esa dirección. Un programa puede usar `0x200` como variable sin conflicto.
- `0x17F` pertenece a `METADATA_VARS`. El estado "lleno" (`SP=0x180`) tampoco accede a esa dirección: `0x17F` es solo la dirección que se intentaría escribir en un `PUSH` ilegal. **Riesgo**: si la CU no comprueba los límites, `PUSH` en `SP=0x180` escribiría en `0x17F` (metadatos) y `DataMemory` **no lo rechazaría**, porque solo valida `< 1024`. Por eso D-6 exige comprobación explícita en la CU.

### 4.7 Alternativa considerada: `SP=0x1FF` con escritura antes de decrementar

| Aspecto | Aprobada D-4/D-8 (`0x200`, pre-decremento) | Alternativa (`0x1FF`, post-decremento) |
| :--- | :--- | :--- |
| Pila vacía | `SP=0x200` | `SP=0x1FF` |
| Primer `PUSH` escribe en | `0x1FF` | `0x1FF` |
| `SP` apunta a | la cima | el siguiente hueco libre |
| Capacidad útil | **128 bytes** | **128 bytes** |
| Detección de vacío | `SP=0x200` (fuera de la región) | `SP=0x1FF` (dentro de la región) |
| Ambigüedad | Ninguna | `0x1FF` es a la vez "vacía" y dirección válida del primer byte |
| Cambios necesarios | Constante, ISA, ADR-009 y 1 prueba | Ninguno en código |
| Coherencia con `CALL`/`RET` | Alta (pre-decremento uniforme) | Media (post-decremento para push, pre-incremento para pop) |

Ambas son funcionalmente viables. Se recomienda la primera porque:

1. El enunciado de esta revisión fija `SP=0x200` como inicialización prevista.
2. `SP` apunta siempre a la cima, lo que hace `CALL`/`RET` y los ejemplos más simples de razonar.
3. El vacío no se confunde con una dirección de dato válida.
4. El coste es cambiar una constante y una prueba, no rediseñar nada.

**Si se prefiere conservar `0x1FF`**, entonces D-4 debe cambiar a "escribir antes de decrementar" y los ejemplos de la §5 se invierten; no es aceptable mantener `0x1FF` con pre-decremento.

### 4.8 Atomicidad de `CALL` y `RET`

`CALL` y `RET` acceden a dos bytes. La regla es **validar todo antes de comprometer nada**:

#### 4.8.1 `CALL`

Antes de la primera escritura, la CU comprueba:

1. **Espacio**: `SP ≥ 0x182` (dos bytes libres).
2. **Destino**: par y `≤ 0x3FC`.
3. **Retorno**: `ret = sitio + 2 ≤ 0x3FC` (equivale a `sitio ≤ 0x3FA`).

Solo si las tres se cumplen:

```
alta ← SP − 1      ; dirección del byte alto
baja ← SP − 2      ; dirección del byte bajo
mem[alta] ← ret[9:8]
mem[baja] ← ret[7:0]
SP ← SP − 2
PC ← destino
```

- Las dos direcciones se calculan **antes** de escribir; ambas están en `[0x180, 0x1FF]` por la comprobación de espacio.
- Si falla cualquier comprobación: **no se escribe ningún byte, no cambia `SP` y no cambia `PC`**; se activa el error correspondiente y `HALT`.
- Una vez iniciada la secuencia, la CU la completa sin posibilidad de aborto: **no hay interrupciones** en el alcance actual (§7.10). No existe un estado intermedio observable.
- No se permite "escribir el alto y luego descubrir que falta espacio": el espacio se comprueba para **dos** bytes, no para uno.

#### 4.8.2 `RET`

Antes de modificar `SP` o `PC`, la CU:

1. Comprueba **ocupación**: `SP ≤ 0x1FE` (dos bytes ocupados).
2. Lee `lo ← mem[SP]` y `hi ← mem[SP+1]` **sin cambiar `SP`** (las lecturas no tienen efectos secundarios).
3. Valida `hi[7:2] = 0`, que `{hi[1:0], lo}` sea **par** y `≤ 0x3FC`.

Solo entonces:

```
SP ← SP + 2
PC ← {hi[1:0], lo}
```

- Si falla la ocupación, el byte alto corrupto o la dirección reconstruida: **no cambia `SP`, no cambia `PC` y no se escribe memoria**; `stack_error` + `HALT`.
- El `PC` que avanzó durante la búsqueda de `RET` (`sitio+2`) se descarta; el valor comprometido es el reconstruido desde la pila.

#### 4.8.3 Resumen

| Operación | Validaciones previas | Commit | Fallo |
| :--- | :--- | :--- | :--- |
| `CALL` | espacio (2), destino, retorno | 2 escrituras + `SP−2` + `PC` | Nada escrito; `SP`/`PC` intactos |
| `RET` | ocupación (2), `hi[7:2]=0`, par, `≤0x3FC` | `SP+2` + `PC` | Nada modificado |

La atomicidad es **arquitectónica**, no transaccional: como no hay interrupciones ni accesos concurrentes a la pila, "validar antes de escribir" basta para garantizar que una operación fallida no deja rastros.

---

## 5. Ejemplos de PUSH, POP, CALL y RET

Todos los ejemplos suponen la convención de §4: `SP=0x200` vacía, pre-decremento en `PUSH`/`CALL`, lectura antes de incremento en `POP`/`RET`, retorno little-endian.

### 5.1 `PUSH` y `POP` con datos

Estado inicial: `SP=0x200`, `R2=0x5A`, `R1=0x33`.

| Paso | Instrucción | `SP` antes | Dirección accedida | Dato | `SP` después | Memoria relevante |
| :---: | :--- | :---: | :---: | :---: | :---: | :--- |
| 1 | `PUSH R2` | `0x200` | `0x1FF` (escritura) | `0x5A` | `0x1FF` | `mem[0x1FF]=0x5A` |
| 2 | `PUSH R1` | `0x1FF` | `0x1FE` (escritura) | `0x33` | `0x1FE` | `mem[0x1FE]=0x33` |
| 3 | `POP R3` | `0x1FE` | `0x1FE` (lectura) | `0x33` | `0x1FF` | `R3=0x33`; `mem[0x1FE]` queda obsoleto |
| 4 | `POP R0` | `0x1FF` | `0x1FF` (lectura) | `0x5A` | `0x200` | `R0=0x5A`; pila vacía |
| 5 | `POP R1` | `0x200` | — | — | `0x200` | **`stack_error`**, no se lee ni se modifica `SP` |

Observaciones:

- Tras el paso 4, `SP=0x200` vuelve exactamente al estado inicial: la pila está vacía y los bytes `0x1FE`/`0x1FF` son basura irrelevante.
- El paso 5 demuestra que el vaciado se detecta **antes** de acceder a `0x200`, que es espacio libre y no sería rechazado por `DataMemory`.

### 5.2 `CALL` desde `0x010` hasta `0x200`

Programa:

```
0x010: 0x00        ; byte bajo de CALL 0x200
0x011: 0xA2        ; byte alto  (palabra 0xA200)
0x012: ...         ; instrucción siguiente (dirección de retorno)
...
0x200: 0x00        ; byte bajo de RET
0x201: 0xB0        ; byte alto  (palabra 0xB000)
```

> **Nota Harvard**: `0x200` en este ejemplo es una dirección de la **memoria de instrucciones** (donde reside `RET`). No tiene relación con `0x200` de la memoria de datos, que es el centinela de pila vacía.

Secuencia de `CALL 0x200`:

| Fase | Acción | `PC` | `SP` | Memoria de pila |
| :--- | :--- | :---: | :---: | :--- |
| `T0` | Lee `0x00` en `0x010`; `PC←PC+1` | `0x011` | `0x200` | — |
| `T1` | Lee `0xA2` en `0x011`; `PC←PC+1` | `0x012` | `0x200` | `ret=0x012` |
| Ejec. 1 | `SP←SP−1=0x1FF`; escribe `ret[9:8]=0x00` | `0x012` | `0x1FF` | `mem[0x1FF]=0x00` (alto) |
| Ejec. 2 | `SP←SP−1=0x1FE`; escribe `ret[7:0]=0x12` | `0x012` | `0x1FE` | `mem[0x1FE]=0x12` (bajo) |
| Salto | `PC←0x200` | `0x200` | `0x1FE` | — |

Estado final: `SP=0x1FE`, `mem[0x1FF]=0x00`, `mem[0x1FE]=0x12`, `PC=0x200`.

Secuencia de `RET`:

| Fase | Acción | `PC` | `SP` | Resultado |
| :--- | :--- | :---: | :---: | :--- |
| `T0` | Lee `0x00` en `0x200`; `PC←PC+1` | `0x201` | `0x1FE` | — |
| `T1` | Lee `0xB0` en `0x201`; `PC←PC+1` | `0x202` | `0x1FE` | el `PC` de fetch se descarta |
| Ejec. 1 | `lo←mem[0x1FE]=0x12`; `SP←0x1FF` | `0x202` | `0x1FF` | — |
| Ejec. 2 | `hi←mem[0x1FF]=0x00`; `SP←0x200` | `0x202` | `0x200` | — |
| Salto | `PC←{hi[1:0],lo}=0x012` | `0x012` | `0x200` | pila vacía, retorno correcto |

**Coherencia clave**: `ret = 0x012 = 0x010 + 2`, que es exactamente la instrucción siguiente. El `PC` que avanza durante la búsqueda de `RET` (`0x202`) se sobrescribe y no afecta al retorno.

### 5.3 Llamadas anidadas

`CALL` en `0x010` (retorno `0x012`) llama a `0x200`; `CALL` en `0x200` (retorno `0x202`) llama a `0x300`.

| Evento | `SP` después | `mem[0x1FF]` | `mem[0x1FE]` | `mem[0x1FD]` | `mem[0x1FC]` |
| :--- | :---: | :---: | :---: | :---: | :---: |
| Inicio | `0x200` | — | — | — | — |
| `CALL` desde `0x010` | `0x1FE` | `0x00` (alto) | `0x12` (bajo) | — | — |
| `CALL` desde `0x200` | `0x1FC` | `0x00` | `0x12` | `0x02` (alto) | `0x02` (bajo) |
| `RET` hacia `0x202` | `0x1FE` | `0x00` | `0x12` | obsoleto | obsoleto |
| `RET` hacia `0x012` | `0x200` | obsoleto | obsoleto | obsoleto | obsoleto |

Cada `RET` consume exactamente los dos bytes del marco superior; el orden alto/bajo se invierte simétricamente respecto a `CALL`.

### 5.4 Profundidad y límites

| Escenario | `SP` | Bytes usados | ¿Válido? |
| :--- | :---: | :---: | :--- |
| Pila vacía | `0x200` | 0 | — |
| 1 `CALL` | `0x1FE` | 2 | Sí |
| 32 `CALL` | `0x1C0` | 64 | Sí |
| 63 `CALL` + 1 `PUSH` | `0x181` | 127 | Sí (`PUSH`), pero **no** otro `CALL` |
| 64 `CALL` | `0x180` | 128 | Sí (llena) |
| 64 `CALL` + `PUSH` | `0x180` | 128 | **No**: `SP=0x180 < 0x181` → `stack_error` |
| 65.º `CALL` | `0x180` | 128 | **No**: `SP=0x180 < 0x182` → `stack_error` |
| `RET` con `SP=0x1FF` | `0x1FF` | 1 | **No**: faltan 2 bytes → `stack_error` |
| `RET` con `SP=0x200` | `0x200` | 0 | **No**: pila vacía → `stack_error` |

El caso "63 `CALL` + 1 `PUSH`" es importante: con un solo byte libre, un `PUSH` es legal pero un `CALL` no. La CU debe comprobar **la operación concreta**, no solo un umbral único de "pila llena".

### 5.5 Ejemplo de desbordamiento

Con `SP=0x180` (pila llena), ejecutar `PUSH R0`:

1. La comprobación `SP ≥ 0x181` falla.
2. No se decrementa `SP`, no se escribe `0x17F` (que es metadatos).
3. Se activa `stack_error` y se fuerza `HALT`.

Sin esta comprobación, la escritura en `0x17F` sería aceptada por `DataMemory` y corrompería variables de metadatos de forma silenciosa.

### 5.6 Matriz de verificación de la pila

Todos los escenarios se comprobaron con un **modelo de referencia C++ independiente** de la convención de §4; los resultados coinciden con la tabla. `SP=0x200` es vacía; `SP=0x180` es llena.

| # | Escenario | `SP` antes | Operación | `SP` después | Efecto esperado | Resultado |
| :---: | :--- | :---: | :--- | :---: | :--- | :---: |
| 1 | PUSH desde vacía | `0x200` | `PUSH R2` | `0x1FF` | `mem[0x1FF] ← R2` | **Válido** |
| 2 | POP del último | `0x1FF` | `POP R0` | `0x200` | `R0 ← mem[0x1FF]`; pila vacía | **Válido** |
| 3 | CALL y RET consecutivos | `0x200` | `CALL`, `RET` | `0x200` | retorno exacto a `sitio+2` | **Válido** |
| 4 | CALL anidados (2) | `0x200` | `CALL`, `CALL`, `RET`, `RET` | `0x200` | marcos LIFO correctos | **Válido** |
| 5 | Pila al máximo | `0x200` | 64 × `CALL` | `0x180` | 128 bytes, sin desbordar | **Válido (llena)** |
| 6 | PUSH sin espacio | `0x180` | `PUSH R0` | `0x180` | `stack_error`; no escribe `0x17F` | **Rechazado** |
| 7 | CALL sin espacio (1 byte) | `0x181` | `CALL` | `0x181` | `stack_error`; no escribe | **Rechazado** |
| 8 | CALL sin espacio (0 bytes) | `0x180` | `CALL` | `0x180` | `stack_error`; no escribe | **Rechazado** |
| 9 | POP con pila vacía | `0x200` | `POP R1` | `0x200` | `stack_error`; no lee `0x200` | **Rechazado** |
| 10 | RET con pila vacía | `0x200` | `RET` | `0x200` | `stack_error`; no lee | **Rechazado** |
| 11 | RET con 1 byte | `0x1FF` | `RET` | `0x1FF` | `stack_error`; no lee | **Rechazado** |
| 12 | PUSH con 1 byte libre | `0x181` | `PUSH R3` | `0x180` | ocupa el último byte | **Válido** |
| 13 | CALL con 2 bytes libres | `0x182` | `CALL` | `0x180` | ocupa exactamente 2 | **Válido** |
| 14 | POP con 1 byte ocupado | `0x1FF` | `POP R0` | `0x200` | consume el último | **Válido** |
| 15 | RET con 2 bytes ocupados | `0x1FE` | `RET` | `0x200` | consume el marco | **Válido** |
| 16 | 63 CALL + 1 PUSH | `0x181` | `PUSH R0` | `0x180` | válido; deja 0 libres | **Válido** |
| 17 | 63 CALL + 1 PUSH + CALL | `0x180` | `CALL` | `0x180` | `stack_error` | **Rechazado** |
| 18 | CALL atómico fallido | `0x181` | `CALL` | `0x181` | ni `mem[0x180]` ni `mem[0x181]` cambian | **Sin efectos** |
| 19 | RET con `hi[7:2]≠0` | `0x1FE` | `RET` | `0x1FE` | `stack_error`; `PC` intacto | **Sin efectos** |

**Observaciones clave**:

- Los casos 12–15 demuestran que el umbral se comprueba **por operación** (1 byte para `PUSH`/`POP`, 2 para `CALL`/`RET`), no con un único "pila llena".
- Los casos 6–11 demuestran que el acceso inválido **no llega a `DataMemory`**: `0x17F` (metadatos) y `0x200` (espacio libre) nunca se leen ni se escriben.
- Los casos 18–19 demuestran la atomicidad de §4.8: un fallo no deja escritura parcial ni cambia `SP`/`PC`.
- La profundidad máxima es **64 llamadas** si solo hay retornos; cada `PUSH` de dato reduce la capacidad restante en 1 byte.

### 5.7 Cobertura de pruebas para la Fase 5

La implementación de la CU deberá incluir, como mínimo:

1. **Modelo de referencia**: una clase C++ con `push`, `pop`, `call`, `ret` y las mismas comprobaciones, usada como oráculo.
2. **Casos dirigidos**: las 19 filas de §5.6, verificando `SP`, memoria, registros, `PC` y señales de error.
3. **Límites exactos**: `PUSH` en `0x181`/`0x180`, `POP` en `0x1FF`/`0x200`, `CALL` en `0x182`/`0x181`, `RET` en `0x1FE`/`0x1FF`.
4. **Anidamiento**: 1, 2, 32 y 64 llamadas; comprobar `SP=0x200−2n`.
5. **Atomicidad**: en un `CALL` fallido, comparar la memoria y `SP` antes/después; deben ser idénticos.
6. **RET corrupto**: escribir un byte alto con bits `7:2 ≠ 0` y comprobar `stack_error` sin cambio de estado.
7. **Aleatorio controlado**: secuencias de operaciones válidas e inválidas contra el modelo, con el mismo estado final o el mismo error.
8. **Regresión**: las 8 suites actuales siguen pasando; solo cambia la expectativa de `SP` cuando se ejecute D-8.

---

## 6. Compatibilidad con la arquitectura existente

### 6.1 `RegisterBank`

| Recurso | Ancho | Uso en el formato | ¿Cambio necesario? |
| :--- | :---: | :--- | :---: |
| `R0–R3` | 8 bits | `Rd`/`Rs` de 2 bits | No |
| `AR0`/`AR1` | 10 bits | Bit `ARx` en clases `0x2`, `0x4`, `0x6` | No |
| `SP` | 10 bits | Pila de §4 | Solo el valor inicial (`0x200`, D-8); sin señal nueva |
| `PC` | 10 bits | `addr10` en saltos y retorno | No |
| `pc_inc` | +1 | Dos pulsos por instrucción | No |
| `pc_write_en`/`pc_in` | 10 bits | `JMP`/`Jcc`/`CALL`/`RET` | No |
| `sp_dec`/`sp_inc`/`sp_write_en` | 10 bits | `PUSH`/`POP`/`CALL`/`RET` | No |
| Banderas Z/C/N/V | 1 bit | `Jcc`, `CMP` | No (`V` queda a `0`) |

El formato **no requiere ninguna señal nueva en el banco de registros**. La única modificación es el valor inicial de `SP` (`0x1FF → 0x200`), aprobado como D-8 y programado como primera tarea de la Fase 5.

### 6.2 `InstructionMemory` y cargador

- La memoria es byte-addressed y de 1 KiB: **512 palabras físicas**, pero solo **511 inicios válidos** (`0x000–0x3FC`).
- `read_word` little-endian ya existe y está probado; la convención de §2.1 es **idéntica**, no una excepción.
- La CPU puede seguir usando el puerto de **byte** (`data_out`) y componer la palabra en dos ciclos. No hace falta un puerto de 16 bits ni cambiar la interfaz.
- El cargador/ensamblador debe: (a) emitir little-endian, (b) alinear a direcciones pares, (c) limitar la imagen a `0x000–0x3FD` (1022 bytes), (d) no escribir `0x3FE`/`0x3FF`, y (e) rellenar con `HALT` (`00 F1`) las zonas no usadas, no con `0x0000` (ver §7.4). La política completa está en §2.6.5.
- La CU comprueba `PC ≤ 0x3FC` antes de cada fetch; `PC=0x3FE` es solo el centinela de fin.

### 6.3 `DataMemory`

- Acepta direcciones de 10 bits y rechaza solo `≥ 1024`. **No conoce la región de pila**: la comprobación de límites es responsabilidad de la CU (D-6).
- La región `0x180–0x1FF` está reservada y no se solapa con nada.
- `0x200` (centinela de vacío) y `0x17F` (primera dirección fuera de la pila) **nunca se acceden** en operaciones válidas.

### 6.4 `Alu8`

- El subopcode ALU es **el valor nativo de `AluOp`**: `ADD=0x0` … `CMP=0x8`. No hay tabla de traducción ni lógica combinacional extra.
- `CMP` se implementa activando la ALU e **inhibiendo `r_write_en`**; solo se capturan banderas.
- Los códigos `0x9–0xF` son **inválidos a nivel de ISA**, aunque la ALU los trate como NOP. La CU debe rechazarlos (§7.6).
- `V` no se genera: `flag_v_in` debe atarse a `0` y `Jcc` no ofrece condiciones con signo. Es coherente con ADR-011 y con el alcance actual.

### 6.5 Entrada/salida

- `IN`/`OUT` disponen de `port8` (8 bits, 256 puertos) y de un registro de 2 bits. El formato los representa sin conflicto.
- `IN` escribe en `Rd` en el ciclo de ejecución; `OUT` lee `Rs` y activa el puerto. Ninguno toca la pila.

### 6.6 Formato `.bc8` y herramientas

- `.bc8` ya es little-endian para sus campos de 16 bits; el formato de instrucción no introduce una endianness distinta.
- El ensamblador (aún no implementado) debe ser la **fuente de verdad** de las codificaciones de §3.5 y validar alineación y `CALL` en `0x3FE`.

### 6.7 Implicaciones para la Unidad de Control (Fase 5, no implementadas)

La CU deberá, como mínimo:

1. Secuenciar `T0`/`T1` de búsqueda y componer `W`.
2. Decodificar `W[15:12]` y el payload por clase.
3. **Conducir siempre `alu_op`** (nunca dejarlo al valor por defecto `0`, que es `ADD`) y calificar `r_write_en`/`flags_write_en` con la validez de la instrucción (R-07).
4. Inhibir `pc_inc` cuando haya escritura de PC (`JMP`/`Jcc`/`CALL`/`RET`).
5. Comprobar límites de pila **antes** de cada acceso (D-6).
6. Tratar opcodes reservados como error, no como NOP (R-08).
7. Propagar `stack_error`/`instruction_error` a una parada determinista (`HALT`).
8. Para `PUSH`/`CALL`, presentar `SP−1` a `DataMemory` (decrementador combinacional) o separar decremento y escritura en ciclos distintos, según §4.3.

### 6.8 Trazabilidad requisito → soporte

| Requisito | Soporte en el formato | Estado |
| :--- | :--- | :---: |
| Inmediato de 8 bits | Clase `0x1`, `W[7:0]` | Cubierto |
| Registro a registro | Clase `0x0` (ALU) y `0x7` (`MOV`) | Cubierto |
| Directo de 10 bits | Clases `0x3`, `0x5`, `0x6` | Cubierto |
| Indirecto por AR0/AR1 | Clases `0x2`, `0x4` | Cubierto (R-10) |
| Saltos y subrutinas | Clases `0x8`, `0x9`, `0xA`, `0xB` | Cubierto |
| E/S aislada | Clases `0xC`, `0xD` | Cubierto |
| Pila de datos | Clase `0xE` (`PUSH`/`POP`) | **Nuevo — D-7** |
| Parada y NOP | Clase `0xF` | Cubierto |

---

## 7. Problemas y limitaciones detectados

### 7.1 Conflicto de `SP` inicial — **resuelto con D-8**

Documentación, hardware y pruebas usaban `0x1FF`; la convención aprobada exige `0x200`. **D-4 no podía aprobarse sin resolver D-8**, porque `0x1FF` con pre-decremento desperdicia el byte `0x1FF` y reduce la capacidad a 127. **Decisión adoptada: opción A**, `SP=0x200` vacía. Opciones consideradas:

- **A (recomendada)**: aprobar `0x200` y actualizar `types.h`, `register_bank.h` (solo el valor), `ISA.md`, ADR-009 y `test_register_bank.cpp:121`.
- **B**: conservar `0x1FF` y cambiar D-4 a post-decremento; los ejemplos de §5 se invierten y el vacío pasa a ser `SP=0x1FF`.

Mantener `0x1FF` **y** pre-decremento es inconsistente y no se recomienda.

### 7.2 `CALL` en `0x3FE` (caso límite no representable) — **resuelto en §2.6**

Si `CALL` ocupa `0x3FE–0x3FF`, su retorno sería `0x400`, imposible en 10 bits. **Solución adoptada**: la última instrucción válida empieza en `0x3FC`, `0x3FE–0x3FF` quedan reservados y no ejecutables, y `CALL` solo es legal si el sitio es `≤ 0x3FA` (retorno `≤ 0x3FC`). La CU comprueba el espacio, el destino y el retorno **antes** de escribir la pila; un fallo produce `instruction_address_error` + `HALT` sin efectos. También es inválido cualquier salto a dirección impar, a `0x3FE` o a `0x3FF`.

Se descartaron truncar a `0x000` (silencioso y peligroso) y usar `0x3FE` como `HALT` de 1 byte (rompe el formato fijo y no elimina el desbordamiento del PC).

### 7.3 Todas las clases están ocupadas

No queda una clase de 4 bits libre para una familia futura. El crecimiento debe canalizarse por:

- **ALU**: subopcodes `0x9–0xF` libres (7). Caben `ADC`, `SBC`, `SHL`, `SHR` y tres más, pero **no** un `ADDI` (no hay bits para un inmediato en la clase ALU).
- **Sistema (`0xF`)**: 14 subopcodes libres. Útil para `CLI`, `SEI`, `EI`, `DI`, `RESET` o pseudooperaciones.
- **`PUSH`/`POP` (`0xE`)**: `W[11:10]=10` y `11` libres (2 suboperaciones).

Si en el futuro se necesita una familia con dirección de 10 bits **y** dos registros, habría que recurrir a una instrucción de 32 bits o a un mecanismo de escape, lo que rompería la regularidad. **No se prevé necesario para el alcance del proyecto**, pero debe quedar documentado como límite.

### 7.4 Memoria de instrucciones no inicializada

`W=0x0000` es una instrucción **válida** (`ADD R0, R0`), no un trap. Si el cargador deja zonas a cero, la CPU ejecutará sumas indefinidamente. **Mitigación**: el cargador debe rellenar con `HALT` (`0xF100`, bytes `00 F1`) o con `NOP` y un `HALT` final.

### 7.5 `ALU_ADD=0x0` es el valor por defecto de la señal (R-07)

En SystemC, una señal `sc_uint<4>` no inicializada vale `0`, que es `ADD`. Un fallo de la CU podría sumar sin activar ninguna bandera de error. **Mitigación obligatoria en la CU**: asignar `alu_op` en **todas** las ramas del proceso y usar `r_write_en`/`flags_write_en` solo tras una decodificación válida.

### 7.6 Códigos ALU reservados (R-08)

La ALU los ejecuta como NOP con `Z=1`. La ISA debe declararlos inválidos y la CU debe inhibir escrituras de registro y banderas. No basta con "la ALU ya devuelve algo determinista".

### 7.7 Sin `V`, sin `ADDI`, sin desplazamientos

- No hay comparaciones con signo ni `JGT`/`JLT`; solo `Z`/`C`.
- No hay `ADDI Rd, imm8`: una constante requiere `LDI` a un registro auxiliar y luego `ADD`, o `LDI` + `ADD`.
- `SHL`/`SHR` no están en la ALU; si se añaden, consumen subopcodes ALU.

Ninguna de estas carencias bloquea la Fase 5, pero condicionan el código que generará el compresor.

### 7.8 Coste de los dos ciclos de búsqueda

Cada instrucción cuesta **2 ciclos de búsqueda** más los de ejecución. Frente a un formato de 8 bits para registro-registro, se pierde throughput, pero se gana regularidad y compatibilidad con `pc_inc` (+1). En una arquitectura simulada y didáctica, la claridad pesa más que el rendimiento; además no hay requisito de tiempo real.

### 7.9 La pila comparte 128 bytes entre datos y retornos

No hay pilas separadas. Un programa con recursión profunda **y** muchos `PUSH` puede agotar la pila antes de 64 llamadas. Es una limitación de diseño aceptada; la CU solo puede detectar el agotamiento, no prevenirlo.

### 7.10 Atomicidad de `CALL`/`RET` — **resuelto en §4.8**

`CALL` y `RET` usan dos accesos a memoria. La CU **valida todo antes de comprometer nada**: espacio/ocupación, destino/retorno y, en `RET`, el byte alto. Un fallo no escribe memoria ni modifica `SP`/`PC`. Una vez iniciada la secuencia válida, se completa sin abortos porque **no hay interrupciones** en el alcance actual. Si en el futuro se añaden interrupciones, deberán inhibirse durante los dos ciclos de acceso.

### 7.11 Validación del byte alto del retorno — **obligatoria**

Forma parte de D-6 y de §4.8: `RET` comprueba `hi[7:2]=0`, que la dirección sea par y `≤ 0x3FC` **antes** de modificar `SP` o `PC`. No es opcional: sin esta comprobación, un byte alto corrupto produciría un `PC` truncado silenciosamente y un salto a una dirección arbitraria. El coste es una OR de 6 bits y un comparador de rango.

---

## 8. Cierre y oficialización

### 8.1 Decisiones oficialmente aprobadas

| # | Decisión | Estado | Registro |
| :---: | :--- | :---: | :--- |
| **D-1** | Instrucciones de 16 bits fijos, little-endian | **Aprobada** | ADR-005 |
| **D-2** | Clase de 4 bits en `W[15:12]` + payload de 12 bits | **Aprobada** | ADR-005 |
| **D-3** | Mapa de opcodes de §3, validado en §3.6 | **Aprobada** | ADR-005 |
| **D-4** | Pila descendente llena, `SP=0x200` vacía, pre-decremento | **Aprobada** | ADR-012 |
| **D-5** | Retorno de 2 bytes little-endian, alto y luego bajo | **Aprobada** | ADR-012 |
| **D-6** | `stack_error` + `HALT`, sin acceso inválido | **Aprobada** | ADR-012 |
| **D-7** | `PUSH`/`POP` en la ISA y `AR0`/`AR1` explícitos | **Aprobada** | ISA v1 + ADR-005 |
| **D-8** | Enmienda ADR-009: `STACK_INIT_SP = 0x200` | **Aprobada** | ADR-009 enmendado |

No hay decisiones abiertas. Las ocho están registradas en `docs/DECISIONS.md` y en este informe.

### 8.2 Límite de la memoria de instrucciones

- **Última instrucción válida: `0x3FC`** (ocupa `0x3FC–0x3FD`).
- **`0x3FE–0x3FF`: reservados, no ejecutables**, con relleno defensivo `HALT` (`00 F1`). No se usan como instrucción terminal de 1 byte.
- **`PC=0x3FE` es el centinela de fin**: se alcanza tras completar la instrucción de `0x3FC`; no se busca allí.
- **Cualquier fetch con `PC > 0x3FC` → `instruction_address_error` + `HALT`**, sin leer memoria ni modificar el PC. No hay envoltura a `0x000`.
- **Destinos de salto**: pares y `≤ 0x3FC`. **`CALL`**: destino par y `≤ 0x3FC`, sitio `≤ 0x3FA`. **`RET`**: par, `≤ 0x3FC`, `hi[7:2]=0`.
- **Cargador**: máximo **1022 bytes** (`0x000–0x3FD`), inicio par, longitud par, sin escribir `0x3FE–0x3FF`, relleno de `HALT` en zonas no usadas.

La capacidad útil es **511 instrucciones**, no 512. La palabra perdida elimina por completo el desbordamiento del PC.

### 8.3 Mapa definitivo de opcodes

El mapa de §3 queda congelado:

- **16 clases** (`0x0–0xF`): ALU, `LDI`, `LOAD [ARx]`, `LOAD [addr]`, `STORE [ARx]`, `STORE [addr]`, `SETAR`, `MOV`, `JMP`, `Jcc`, `CALL`, `RET`, `IN`, `OUT`, `PUSH`/`POP`, sistema (`NOP`/`HALT`).
- **ALU**: subopcode nativo `0x0–0x8` (`ADD`…`CMP`); `0x9–0xF` reservados e inválidos. `ADC`, `SBC`, `SHL`, `SHR` **no forman parte de la ISA v1**.
- **`Jcc`**: `00=JZ`, `01=JNZ`, `10=JC`, `11=JNC`.
- **Sistema**: `0x0=NOP`, `0x1=HALT`; resto inválido.
- **`PUSH`/`POP`**: `00=PUSH`, `01=POP`; resto inválido.
- **Vectores dorados**: las 25 codificaciones de §3.5, verificadas **25/25**.
- **Validación canónica**: máscaras de §3.6.2; toda palabra no canónica produce `instruction_error` + `HALT`.

### 8.4 Pila: funcionamiento y límites

- **Vacía**: `SP=0x200` (centinela un byte por encima de `0x1FF`).
- **Llena**: `SP=0x180` (128 bytes ocupados).
- **`PUSH`**: `SP←SP−1`; `mem[SP]←Rs`. Válido si `SP ≥ 0x181`.
- **`POP`**: `Rd←mem[SP]`; `SP←SP+1`. Válido si `SP ≤ 0x1FF`.
- **`CALL`**: retorno `sitio+2`; escribe alto en `SP−1`, bajo en `SP−2`; `SP←SP−2`; `PC←destino`. Válido si `SP ≥ 0x182`, destino y retorno válidos.
- **`RET`**: lee bajo en `SP`, alto en `SP+1`; valida; `SP←SP+2`; `PC←{hi[1:0],lo}`. Válido si `SP ≤ 0x1FE` y retorno válido.
- **Profundidad**: 64 llamadas si solo hay retornos; 128 bytes compartidos con `PUSH` de datos.
- **Atomicidad**: toda validación ocurre antes de escribir; un fallo no deja escritura parcial ni cambia `SP`/`PC`.
- **Errores**: `stack_error` + `HALT`, sin traps ni recuperación.

La matriz completa de 19 escenarios está en §5.6 y la cobertura de pruebas en §5.7.

### 8.5 Documentos actualizados en esta revisión

| Documento | Cambio |
| :--- | :--- |
| `docs/ARCHITECTURE_DECISIONS_PHASE5.md` | Estado aprobado; §2.6 (límite `0x3FC`); §3.6 (validación D-3); §4.8 (atomicidad); §5.6–§5.7 (matriz de pila); §8 (cierre) |
| `docs/DECISIONS.md` | ADR-005 y ADR-012 aprobados; ADR-009 enmendado a `SP=0x200`; ADR-010 actualizado; §3 y §5 sin bloqueantes; registro de cambios |
| `docs/ISA.md` | Reescrito: formato definitivo, mapa de opcodes, `PUSH`/`POP`, `CALL`/`RET`, direccionamiento, límites y política de inválidos |
| `docs/ARCHITECTURE.md` | `SP=0x200`, pila descendente llena, instrucciones de 16 bits, límite `0x3FC` y cargador |
| `docs/REVIEW_BEFORE_PHASE5.md` | R-05/R-06/R-10 resueltos; R-07/R-08 mitigados; veredicto APTO |
| `IMPLEMENTATION_STATUS.md` | Fase 5 autorizada; D-8 como primera tarea; estado real de `0x1FF` en hardware |
| `OPENCODE_START_HERE.md` | Sin bloqueantes; inicio autorizado de la Fase 5 |
| `HANDOFF_REPORT.md` | §6.2, §11.2, §12 y prompt de continuidad actualizados |
| `PROJECT_STRUCTURE.md` | Nota de la constante pendiente y del formato de instrucción |

**`hardware/` y `tests/` no se han modificado en esta revisión.**

### 8.6 Contradicciones pendientes con el hardware actual

| Punto | Estado real | ¿Contradicción? | Resolución |
| :--- | :--- | :---: | :--- |
| `STACK_INIT_SP` | `hardware/common/types.h` y reset de `RegisterBank` usan `0x1FF`; `test_register_bank.cpp:121` lo espera | **Diferencia deliberada, no defecto** | Primera tarea de la Fase 5: cambiar constante, reset y expectativa a `0x200` |
| `InstructionMemory` | Acepta hasta 1024 bytes en `load_program` | **No**: la política de 1022 bytes es del cargador/ensamblador | El cargador rechaza `0x3FE–0x3FF`; la CU rechaza fetch `>0x3FC` |
| `DataMemory` | Solo rechaza direcciones `≥1024`; no conoce la pila | **No**: la comprobación es de la CU | `stack_error` antes de todo acceso (D-6) |
| `Alu8` códigos `0x9–0xF` | NOP determinista con `Z=1` | **No**: la ISA los declara inválidos | La CU inhibe escrituras y señaliza `instruction_error` |
| `V` | No generada por la ALU | **No**: la ISA v1 no la usa | `flag_v_in=0`; sin `Jcc` con signo |
| `pc_inc` | Solo `+1` | **No**: el formato usa dos pulsos | FSM de dos ciclos; sin hardware nuevo |

No hay contradicciones funcionales que impidan la Fase 5. La única diferencia que exige tocar código es la constante de `SP`, ya planificada y aprobada.

### 8.7 Veredicto

> ## **APTO PARA INICIAR LA FASE 5: UNIDAD DE CONTROL Y CPU**
>
> El formato de instrucción, el mapa de opcodes, la convención de pila, el límite de la memoria de instrucciones y la política de errores están cerrados, validados y registrados. No quedan decisiones abiertas ni contradicciones funcionales con el hardware de las Fases 1–4.

### 8.8 Primeras acciones obligatorias de la Fase 5

1. **Sincronizar `SP`**: `hardware/common/types.h` (`STACK_INIT_SP 0x1FF→0x200`), reset en `hardware/cpu/register_bank.h` y expectativa en `tests/unit/test_register_bank.cpp:121`.
2. **Verificar regresión**: las 8 suites deben pasar (la única expectativa que cambia es la de `SP`).
3. **Implementar el ensamblador de referencia** con las 25 codificaciones de §3.5 y las validaciones de §2.6.5.
4. **Implementar la CU**: FSM de fetch de 2 ciclos, decodificador canónico, ruta de ALU, `LOAD`/`STORE`, saltos, `CALL`/`RET`, `PUSH`/`POP`, comprobaciones de pila y errores.
5. **Pruebas de CPU**: vectores de codificación, matriz de pila §5.6, límites `0x3FC`/`0x3FE`, atomicidad y programas pequeños.

---

## 9. Registro de cambios de esta revisión

| Fecha | Cambio | Resultado |
| :---: | :--- | :--- |
| 16-nov-2026 | D-1…D-8 revisadas y aprobadas | Decisiones oficializadas |
| 16-nov-2026 | Límite `0x3FE` resuelto | `0x3FC` última instrucción; `0x3FE–0x3FF` reservados; sin envoltura de PC |
| 16-nov-2026 | D-3 validada | 16 clases disjuntas, 19.607 palabras canónicas, 25/25 vectores correctos |
| 16-nov-2026 | Pila simulada contra modelo de referencia | 19 escenarios correctos, incluida atomicidad |
| 16-nov-2026 | ADR-005, ADR-009 y ADR-012 oficializados | `docs/DECISIONS.md` actualizado |
| 16-nov-2026 | ISA y arquitectura actualizadas | `docs/ISA.md` y `docs/ARCHITECTURE.md` |
| 16-nov-2026 | Hardware y pruebas intactos | `hardware/` y `tests/` sin cambios |

---

## Anexo A. Trazabilidad de esta revisión

| Hallazgo previo | Cómo se resuelve aquí |
| :--- | :--- |
| **R-05** (ADR-005 abierto) | §1–§3: alternativa elegida, formato y mapa de opcodes; **resuelto** |
| **R-06** (pila sin convención) | §4–§5: pre/post, orden de bytes, límites, atomicidad y matriz; **resuelto** |
| **R-07** (`ALU_ADD=0` por defecto) | §6.7 y §7.5: la CU conduce siempre `alu_op` y califica las escrituras; **mitigado por política** |
| **R-08** (reservados como NOP con `Z=1`) | §3.6.6 y §7.6: inválidos a nivel de ISA; **resuelto** |
| **R-10** (`[AR]` genérico) | §2.3 y §3.5: bit `ARx` explícito en clases `0x2`, `0x4`, `0x6`; **resuelto** |
| **R-04** (PC avanza +1) | §2.4: dos pulsos por instrucción, sin hardware nuevo; **resuelto** |
| **ADR-009** (`SP=0x1FF`) | §4.1 y §7.1: enmienda aprobada a `0x200`; **resuelto en documentación**, pendiente de sincronizar en código |

| Documento | Estado tras esta revisión |
| :--- | :--- |
| `docs/ARCHITECTURE_DECISIONS_PHASE5.md` | **Aprobado** (este informe) |
| `docs/DECISIONS.md` | ADR-005/012 aprobados; ADR-009 enmendado |
| `docs/ISA.md` | Reescrito con el formato y mapa definitivos |
| `docs/ARCHITECTURE.md` | Actualizado a `SP=0x200` y límite `0x3FC` |
| `hardware/` | **Sin cambios** (D-8 se aplica en Fase 5) |
| `tests/` | **Sin cambios** (D-8 se aplica en Fase 5) |
| Fase 5 | **AUTORIZADA** — APTO PARA INICIAR |






