# ISA v2.1: Instrucciones de 1, 2 y 3 Bytes

**Proyecto**: ByteCompress-8
**Fecha**: 16 de noviembre de 2026
**Estado**: ISA v2.0 aprobada para la Fase 5 mediante ADR-013, con extensión aditiva `INC ARx` aprobada mediante ADR-014
**Relación con la arquitectura vigente**: esta es la ISA normativa. La decisión anterior de 16 bits fijos queda supersedida; el hardware de memoria y registros no cambia.
**Implementación de referencia**: `hardware/isa/decodificador.h`, `hardware/isa/ensamblador.h`, `tests/unit/prueba_decodificador.cpp`
**Estado actual**: decodificador, ensamblador y ejecución en `bc8::Cpu` están implementados; el firmware de compresión/descompresión usa esta ISA.

---

## 0. Estado y decisión arquitectónica

### 0.1 Decisión aprobada

ADR-005 aprobó originalmente instrucciones de 16 bits fijos. El requerimiento explícito de esta fase selecciona instrucciones de **1, 2 y 3 bytes**; ADR-013 registra la enmienda. Se conservan la arquitectura de 8 bits, el direccionamiento de 10 bits, la memoria Harvard, el banco de registros, la pila ADR-012 y la ALU existente.

### 0.2 Auditoría de la codificación

- Los dos bits superiores (`LL`) distinguen tres longitudes; los 16 opcodes se interpretan en espacios separados por longitud, por lo que no hay colisiones entre familias.
- Las instrucciones de 2 bytes disponen de 10 bits de payload; las de 3 bytes, de 18. Esto representa los 4 GPR, AR0/AR1, inmediatos/puertos de 8 bits y direcciones de 10 bits sin truncamiento.
- Las instrucciones de control e indirectas caben en 2 bytes; `LOAD`/`STORE` directos necesitan 3 bytes para acomodar opcode, registro y dirección de 10 bits.
- Los tests recorren exhaustivamente las codificaciones de 1, 2 y 3 bytes, validan los límites y comprueban los campos. La herramienta de ensamblado además verifica que las etiquetas de control apunten a inicios de instrucción.

### 0.3 Decisión y trade-offs

Se adopta el formato requerido por esta fase. Frente al formato fijo anterior, ahorra espacio en operaciones unarias y de pila, pero los accesos directos a datos ocupan un byte adicional y la FSM debe realizar búsquedas de longitud variable. Al no haber alineación, el decodificador por sí solo no puede reconocer saltos a bytes interiores; el ensamblador valida los destinos y cualquier cargador futuro debe conservar esa validación. Estas limitaciones no impiden la arquitectura y quedan como criterios obligatorios de integración.

---

## 1. Principios de diseño

- **8 bits de datos**, **10 bits de dirección**, organización Harvard, una sola CPU.
- Instrucciones de **1, 2 o 3 bytes**.
- Los **dos bits más significativos del primer byte** codifican la longitud.
- Los 4 bits siguientes son el **opcode**, interpretado dentro de la clase de longitud.
- Los bits restantes son operandos, con campos contiguos y alineados a la base del payload.
- **Sin alineación obligatoria**: una instrucción puede empezar en cualquier dirección de byte.
- **Pila y `CALL`/`RET`** conservan la convención aprobada en ADR-012: pila descendente llena, `SP=0x200` vacía, retorno de 2 bytes little-endian, atomicidad y límites.

---

## 2. Formato y longitud

### 2.1 Primer byte

```
bit:   7  6 | 5  4  3  2 | 1  0
      +-----+------------+-----+
      | LL  |   OPCODE   | P1 P0|
      +-----+------------+-----+
        2          4         2
```

| Campo | Bits | Significado |
| :--- | :---: | :--- |
| `LL` | `b0[7:6]` | Longitud: `00`=1 byte, `01`=2 bytes, `10`=3 bytes, `11`=inválido |
| `OPCODE` | `b0[5:2]` | Operación, interpretada según `LL` |
| `P1 P0` | `b0[1:0]` | Para 1 byte: registro `R`; para 2/3 bytes: bits altos del payload |

### 2.2 Payload

