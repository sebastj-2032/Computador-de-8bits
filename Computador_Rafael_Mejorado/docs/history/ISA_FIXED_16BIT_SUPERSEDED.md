# Especificación Histórica de ISA de 16 Bits Fijos (Supersedida)

> **Archivo supersedido**: esta propuesta no describe la ISA ejecutada por la
> CPU. La codificación vigente de 1, 2 y 3 bytes está en
> [`../ISA.md`](../ISA.md); la decisión histórica completa está en
> [`ARCHITECTURE_DECISIONS_PHASE5.md`](ARCHITECTURE_DECISIONS_PHASE5.md).

**Estado**: **Supersedida por ADR-013** (16 de noviembre de 2026).
**Uso**: Archivo histórico para conservar la decisión original ADR-005. No es normativa para la CPU futura.
**Decisiones de referencia**: ADR-005 (formato), ADR-009 enmendado (registros), ADR-012 (pila)
**Informe de diseño**: `ARCHITECTURE_DECISIONS_PHASE5.md`

---

## 1. Filosofía de Diseño: RISC Load-Store

ByteCompress-8 adopta una filosofía RISC Load-Store con instrucciones de **longitud fija de 16 bits**:

- **Operaciones confinadas a registros**: las operaciones aritméticas y lógicas (`ADD`, `SUB`, `AND`, `OR`, `XOR`, etc.) operan estrictamente sobre el banco de registros (`R0`–`R3`).
- **Acceso exclusivo a memoria**: la interacción con la memoria de datos (1 KiB) se limita a `LOAD` y `STORE`.
- **Regularidad**: todas las instrucciones ocupan 2 bytes y se buscan con la misma secuencia de dos ciclos. Esto mantiene el decodificador y la FSM simples y verificables.
- **Pila explícita**: `PUSH`/`POP` para datos y `CALL`/`RET` para retornos de 10 bits.

---

## 2. Recursos Visibles por el Programador

### 2.1 Registros de Propósito General (GPR, 8 bits)

| Registro | Código | Uso convencional |
| :--- | :---: | :--- |
| `R0` | `00` | Acumulador primario y retorno de funciones |
| `R1` | `01` | Registro de trabajo / contador de bucle |
| `R2` | `10` | Búfer temporal de byte |
| `R3` | `11` | Registro auxiliar / longitud de flujo |

### 2.2 Registros de Dirección y Punteros Especiales (10 bits)

| Registro | Ancho | Descripción |
| :--- | :---: | :--- |
| `AR0` | 10 bits | Puntero primario a memoria de datos para acceso indirecto |
| `AR1` | 10 bits | Puntero secundario a memoria de datos para acceso indirecto |
| `PC` | 10 bits | Contador de programa. Inicia en `0x000` |
| `SP` | 10 bits | Puntero de pila. Inicia en **`0x200`** (pila vacía) |

**Contador de programa (`PC`)**:

- Direcciona bytes de la memoria de instrucciones (`0x000–0x3FF`).
- Solo puede **iniciar** una instrucción en una dirección **par y `≤ 0x3FC`**.
- Tras la búsqueda de una instrucción, `PC = dirección + 2`. El valor **`0x3FE`** es el centinela de fin de memoria: no es una dirección de instrucción.
- Cualquier intento de buscar con `PC > 0x3FC` produce `instruction_address_error` + `HALT` (ver §7).

**Puntero de pila (`SP`)**:

- La pila ocupa `0x180–0x1FF` (128 bytes) en la memoria de datos.
- `SP=0x200` significa **pila vacía** (centinela un byte por encima de `0x1FF`).
- `SP=0x180` significa **pila llena** (128 bytes ocupados).
- `SP` apunta siempre a la **cima ocupada** (último byte escrito). La pila es byte a byte; no exige alineación.
- `SP=0x200` no se lee ni se escribe en operaciones válidas: pertenece a `FREE_SPACE`.

### 2.3 Registro de Banderas (`FLAGS`)

| Bandera | Nombre | Significado |
| :---: | :--- | :--- |
| `Z` | Zero | `1` si el resultado de 8 bits es `0x00` |
| `C` | Carry / Borrow | Acarreo sin signo en suma; préstamo sin signo en resta |
| `N` | Negative | Bit 7 del resultado |
| `V` | Overflow | **Reservada**: la ALU de la v1 no la genera; `flag_v_in` se ata a `0` |

