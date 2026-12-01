# REVISIÓN DE CONSISTENCIA Y VALIDACIÓN PREVIA A LA FASE 5

> **Documento histórico**: evalúa el hardware de las Fases 1–4 antes de la
> CPU, pipeline, firmware y CLI. Conserva sus hallazgos de aquella revisión;
> no es una auditoría del estado actual. La arquitectura vigente se resume en
> [`../ARCHITECTURE.md`](../ARCHITECTURE.md) y el estado actual en
> [`../status/IMPLEMENTATION_STATUS.md`](../status/IMPLEMENTATION_STATUS.md).

> **Nota de vigencia**: esta revisión valida las Fases 1–4 y recoge la decisión original de 16 bits fijos. ADR-013 posteriormente enmendó ADR-005 y adoptó la ISA variable de 1/2/3 bytes. Este documento sigue siendo evidencia de la revisión de hardware, pero no es la fuente normativa del formato vigente.

**Proyecto**: ByteCompress-8
**Fecha**: 16 de noviembre de 2026
**Alcance**: Fases 1–4 (entorno, aritmética básica, memorias/registros y ALU)
**Método**: inspección del código real, contraste con la documentación y ejecución de la suite completa

---

## 0. Veredicto

> ## **APTO**
>
> No se ha encontrado ningún defecto funcional en el hardware implementado. Las 8 suites pasan al 100% y la ALU está verificada exhaustivamente (395.776 vectores + 32 casos SystemC, 0 fallos).
>
> Las 3 correcciones documentales se aplicaron en esta revisión (sin tocar código) y las **2 decisiones arquitectónicas abiertas** —**ADR-005** (formato de instrucción) y la **convención de CALL/RET/PUSH/POP**— quedaron **resueltas y aprobadas** el 16-nov-2026. El proyecto está **APTO PARA INICIAR LA FASE 5**.
>
> **Actualización (16-nov-2026)**: el cierre está en `docs/ARCHITECTURE_DECISIONS_PHASE5.md`; ADR-005, ADR-009 (enmendado) y ADR-012 están oficializados en `docs/DECISIONS.md`, y la ISA definitiva en `docs/ISA.md`. Los hallazgos R-05, R-06 y R-10 quedan **cerrados**; R-07 y R-08 quedan **mitigados por política obligatoria de la CU**.

---

## 1. Estado general

La revisión ha sido **satisfactoria**. El código cumple lo que declara:

- La ALU implementa exactamente las 9 operaciones del alcance de la Fase 4.
- La reutilización de `Adder8` es real y verificable, no una duplicación encubierta.
- La convención `C = préstamo` en SUB/DEC/CMP es coherente con el `cout` de `Adder8` y con la ISA, y es compatible con una futura `SBC` multibyte.
- `Z` y `N` se calculan siempre a partir del resultado de 8 bits.
- Las operaciones lógicas y los códigos reservados son deterministas.
- No hay regresiones en las Fases 1–3.

El único desajuste relevante es **documental**: la ISA describía la pila en `0x3FF` y afirmaba que ADD/SUB actualizan `V`, algo que el hardware no hace. Ambas afirmaciones se han corregido. Además, la revisión ha destapado dos **restricciones de integración** que no son errores de las fases anteriores, pero que deben decidirse antes de escribir la unidad de control.

---

## 2. Verificaciones realizadas

### 2.1 Entorno y comandos

Verificación funcional en **WSL 2 Ubuntu** (C++17, SystemC 3.0.2):

```bash
cd "/mnt/c/Users/herna/c++ projects/Arquitectura/Computador Inicial"
cmake --build build-linux
ctest --test-dir build-linux --output-on-failure
./build-linux/tests/test_alu8 | tail -12
```

Compilación nativa en Windows (MSYS2 MinGW-w64, C++20):

```powershell
cmake --build build
```

Resultado: compilación sin advertencias ni errores. La **ejecución** de binarios en Windows nativo sigue condicionada por LIM-001 (Smart App Control), por lo que la validación funcional se realiza en WSL 2.

### 2.2 Archivos inspeccionados