| Longitud | Bytes | Payload | Composición |
| :---: | :---: | :---: | :--- |
| 1 | `b0` | 2 bits | `R = b0[1:0]` |
| 2 | `b0 b1` | 10 bits | `p[9:0] = {b0[1:0], b1[7:0]}` |
| 3 | `b0 b1 b2` | 18 bits | `p[17:0] = {b0[1:0], b1[7:0], b2[7:0]}` |

El payload se interpreta en **big-endian dentro de la instrucción**: los bits de `b0` son los más significativos. No se confunde con el orden little-endian de los datos de 16 bits del formato `.bc8`: son convenciones distintas.

### 2.3 Longitud a partir del primer byte

```
len = (b0[7:6] == 00) ? 1 :
      (b0[7:6] == 01) ? 2 :
      (b0[7:6] == 10) ? 3 : 0;   // 0 = inválido
```

La CU conoce la longitud **con el primer byte**, antes de leer los siguientes. Eso permite validar el espacio y leer exactamente los bytes necesarios.

### 2.4 Avance del PC

| Caso | Avance |
| :--- | :--- |
| Instrucción de 1 byte | `PC ← PC + 1` |
| Instrucción de 2 bytes | `PC ← PC + 2` |
| Instrucción de 3 bytes | `PC ← PC + 3` |
| Salto/llamada/retorno | `PC ← destino`; se inhibe el avance secuencial |

La búsqueda puede usar de 1 a 3 pulsos de `pc_inc` (+1), o un sumador de longitud. El `RegisterBank` actual solo tiene `pc_inc` (+1), que sigue siendo suficiente: la FSM emite uno, dos o tres pulsos.

---

## 3. Codificación de registros y campos

### 3.1 Registros de propósito general (8 bits)

`Rd` y `Rs` son de **2 bits**:

| Código | Registro |
| :---: | :--- |
| `00` | `R0` |
| `01` | `R1` |
| `10` | `R2` |
| `11` | `R3` |

### 3.2 Registros de dirección (10 bits)

`ARx` es de **1 bit**:

| Código | Registro |
| :---: | :--- |
| `0` | `AR0` |
| `1` | `AR1` |

`LDI10` usa **dos opcodes** (`LDI10 AR0` y `LDI10 AR1`) para que la dirección de 10 bits ocupe todo el payload de 10 bits. No se desperdicia un bit en un selector.

### 3.3 Otros campos

| Campo | Bits | Rango | Uso |
| :--- | :---: | :--- | :--- |
| `addr10` | 10 | `0x000–0x3FF` | Direcciones de datos y de control |
| `imm8` | 8 | `0x00–0xFF` | Inmediato de 8 bits |
| `port8` | 8 | `0x00–0xFF` | Puerto de E/S aislada |
| `alu_op` | 3 | `0–5` | ADD, SUB, AND, OR, XOR, CMP |
| `wb` | 1 | `0/1` | `1` escribe el resultado; `0` solo banderas (CMP) |

### 3.4 Transferencias entre anchos

- `MOV` es **solo GPR a GPR** (8 bits).
- `LDI` carga un GPR de 8 bits.
- `LDI10` carga un AR de 10 bits.
- **No hay `MOV` directo entre un GPR de 8 bits y un AR de 10 bits.** Para cargar un AR se usa `LDI10`; para usar un AR como dirección, `LOAD`/`STORE` indirectos. Esta es una limitación deliberada y documentada; no se necesita para el repertorio de la fase.

### 3.5 Correspondencia con la ALU implementada

Los subopcodes de ALU de esta ISA no coinciden todos con los valores del enum `bc8::AluOp` existente. El decodificador proporciona `to_hardware_alu_op` para realizar una conversión explícita:

| `AluOp8` de la ISA | `bc8::AluOp` de hardware |
| :--- | :--- |
| `ADD=0` | `ALU_ADD=0` |
| `SUB=1` | `ALU_SUB=1` |
| `AND=2` | `ALU_AND=4` |
| `OR=3` | `ALU_OR=5` |
| `XOR=4` | `ALU_XOR=6` |
| `CMP=5` | `ALU_CMP=8` |

Un código no válido se rechaza; no se traduce a una operación predeterminada.