Solo las **nueve operaciones de la ALU** (§4.2) modifican `Z`, `C` y `N`. Las transferencias, saltos, pila, E/S y control **no modifican las banderas**.

### 2.4 Convenciones de la ALU v1

La ALU implementa `ADD`, `SUB`, `INC`, `DEC`, `AND`, `OR`, `XOR`, `NOT` y `CMP`:

- **Carry / Borrow (`C`)**:
  - `ADD` e `INC`: `C=1` si hay acarreo sin signo fuera del bit 7. En `INC`, equivale a `A=0xFF`.
  - `SUB`, `DEC` y `CMP`: `C=1` si hay préstamo sin signo. En `SUB`/`CMP`, equivale a `A < B`; en `DEC`, a `A=0x00`.
  - `AND`, `OR`, `XOR` y `NOT`: `C=0`.
- **Zero (`Z`)**: `Z=1` si el resultado de 8 bits es `0x00`, para las nueve operaciones.
- **Negative (`N`)**: copia del bit 7 del resultado.
- **Comparación sin signo con `CMP`**: `A < B` ⇔ `C=1`; `A = B` ⇔ `Z=1`; `A > B` ⇔ `C=0` y `Z=0`.
- **No hay comparación con signo**: sin `V`, `Jcc` solo ofrece condiciones basadas en `Z` y `C`.

**Operaciones diferidas**: `ADC`, `SBC`, `SHL` y `SHR` **no forman parte de la ISA v1**. Sus subopcodes quedan reservados e **inválidos** (§5.2). La bandera `V` tampoco se implementa.

---

## 3. Formato de Instrucción

### 3.1 Palabra y orden de bytes

La instrucción es una palabra `W[15:0]` de 16 bits, almacenada en dos bytes consecutivos en **little-endian**:

```
Dirección A (par):   mem[A]   = W[7:0]    (byte bajo)
Dirección A+1:       mem[A+1] = W[15:8]   (byte alto)

W = mem[A] | (mem[A+1] << 8)
```

Ejemplo: `LDI R0, 0x41` = `0x1041` → `mem[A]=0x41`, `mem[A+1]=0x10`.

Este orden coincide con `InstructionMemory::read_word` y con el formato `.bc8`.

### 3.2 Clase y payload

```
 15 14 13 12 | 11 10  9  8 |  7  6  5  4 |  3  2  1  0
+------------+-------------------------------------------+
|   CLASE    |            PAYLOAD (12 bits)              |
+------------+-------------------------------------------+
    4 bits                    12 bits
```

- **`W[15:12]` — clase**: familia de instrucción; primer nivel de decodificación.
- **`W[11:0]` — payload**: interpretado según la clase.

Reglas de campo:

1. La **dirección de 10 bits**, cuando existe, ocupa siempre `W[9:0]`.
2. El **inmediato o puerto de 8 bits**, cuando existe, ocupa siempre `W[7:0]`.
3. El **registro único** de transferencia, cuando existe, ocupa `W[11:10]`.
4. Los **pares de registros** de ALU/`MOV` ocupan `W[7:6]=Rd` y `W[5:4]=Rs`.
5. Los bits no asignados por el formato valen **siempre 0** (canonicidad, §7.1).

### 3.3 Formatos por clase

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

### 3.4 Búsqueda y avance del PC

La búsqueda usa **dos ciclos** con dos pulsos de `pc_inc` (+1), sin necesidad de un contador de 16 bits:

| Ciclo | Acción | Efecto en PC |
| :---: | :--- | :--- |
| `T0` | `addr ← PC`; `W[7:0] ← InstructionMemory.data_out` | `PC ← PC+1` |
| `T1` | `addr ← PC`; `W[15:8] ← InstructionMemory.data_out` | `PC ← PC+1` |
| `T2…` | Decodificación y ejecución | Sin avance secuencial |

Consecuencias:

- Tras la búsqueda, `PC = dirección + 2`. Esa es la dirección de retorno que empuja `CALL`.
- `pc_inc` se **inhibe** cuando `pc_write_en` está activo (`JMP`, `Jcc` tomado, `CALL`, `RET`).
- La misma secuencia de dos búsquedas sirve para todas las instrucciones.
- El coste mínimo es 2 ciclos de búsqueda más los de ejecución; el número exacto de ciclos de ejecución es una decisión de la FSM de la CU.

### 3.5 Alineación y destinos válidos

- Toda instrucción debe empezar en una dirección **par**.
- Los destinos de `JMP`, `Jcc` y `CALL` deben ser **pares y `≤ 0x3FC`**.
- `CALL` solo es válido si el sitio es **`≤ 0x3FA`**, porque el retorno (`sitio+2`) debe ser un inicio válido (`≤ 0x3FC`).
- `RET` debe reconstruir una dirección **par y `≤ 0x3FC`**, con `hi[7:2]=0`.
- Las direcciones de **datos** (`LOAD`/`STORE`/`SETAR`) son de 10 bits y pueden ser pares o impares en todo `0x000–0x3FF`; no se alinean.

### 3.6 Límite superior de la memoria de instrucciones

| Dirección | Uso | ¿Inicio de instrucción? |
| :---: | :--- | :---: |
| `0x000–0x3FB` | Programa, instrucciones alineadas | Sí (pares) |
| `0x3FC–0x3FD` | **Última instrucción válida** | Sí, en `0x3FC` |
| `0x3FE–0x3FF` | **Reservado, no ejecutable**; relleno defensivo `HALT` (`00 F1`) | **No** |

- **Última dirección válida para iniciar una instrucción: `0x3FC`.**
- `0x3FE–0x3FF` no forman parte de la imagen de programa y no son destino de salto.
- `PC=0x3FE` es el centinela de fin: se alcanza tras completar la instrucción de `0x3FC`, pero no se busca allí.
- Cualquier fetch con `PC > 0x3FC` → `instruction_address_error` + `HALT`, sin leer memoria ni modificar el PC.
- **No hay envoltura del PC a `0x000`.**
- La capacidad útil es de **511 instrucciones**, no 512.

---

## 4. Repertorio de Instrucciones

Convenciones de la tabla:

- **Banderas**: `—` significa que la instrucción no modifica `Z`, `C` ni `N`.
- **Clase**: clase de 4 bits de §3.3.
- `mem[x]` es la memoria de datos; `port[x]` es el espacio de E/S aislada.

### 4.1 Transferencia de Datos

| Instrucción | Semántica | Banderas | Clase |
| :--- | :--- | :---: | :---: |
| `LDI Rd, imm8` | `Rd ← imm8` | — | `0x1` |
| `MOV Rd, Rs` | `Rd ← Rs` | — | `0x7` |
| `LOAD Rd, [ARx]` | `Rd ← mem[ARx]`; `x ∈ {0,1}` | — | `0x2` |
| `LOAD Rd, [addr10]` | `Rd ← mem[addr10]` | — | `0x3` |
| `STORE [ARx], Rs` | `mem[ARx] ← Rs` | — | `0x4` |
| `STORE [addr10], Rs` | `mem[addr10] ← Rs` | — | `0x5` |
| `SETAR ARx, addr10` | `ARx ← addr10`; `x ∈ {0,1}` | — | `0x6` |

### 4.2 Aritmética y Lógica (ALU)

| Subop | Instrucción | Semántica | Escribe `Rd` | Banderas | Clase |
| :---: | :--- | :--- | :---: | :---: | :---: |
| `0x0` | `ADD Rd, Rs` | `Rd ← Rd + Rs` | Sí | `Z,C,N` | `0x0` |
| `0x1` | `SUB Rd, Rs` | `Rd ← Rd − Rs` | Sí | `Z,C,N` | `0x0` |
| `0x2` | `INC Rd` | `Rd ← Rd + 1` (`Rs=00`) | Sí | `Z,C,N` | `0x0` |
| `0x3` | `DEC Rd` | `Rd ← Rd − 1` (`Rs=00`) | Sí | `Z,C,N` | `0x0` |
| `0x4` | `AND Rd, Rs` | `Rd ← Rd & Rs` | Sí | `Z,C,N` | `0x0` |
| `0x5` | `OR Rd, Rs` | `Rd ← Rd \| Rs` | Sí | `Z,C,N` | `0x0` |
| `0x6` | `XOR Rd, Rs` | `Rd ← Rd ^ Rs` | Sí | `Z,C,N` | `0x0` |
| `0x7` | `NOT Rd` | `Rd ← ~Rd` (`Rs=00`) | Sí | `Z,C,N` | `0x0` |
| `0x8` | `CMP Rd, Rs` | Calcula `Rd − Rs` | **No** | `Z,C,N` | `0x0` |
| `0x9–0xF` | Reservado | **Inválido** → `instruction_error` | No | No | `0x0` |