| Archivo | Qué se verificó |
| :--- | :--- |
| `hardware/cpu/alu8.h` | Interfaz, `evaluate_logic`, `evaluate_arith`, `compute`, sensibilidad, asignación de salidas |
| `hardware/cpu/adder8.h` | Ecuación de `cin` efectivo, `cout` en suma/resta, `V = c6 ^ c7`, `evaluate_logic` |
| `hardware/cpu/full_adder.h` | Ecuaciones booleanas base |
| `hardware/common/types.h` | `data_t`, `alu_op_t`, `AluOp`, `Flags`, `DataMemoryMap` |
| `hardware/cpu/register_bank.h` | PC (`pc_inc` +1), SP (`sp_inc`/`sp_dec`), flags, `flags_write_en` |
| `hardware/memory/instruction_memory.h` | Memoria direccionable por byte, `data_out` de 8 bits |
| `tests/unit/test_alu8.cpp` | Modelo de referencia, vectores, casos SystemC |
| `docs/ISA.md`, `docs/DECISIONS.md`, `docs/ARCHITECTURE.md` | Convenciones, ADR-005/008/009/011, coherencia |
| `tests/CMakeLists.txt` | Registro de las 8 pruebas |

### 2.3 Resultados reales de la suite

```
1/8 SanityTest .......................   Passed
2/8 SystemCEnvIntegrationTest ........   Passed
3/8 FullAdderTest ....................   Passed
4/8 RippleCarryAdder8Test ............   Passed
5/8 Adder8Test .......................   Passed
6/8 RegisterBankTest .................   Passed
7/8 MemoriesTest .....................   Passed
8/8 Alu8Test .........................   Passed

100% tests passed, 0 tests failed out of 8
```

Salida específica de `Alu8Test`:

```
Vectores puros verificados : 395776
Casos SystemC verificados  : 32
Fallos                     : 0
Alu8: TODAS LAS PRUEBAS PASARON CON EXITO.
```

**Desglose comprobado**: 6 operaciones binarias × 65.536 = 393.216; 3 unarias × 256 = 768; códigos reservados `0x9`–`0xF` = 7 × 256 = 1.792. Total = **395.776**.

---

## 3. Verificación funcional de la ALU

### 3.1 Operaciones implementadas

| Código | Operación | ¿Implementada? | ¿Coincide con la documentación? |
| :---: | :--- | :---: | :---: |
| `0x0` | ADD | Sí | Sí |
| `0x1` | SUB | Sí | Sí |
| `0x2` | INC | Sí | Sí |
| `0x3` | DEC | Sí | Sí |
| `0x4` | AND | Sí | Sí |
| `0x5` | OR | Sí | Sí |
| `0x6` | XOR | Sí | Sí |
| `0x7` | NOT | Sí | Sí |
| `0x8` | CMP | Sí | Sí |
| `0x9`–`0xF` | Reservados | NOP determinista | Sí (ADR-011) |

La interfaz real coincide con lo documentado: `operand_a`, `operand_b`, `alu_op` (4 bits) como entradas; `result`, `flag_z`, `flag_c`, `flag_n` como salidas. **No existe puerto `cin` ni salida `flag_v`**, tal como declara ADR-011.

### 3.2 Evidencia concreta (casos verificados y recalculados a mano)

| Operación | Caso | Resultado | Z | C | N |
| :--- | :--- | :---: | :---: | :---: | :---: |
| ADD | `0xFF + 0x01` | `0x00` | 1 | 1 | 0 |
| ADD | `0x7F + 0x01` | `0x80` | 0 | 0 | 1 |
| ADD | `0x05 + 0x07` | `0x0C` | 0 | 0 | 0 |
| SUB | `0x0A - 0x04` | `0x06` | 0 | 0 | 0 |
| SUB | `0x07 - 0x07` | `0x00` | 1 | 0 | 0 |
| SUB | `0x04 - 0x0A` | `0xFA` | 0 | 1 | 1 |
| SUB | `0x00 - 0xFF` | `0x01` | 0 | 1 | 0 |
| INC | `0xFF + 1` | `0x00` | 1 | 1 | 0 |
| DEC | `0x00 - 1` | `0xFF` | 0 | 1 | 1 |
| AND | `0xF0 & 0x0F` | `0x00` | 1 | 0 | 0 |
| OR | `0xF0 \| 0x0F` | `0xFF` | 0 | 0 | 1 |
| XOR | `0xAA ^ 0x55` | `0xFF` | 0 | 0 | 1 |
| NOT | `~0x00` | `0xFF` | 0 | 0 | 1 |
| CMP | `0x80` vs `0x7F` | `0x01` | 0 | 0 | 0 |
| CMP | `0x7F` vs `0x80` | `0xFF` | 0 | 1 | 1 |