---

## 4. Mapa de opcodes

Los tres espacios de opcode son **independientes**: la longitud forma parte del opcode. No hay colisiones entre una instrucción de 1 byte y una de 2 bytes aunque compartan el valor `OPCODE`.

### 4.1 Instrucciones de 1 byte (`LL=00`)

Formato: `00 OOOO RR`.

| `OPCODE` | Mnemónico | Semántica | Campos | Canónico |
| :---: | :--- | :--- | :--- | :--- |
| `0x0` | `INC Rd` | `Rd ← Rd + 1`; Z,C,N | `Rd=R` | Siempre |
| `0x1` | `DEC Rd` | `Rd ← Rd − 1`; Z,C,N | `Rd=R` | Siempre |
| `0x2` | `NOT Rd` | `Rd ← ~Rd`; Z,C,N; C=0 | `Rd=R` | Siempre |
| `0x3` | `PUSH Rs` | `SP←SP−1`; `mem[SP]←Rs` | `Rs=R` | Siempre |
| `0x4` | `POP Rd` | `Rd←mem[SP]`; `SP←SP+1` | `Rd=R` | Siempre |
| `0x5` | `RET` | Desempuja el retorno y salta | — | `R=00` |
| `0x6` | `NOP` | Sin efecto | — | `R=00` |
| `0x7` | `HALT` | Detiene la CPU | — | `R=00` |
| `0x8` | `INC ARx` | `ARx ← (ARx + 1) mod 1024` | `R[0]=ARx`; `R[1]=0` |
| `0x9–0xF` | Reservado | Inválido → `instruction_error` | — | — |

### 4.2 Instrucciones de 2 bytes (`LL=01`)

Formato: `01 OOOO P9 P8 | P7…P0`.

| `OPCODE` | Mnemónico | Payload `p[9:0]` | Canónico |
| :---: | :--- | :--- | :--- |
| `0x0` | `ALU` | `alu_op[9:7]`, `Rd[6:5]`, `Rs[4:3]`, `wb[2]`, `p[1:0]=00` | `alu_op≤5`; `wb=0` solo para CMP; `wb=1` para el resto |
| `0x1` | `MOV Rd,Rs` | `Rd[9:8]`, `Rs[7:6]`, `p[5:0]=0` | `p[5:0]=0` |
| `0x2` | `LDI Rd,imm8` | `Rd[9:8]`, `imm8[7:0]` | Siempre |
| `0x3` | `LDI10 AR0,addr10` | `addr10[9:0]` | Siempre |
| `0x4` | `LDI10 AR1,addr10` | `addr10[9:0]` | Siempre |
| `0x5` | `JMP addr10` | `addr10[9:0]` | Destino `≤0x3FE` |
| `0x6` | `JZ addr10` | `addr10[9:0]` | Destino `≤0x3FE` |
| `0x7` | `JNZ addr10` | `addr10[9:0]` | Destino `≤0x3FE` |
| `0x8` | `JC addr10` | `addr10[9:0]` | Destino `≤0x3FE` |
| `0x9` | `JNC addr10` | `addr10[9:0]` | Destino `≤0x3FE` |
| `0xA` | `CALL addr10` | `addr10[9:0]` | Destino `≤0x3FE` y retorno `≤0x3FE` |
| `0xB` | `LOAD Rd,[ARx]` | `Rd[9:8]`, `ARx[7]`, `p[6:0]=0` | `p[6:0]=0` |
| `0xC` | `STORE [ARx],Rs` | `Rs[9:8]`, `ARx[7]`, `p[6:0]=0` | `p[6:0]=0` |
| `0xD` | `IN Rd,port8` | `Rd[9:8]`, `port8[7:0]` | Siempre |
| `0xE` | `OUT port8,Rs` | `Rs[9:8]`, `port8[7:0]` | Siempre |
| `0xF` | Reservado | — | Inválido |

### 4.3 Instrucciones de 3 bytes (`LL=10`)

Formato: `10 OOOO P17 P16 | P15…P8 | P7…P0`.