Notas:

- `INC`, `DEC` y `NOT` son unarios: el campo `Rs` debe ser `00`; otra codificación es no canónica e inválida.
- `CMP` activa la ALU pero **inhibe la escritura del registro**; solo actualiza banderas.
- `ADC`, `SBC`, `SHL` y `SHR` **no existen en la v1**. No se codifican como NOP.

### 4.3 Control de Flujo

| Instrucción | Semántica | Banderas | Clase |
| :--- | :--- | :---: | :---: |
| `JMP addr10` | `PC ← addr10` | — | `0x8` |
| `JZ addr10` | Si `Z=1`: `PC ← addr10` | — | `0x9` |
| `JNZ addr10` | Si `Z=0`: `PC ← addr10` | — | `0x9` |
| `JC addr10` | Si `C=1`: `PC ← addr10` | — | `0x9` |
| `JNC addr10` | Si `C=0`: `PC ← addr10` | — | `0x9` |
| `CALL addr10` | Empuja el retorno y `PC ← addr10` | — | `0xA` |
| `RET` | Desempuja el retorno y `PC ← ret` | — | `0xB` |

Condiciones de `Jcc` (`W[11:10]`):

| `cond` | Mnemónico | Condición |
| :---: | :--- | :--- |
| `00` | `JZ` | `Z=1` |
| `01` | `JNZ` | `Z=0` |
| `10` | `JC` | `C=1` |
| `11` | `JNC` | `C=0` |

No hay condiciones con signo (`JGT`, `JLT`, etc.) porque `V` no se genera.

### 4.4 Pila

| Instrucción | Semántica | Banderas | Clase |
| :--- | :--- | :---: | :---: |
| `PUSH Rs` | `SP ← SP−1`; `mem[SP] ← Rs` | — | `0xE` |
| `POP Rd` | `Rd ← mem[SP]`; `SP ← SP+1` | — | `0xE` |

`CALL` y `RET` también usan la pila; su convención completa está en §6.

### 4.5 Entrada / Salida Aislada

| Instrucción | Semántica | Banderas | Clase |
| :--- | :--- | :---: | :---: |
| `IN Rd, port8` | `Rd ← port[port8]` | — | `0xC` |
| `OUT port8, Rs` | `port[port8] ← Rs` | — | `0xD` |

`port8` cubre 256 puertos (`0x00–0xFF`). La E/S está desacoplada de la memoria de datos.

### 4.6 Control del Sistema

| Subop | Instrucción | Semántica | Banderas | Clase |
| :---: | :--- | :--- | :---: | :---: |
| `0x0` | `NOP` | No altera estado; consume ciclo | — | `0xF` |
| `0x1` | `HALT` | Detiene la CPU hasta `reset` | — | `0xF` |
| `0x2–0xF` | Reservado | **Inválido** → `instruction_error` | No | `0xF` |

`HALT` detiene la búsqueda y la ejecución. El `PC` queda en el valor que tenía tras la búsqueda (`sitio+2`) y el estado arquitectónico se conserva. Los errores de §7 también fuerzan `HALT`.

---

## 5. Codificación

### 5.1 Mapa de clases (`W[15:12]`)

