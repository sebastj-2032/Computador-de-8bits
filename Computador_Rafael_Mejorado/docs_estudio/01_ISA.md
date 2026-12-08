# ISA de ByteCompress-8: repertorio e implementación

> **Fuente normativa para el estudio:** el código actual en
> `hardware/isa/decodificador.h`, `hardware/isa/ensamblador.h` y `hardware/cpu/cpu.h`.
> Las especificaciones históricas en `docs/` se usan como contexto y se
> contrastan con esas fuentes.

## 1. Concepto y función

Una **ISA** (*Instruction Set Architecture*) define el contrato visible entre
el software y el procesador: instrucciones disponibles, codificación binaria,
operandos y efectos arquitectónicos. El ensamblador convierte operaciones
legibles en bytes de esa ISA; el decodificador convierte esos bytes en campos
que la CPU puede ejecutar.

En ByteCompress-8, los programas de firmware se generan como imágenes de bytes
con la ISA v2.1. `InstructionMemory` entrega los bytes a la etapa Fetch/Decode
de `Cpu`; el decodificador produce una `DecodedInstruction`, y la CPU usa sus
campos para seleccionar registros, ALU, memoria, E/S o control de flujo. La
ISA opera con datos de 8 bits y direcciones de 10 bits, pero sus instrucciones
ocupan 1, 2 o 3 bytes.

## 2. Ubicación en el proyecto