Todos los casos anteriores están cubiertos además por barrido exhaustivo contra un modelo independiente.

### 3.3 Reutilización de `Adder8`: verificada, no supuesta

`Alu8::evaluate_arith` invoca `Adder8::evaluate_logic(val_a, val_b, /*cin=*/false, is_sub, ...)`. Es decir:

- ADD usa `sub=false` → `A + B`.
- SUB, DEC y CMP usan `sub=true` → `A + ~B + 1` (con `cin=0`).
- INC usa `sub=false` con `B=1`.
- DEC usa `sub=true` con `B=1`.

La prueba **no es tautológica**: el modelo de referencia de `test_alu8.cpp` calcula con aritmética entera (`(int)a - (int)b`, `(unsigned)a + (unsigned)b`) y **no** utiliza `Adder8`. Por tanto, los 395.776 vectores validan conjuntamente la ALU y la corrección de la reutilización del sumador.

---

## 4. Banderas y convención de préstamo

### 4.1 Derivación de `C` en resta

En `Adder8`, para `sub=true` y `cin=0`:

```
c_in_eff = !cin = 1
resultado = A + ~B + 1        (complemento a dos)
c7        = acarreo saliente del bit 7
cout      = !c7               (rama de resta)
```

Por tanto:

- Si `A >= B`: la suma no desborda 8 bits → `c7=1` → `cout=0` → **no hay préstamo**.
- Si `A < B`: `c7=0` → `cout=1` → **hay préstamo**.

La ALU hereda directamente ese `cout` como `flag_c`, sin invertirlo ni reinterpretarlo. **No hay contradicción.**

Comprobación numérica: `0x04 - 0x0A` → `0x04 + 0xF5 + 1 = 0xFA`, `c7=0`, luego `C=1`; y efectivamente `4 < 10`.

### 4.2 ¿Es compatible esta convención con una futura `SBC`?

Sí. Con `cin = C`:

- `SUB` con `cin=0`: `A - B`.
- `SBC` con `cin=1` (préstamo previo): `c_in_eff = 0` → `A + ~B + 0 = A - B - 1`.

La convención `C = préstamo` es por tanto **multibyte-safe** y coherente con la ISA (`SBC Rd, Rs: Rd = Rd - Rs - Carry`). Lo mismo ocurre con `ADC` (`cin=1` → `A + B + 1`). Esto confirma que la decisión de ADR-011 no hipoteca la aritmética extendida; solo falta exponer el `cin` y la operación.

### 4.3 `Z` y `N`

- `Z = (resultado == 0x00)`, calculado en la ALU para las nueve operaciones. No se delega en el `zero` interno de `Adder8`, aunque coincidiría.
- `N = bit 7 del resultado`, calculado como `(r >> 7) & 1`. Correcto para las nueve operaciones, incluidas las lógicas.
- La prueba comprueba las tres banderas de forma conjunta en todos los vectores, lo que subsume la verificación individual. Además hay casos dirigidos por puerto para cada bandera.

### 4.4 Determinismo de operaciones lógicas y códigos reservados

- AND, OR, XOR y NOT asignan siempre `r` y `c=false`; `Z` y `N` se derivan al final. Determinista.
- Los códigos `0x9`–`0xF` caen en `default`: `r=0x00`, `c=false`, `Z=1`, `N=0`. Determinista.
- `compute()` es un único `SC_METHOD` que asigna **las cuatro salidas en cada ejecución**, sin latches y sin riesgo de E115.
- En SystemC las señales no inicializadas valen `0`, por lo que no hay propagación de `X` como en Verilog.