| Clase | Mnemónico | Formato del payload | Estado |
| :---: | :--- | :--- | :--- |
| `0x0` | ALU (`ADD`…`CMP`) | `alu_op` + `Rd` + `Rs` + `0000` | Definida |
| `0x1` | `LDI` | `00` + `Rd` + `imm8` | Definida |
| `0x2` | `LOAD` indirecto | `Rd` + `ARx` + 9 ceros | Definida |
| `0x3` | `LOAD` directo | `Rd` + `addr10` | Definida |
| `0x4` | `STORE` indirecto | `Rs` + `ARx` + 9 ceros | Definida |
| `0x5` | `STORE` directo | `Rs` + `addr10` | Definida |
| `0x6` | `SETAR` | `ARx` + `0` + `addr10` | Definida |
| `0x7` | `MOV` | `0000` + `Rd` + `Rs` + `0000` | Definida |
| `0x8` | `JMP` | `00` + `addr10` | Definida |
| `0x9` | `Jcc` | `cond` + `addr10` | Definida |
| `0xA` | `CALL` | `00` + `addr10` | Definida |
| `0xB` | `RET` | reservado (todo 0) | Definida |
| `0xC` | `IN` | `Rd` + `00` + `port8` | Definida |
| `0xD` | `OUT` | `Rs` + `00` + `port8` | Definida |
| `0xE` | `PUSH`/`POP` | `op` + `R` + 8 ceros | Definida |
| `0xF` | Sistema | `subop` + 8 ceros | Definida |

**Las 16 clases están asignadas.** El crecimiento futuro se hace por subopcodes, no por clases nuevas.

### 5.2 Subopcodes ALU (`0x0`, `W[11:8]`)

El subopcode es exactamente el valor de `AluOp`:

| `W[11:8]` | Operación |
| :---: | :--- |
| `0x0` | `ADD` |
| `0x1` | `SUB` |
| `0x2` | `INC` |
| `0x3` | `DEC` |
| `0x4` | `AND` |
| `0x5` | `OR` |
| `0x6` | `XOR` |
| `0x7` | `NOT` |
| `0x8` | `CMP` |
| `0x9–0xF` | Reservado / inválido |

### 5.3 Condiciones `Jcc` (`0x9`, `W[11:10]`)

| `W[11:10]` | Condición |
| :---: | :--- |
| `00` | `JZ` |
| `01` | `JNZ` |
| `10` | `JC` |
| `11` | `JNC` |

### 5.4 Subopcodes de sistema y pila

| Clase | Campo | Valores válidos | Inválidos |
| :---: | :--- | :--- | :--- |
| `0xF` | `W[11:8]` | `0x0=NOP`, `0x1=HALT` | `0x2–0xF` |
| `0xE` | `W[11:10]` | `00=PUSH`, `01=POP` | `10`, `11` |

### 5.5 Vectores dorados

Estas 25 codificaciones son la referencia del ensamblador y del decodificador. `W` es la palabra de 16 bits; en memoria se escribe little-endian.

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

Comprobaciones de campo:

- `0x3D23` = `0011 11 01 0010 0011`: clase `3`, `Rd=11` (R3), `addr10=0x123`.
- `0x6923` = `0110 1 0 01 0010 0011`: clase `6`, `ARx=1` (AR1), `addr10=0x123`.
- `0x9C20` = `1001 11 00 0010 0000`: clase `9`, `cond=11` (JNC), `addr10=0x020`.
- `0xE600` = `1110 01 10 0000 0000`: clase `E`, `op=01` (POP), `R=10` (R2).

### 5.6 Máscaras canónicas

Una palabra es canónica si `(W & máscara) == valor` y se cumplen las comprobaciones adicionales:

| Clase | Instrucción | Máscara | Valor | Comprobación adicional |
| :---: | :--- | :---: | :---: | :--- |
| `0x0` | ALU | `0xF00F` | `0x0000` | `alu_op ∈ 0x0–0x8`; INC/DEC/NOT exigen `Rs=00` |
| `0x1` | `LDI` | `0xFC00` | `0x1000` | — |
| `0x2` | `LOAD [ARx]` | `0xF1FF` | `0x2000` | — |
| `0x3` | `LOAD [addr10]` | `0xF000` | `0x3000` | — |
| `0x4` | `STORE [ARx]` | `0xF1FF` | `0x4000` | — |
| `0x5` | `STORE [addr10]` | `0xF000` | `0x5000` | — |
| `0x6` | `SETAR` | `0xF400` | `0x6000` | — |
| `0x7` | `MOV` | `0xFF0F` | `0x7000` | — |
| `0x8` | `JMP` | `0xFC00` | `0x8000` | Destino par y `≤ 0x3FC` |
| `0x9` | `Jcc` | `0xF000` | `0x9000` | Destino par y `≤ 0x3FC` |
| `0xA` | `CALL` | `0xFC00` | `0xA000` | Destino par y `≤ 0x3FC`; sitio `≤ 0x3FA` |
| `0xB` | `RET` | `0xFFFF` | `0xB000` | Retorno válido (§6.3) |
| `0xC` | `IN` | `0xF300` | `0xC000` | — |
| `0xD` | `OUT` | `0xF300` | `0xD000` | — |
| `0xE` | `PUSH`/`POP` | `0xF0FF` | `0xE000` | `op ∈ {00, 01}` |
| `0xF` | Sistema | `0xF0FF` | `0xF000` | `subop ∈ {0x0, 0x1}` |

La alineación y el límite `0x3FC` se aplican solo a **direcciones de instrucción**. Las direcciones de datos no se alinean.

---

## 6. Pila y Subrutinas

### 6.1 Convención

- Pila **descendente llena**: crece de `0x1FF` hacia `0x180`.
- `SP` apunta a la **cima ocupada**.
- `SP=0x200` = vacía; `SP=0x180` = llena (128 bytes).
- `PUSH`/`CALL` **decrementan antes** de escribir; `POP`/`RET` **leen antes** de incrementar.
- La pila es byte a byte; no exige alineación.

```
Dirección    Contenido              SP
0x200        (centinela de vacío)   ← vacía
0x1FF        último byte empujado   ← SP tras un PUSH
0x1FE        penúltimo byte
...
0x180        fondo de la pila       ← SP con 128 bytes (llena)
0x17F        (fuera de la pila)     ← nunca alcanzado por una operación válida
```

### 6.2 Operaciones y límites

| Operación | Secuencia | Condición de validez | Error |
| :--- | :--- | :--- | :--- |
| `PUSH Rs` | `SP←SP−1`; `mem[SP]←Rs` | `SP ≥ 0x181` | `stack_error` (desbordamiento) |
| `POP Rd` | `Rd←mem[SP]`; `SP←SP+1` | `SP ≤ 0x1FF` | `stack_error` (vaciado) |
| `CALL` | Retorno `ret=sitio+2`; alto en `SP−1`, bajo en `SP−2`; `SP←SP−2`; `PC←destino` | `SP ≥ 0x182`; destino par `≤0x3FC`; `ret ≤0x3FC` | `stack_error` o `instruction_address_error` |
| `RET` | `lo←mem[SP]`; `hi←mem[SP+1]`; valida; `SP←SP+2`; `PC←{hi[1:0],lo}` | `SP ≤ 0x1FE`; `hi[7:2]=0`; dirección par `≤0x3FC` | `stack_error` |

**Profundidad**: 64 llamadas si solo hay retornos; 128 bytes compartidos con `PUSH` de datos. Cada `PUSH` reduce en 1 byte la capacidad restante y cada `CALL` en 2.

### 6.3 Atomicidad

- **`CALL`**: comprueba espacio (2 bytes), destino y retorno **antes** de escribir. Si algo falla, no se escribe ningún byte, no cambia `SP` y no cambia `PC`.
- **`RET`**: lee ambos bytes **sin cambiar `SP`**, valida y solo entonces actualiza `SP` y `PC`. Si falla, no cambia nada.
- No hay escrituras parciales ni estados intermedios observables. No hay interrupciones en el alcance actual; si se añaden, deberán inhibirse durante los dos accesos.

### 6.4 Orden de bytes del retorno

`ret` es el PC después de la búsqueda completa (`sitio+2`). Se almacena little-endian:

```
SP tras CALL = S
mem[S]     = ret[7:0]     (byte bajo)
mem[S + 1] = ret[9:8]     (byte alto, solo 2 bits significativos)
```

`CALL` empuja primero el alto (en `SP−1`) y luego el bajo (en `SP−2`); `RET` lee primero el bajo y luego el alto. El byte alto debe tener `bits 7:2 = 0`.