| Responsabilidad | Archivo y símbolos principales |
|---|---|
| Etiquetas internas de operación ya decodificada | [decoder.h: `Op`](../hardware/isa/decodificador.h#L42) |
| Subcódigos de ALU propios de la ISA | [decoder.h: `AluOp8`](../hardware/isa/decodificador.h#L80) |
| Campos que produce el decoder | [decoder.h: `DecodedInstruction`](../hardware/isa/decodificador.h#L129) |
| Longitud y decodificación de bytes | [decoder.h: `instruction_length()`](../hardware/isa/decodificador.h#L148), [decoder.h: `decode()`](../hardware/isa/decodificador.h#L236) |
| Conversión de subcódigo ALU a selector de hardware | [decoder.h: `to_hardware_alu_op()`](../hardware/isa/decodificador.h#L91) |
| Codificación de instrucciones y validación de etiquetas | [assembler.h: `Assembler`](../hardware/isa/ensamblador.h#L30), [métodos de emisión](../hardware/isa/ensamblador.h#L214), [`finalize()`](../hardware/isa/ensamblador.h#L56) |
| Fetch, almacenamiento interetapa y emisión a ejecución | [cpu.h: `PipelineEntry`](../hardware/cpu/cpu.h#L141), [`progress_fetch_stage()`](../hardware/cpu/cpu.h#L686), [`queue_fetch_entry()`](../hardware/cpu/cpu.h#L664), [`issue_fetch_entry()`](../hardware/cpu/cpu.h#L749) |
| Selección del comportamiento por operación | [cpu.h: `drive_execute()`](../hardware/cpu/cpu.h#L375), [`advance_execute_stage()`](../hardware/cpu/cpu.h#L786) |
| Ejemplo que ensambla y carga un programa | [sim_main.cpp: `sc_main()`](../sim/simulacion.cpp#L9) |
| Pruebas de campos, codificación y ensamblador | [prueba_decodificador.cpp](../tests/unit/prueba_decodificador.cpp) |

`Op` no contiene los valores binarios de los opcodes. Por ejemplo, `Op::INC`
es una etiqueta C++ para el resultado del decoder; el opcode binario `0x0` se
asigna en el `switch` de `decode()` para la clase de 1 byte. El mismo valor
numérico de opcode puede significar otra cosa en una clase de longitud
diferente.

## 3. Número de instrucciones

Contando **formas semánticas codificadas** —y no cada posible combinación de
registros, inmediatos o direcciones— hay **31 instrucciones**:

- 9 formas de 1 byte.
- 20 formas de 2 bytes.
- 2 formas de 3 bytes.

El número depende de cómo se cuentan las familias. En `enum class Op` hay 26
etiquetas válidas (excluyendo `INVALID`): `ALU` es una etiqueta común, pero sus
seis operaciones se distinguen con un subcódigo; `LDI10 AR0` y `LDI10 AR1`
son etiquetas y opcodes separados. Al expandir las seis operaciones ALU, el
total resulta **31**. `INC ARx` se cuenta como una forma con un selector AR de
1 bit, no como dos instrucciones diferentes.

| Clase | Cálculo de formas | Total |
|---|---:|---:|
| 1 byte | `INC`, `DEC`, `NOT`, `PUSH`, `POP`, `RET`, `NOP`, `HALT`, `INC ARx` | 9 |
| 2 bytes | 6 operaciones ALU + `MOV`, `LDI`, dos variantes `LDI10`, 6 de control, 2 indirectas, `IN`, `OUT` | 20 |
| 3 bytes | `LOAD` directo y `STORE` directo | 2 |
| **Total** |  | **31** |

**Decisión documentada:** ADR-013 establece longitudes 1/2/3 bytes y espacios
de opcode separados por longitud; ADR-014 asigna el opcode de 1 byte `0x8` a
`INC ARx`. Véanse [DECISIONS.md, ADR-013 y ADR-014](../docs/DECISIONS.md#L117).

**Deducción desde el código:** hay cuatro bits de opcode por cada una de tres
clases de longitud, por lo que caben hasta 16 opcodes principales en cada
clase. El decoder utiliza 9 opcodes de la clase de 1 byte, 15 de la clase de
2 bytes (el `0x0` ALU contiene seis subcódigos) y 2 de la clase de 3 bytes.
Esto explica el repertorio implementado, pero no significa que los 48 valores
posibles sean instrucciones ocupadas.

La ALU de hardware tiene además selectores `INC`, `DEC` y `NOT`, pero esas
operaciones se codifican en la ISA como instrucciones unarias de 1 byte. Los
subcódigos del opcode `ALU` son solo `ADD`, `SUB`, `AND`, `OR`, `XOR` y
`CMP`; no hay `ADC`, `SBC`, `SHL` o `SHR` en esta ISA.

## 4. Formato binario

Cada instrucción ocupa 8, 16 o 24 bits. No hay alineación obligatoria: el
primer byte de una instrucción puede estar en cualquier dirección ejecutable.

### 4.1 Prefijo y payload

```text
Primer byte b0:
 bit:   7  6 | 5  4  3  2 | 1  0
       +-----+------------+-----+
 campo | LL  |   OPCODE   | P1P0|
 bits  |  2  |      4     |  2  |
       +-----+------------+-----+

LL = 00: 1 byte; LL = 01: 2 bytes; LL = 10: 3 bytes; LL = 11: inválido

Instrucción de 1 byte:  [ b0 ]
Instrucción de 2 bytes: [ b0 ][ b1 ]       payload p[9:0]  = {b0[1:0], b1}
Instrucción de 3 bytes: [ b0 ][ b1 ][ b2 ] payload p[17:0] = {b0[1:0], b1, b2}
```

El payload se interpreta en orden **big-endian dentro de la instrucción**:
los dos bits de payload de `b0` son los más significativos. Esto no es un
endianness general para todos los datos del sistema; es la regla de
reconstrucción de campos de la instrucción.

`b0[5:2]` es un opcode de 4 bits, interpretado dentro de la clase `LL`.
`b0[1:0]` tiene doble uso:

- Con `LL=00`, codifica un selector de 2 bits para `R0–R3`, o el selector de
  AR en `INC ARx` (el bit alto debe ser cero).
- Con `LL=01` o `LL=10`, son los dos bits más altos del payload.

Los GPR `R0–R3` se seleccionan con dos bits. `AR0`/`AR1` se seleccionan con
un bit. Los campos `imm8`, `port8` y `addr10` son valores sin signo en sus
anchos; `addr10` de memoria de datos puede incluir `0x3FF`. Para fetch y
destinos de control, el último byte/destino ejecutable es `0x3FE`; `0x3FF` es
centinela.

### 4.2 Campos usados por familia

| Familia | Campos del payload |
|---|---|
| 1 byte | `R=b0[1:0]`. Se interpreta como `Rd`/`Rs`, o como selector `ARx`; las formas sin operando exigen `R=00`. |
| ALU, 2 bytes | `alu[9:7]`, `Rd[6:5]`, `Rs[4:3]`, `wb[2]`, `p[1:0]=00`. `wb=0` solo es canónico para `CMP`. |
| `MOV`, 2 bytes | `Rd=p[9:8]`, `Rs=p[7:6]`, `p[5:0]=0`. |
| `LDI`, 2 bytes | `Rd=p[9:8]`, `imm8=p[7:0]`. |
| `LDI10`, 2 bytes | El opcode escoge AR0 o AR1; `addr10=p[9:0]`. |
| Saltos y `CALL`, 2 bytes | `addr10=p[9:0]`. |
| `LOAD`/`STORE` indirectos, 2 bytes | GPR en `p[9:8]`, selector AR en `p[7]`, `p[6:0]=0`. |
| `IN`/`OUT`, 2 bytes | GPR en `p[9:8]`, `port8=p[7:0]`. |
| `LOAD`/`STORE` directos, 3 bytes | GPR en `p[17:16]`, `addr10=p[15:6]`, `p[5:0]=0`. |

El acceso directo requiere 18 bits: 2 de longitud + 4 de opcode + 2 de GPR +
10 de dirección = 18. No cabe en 16 bits, por eso esos dos accesos ocupan
tres bytes. Los modos indirectos usan solo el selector AR y caben en dos.

## 5. Repertorio y efectos por instrucción

En las tablas, “PC secuencial” significa `instruction_pc_ + decoded_.length`.
Las instrucciones no indicadas como modificadoras de banderas no alteran
`Z`, `C` ni `N`. La ruta de CPU expone y actualiza efectivamente esas tres
banderas; `V` no es una salida de la ALU para la ISA actual.

### 5.1 Instrucciones de 1 byte (`LL=00`)

El opcode indicado es `b0[5:2]`; `R` son los dos bits bajos de `b0`.

| Instrucción | Opcode | Categoría | Formato | Operandos | Función y efectos (registros, banderas, PC) | Decodificación → ejecución |
|---|---:|---|---|---|---|---|
| `INC Rd` | `0x0` | Aritmética unaria | 1 byte, `LL=00` | GPR `Rd=R` | `Rd←Rd+1` modular; actualiza `Z,C,N`; PC secuencial | [`decode()` L274](../hardware/isa/decodificador.h#L274) → [`drive_execute()` L394](../hardware/cpu/cpu.h#L394), ALU |
| `DEC Rd` | `0x1` | Aritmética unaria | 1 byte, `LL=00` | GPR `Rd=R` | `Rd←Rd−1` modular; actualiza `Z,C,N`; PC secuencial | [`decode()` L275](../hardware/isa/decodificador.h#L275) → [`drive_execute()` L395](../hardware/cpu/cpu.h#L395), ALU |
| `NOT Rd` | `0x2` | Lógica unaria | 1 byte, `LL=00` | GPR `Rd=R` | `Rd←~Rd` (8 bits); actualiza `Z,N`, y la ALU produce `C=0`; PC secuencial | [`decode()` L276](../hardware/isa/decodificador.h#L276) → [`drive_execute()` L396](../hardware/cpu/cpu.h#L396), ALU |
| `PUSH Rs` | `0x3` | Pila / almacenamiento | 1 byte, `LL=00` | GPR fuente `Rs=R`; SP | Escribe el byte en la pila y decrementa `SP`; PC secuencial si completa; banderas intactas | [`decode()` L277](../hardware/isa/decodificador.h#L277) → [`advance_execute_stage()` L806](../hardware/cpu/cpu.h#L806), [`drive_outputs()` L553](../hardware/cpu/cpu.h#L553) |
| `POP Rd` | `0x4` | Pila / carga | 1 byte, `LL=00` | GPR destino `Rd=R`; SP | `Rd←mem[SP]`, luego `SP←SP+1`; PC secuencial; banderas intactas | [`decode()` L278](../hardware/isa/decodificador.h#L278) → [`advance_execute_stage()` L818](../hardware/cpu/cpu.h#L818), [`drive_outputs()` L564](../hardware/cpu/cpu.h#L564) |
| `RET` | `0x5` | Control / pila | 1 byte, `LL=00` | `R=00`; SP y dos bytes de RAM | Recupera dirección de retorno, actualiza `SP` y redirige PC; banderas intactas | [`decode()` L279](../hardware/isa/decodificador.h#L279) → [`advance_execute_stage()` L850](../hardware/cpu/cpu.h#L850), [`drive_outputs()` L601](../hardware/cpu/cpu.h#L601) |
| `NOP` | `0x6` | Control | 1 byte, `LL=00` | `R=00` | No cambia GPR ni banderas; PC secuencial | [`decode()` L283](../hardware/isa/decodificador.h#L283) → [`drive_execute()` L454](../hardware/cpu/cpu.h#L454) |
| `HALT` | `0x7` | Control | 1 byte, `LL=00` | `R=00` | Pasa el estado de CPU a detenido. No solicita avance secuencial de PC; banderas intactas | [`decode()` L287](../hardware/isa/decodificador.h#L287) → [`advance_execute_stage()` L869](../hardware/cpu/cpu.h#L869) |
| `INC ARx` | `0x8` | Aritmética de dirección | 1 byte, `LL=00` | `R[0]` elige AR0/AR1; `R[1]` debe ser 0 | `ARx←(ARx+1) mod 1024`; no cambia banderas; PC secuencial | [`decode()` L291](../hardware/isa/decodificador.h#L291) → [`drive_execute()` L437](../hardware/cpu/cpu.h#L437) |

Para `RET`, `R≠00` es `NON_CANONICAL`; para `INC ARx`, `R[1]≠0` también
lo es. Los códigos de 1 byte `0x9–0xF` son reservados.

### 5.2 Instrucciones de 2 bytes (`LL=01`)

`ALU` tiene opcode principal `0x0`; su subopcode de tres bits distingue seis
operaciones. Los opcodes principales `0x1–0xE` identifican las demás formas.

| Instrucción | Opcode principal / subopcode | Categoría | Formato | Operandos | Función y efectos (registros, banderas, PC) | Decodificación → ejecución |
|---|---|---|---|---|---|---|
| `ADD Rd,Rs` | `0x0 / alu=0` | Aritmética | 2 bytes, `LL=01` | GPR `Rd`, GPR `Rs` | `Rd←Rd+Rs`; escribe `Rd`, actualiza `Z,C,N`; PC secuencial | [`decode()` L311](../hardware/isa/decodificador.h#L311) → [`drive_execute()` L380](../hardware/cpu/cpu.h#L380), [`Alu8::compute()`](../hardware/alu/alu.h#L176) |
| `SUB Rd,Rs` | `0x0 / alu=1` | Aritmética | 2 bytes, `LL=01` | GPR `Rd`, GPR `Rs` | `Rd←Rd−Rs`; escribe `Rd`, actualiza `Z,C,N`; PC secuencial | Mismo decode ALU → `drive_execute()` L380 y ALU |
| `AND Rd,Rs` | `0x0 / alu=2` | Lógica | 2 bytes, `LL=01` | GPR `Rd`, GPR `Rs` | `Rd←Rd & Rs`; escribe `Rd`, actualiza `Z,C,N`; PC secuencial | Mismo decode ALU → `drive_execute()` L380 y ALU |
| `OR Rd,Rs` | `0x0 / alu=3` | Lógica | 2 bytes, `LL=01` | GPR `Rd`, GPR `Rs` | `Rd←Rd \| Rs`; escribe `Rd`, actualiza `Z,C,N`; PC secuencial | Mismo decode ALU → `drive_execute()` L380 y ALU |
| `XOR Rd,Rs` | `0x0 / alu=4` | Lógica | 2 bytes, `LL=01` | GPR `Rd`, GPR `Rs` | `Rd←Rd ^ Rs`; escribe `Rd`, actualiza `Z,C,N`; PC secuencial | Mismo decode ALU → `drive_execute()` L380 y ALU |
| `CMP Rd,Rs` | `0x0 / alu=5` | Comparación | 2 bytes, `LL=01` | GPR `Rd`, GPR `Rs` | Calcula `Rd−Rs`, no escribe `Rd` (`wb=0`); actualiza `Z,C,N`; PC secuencial | Mismo decode ALU → `drive_execute()` L380; la escritura se inhibe con `decoded_.writeback` |
| `MOV Rd,Rs` | `0x1` | Transferencia entre registros | 2 bytes, `LL=01` | GPR destino y fuente | Copia `Rs` a `Rd`; banderas intactas; PC secuencial | [`decode()` L333](../hardware/isa/decodificador.h#L333) → [`drive_execute()` L414](../hardware/cpu/cpu.h#L414) |
| `LDI Rd,imm8` | `0x2` | Carga inmediata | 2 bytes, `LL=01` | GPR y byte inmediato | `Rd←imm8`; banderas intactas; PC secuencial | [`decode()` L342](../hardware/isa/decodificador.h#L342) → [`drive_execute()` L422](../hardware/cpu/cpu.h#L422) |
| `LDI10 AR0,addr10` | `0x3` | Carga inmediata de dirección | 2 bytes, `LL=01` | Dirección de 10 bits | `AR0←addr10`; banderas intactas; PC secuencial | [`decode()` L347](../hardware/isa/decodificador.h#L347) → [`drive_execute()` L429](../hardware/cpu/cpu.h#L429) |
| `LDI10 AR1,addr10` | `0x4` | Carga inmediata de dirección | 2 bytes, `LL=01` | Dirección de 10 bits | `AR1←addr10`; banderas intactas; PC secuencial | [`decode()` L352](../hardware/isa/decodificador.h#L352) → [`drive_execute()` L430](../hardware/cpu/cpu.h#L430) |
| `JMP addr10` | `0x5` | Control incondicional | 2 bytes, `LL=01` | Destino absoluto | Redirige PC a `addr10`; banderas intactas | [`decode()` L357](../hardware/isa/decodificador.h#L357) → [`branch_taken()` L365](../hardware/cpu/cpu.h#L365), `advance_execute_stage()` |
| `JZ addr10` | `0x6` | Control condicional | 2 bytes, `LL=01` | Destino; consulta `Z` | Si `Z=1`, redirige; si no, PC secuencial; banderas intactas | [`decode()` L358](../hardware/isa/decodificador.h#L358) → `branch_taken()` y `advance_execute_stage()` |
| `JNZ addr10` | `0x7` | Control condicional | 2 bytes, `LL=01` | Destino; consulta `Z` | Si `Z=0`, redirige; si no, PC secuencial; banderas intactas | [`decode()` L359](../hardware/isa/decodificador.h#L359) → `branch_taken()` y `advance_execute_stage()` |
| `JC addr10` | `0x8` | Control condicional | 2 bytes, `LL=01` | Destino; consulta `C` | Si `C=1`, redirige; si no, PC secuencial; banderas intactas | [`decode()` L360](../hardware/isa/decodificador.h#L360) → `branch_taken()` y `advance_execute_stage()` |
| `JNC addr10` | `0x9` | Control condicional | 2 bytes, `LL=01` | Destino; consulta `C` | Si `C=0`, redirige; si no, PC secuencial; banderas intactas | [`decode()` L361](../hardware/isa/decodificador.h#L361) → `branch_taken()` y `advance_execute_stage()` |
| `CALL addr10` | `0xA` | Subrutina / control | 2 bytes, `LL=01` | Destino y retorno `instruction_pc_+length` | Guarda retorno en dos bytes de pila, mueve `SP` dos posiciones y redirige PC; banderas intactas | [`decode()` L372](../hardware/isa/decodificador.h#L372) → [`advance_execute_stage()` L829](../hardware/cpu/cpu.h#L829), estados CALL en `drive_outputs()` |
| `LOAD Rd,[ARx]` | `0xB` | Carga indirecta | 2 bytes, `LL=01` | GPR destino, selector y dirección de ARx | `Rd←mem[ARx]`; banderas intactas; PC secuencial tras lectura/commit | [`decode()` L387](../hardware/isa/decodificador.h#L387) → estado `MEMORY_READ` y [`MEMORY_COMMIT`](../hardware/cpu/cpu.h#L519) |
| `STORE [ARx],Rs` | `0xC` | Almacenamiento indirecto | 2 bytes, `LL=01` | GPR fuente, selector y dirección de ARx | `mem[ARx]←Rs`; banderas intactas; PC secuencial tras escritura | [`decode()` L396](../hardware/isa/decodificador.h#L396) → `MEMORY_WRITE` en [`drive_outputs()`](../hardware/cpu/cpu.h#L536) |
| `IN Rd,port8` | `0xD` | Entrada de E/S aislada | 2 bytes, `LL=01` | Puerto y GPR destino | Lee del puerto, escribe byte en `Rd`; banderas intactas; PC secuencial tras commit | [`decode()` L405](../hardware/isa/decodificador.h#L405) → [`advance_execute_stage()` L861](../hardware/cpu/cpu.h#L861), `IO_READ`/`IO_READ_COMMIT` |
| `OUT port8,Rs` | `0xE` | Salida de E/S aislada | 2 bytes, `LL=01` | Puerto y GPR fuente | Escribe el byte de `Rs` al puerto; banderas intactas; PC secuencial | [`decode()` L410](../hardware/isa/decodificador.h#L410) → [`advance_execute_stage()` L865](../hardware/cpu/cpu.h#L865), `IO_WRITE` |

Para la familia de control, `decode()` verifica rango de destino, pero el
assembler valida además que el destino apunte a un inicio de instrucción.
La CPU no conserva un mapa de inicios y no puede detectar por sí sola un salto
a un byte interior que también forme una codificación válida.

### 5.3 Instrucciones de 3 bytes (`LL=10`)

| Instrucción | Opcode | Categoría | Formato | Operandos | Función y efectos (registros, banderas, PC) | Decodificación → ejecución |
|---|---:|---|---|---|---|---|
| `LOAD Rd,[addr10]` | `0x0` | Carga directa de memoria | 3 bytes, `LL=10` | GPR destino y dirección absoluta de datos | Lee un byte, escribe `Rd`; banderas intactas; PC secuencial tras commit | [`decode()` L428](../hardware/isa/decodificador.h#L428) → estados `MEMORY_READ`/`MEMORY_COMMIT` |
| `STORE [addr10],Rs` | `0x1` | Almacenamiento directo en memoria | 3 bytes, `LL=10` | Dirección absoluta de datos y GPR fuente | Escribe un byte en memoria; banderas intactas; PC secuencial tras escritura | [`decode()` L437](../hardware/isa/decodificador.h#L437) → estado `MEMORY_WRITE` |

Los bits `p[5:0]` deben ser cero. Los opcodes principales `0x2–0xF` de esta
clase son reservados.

### 5.4 Efectos de banderas y restricciones importantes

- `ADD`, `SUB`, `AND`, `OR`, `XOR`, `CMP`, `INC`, `DEC` y `NOT` actualizan
  `Z,C,N`. `CMP` no escribe el GPR destino; compara calculando una resta.
- `C` representa acarreo en suma y préstamo en resta según la convención de la
  ALU del proyecto. Las operaciones lógicas ponen `C=0`.
- Las demás instrucciones de la tabla no solicitan escritura de banderas.
- `CALL`, `RET`, `PUSH` y `POP` pueden terminar en `stack_error` si el valor de
  `SP` no cumple el rango verificado en la CPU.
- `INVALID_LENGTH`, `TRUNCATED`, `RESERVED_OPCODE` y `NON_CANONICAL` son
  errores de instrucción. `OUT_OF_RANGE` e `INVALID_TARGET` se traducen en
  error de dirección. El paquete rechazado no se ejecuta.

En la pila, `PUSH` escribe en `SP−1` y solo después compromete el nuevo `SP`;
`POP` lee en `SP`, escribe el GPR y compromete `SP+1`. En `CALL`, la CPU
calcula el retorno como `instruction_pc_ + decoded_.length`, escribe sus dos
bits altos en `SP−1`, sus ocho bits bajos en `SP−2`, y luego compromete
`SP−2` y el destino. `RET` hace lo inverso: lee primero el byte bajo de `SP`,
después el alto de `SP+1`, valida sus bits altos y el rango, y solo entonces
actualiza `SP+2` y PC. Véanse
[`CALL` en `advance_execute_stage()`](../hardware/cpu/cpu.h#L829),
[`CALL` en `drive_outputs()`](../hardware/cpu/cpu.h#L578),
[`RET` en `drive_outputs()`](../hardware/cpu/cpu.h#L596) y
[`RETURN_HIGH`](../hardware/cpu/cpu.h#L953).

## 6. Implementación de la codificación y decodificación

### 6.1 La longitud se obtiene del primer byte

En [`instruction_length()`](../hardware/isa/decodificador.h#L148) se examinan solo
los dos bits superiores:

```cpp
inline uint8_t instruction_length(uint8_t b0) {
    switch ((b0 >> 6) & 0x03u) {
        case 0x0: return 1;
        case 0x1: return 2;
        case 0x2: return 3;
        default:  return 0;
    }
}
```

`b0 >> 6` mueve `LL` a los bits bajos y la máscara `0x03` descarta los demás
campos. La longitud `0` representa el prefijo `11`, que no es instrucción.
Esta decisión permite a la CPU saber cuántos bytes solicitar antes de
interpretar el resto.

### 6.2 El decoder representa el resultado, no los bytes

[`DecodedInstruction`](../hardware/isa/decodificador.h#L129) almacena una operación
abstracta y sus operandos:

```cpp
struct DecodedInstruction {
    Op op = Op::INVALID;
    uint8_t length = 0;
    uint8_t rd = 0;
    uint8_t rs = 0;
    uint8_t ar = 0;
    uint16_t addr10 = 0;
    uint8_t imm8 = 0;
    uint8_t port8 = 0;
    AluOp8 alu = AluOp8::ADD;
    bool writeback = false;
    DecodeError error = DecodeError::NONE;

    bool ok() const { return error == DecodeError::NONE; }
};
```

Los campos no usados por una operación quedan en sus valores iniciales. Por
ejemplo, un `LDI` informa `op`, `rd` e `imm8`; una instrucción `JZ` informa
`op` y `addr10`. `ok()` es la condición que la CPU usa para decidir si el
paquete puede ejecutarse.

`decode(bytes, available, pc)` en
[`decoder.h`](../hardware/isa/decodificador.h#L236) valida, en orden, dirección de
inicio, presencia del primer byte, prefijo de longitud, límite de memoria,
disponibilidad de todos los bytes y canonicidad de los campos. Después extrae
opcode y payload. Para 2 bytes, la reconstrucción es:

```cpp
const uint16_t p =
    (uint16_t)(((uint16_t)(b0 & 0x03u) << 8) | bytes[1]);
```

Los dos bits bajos del primer byte se desplazan a `p[9:8]`; `bytes[1]`
ocupa `p[7:0]`. En la clase ALU, el mismo payload se separa así:

```cpp
const uint8_t alu_code = (uint8_t)((p >> 7) & 0x07u);
d.rd = (uint8_t)((p >> 5) & 0x03u);
d.rs = (uint8_t)((p >> 3) & 0x03u);
d.writeback = ((p >> 2) & 0x01u) != 0;
```

El desplazamiento coloca cada campo en los bits bajos y la máscara conserva
solo su anchura. Luego `decode()` rechaza subcódigos ALU mayores que 5, bits
reservados no nulos y un `writeback` incongruente con CMP.

Para las instrucciones de 1 byte, el decoder usa el opcode y extrae el
selector de registro de `b0`:

```cpp
const uint8_t opcode = (uint8_t)((b0 >> 2) & 0x0Fu);
const uint8_t r = (uint8_t)(b0 & 0x03u);
switch (opcode) {
    case 0x0: d.op = Op::INC;  d.rd = r; break;
    case 0x1: d.op = Op::DEC;  d.rd = r; break;
    case 0x2: d.op = Op::NOT;  d.rd = r; break;
    case 0x3: d.op = Op::PUSH; d.rs = r; break;
    case 0x4: d.op = Op::POP;  d.rd = r; break;
    case 0x5:
        if (r != 0) { d.error = DecodeError::NON_CANONICAL; return d; }
        d.op = Op::RET;
        break;
    case 0x6:
        if (r != 0) { d.error = DecodeError::NON_CANONICAL; return d; }
        d.op = Op::NOP;
        break;
    case 0x7:
        if (r != 0) { d.error = DecodeError::NON_CANONICAL; return d; }
        d.op = Op::HALT;
        break;
    case 0x8:
        if ((r & 0x02u) != 0) {
            d.error = DecodeError::NON_CANONICAL;
            return d;
        }
        d.op = Op::INC_AR;
        d.ar = (uint8_t)(r & 0x01u);
        break;
    default:
        d.error = DecodeError::RESERVED_OPCODE;
        return d;
}
```

El fragmento corresponde a `decode()` en
[decoder.h](../hardware/isa/decodificador.h#L268). La extracción permite que `INC`
y `DEC` marquen un destino (`rd`), mientras `PUSH` marca una fuente (`rs`);
la CPU no tiene que volver a interpretar los bits originales.

### 6.3 El ensamblador produce bytes conforme al mismo formato

El método [`Assembler::alu()`](../hardware/isa/ensamblador.h#L103) valida
registros y subopcode, empaqueta campos, y delega la escritura de los dos
bytes:

```cpp
const uint8_t wb = (code == 5) ? 0u : 1u;
const uint16_t p = (uint16_t)(((uint16_t)code << 7) |
                              ((uint16_t)rd << 5) |
                              ((uint16_t)rs << 3) |
                              ((uint16_t)wb << 2));
return emit_2(0x0, p);
```

`emit_2()` en [assembler.h](../hardware/isa/ensamblador.h#L227) forma el primer
byte con el prefijo `01`, el opcode y los dos bits altos del payload; el
segundo byte recibe los ocho bits bajos. `emit_1()` y `emit_3()` implementan
respectivamente los prefijos `00` y `10` ([líneas 214](../hardware/isa/ensamblador.h#L214)
y [236](../hardware/isa/ensamblador.h#L236)).

Este es el emisor real de una instrucción de 2 bytes:

```cpp
bool emit_2(uint8_t opcode, uint16_t payload10) {
    if (!ensure_space(2)) return false;
    mark_start(image_.size());
    image_.push_back((uint8_t)(0x40u | ((opcode & 0x0Fu) << 2) |
                               ((payload10 >> 8) & 0x03u)));
    image_.push_back((uint8_t)(payload10 & 0x00FFu));
    return true;
}
```

`0x40` establece el prefijo `01`; `opcode<<2` pone el opcode en los bits 5:2;
los dos bits altos del payload ocupan `b0[1:0]`, y el segundo `push_back`
emite los ocho bits restantes. `ensure_space()` evita que la instrucción
invada el centinela; `mark_start()` registra la dirección para validar
destinos al terminar de ensamblar. El original está en
[assembler.h: `emit_2()`](../hardware/isa/ensamblador.h#L227).

En salto/llamada, `emit_jump()` registra el sitio y valida el rango. Al
finalizar, `Assembler::finalize()` resuelve etiquetas y consulta `starts_` para
exigir que el destino sea inicio de instrucción. Esta verificación pertenece
al ensamblador; el decoder genérico solo puede comprobar el rango de dirección.

### 6.4 De los bytes a la ejecución en CPU

La etapa `progress_fetch_stage()` obtiene `b0`, llama a
`instruction_length()` y lee los bytes restantes en ciclos de fetch. Cuando
completa la instrucción, `queue_fetch_entry()` llama a `decode()` y guarda
bytes, PC, longitud e instrucción decodificada en `PipelineEntry`. Más tarde,
`issue_fetch_entry()` mueve esa estructura al contexto de ejecución y
comprueba `decoded_.ok()`. Las referencias exactas están en
[cpu.h: `progress_fetch_stage()`](../hardware/cpu/cpu.h#L686),
[`queue_fetch_entry()`](../hardware/cpu/cpu.h#L664) y
[`issue_fetch_entry()`](../hardware/cpu/cpu.h#L749).

La CPU diferencia errores de instrucción y de dirección antes de ejecutar:

```cpp
if (!decoded_.ok()) {
    const bool address_error =
        decoded_.error == isa::DecodeError::INVALID_TARGET ||
        decoded_.error == isa::DecodeError::OUT_OF_RANGE;
    stop_with_instruction_error(address_error);
    return false;
}
```

En [`issue_fetch_entry()`](../hardware/cpu/cpu.h#L749), solo
`INVALID_TARGET` y `OUT_OF_RANGE` se convierten en error de dirección; los
demás errores del decoder terminan como error de instrucción. La función
retorna sin pasar a `CpuState::EXECUTE`, por lo que la instrucción inválida
no llega a `drive_execute()`.

Con una instrucción válida, `drive_execute()` usa `switch(decoded_.op)` para
seleccionar el camino. Las instrucciones que requieren varios ciclos, como
memoria, pila y E/S, continúan en `advance_execute_stage()` y
`drive_outputs()`.

El caso ALU muestra qué campos consumen las señales de la CPU:

```cpp
case isa::Op::ALU:
    r_read1_idx_sig.write(decoded_.rd);
    r_read2_idx_sig.write(decoded_.rs);
    set_alu_operation(decoded_.alu);
    r_write_idx_sig.write(decoded_.rd);
    r_write_data_sig.write(alu_result_sig.read());
    r_write_enable_sig.write(decoded_.writeback);
    flag_z_in_sig.write(alu_flag_z_sig.read());
    flag_c_in_sig.write(alu_flag_c_sig.read());
    flag_n_in_sig.write(alu_flag_n_sig.read());
    flags_write_enable_sig.write(true);
    write_next_pc(sequential_pc);
    break;
```

El bloque pertenece a
[`Cpu::drive_execute()`](../hardware/cpu/cpu.h#L380). `decoded_.rd` y
`decoded_.rs` seleccionan los dos puertos de lectura del banco; `decoded_.alu`
se convierte en el selector de `Alu8`; el resultado vuelve al puerto de
escritura. `writeback` distingue CMP del resto. Las salidas de bandera se
preparan para escritura y `sequential_pc` es la dirección siguiente a la
instrucción, calculada a partir de su longitud.

## 7. PC, registros y ALU: relación con la ejecución

La CPU lee operandos del `RegisterBank` usando índices de registro decodificados.
Para operaciones ALU, `drive_execute()` pone `decoded_.rd` y `decoded_.rs` en
los selectores de lectura, transforma el subopcode de ISA a selector de
hardware y habilita escritura del destino salvo en `CMP`. La salida
combinacional de `Alu8` provee resultado y `Z,C,N`.

Los subopcodes de ISA y selectores de hardware tienen numeraciones distintas
para varias operaciones. `to_hardware_alu_op()` de
[decoder.h](../hardware/isa/decodificador.h#L91) realiza la traducción; la CPU la
solicita desde [`set_alu_operation()`](../hardware/cpu/cpu.h#L358). No se debe
conectar directamente el valor de `AluOp8` al puerto `alu_op`.

La actualización secuencial del PC está dividida entre CPU y banco:

```cpp
void write_next_pc(uint16_t value) {
    pc_write_data_sig.write((addr_t)(value & ADDR_MASK));
    pc_write_enable_sig.write(true);
}
```

`write_next_pc()` en [cpu.h](../hardware/cpu/cpu.h#L352) presenta el nuevo
valor y habilita la escritura. En el flanco, `RegisterBank::sync_update()`
prioriza esa escritura:

```cpp
if (pc_write_en.read() == true) {
    pc = (addr_t)(pc_in.read() & ADDR_MASK);
} else if (pc_inc.read() == true) {
    pc = (addr_t)((pc + 1) & ADDR_MASK);
}
```

Véase [register_bank.h](../hardware/registros/banco_registros.h#L125). En la ruta de
instrucciones de esta CPU, la CPU calcula `instruction_pc_ + decoded_.length`
para la continuación; en saltos escribe el destino. No se debe asumir que el
PC avanza siempre una sola posición.

## 8. Recorrido de ejemplo: `ADD R0,R1`

La demo real de [sim_main.cpp](../sim/simulacion.cpp#L81) ensambla:

```cpp
program.ldi(0, 0x28);
program.ldi(1, 0x14);
program.alu(bc8::isa::AluOp8::ADD, 0, 1);
program.halt();
```

1. `Assembler::ldi()` emite `48 28` y `49 14`. `Assembler::alu(ADD,0,1)`
   calcula `p=0x00C`: subopcode ADD=`000`, `Rd=00`, `Rs=01`, `wb=1`; `emit_2`
   emite `40 0C`. `HALT` emite `1C`. La imagen resultante es
   `48 28 49 14 40 0C 1C`.
2. `sim_main.cpp` llama `finalize()` y carga `program.image()` en
   `InstructionMemory::load_program()` ([sim_main.cpp, carga](../sim/simulacion.cpp#L87)).
3. En el fetch de `40 0C`, `LL=01` determina longitud 2 y opcode principal
   `0x0`. `decode()` reconstruye `p=0x00C` y produce
   `{op=ALU, alu=ADD, rd=0, rs=1, writeback=true, length=2}`.
4. `drive_execute()` selecciona R0/R1 como operandos y `ALU_ADD`. Si sus
   contenidos son `0x28` y `0x14`, la ALU produce `0x3C`; la CPU escribe R0,
   actualiza banderas y prepara PC=`instruction_pc_+2`.
5. El banco de registros compromete la escritura en su proceso síncrono. La
   CPU ejecuta después `HALT`; la demo comprueba R0=`0x3C`.

El flujo es:

```mermaid
sequenceDiagram
    participant A as Assembler
    participant M as InstructionMemory
    participant F as Fetch/Decode de Cpu
    participant D as decode()
    participant E as drive_execute()
    participant R as RegisterBank / Alu8
    A->>A: alu(ADD, R0, R1)
    A->>M: bytes 40 0C en la imagen
    M->>F: b0 y b1 por dirección
    F->>D: bytes, cantidad disponible y PC
    D-->>F: DecodedInstruction válida
    F->>E: emitir paquete a Execute
    E->>R: leer R0/R1, seleccionar ADD
    R-->>E: resultado 0x3C y Z/C/N
    E->>R: escribir R0 y PC secuencial
```

## 9. Pruebas y demostración

La prueba más directa de la ISA es
[tests/unit/prueba_decodificador.cpp](../tests/unit/prueba_decodificador.cpp): incluye pruebas
de longitud (`test_instruction_length`), vectores de 1/2/3 bytes, codificaciones
inválidas, round-trip ensamblador→decoder y errores del ensamblador. La
ejecución integrada está en [tests/unit/prueba_cpu.cpp](../tests/unit/prueba_cpu.cpp)
y el pipeline diferencial en
[tests/unit/prueba_cpu_pipeline.cpp](../tests/unit/prueba_cpu_pipeline.cpp).

Para repetir la demo, desde la raíz:

```powershell
.\run_sim.ps1
```

O configurar, compilar y probar con CMake/CTest:

```powershell
cmake -S . -B build
cmake --build build
ctest --test-dir build --output-on-failure
```

El script [run_tests.ps1](../run_tests.ps1) también ejecuta la suite y puede
usar WSL. Las instrucciones de CLI no son una prueba aislada de la ISA: el
runner ejecuta firmware completo en SystemC.

## 10. Decisiones y límites que conviene distinguir

**Decisiones registradas:** ADR-013 sustituyó el formato histórico de 16 bits
fijos por instrucciones variables de 1/2/3 bytes; ADR-014 agregó `INC ARx`.
Los accesos directos a datos ocupan 3 bytes, los indirectos 2, y los destinos
de control no tienen alineación fija.

**Consecuencias observables en el código:**

- `LL=11`, opcodes reservados, campos no canónicos y subopcodes ALU mayores
  que 5 se rechazan.
- El decoder valida el rango ejecutable, pero no puede saber qué bytes son
  inicios de instrucción; `Assembler::finalize()` sí conserva esa información
  y valida destinos ensamblados.
- No existe representación de un inmediato con signo en `DecodedInstruction`;
  `imm8` es un byte y las operaciones ALU son registro-registro.
- Las instrucciones de 2 y 3 bytes deben leerse completamente antes de
  emitirse al pipeline. La frontera de memoria y los truncamientos producen
  errores distintos según el punto de fallo.
- `docs/ISA_PHASE5_VARIABLE.md` contiene antecedentes extensos de la decisión,
  pero las explicaciones de este documento siguen los campos y ramas del
  decoder actual, no se basan en copiar esa especificación.

## 11. Síntesis para la defensa

Debo poder explicar que la ISA es el contrato que convierte un programa
ensamblado en operaciones ejecutables por la CPU; que el primer byte identifica
longitud y opcode; que el opcode se interpreta dentro de una de tres clases;
y que `decode()` entrega campos estructurados que la CPU usa para controlar
registros, ALU, PC, memoria y E/S. La cifra de 31 cuenta formas semánticas
codificadas, mientras que los 26 valores `Op` son etiquetas internas y no
opcodes binarios.

### Preguntas técnicas

**¿Por qué no hay un solo opcode global para toda la ISA?**  
Los 4 bits `b0[5:2]` se interpretan dentro de la clase indicada por `LL`.
Así existen espacios independientes de hasta 16 códigos para cada longitud;
lo implementa el `switch` de `decode()` separado por longitudes.

**¿Por qué `LOAD Rd,[addr10]` necesita tres bytes?**  
La instrucción requiere 18 bits en total (longitud, opcode, GPR y dirección).
La codificación de 2 bytes solo tiene 16 bits; el decoder usa `p[17:16]` para
el GPR y `p[15:6]` para la dirección en la clase de 3 bytes.

**¿`Op::INC` vale lo mismo que el opcode de `INC`?**  
No. `Op` es la representación interna de la operación decodificada. El opcode
binario de 1 byte `0x0` se asigna explícitamente en `decode()` y luego se
traduce a `Op::INC`.

**¿Cómo evita el ensamblador saltar a mitad de una instrucción?**  
Marca cada dirección de inicio al emitir una instrucción. `finalize()` recorre
los destinos registrados y rechaza los que no estén marcados en `starts_`.
La CPU y el decoder por sí solos no tienen ese mapa.

**¿Qué ocurre con `CMP`?**  
El decoder fija `writeback=false` para el subopcode CMP. `drive_execute()`
calcula la resta mediante la ALU y habilita la escritura de banderas, pero
`r_write_enable_sig` recibe `decoded_.writeback`, así que no sobrescribe `Rd`.

**¿La ISA implementa `ADC`, `SBC` o desplazamientos?**  
No. El enum `AluOp8` de la ISA termina en `CMP=5`, y `decode()` rechaza valores
mayores que 5. Que haya operaciones adicionales en otro selector de hardware
no las convierte en instrucciones codificadas de esta ISA.