> **Matiz importante para la Fase 5**: el "NOP determinista" de los códigos reservados es un comportamiento **de la ALU**, no un NOP arquitectónico. Produce `Z=1`; si la unidad de control escribiera banderas con un opcode inválido, alteraría el estado. La CPU debe inhibir `flags_write_en` (y `r_write_en`) ante un opcode no válido. Ver R-08.

---

## 5. Coherencia con la ISA y la arquitectura

### 5.1 Lo que coincide

- Las 9 operaciones y sus códigos coinciden con `docs/ISA.md` §2.4 y §4.2, salvo las ausencias declaradas.
- `C` (carry/borrow), `Z` y `N` coinciden con §2.3.
- La arquitectura de 8 bits, Harvard, 1 KiB/1 KiB, 10 bits, R0–R3, AR0/AR1, SP y PC coincide con `docs/ARCHITECTURE.md`.
- `docs/DECISIONS.md` ADR-011 describe exactamente el módulo implementado.
- `docs/ARCHITECTURE.md` ya refleja la ALU de 9 operaciones y la nota sobre `V`.

### 5.2 Lo que no está implementado (y es esperado)

| Elemento documentado | Estado real | Fase natural |
| :--- | :--- | :---: |
| `ADC`, `SBC` | No implementados; la ALU no tiene `cin` | Decisión Fase 5 |
| `SHL`, `SHR` | No implementados; el selector 4 bits tiene espacio | Decisión Fase 5 |
| Bandera `V` | No expuesta; `Adder8` ya la calcula internamente | Decisión Fase 5 |
| `LDI`, `MOV`, `LOAD`, `STORE`, `SETAR` | No implementados | Fase 5 |
| `JMP`, `JZ`, `JNZ`, `JC`, `JNC`, `CALL`, `RET` | No implementados | Fase 5 |
| `IN`, `OUT`, `NOP`, `HALT` | No implementados | Fases 5–6 |

**No es una contradicción**: la CPU no forma parte del alcance de las Fases 1–4. Lo relevante es que **la ALU sí cubre las operaciones aritmético-lógicas que la CPU necesita para un primer núcleo funcional**.

### 5.3 ¿Bloquea la ausencia de V, ADC, SBC, SHL y SHR?

**No bloquea la Fase 5.**

- **V**: solo es necesaria para comparaciones y desbordamientos **con signo**. La compresión trabaja con bytes, longitudes y contadores **sin signo**. `CMP` cubre `<`, `=`, `>` sin signo con `C`/`Z`. Puede mantenerse como limitación documentada y añadirse después (coste de implementación bajo: `Adder8` ya calcula `c6 ^ c7`).
- **ADC/SBC**: solo son necesarias para aritmética **multibyte**. Un contador de 16 bits puede implementarse con `INC` + salto por `Z`/`C` (al pasar de `0xFF` a `0x00`, `Z=1` y `C=1`). No hay requisito inmediato de la Fase 5.
- **SHL/SHR**: no son necesarias para el ciclo de instrucción ni para las operaciones de la ALU de la fase. Si el algoritmo `.bc8` las requiere, se añaden después sin afectar a las operaciones existentes.

**Conclusión parcial**: pueden posponerse, siempre que la ISA definitiva no incluya instrucciones que las exijan en la primera versión de la CPU.

---

## 6. Problemas encontrados