| `OPCODE` | Mnemónico | Payload `p[17:0]` | Canónico |
| :---: | :--- | :--- | :--- |
| `0x0` | `LOAD Rd,[addr10]` | `Rd[17:16]`, `addr10[15:6]`, `p[5:0]=0` | `p[5:0]=0` |
| `0x1` | `STORE [addr10],Rs` | `Rs[17:16]`, `addr10[15:6]`, `p[5:0]=0` | `p[5:0]=0` |
| `0x2–0xF` | Reservado | — | Inválido |

### 4.4 Por qué `LOAD`/`STORE` directos son de 3 bytes

Un `LOAD`/`STORE` directo necesita `opcode` + `Rd/Rs` (2 bits) + `addr10` (10 bits). Con el opcode de 4 bits y la longitud de 2 bits, el total es `2 + 4 + 2 + 10 = 18` bits, que no caben en 2 bytes. La forma de 3 bytes es la consecuencia directa del formato uniforme `LL + OPCODE + payload`. Las formas **indirectas** sí caben en 2 bytes porque solo necesitan `ARx` (1 bit), no `addr10`.

---

## 5. Semántica exacta

Convenciones:

- `mem[x]` es la memoria de datos; `port[x]` es la E/S aislada.
- `—` en banderas significa que no se modifican `Z`, `C` ni `N`.
- `V` no se usa en esta ISA.
- `PC` es la dirección de la instrucción en curso; `len` es su longitud.

### 5.1 Transferencia

| Instrucción | Semántica | Banderas | Bytes |
| :--- | :--- | :---: | :---: |
| `MOV Rd,Rs` | `Rd ← Rs` | — | 2 |
| `LDI Rd,imm8` | `Rd ← imm8` | — | 2 |
| `LDI10 ARx,addr10` | `ARx ← addr10` | — | 2 |
| `LOAD Rd,[ARx]` | `Rd ← mem[ARx]` | — | 2 |
| `LOAD Rd,[addr10]` | `Rd ← mem[addr10]` | — | 3 |
| `STORE [ARx],Rs` | `mem[ARx] ← Rs` | — | 2 |
| `STORE [addr10],Rs` | `mem[addr10] ← Rs` | — | 3 |

### 5.2 Aritmética, lógica y comparación

| `alu_op` | Operación | Semántica | Escribe `Rd` | Banderas |
| :---: | :--- | :--- | :---: | :---: |
| `0` | `ADD Rd,Rs` | `Rd ← Rd + Rs` | Sí | Z,C,N |
| `1` | `SUB Rd,Rs` | `Rd ← Rd − Rs` | Sí | Z,C,N |
| `2` | `AND Rd,Rs` | `Rd ← Rd & Rs` | Sí | Z,C,N |
| `3` | `OR Rd,Rs` | `Rd ← Rd \| Rs` | Sí | Z,C,N |
| `4` | `XOR Rd,Rs` | `Rd ← Rd ^ Rs` | Sí | Z,C,N |
| `5` | `CMP Rd,Rs` | Calcula `Rd − Rs` | **No** (`wb=0`) | Z,C,N |

- `INC`, `DEC` y `NOT` son unarios de 1 byte y modifican `Z,C,N`.
- `INC ARx` incrementa el registro de dirección de 10 bits módulo 1024; no altera las banderas. Su bit `R[0]` selecciona AR0/AR1 y `R[1]` debe ser cero.
- `CMP` activa la ALU, pero la CPU inhibe `r_write_en`; solo actualiza banderas.
- `C` sigue la convención aprobada: acarreo sin signo en suma, préstamo sin signo en resta/comparación. `INC` con `0xFF` produce `C=1`; `DEC` con `0x00` produce `C=1`.
- `N` es el bit 7 del resultado. `Z` es `1` si el resultado de 8 bits es `0x00`.
- `AND`, `OR`, `XOR` y `NOT` producen `C=0`.

### 5.3 Control de flujo

| Instrucción | Semántica | Banderas |
| :--- | :--- | :---: |
| `JMP addr10` | `PC ← addr10` | — |
| `JZ addr10` | Si `Z=1`: `PC ← addr10` | — |
| `JNZ addr10` | Si `Z=0`: `PC ← addr10` | — |
| `JC addr10` | Si `C=1`: `PC ← addr10` | — |
| `JNC addr10` | Si `C=0`: `PC ← addr10` | — |
| `CALL addr10` | Empuja `PC+len`; `PC ← addr10` | — |
| `RET` | Desempuja el retorno; `PC ← ret` | — |

