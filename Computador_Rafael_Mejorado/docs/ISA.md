# Especificación del Conjunto de Instrucciones (ISA): ByteCompress-8

**Versión normativa**: ISA v2.1  
**Estado**: ISA v2.0 aprobada por ADR-013, con `INC ARx` aditiva aprobada por ADR-014 (17 de noviembre de 2026); ejecutada por `bc8::Cpu`  
**Decisión anterior**: ADR-005 de 16 bits fijos, supersedida por ADR-013  
**Especificación formal completa**: [ISA_PHASE5_VARIABLE.md](./ISA_PHASE5_VARIABLE.md)

Este archivo identifica la ISA usada por la CPU y las herramientas. La tabla de bits, semántica, casos límite, vectores dorados y política de errores se definen normativamente en la especificación completa enlazada arriba.

## Arquitectura y formato

- Datos y GPR de **8 bits**; direcciones de **10 bits**.
- Una CPU, memoria Harvard, 1 KiB de instrucciones y 1 KiB de datos.
- La instrucción mide **1, 2 o 3 bytes**. `b0[7:6]` codifica `00`, `01`, `10`; `11` es inválido. `b0[5:2]` selecciona un opcode dentro del espacio de su longitud.
- El payload es big-endian dentro de la instrucción: `p={b0[1:0],b1}` para 2 bytes y `p={b0[1:0],b1,b2}` para 3 bytes.
- No hay alineación de instrucciones. `PC` avanza por la longitud decodificada. Una instrucción debe terminar como máximo en `0x3FE`; `0x3FF` es centinela no ejecutable. El cargador debe rechazar destinos que no sean inicios de instrucción.
- Las direcciones de datos son bytes y cubren `0x000–0x3FF`. Las direcciones de control deben estar en `0x000–0x3FE`.

## Repertorio

| Longitud | Instrucciones |
| :---: | :--- |
| 1 byte | `INC`, `DEC`, `NOT`, `PUSH`, `POP`, `RET`, `NOP`, `HALT`, `INC ARx` |
| 2 bytes | `ADD`, `SUB`, `AND`, `OR`, `XOR`, `CMP`, `MOV`, `LDI`, `LDI10`, `JMP`, `JZ`, `JNZ`, `JC`, `JNC`, `CALL`, `LOAD`/`STORE` indirectos, `IN`, `OUT` |
| 3 bytes | `LOAD`/`STORE` directos con `addr10` |

`Rd`/`Rs` seleccionan `R0–R3` con 2 bits; `ARx` selecciona `AR0`/`AR1` con 1 bit. `LDI10` carga un AR de 10 bits y `INC ARx` lo incrementa módulo 1024 para recorrer buffers. No existe transferencia directa GPR↔AR. Los bits reservados deben ser cero; las codificaciones no canónicas y opcodes reservados se rechazan.

Los subopcodes ALU de la ISA se traducen explícitamente al selector `bc8::CodigoAlu` mediante `bc8::isa::a_codigo_alu` en [isa.h](../hardware/isa/isa.h); sus valores no son idénticos para `AND`, `OR`, `XOR` y `CMP`.

## Semántica de control y pila

- `JMP` y los `Jcc` toman una dirección absoluta de 10 bits. `JZ`, `JNZ`, `JC` y `JNC` observan `Z` y `C`.
- `CALL` es una instrucción de 2 bytes y apila `PC+2`. La pila descendente llena y sus límites siguen ADR-012: `SP=0x200` vacía, `SP=0x180` llena, `PUSH`/`CALL` pre-decrementan y `POP`/`RET` leen antes de incrementar.
- `CMP` actualiza `Z/C/N` sin escribir el GPR. Las instrucciones no aritméticas no alteran las banderas. `V`, `ADC`, `SBC`, `SHL` y `SHR` no forman parte de esta ISA.
- Instrucción inválida, fetch/destino fuera de rango o error de pila detienen la CPU con el error correspondiente, sin efectos arquitectónicos parciales.

## Implementación y límites de alcance

- Decodificador puro: [decoder.h](../hardware/isa/decodificador.h).
- CPU segmentada: [cpu.h](../hardware/cpu/cpu.h); organización, riesgos y temporización: [CPU_PHASE7_PIPELINE.md](./CPU_PHASE7_PIPELINE.md).
- Ensamblador de referencia con etiquetas y validación de destinos: [assembler.h](../hardware/isa/ensamblador.h).
- La extensión aditiva `INC ARx`, el opcode y su justificación se registran en ADR-014 de [DECISIONS.md](./DECISIONS.md).
- Pruebas: [prueba_decodificador.cpp](../tests/unit/prueba_decodificador.cpp) y [prueba_cpu.cpp](../tests/unit/prueba_cpu.cpp).
- La CPU ejecuta imágenes cargadas en `InstructionMemory`; `Assembler::finalize()` comprueba que los destinos de control sean inicios de instrucción. `IN`/`OUT` se integran con `ByteStreamIO`; el mapa de puertos y su contrato están en [BYTESTREAMIO_PHASE8.md](./BYTESTREAMIO_PHASE8.md). El runner `bc8` ensambla y carga sus firmware integrados y gestiona archivos; no existe un comando general para cargar imágenes arbitrarias del usuario.
- El formato de archivo `.bc8` es independiente de la codificación de instrucciones y conserva su propia especificación en [BC8_FORMAT.md](./BC8_FORMAT.md).