| ID | Tipo | Gravedad | Descripción | Causa | Impacto | Estado |
| :---: | :--- | :---: | :--- | :--- | :--- | :---: |
| **R-01** | Documentación | Media | `ISA.md` fijaba `SP` en `0x3FF`; el hardware, ADR-009 y `DataMemoryMap` usaban entonces `0x1FF` (región `0x180`–`0x1FF`) | Redacción inicial previa a ADR-009 | Confusión en `PUSH`/`POP`/`CALL`/`RET` | **Corregido**; valor vigente `0x200` por D-8 |
| **R-02** | Documentación | Media | `ISA.md` §4.2 afirmaba que `ADD`/`SUB` actualizan `V`; `Alu8` no expone `V` | ISA de referencia anterior a la Fase 4 | Un integrador podría asumir `V` válida y cablearla mal | **Corregido** |
| **R-03** | Documentación | Baja | `ISA.md` §2.2 hablaba de `AR`/`DP` en singular; el hardware expone `AR0` y `AR1` | ISA anterior a la Fase 3 | Ambigüedad en `LOAD`/`STORE` indirectos | **Corregido** |
| **R-04** | Documentación / Integración | Media | `ISA.md` afirmaba que el PC "avanza en pasos de 1"; `RegisterBank` solo implementa `pc_inc` (+1) | Decisión de formato aún abierta (ADR-005) | Un formato fijo de 16 bits exige dos búsquedas o PC+2 | **Resuelto** (dos pulsos, ISA §3.4) |
| **R-05** | Integración | **Media (bloqueante F5)** | **ADR-005 sin resolver**: 16 bits fijo vs. híbrido. Con 16 bits fijo, `pc_inc` +1 obliga a una búsqueda de 2 ciclos por instrucción o a ampliar el PC | Decisión provisional desde Fase 1 | Define el decodificador, el avance del PC y el mapa de opcodes | **Resuelto** — ADR-005 aprobado |
| **R-06** | Arquitectura | **Media (bloqueante F5)** | **`CALL`/`RET`/`PUSH`/`POP`**: el PC es de 10 bits, pero la pila y la memoria de datos son de 8 bits. No hay convención de orden de bytes ni de pre/post-decremento de `SP` | La ISA describe `CALL` pero no su codificación en memoria | La pila debe guardar 2 bytes por retorno; profundidad efectiva 64, no 128 | **Resuelto** — ADR-012 aprobado |
| **R-07** | Integración | Baja-Media | `ALU_ADD = 0x0`: un `alu_op` no asignado vale `0` en SystemC y ejecuta una **suma**, no un NOP | El código 0 es una operación válida y también el valor por defecto de la señal | Un fallo de la unidad de control podría sumar silenciosamente sin activar banderas de error | **Mitigado por política** — la CU conduce siempre `alu_op` y califica escrituras |
| **R-08** | Semántica | Baja | El "NOP determinista" reservado produce `Z=1`; no es un NOP arquitectónico que preserve banderas | Convención de ADR-011 | Si la CU escribe banderas con opcode inválido, corrompe el estado | **Resuelto** — subops reservados inválidos (ISA §7) |
| **R-09** | Cobertura | Baja | El barrido puro de `INC`/`DEC`/`NOT` usa `B=0x00`; solo los 3 casos de puerto usan `B≠0` | Simplicidad del modelo unario | El contrato "ignora `operand_b`" está verificado, pero con menor densidad | **Propuesta de prueba** (no bloqueante) |
| **R-10** | Documentación | Baja | `ISA.md` §4.1 usa `[AR]` genérico sin indicar `AR0`/`AR1` por instrucción | ISA anterior a la Fase 3 | Ambigüedad de codificación en accesos indirectos | **Resuelto** — bit `ARx` explícito (ISA §3.3) |

**No se ha detectado ningún defecto de gravedad alta o crítica en el hardware.**

---

## 7. Correcciones necesarias (aplicadas)

Todas son **documentales**. No se ha modificado ningún componente funcional ni ninguna prueba.

| Archivo | Corrección |
| :--- | :--- |
| `docs/ISA.md` §2.2 | `SP` pasa de "`0x3FF`" a la convención real: región `0x180`–`0x1FF`. En el momento de esta corrección el valor inicial era `0x1FF` (ADR-009); **posteriormente D-8 lo fijó en `0x200`** como pila vacía. |
| `docs/ISA.md` §2.2 | `AR`/`DP` se sustituye por `AR0`/`AR1`, indicando que la codificación debe seleccionar uno. |
| `docs/ISA.md` §3.1 | Se aclara el avance del PC y se añade la restricción detectada: `RegisterBank` solo soporta `pc_inc` +1. |
| `docs/ISA.md` §4.2 | `ADD`/`SUB` dejan de afirmar que actualizan `V`; se remite a §2.4. |

**No se requiere ninguna corrección de código para cerrar la revisión.**

---

## 8. Decisiones resueltas

### 8.1 Cerradas el 16-nov-2026