- No hay saltos relativos ni condiciones con signo.
- Un `Jcc` no tomado avanza el PC a `PC+len`.

### 5.4 Pila

| Instrucción | Semántica | Condición | Error |
| :--- | :--- | :--- | :--- |
| `PUSH Rs` | `SP←SP−1`; `mem[SP]←Rs` | `SP ≥ 0x181` | `stack_error` |
| `POP Rd` | `Rd←mem[SP]`; `SP←SP+1` | `SP ≤ 0x1FF` | `stack_error` |
| `CALL` | alto en `SP−1`, bajo en `SP−2`; `SP←SP−2`; `PC←destino` | `SP ≥ 0x182`; destino y retorno válidos | `stack_error` / `instruction_address_error` |
| `RET` | lee bajo en `SP`, alto en `SP+1`; valida; `SP←SP+2`; `PC←ret` | `SP ≤ 0x1FE`; `hi[7:2]=0`; `ret ≤ 0x3FE` | `stack_error` / `instruction_address_error` |

La convención es la de ADR-012: `SP=0x200` vacía, `SP=0x180` llena, retorno de 2 bytes little-endian, atomicidad (validar antes de escribir). La única diferencia es que ahora `ret = PC + len`, no `PC + 2`.

### 5.5 E/S y control

| Instrucción | Semántica | Banderas |
| :--- | :--- | :---: |
| `IN Rd,port8` | `Rd ← port[port8]` | — |
| `OUT port8,Rs` | `port[port8] ← Rs` | — |
| `NOP` | Sin efecto | — |
| `HALT` | Detiene la CPU hasta `reset` | — |

---

## 6. Modos de direccionamiento

| Modo | Instrucciones | Codificación | Ejemplo |
| :--- | :--- | :--- | :--- |
| Inmediato 8 | `LDI` | `imm8` en `p[7:0]` | `LDI R0,0x41` |
| Inmediato 10 | `LDI10` | `addr10` en `p[9:0]` | `LDI10 AR1,0x123` |
| Registro a registro | `ALU`, `MOV` | `Rd`/`Rs` de 2 bits | `ADD R1,R2` |
| Indirecto por registro | `LOAD`/`STORE [ARx]` | `ARx` de 1 bit | `LOAD R3,[AR1]` |
| Directo absoluto | `LOAD`/`STORE [addr10]` | `addr10` de 10 bits | `STORE [0x123],R3` |
| Absoluto de control | `JMP`, `Jcc`, `CALL` | `addr10` de 10 bits | `CALL 0x200` |
| Implícito (SP/PC) | `PUSH`, `POP`, `RET`, `CALL` | Sin campo de dirección | `PUSH R2` |
| E/S aislada | `IN`, `OUT` | `port8` de 8 bits | `OUT 0x05,R2` |
| Sin operando | `NOP`, `HALT`, `RET` | Payload reservado a 0 | `HALT` |

No se define direccionamiento relativo al PC ni indexado con desplazamiento. No son necesarios para el repertorio y no caben en el presupuesto de bits sin una clase nueva.

---

## 7. Direcciones de 10 bits, fin de memoria y saltos

### 7.1 Representación

Toda dirección de 10 bits ocupa exactamente 10 bits contiguos:

- 2 bytes: `addr10 = p[9:0]`.
- 3 bytes: `addr10 = p[15:6]` (para `LOAD`/`STORE` directos).

Las direcciones de **datos** pueden ser `0x000–0x3FF`, pares o impares; no se alinean. Las direcciones de **control** (destinos de salto/llamada y retorno) deben ser **direcciones de instrucción válidas**.

### 7.2 Última dirección ejecutable

| Dirección | Uso |
| :---: | :--- |
| `0x000–0x3FE` | Programa ejecutable; cualquier byte puede ser inicio de instrucción |
| `0x3FF` | **Reservado / centinela**; no es inicio de instrucción ni parte de una instrucción |
| `PC=0x3FF` | Centinela de fin: se alcanza al terminar una instrucción en `0x3FE`; buscar allí es error |

