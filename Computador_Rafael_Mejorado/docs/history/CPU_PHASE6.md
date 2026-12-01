# CPU ByteCompress-8: organizacion multiciclo previa al pipeline

> **Alcance histórico**: este documento describe la CPU serial de la Fase 6.
> La implementación vigente añade Fetch/Decode y Execute segmentados en la
> Fase 7; consulta [`CPU_PHASE7_PIPELINE.md`](../CPU_PHASE7_PIPELINE.md) para
> las etapas y temporización actuales.

**Estado**: implementada y validada en WSL 2 Ubuntu.
**Modulo**: `hardware/cpu/cpu.h` (`bc8::Cpu`).
**Prueba de programas**: `tests/unit/test_cpu.cpp` (`CpuTest`).
**ISA**: `docs/ISA_PHASE5_VARIABLE.md` (ADR-013).

## Organizacion

Hay una sola CPU. `Cpu` contiene una instancia del `RegisterBank` y una de
`Alu8`; las memorias Harvard son modulos externos conectados por buses
separados. La interfaz tambien expone un bus de puertos aislados para `IN` y
`OUT`. No implementa ni instancia `ByteStreamIO`.

La unidad de control es una FSM multiciclo. El proceso secuencial avanza con
`clk.pos()` y el proceso combinacional conduce los buses y habilitadores. El
PC no se incrementa al buscar cada byte: se conserva en la direccion inicial
de la instruccion hasta que esta termina correctamente. Los resultados,
banderas, SP y PC se confirman en el flanco de reloj indicado por su estado.

## Flujo de ejecucion

1. `FETCH_FIRST` lee `b0` en el PC. Un PC fuera de `0x000–0x3FE` se rechaza
   antes de presentar esa direccion a la memoria.
2. Los bits `LL` determinan si siguen `FETCH_SECOND` y `FETCH_THIRD`. El
   control verifica que todos los bytes quepan antes del centinela `0x3FF`.
3. Al recibir el ultimo byte, `bc8::isa::decode` valida longitud, opcode,
   campos canonicos, destino y retorno.
4. `EXECUTE` selecciona operandos, operacion ALU y escritura de registros.
   Las instrucciones de memoria, pila y puertos pasan a estados dedicados.
5. Cada instruccion ordinaria escribe `PC + length` al confirmar. Saltos y
   retornos escriben el destino; `HALT` y los errores dejan el PC en la
   instruccion que los produjo.

La FSM cubre las familias completas de la ISA: aritmetica/logica, movimiento,
inmediatos, accesos directos e indirectos, saltos, pila, subrutinas, puertos,
`NOP` y `HALT`.

## Temporizacion

El conteo es en flancos activos, desde el primer fetch hasta el compromiso del
resultado. El primer byte consume un ciclo; cada byte adicional consume uno.

| Operacion | Ciclos de fetch | Ciclos posteriores | Total |
| :--- | ---: | ---: | ---: |
| Instruccion ordinaria de 1 byte (`INC`, `NOP`, etc.) | 1 | 1 de ejecucion | 2 |
| Instruccion ordinaria de 2 bytes (ALU, `LDI`, salto) | 2 | 1 de ejecucion | 3 |
| Instruccion ordinaria de 3 bytes | 3 | 1 de ejecucion | 4 |
| `LOAD` | longitud (2 o 3) | ejecucion, lectura y compromiso | longitud + 3 |
| `STORE` | longitud (2 o 3) | ejecucion y escritura | longitud + 2 |
| `PUSH` / `POP` | 1 | ejecucion + escritura / lectura y compromiso | 3 / 4 |
| `CALL` | 2 | validacion, escritura high, escritura low y compromiso | 6 |
| `RET` | 1 | lectura low, lectura high y compromiso | 5 |
| `IN` / `OUT` | 2 | ejecucion + lectura y compromiso / escritura | 5 / 4 |

`DataMemory` realiza escrituras en el flanco activo y presenta lecturas
combinacionales mientras `data_read_enable` esta activo. La CPU captura la
lectura antes de deshabilitarla y escribe el registro en un estado posterior.
Para `CALL`, se validan destino, retorno y espacio de pila antes de escribir
los dos bytes; `RET` valida los dos bytes leidos antes de modificar SP o PC.

## Pila y errores

- Reset: `SP=0x200` (pila vacia).
- `PUSH`: acepta SP previo en `0x181–0x200`; escribe en `SP-1`.
- `POP`: acepta SP en `0x180–0x1FF`; lee antes de avanzar.
- `CALL`: acepta SP previo en `0x182–0x200`; almacena retorno little-endian.
- `RET`: acepta SP en `0x180–0x1FE`; valida primero la direccion restaurada.
- Errores de codificacion detienen con `instruction_error`; fetch, destino o
  retorno fuera de rango con `instruction_address_error`; limites o datos de
  pila corruptos con `stack_error`. Los indicadores permanecen activos hasta
  reset.

La CPU valida rangos, pero no puede descubrir si un destino permitido cae en
medio de otra instruccion. La imagen debe generarse/validarse con
`Assembler::finalize()` o con un cargador futuro que conserve la misma
validacion de inicios.

## Interfaz de E/S

`IN` afirma `io_read_enable` durante un ciclo y captura `io_read_data` en el
siguiente flanco; el periférico debe presentar el dato combinacionalmente
durante ese ciclo. `OUT` afirma `io_write_enable`, puerto y dato hasta el
flanco de escritura. Esta es la interfaz de la CPU, no una implementacion de
`ByteStreamIO`.

## Verificacion

`CpuTest` ejecuta imagenes ensambladas a traves de la CPU, las dos memorias y
la ALU SystemC. Comprueba PC y resultados, las operaciones ALU, R0–R3,
AR0/AR1, LOAD/STORE directo e indirecto, las cuatro condiciones de salto,
JMP, CALL/RET, PUSH/POP, IN/OUT, HALT, instrucciones invalidas, fetch en el
limite y errores de pila. El demo `bytecompress8_sim` ejecuta un programa
pequeno y valida su resultado sin calcularlo en el host.