1. **ADR-005 — Formato de instrucción (resuelto).**
   - **Decisión**: fijo de 16 bits, little-endian, clase de 4 bits en `W[15:12]` + payload de 12 bits.
   - **Búsqueda**: dos ciclos con `pc_inc` (+1); `PC = sitio + 2`.
   - **Mapa de opcodes**: 16 clases; ALU `0x0–0x8`; sistema `0x0/0x1`; `PUSH`/`POP` `00/01`.
   - **Límite**: última instrucción en `0x3FC`; `0x3FE–0x3FF` reservados; `PC > 0x3FC` → `instruction_address_error` + `HALT`.
   - **Referencia**: `docs/ARCHITECTURE_DECISIONS_PHASE5.md` §2–§3 y `docs/ISA.md`.

2. **Convención de pila (resuelto).**
   - **Anchura del retorno**: 2 bytes por dirección de 10 bits.
   - **Orden**: little-endian; `CALL` empuja alto y luego bajo; `RET` lee bajo y luego alto.
   - **`SP`**: descendente llena; `0x200` vacía; pre-decremento en `PUSH`/`CALL`, lectura antes de incremento en `POP`/`RET`.
   - **Límites**: `PUSH ≥ 0x181`, `POP ≤ 0x1FF`, `CALL ≥ 0x182`, `RET ≤ 0x1FE`; violación → `stack_error` + `HALT`.
   - **Atomicidad**: validar todo antes de escribir; sin efectos parciales.
   - **Profundidad**: 64 llamadas (128 bytes compartidos con `PUSH`).
   - **Referencia**: `docs/ARCHITECTURE_DECISIONS_PHASE5.md` §4–§5 y `docs/ISA.md` §6.

3. **Política de `V` (resuelto).**
   - **Decisión**: `V` no se implementa en la v1; `flag_v_in = 0`; no hay `Jcc` con signo. `ADC`, `SBC`, `SHL` y `SHR` quedan fuera de la ISA v1 y sus códigos son reservados-inválidos.

### 8.2 Pendiente de implementación (no de decisión)

| Tarea | Archivos | Fase |
| :--- | :--- | :---: |
| Sincronizar `SP` a `0x200` | `hardware/common/types.h`, `hardware/cpu/register_bank.h`, `tests/unit/test_register_bank.cpp` | Primera tarea de Fase 5 |
| Ensamblador/cargador con límite 1022 bytes y validaciones | Herramientas nuevas | Fase 5 |
| CU: fetch check, decodificador canónico, pila, errores | `hardware/cpu/` | Fase 5 |
| Pruebas de integración de CPU | `tests/unit/` | Fase 5 |

### 8.3 Pueden posponerse sin comprometer la arquitectura

| Decisión | Puede esperar porque… |
| :--- | :--- |
| Implementar `ADC`/`SBC` | No son necesarias para un primer núcleo ni para la compresión byte a byte; la convención de `C` ya es compatible. |
| Implementar `SHL`/`SHR` | No intervienen en el ciclo de instrucción ni en las operaciones actuales; hay subopcodes reservados. |
| Añadir `flag_v` a `Alu8` | `Adder8` ya calcula `c6 ^ c7`; es un cambio aditivo de bajo coste cuando se decida. |
| Mapa completo de opcodes de E/S (`IN`/`OUT`) | Corresponde a la Fase 6. |
| Formato `.bc8` y algoritmo de compresión | Fase 8. |
| Contadores de 16 bits para frecuencias | Se resuelve en software con `INC` + salto por `Z`/`C`, o con `ADC` si se incorpora después. |

---

## 9. Cobertura de pruebas y pruebas adicionales propuestas

La cobertura actual es **suficiente** para cerrar la Fase 4. No se han añadido pruebas para no alterar componentes ya validados.

Propuestas **opcionales** (no bloqueantes, a valorar en la Fase 5):

1. **Barrido unario con `B≠0`**: repetir `INC`/`DEC`/`NOT` con `B=0xFF` (768 vectores adicionales) para reforzar el contrato "ignora `operand_b`" en el modelo puro, no solo en los 3 casos de puerto.
2. **Reservados con barrido de `B`**: 7 × 256 × 256 si se desea demostrar independencia total de `B` (hoy se demuestra con `B` fijo y por construcción del `switch`).
3. **Prueba de integración ALU + `RegisterBank`**: corresponde a la Fase 5; verificará `flags_write_en`, la escritura del resultado y la inhibición en `CMP`.
4. **Prueba de cambio exclusivo de `alu_op`**: cambiar solo el selector manteniendo `A`/`B` y comprobar que la salida se actualiza (la sensibilidad ya lo garantiza, pero no está ejercitada a nivel de puerto).