- Una búsqueda en `PC` con longitud `len` es válida solo si `PC + len − 1 ≤ 0x3FE` (es decir, `PC + len ≤ 0x3FF`).
- Si no, `instruction_address_error` + `HALT`, sin leer memoria ni modificar el PC.
- No hay envoltura del PC a `0x000`.

### 7.3 Destinos válidos

| Instrucción | Condición |
| :--- | :--- |
| `JMP` / `Jcc` | `addr ≤ 0x3FE` |
| `CALL` | `addr ≤ 0x3FE` y `PC + len ≤ 0x3FE` (retorno válido) |
| `RET` | `ret ≤ 0x3FE` y `hi[7:2]=0` |

- `CALL` en `0x3FD` (2 bytes) tendría retorno `0x3FF` y se rechaza; en `0x3FC` el retorno `0x3FE` es válido.
- `CALL` en `0x3FE` (2 bytes) no cabe: `PC + len = 0x400`; se rechaza antes de escribir la pila.
- Un `JMP` a `0x3FE` es válido si allí empieza una instrucción de 1 byte; un `JMP` a `0x3FF` siempre es inválido.

### 7.4 Limitación de la alineación

Al no haber alineación, la CPU **no puede detectar** un salto al byte intermedio de una instrucción: decodificará lo que encuentre. La garantía de que todo destino es un inicio real de instrucción es responsabilidad del **ensamblador y del cargador**, que conocen las longitudes. Esta es una diferencia importante frente a la ISA de 16 bits fijos, donde la paridad permitía detectar destinos impares.

---

## 8. Instrucciones inválidas y errores

### 8.1 Reglas de canonicidad

Una instrucción es válida solo si:

1. `LL ≠ 11`.
2. El opcode está definido en la tabla de su longitud.
3. Los bits reservados valen `0`.
4. `alu_op ≤ 5`; `wb` es coherente (CMP=0, resto=1).
5. `RET`, `NOP` y `HALT` tienen `R=00`.
6. El destino/retorno de control es válido (`≤0x3FE`).
7. La instrucción no cruza `0x3FE` ni empieza en `0x3FF`.

Cualquier otra combinación es **inválida**.

### 8.2 Errores

| Error | Causa | Efectos |
| :--- | :--- | :--- |
| `instruction_error` | `LL=11`, opcode reservado, bits no canónicos, truncamiento | Ningún registro, memoria, bandera, `SP` ni `PC` |
| `instruction_address_error` | Fetch fuera de `0x000–0x3FE`, destino o retorno inválido | Ninguna lectura, ningún `PC` nuevo, ninguna escritura de pila |
| `stack_error` | `PUSH`/`POP`/`CALL`/`RET` fuera de límites, retorno corrupto | Ningún `SP`, memoria ni `PC` |

Todos los errores fuerzan `HALT` y son observables. La prioridad es la de la tabla.
El decodificador comprueba `PC > 0x3FE` antes de acceder al buffer; una vez leido `b0`, comprueba que la instruccion completa quepa en memoria antes de clasificar una falta de bytes como truncamiento. Asi, una instruccion que cruza `0x3FE` produce `instruction_address_error`, mientras que una imagen incompleta dentro del rango ejecutable produce `instruction_error`.

### 8.3 Recuento del espacio de codificación

| Longitud | Combinaciones con ese prefijo | Válidas |
| :---: | ---: | ---: |
| 1 byte (`00`) | 64 | 23 |
| 2 bytes (`01`) | 16.384 | 11.386 |
| 3 bytes (`10`) | 4.194.304 | 8.192 |
| `11` | 4.194.304 | 0 (inválido) |
| **Total** | **8.388.608** | **19.601** |

El total de palabras válidas es **19.601**, frente a 19.607 de la ISA de 16 bits fijos. La diferencia es anecdótica; lo relevante es que la partición es disjunta y no hay ambigüedad.

> Los recuentos de 2 bytes incluyen los 1.023 destinos válidos por salto/llamada. Los de 3 bytes incluyen las 1.024 direcciones de datos por `LOAD`/`STORE`. Se verifican exhaustivamente en `tests/unit/prueba_decodificador.cpp`.