---

## 7. Instrucciones Inválidas y Errores

### 7.1 Reglas canónicas

Una instrucción es válida solo si:

1. `PC ≤ 0x3FC` antes de la búsqueda.
2. La clase está definida (todas lo están).
3. `(W & máscara) == valor` según §5.6.
4. El subopcode está en el rango válido.
5. Los campos unarios (`Rs` en INC/DEC/NOT) son `00`.
6. Los operandos de control (destino, retorno) son válidos.

Cualquier otra palabra es **inválida**.

### 7.2 Tipos de error y orden de comprobación

| Orden | Comprobación | Error | Efectos |
| :---: | :--- | :--- | :--- |
| 1 | `PC ≤ 0x3FC` antes del fetch | `instruction_address_error` | Sin lectura, sin `pc_inc` |
| 2 | Clase, máscara y subop | `instruction_error` | Sin registros, memoria, banderas, `SP` ni `PC` |
| 3 | Destino/retorno de control | `instruction_address_error` | Sin `PC`, sin escritura de pila |
| 4 | Límites de pila | `stack_error` | Sin `SP`, memoria ni `PC` |
| 5 | Ejecución | — | Efectos completos o ninguno |

### 7.3 Política

- **Sin efectos parciales**: una instrucción inválida no escribe registros, memoria ni banderas, y no modifica `SP` ni `PC`.
- **Parada determinista**: cualquier error fuerza `HALT` hasta `reset`. No hay traps ni recuperación automática.
- **Errores observables**: `instruction_error`, `instruction_address_error` y `stack_error` son salidas de la CU (no del hardware actual) para pruebas y diagnóstico.
- **Prioridad**: se reporta la primera comprobación que falla, en el orden de §7.2.
- **`pc_inc` inhibido** en errores y en saltos válidos.

---

## 8. Cargador de Programas

`InstructionMemory` tiene 1024 bytes físicos, pero la imagen ejecutable es de **1022 bytes** (`0x000–0x3FD`):

1. **Longitud máxima**: 1022 bytes (`0x3FE` bytes) = **511 instrucciones** (`0x000–0x3FC`).
2. **Inicio par** y **longitud par**. Una longitud impar se rechaza.
3. **No escribir** `0x3FE` ni `0x3FF`; si la imagen los cubriera, se rechaza el programa completo.
4. **Relleno**: las posiciones no escritas dentro de la zona de programa se rellenan con `HALT` (`00 F1`), no con `0x0000` (que decodifica como `ADD R0,R0`).
5. `0x3FE–0x3FF` se inicializan al patrón `HALT` (`00 F1`) y quedan fuera del espacio cargable.
6. **Validaciones del ensamblador/cargador**:
   - Instrucciones en dirección impar → rechazar.
   - `CALL` con sitio `> 0x3FA` → rechazar.
   - Destinos de salto impares o `> 0x3FC` → rechazar.
   - Campos reservados distintos de cero → rechazar.
   - Subopcodes reservados → rechazar.

---

## 9. Estado de Implementación y Compatibilidad

| Elemento | Estado |
| :--- | :--- |
| ISA v1 (formato, opcodes, pila) | **Aprobada** |
| `Alu8` (9 operaciones, Z/C/N) | Implementada y verificada (Fase 4) |
| `RegisterBank` | Implementado; `SP` aún en `0x1FF` |
| `InstructionMemory` / `DataMemory` | Implementadas (Fase 3) |
| Unidad de Control | **No implementada** (Fase 5) |
| Ensamblador | **No implementado** |
| Cargador con límite de 1022 bytes | **Pendiente de implementación** |

**Primera tarea de la Fase 5**: sincronizar `STACK_INIT_SP` de `0x1FF` a `0x200` en `hardware/common/types.h`, el reset de `RegisterBank` y `tests/unit/test_register_bank.cpp:121`.

**Nota**: la ALU actual trata los códigos `0x9–0xF` como NOP determinista con `Z=1`. Eso es un comportamiento interno del módulo, **no** una instrucción válida de la ISA: la CU debe decodificarlos como `instruction_error` e inhibir toda escritura.