---

## 10. Estado de las Fases 1–4 y regresiones

| Fase | Estado | Evidencia |
| :--- | :---: | :--- |
| Fase 1 — Entorno y estructura | **Funcional** | `SanityTest` y `SystemCEnvIntegrationTest` pasan |
| Fase 2 — Componentes digitales | **Funcional** | `FullAdderTest`, `RippleCarryAdder8Test`, `Adder8Test` pasan (262.144 vectores) |
| Fase 3 — Memorias y registros | **Funcional** | `RegisterBankTest` y `MemoriesTest` pasan |
| Fase 4 — ALU | **Funcional** | `Alu8Test` pasa (395.776 vectores + 32 casos) |

- **Regresiones**: ninguna. Las 8 suites pasan al 100% tras la revisión.
- **Compilación**: limpia en WSL 2 (C++17) y en Windows/MSYS2 (C++20), sin advertencias.
- **Ejecución en Windows nativo**: no verificable por LIM-001; se mantiene la validación en WSL 2.

---

## 11. Preparación para la Fase 5

**Preparación técnica del hardware: alta.** La ALU, el banco de registros y las memorias están listos para integrarse. No hay que reescribir nada.

**Preparación documental y de decisiones: completa.**

- [x] **ADR-005**: formato fijo de 16 bits, little-endian, clase + payload.
- [x] **Mapa de opcodes** y política de opcode inválido.
- [x] **Convención de pila**: 2 bytes por PC, orden little-endian, pre-decremento en `PUSH`/`CALL`, atomicidad y límites.
- [x] **Límite de memoria**: última instrucción en `0x3FC`; `0x3FE–0x3FF` reservados; sin envoltura del PC.
- [x] **Política de `V`**: reservada (`flag_v_in = 0`); `ADC`, `SBC`, `SHL`, `SHR` fuera de la v1.

**La Fase 5 está autorizada.** El orden de trabajo recomendado es: sincronizar `SP` a `0x200` → decodificador → FSM de búsqueda (2 bytes) → ruta de datos de la ALU → `LOAD`/`STORE` → saltos → `CALL`/`RET` → `PUSH`/`POP` → pruebas de integración con programas pequeños.

---

## 12. Conclusión

> ## **APTO**
>
> - **Hardware de las Fases 1–4**: correcto, sin defectos funcionales, sin regresiones, verificado exhaustivamente.
> - **Correcciones aplicadas**: 4 ajustes documentales en `docs/ISA.md`, sin tocar código.
> - **Decisiones bloqueantes**: **resueltas** el 16-nov-2026 (ADR-005, ADR-012 y enmienda ADR-009).
> - **No bloqueantes**: `V`, `ADC`, `SBC`, `SHL`, `SHR`; quedan fuera de la ISA v1 y documentados.
>
> El proyecto está **APTO PARA INICIAR LA FASE 5: UNIDAD DE CONTROL Y CPU**. La única tarea previa es sincronizar `STACK_INIT_SP` a `0x200` y su prueba.

---

## Anexo A. Trazabilidad de la revisión

- Código inspeccionado: `alu8.h` (160 líneas), `adder8.h` (135), `register_bank.h` (228), `full_adder.h`, `types.h`, `instruction_memory.h`.
- Pruebas ejecutadas: 8/8 suites, 0 fallos.
- Vectores verificados: 395.776 puros + 32 SystemC.
- Documentos corregidos: `docs/ISA.md` (4 puntos) y reescrito con la ISA v1 definitiva.
- Documentos de seguimiento actualizados: `IMPLEMENTATION_STATUS.md`, `OPENCODE_START_HERE.md`, `docs/DECISIONS.md`, `docs/ARCHITECTURE.md` y `docs/ARCHITECTURE_DECISIONS_PHASE5.md`.
- Fase 5: **autorizada** (16-nov-2026). No iniciada todavía; la primera tarea es sincronizar `STACK_INIT_SP` a `0x200`.