---

## 9. Comparación con la ISA de 16 bits fijos

| Criterio | 16 bits fijos (ADR-005 original, supersedida) | 1/2/3 bytes (ADR-013 vigente) |
| :--- | :--- | :--- |
| Búsqueda | Siempre 2 ciclos | 1–3 ciclos según longitud |
| Alineación | Solo pares; destinos impares detectables | Sin alineación; destinos intermedios no detectables |
| `LOAD`/`STORE` directo | 2 bytes | **3 bytes** |
| `LOAD`/`STORE` indirecto | 2 bytes | 2 bytes |
| ALU registro-registro | 2 bytes | 2 bytes |
| Unarias / pila / control | 2 bytes | **1 byte** |
| Saltos | 2 bytes | 2 bytes |
| Complejidad de la CU | Baja y uniforme | Media: longitud variable y más casos límite |
| Fin de memoria | `0x3FC` última, `0x3FE` centinela | `0x3FE` última, `0x3FF` centinela |
| Espacio de opcodes | 16 clases con subopcodes | 3 tablas de 16 opcodes |
| Validación de destinos | Paridad + rango | Solo rango; el ensamblador debe garantizar inicios |
| Código para memoria | Más compacto en accesos directos | Más compacto en unarias/control, más voluminoso en accesos directos |

**Conclusión técnica**: la variante de 1/2/3 bytes es viable y es la opción normativa requerida para esta fase, pero no es universalmente superior. Ahorra un byte en instrucciones unarias y de pila, pierde uno en cada acceso directo a memoria y añade casos de longitud y límite al fetch. La CPU deberá implementar el avance por longitud y la comprobación previa del rango; no se debe reutilizar la política de alineación de la ISA fija anterior.

---

## 10. Vectores de referencia

`b0`, `b1`, `b2` son los bytes en memoria, en orden de dirección creciente. No se aplica little-endian: el primer byte contiene la longitud y el opcode.

### 10.1 1 byte

| Instrucción | `b0` |
| :--- | :---: |
| `INC R0` | `0x00` |
| `INC R3` | `0x03` |
| `DEC R2` | `0x06` |
| `NOT R1` | `0x09` |
| `PUSH R2` | `0x0E` |
| `POP R3` | `0x13` |
| `RET` | `0x14` |
| `NOP` | `0x18` |
| `HALT` | `0x1C` |

### 10.2 2 bytes

| Instrucción | `b0` | `b1` |
| :--- | :---: | :---: |
| `MOV R1,R2` | `0x45` | `0x80` |
| `LDI R0,0x41` | `0x48` | `0x41` |
| `LDI R3,0xFF` | `0x4B` | `0xFF` |
| `LDI10 AR0,0x123` | `0x4D` | `0x23` |
| `LDI10 AR1,0x123` | `0x51` | `0x23` |
| `JMP 0x020` | `0x54` | `0x20` |
| `JZ 0x020` | `0x58` | `0x20` |
| `JNZ 0x020` | `0x5C` | `0x20` |
| `JC 0x020` | `0x60` | `0x20` |
| `JNC 0x020` | `0x64` | `0x20` |
| `CALL 0x200` | `0x6A` | `0x00` |
| `LOAD R3,[AR1]` | `0x6F` | `0x80` |
| `STORE [AR0],R2` | `0x72` | `0x00` |
| `IN R1,0x05` | `0x75` | `0x05` |
| `OUT 0x05,R2` | `0x7A` | `0x05` |
| `ADD R1,R2` | `0x40` | `0x34` |
| `SUB R3,R0` | `0x40` | `0xE4` |
| `AND R0,R1` | `0x41` | `0x0C` |
| `OR R2,R3` | `0x41` | `0xDC` |
| `XOR R1,R1` | `0x42` | `0x2C` |
| `CMP R2,R1` | `0x42` | `0xC8` |

### 10.3 3 bytes

| Instrucción | `b0` | `b1` | `b2` |
| :--- | :---: | :---: | :---: |
| `LOAD R3,[0x123]` | `0x83` | `0x48` | `0xC0` |
| `STORE [0x123],R3` | `0x87` | `0x48` | `0xC0` |

### 10.4 Comprobación de campos

- `0x45 0x80`: `LL=01`, `OPCODE=1` (MOV), `p=0x180`; `Rd=01` (R1), `Rs=10` (R2). ✓
- `0x4D 0x23`: `LL=01`, `OPCODE=3` (LDI10 AR0), `p=0x123`. ✓
- `0x6A 0x00`: `LL=01`, `OPCODE=10` (CALL), `p=0x200`. ✓
- `0x40 0x34`: `LL=01`, `OPCODE=0` (ALU), `p=0x034`; `alu_op=000` (ADD), `Rd=01` (R1), `Rs=10` (R2), `wb=1`. ✓
- `0x42 0xC8`: `LL=01`, `OPCODE=0` (ALU), `p=0x2C8`; `alu_op=101` (CMP), `Rd=10` (R2), `Rs=01` (R1), `wb=0`. ✓
- `0x83 0x48 0xC0`: `LL=10`, `OPCODE=0` (LOAD directo), `p=0x348C0`; `Rd=11` (R3), `addr10=0x123`, `p[5:0]=0`. ✓

---

## 11. Cargador y ensamblador

1. **Imagen máxima**: `0x000–0x3FE` (1023 bytes). No se escribe `0x3FF`.
2. **Sin alineación**: cada instrucción se coloca en la dirección actual; el ensamblador avanza 1, 2 o 3 bytes.
3. **Relleno**: las zonas no usadas se rellenan con `HALT` (`0x1C`), no con `0x00` (que decodifica como `INC R0`).
4. **Validaciones**:
   - No emitir una instrucción que termine en `0x3FF` o más allá.
   - Destinos de salto/llamada `≤0x3FE`.
   - `CALL` con retorno `≤0x3FE`.
   - Campos reservados a `0`.
   - Subopcodes reservados rechazados.
   - Etiquetas duplicadas o no definidas rechazadas.
5. **Etiquetas**: resuelven a direcciones de byte; el ensamblador parchea los 10 bits en la instrucción de 2 bytes correspondiente.
6. **`0x3FF`**: se inicializa a `HALT` como defensa en profundidad, aunque la CU nunca debe buscar allí.

El ensamblador de referencia (`hardware/isa/ensamblador.h`) implementa estas reglas para el subconjunto de la fase y se usa en las pruebas de ida y vuelta.

---

## 12. Pruebas de la especificación

`tests/unit/prueba_decodificador.cpp` cubre:

1. Longitud de cada instrucción (1, 2, 3 y `11` inválido).
2. Decodificación de todas las instrucciones de las tres tablas.
3. Extracción de `Rd`, `Rs`, `ARx`, `addr10`, `imm8`, `port8`, `alu_op` y `wb`.
4. Codificaciones no canónicas y opcodes reservados.
5. Truncamiento (faltan bytes para la longitud declarada).
6. Direcciones de 10 bits en los límites (`0x000`, `0x3FE`, `0x3FF`).
7. Inmediatos `0x00` y `0xFF`.
8. Direccionamiento indirecto con `AR0` y `AR1`.
9. Extracción exhaustiva de inmediatos, puertos y direcciones para los valores representables; barrido de 1 byte (64 combinaciones con prefijo `00`), 2 bytes (16.384 con prefijo `01`) y 3 bytes (4.194.304 con prefijo `10`), con recuento de válidas.
10. Ensamblador/decodificador de ida y vuelta con etiquetas.
11. Rechazo de destinos y retornos fuera de rango.

---

## 13. Estado de implementación

| Elemento | Estado |
| :--- | :--- |
| Especificación formal | **Aprobada** (ADR-013; documento normativo) |
| Decodificador puro | **Implementado y probado** (`hardware/isa/decodificador.h`) |
| Ensamblador de referencia | **Implementado y probado** (`hardware/isa/ensamblador.h`) |
| Suite del decodificador | **60.618 comprobaciones, 0 fallos** en la última ejecución |
| CPU completa | **No implementada** (fuera del alcance de esta fase) |
| Cargador que valide y cargue imágenes | **Pendiente** |
