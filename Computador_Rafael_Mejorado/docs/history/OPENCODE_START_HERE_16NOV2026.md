# Guía histórica de incorporación para OpenCode (16 de noviembre de 2026)

> **Documento histórico**: conserva las instrucciones de incorporación previas a
> las fases 9–10 y a la CLI segura. Sus estados, rutas y cantidades de pruebas
> ya no son vigentes. La guía actual está en
> [`OPENCODE_START_HERE.md`](../development/OPENCODE_START_HERE.md); el estado
> comprobado está en [`IMPLEMENTATION_STATUS.md`](../status/IMPLEMENTATION_STATUS.md).

Bienvenido, agente de OpenCode. El contenido siguiente se conserva únicamente
como registro de las decisiones e instrucciones vigentes en la fecha indicada.

---

## 1. Reglas Inviolables de la Arquitectura

1. **Una Sola CPU**: ByteCompress-8 es una máquina de propósito específico monoprocesador. **Bajo ninguna circunstancia crees un segundo núcleo o soporte multiprocesador.** La integración externa es un trabajo futuro ajeno a este repositorio.
2. **Arquitectura Harvard Estricta**:
   - Memoria de Instrucciones de 1 KiB (ROM/RAM) separada de la Memoria de Datos.
   - Memoria de Datos de 1 KiB (RAM) con mapa de 5 regiones fijas.
   - Espacios de memoria y buses completamente desacoplados.
3. **Anchos de Bus y Tipos**:
   - Datos: 8 bits (`bc8::data_t` / `sc_uint<8>`).
   - Direcciones: 10 bits (`bc8::addr_t` / `sc_uint<10>`), rango `0x000` a `0x3FF`.
4. **Conservación del Código Existente**:
   - No reconstruyas componentes ya terminados. Reutiliza las estructuras validadas.
   - No rompas las pruebas existentes (la suite vigente debe mantenerse en 13/13 pasando en WSL).

---

## 2. Dónde Está Cada Cosa

| Componente | Archivo de Cabecera | Archivo de Prueba | Estado |
| :--- | :--- | :--- | :---: |
| Tipos y Constantes | `hardware/common/types.h` | `tests/unit/test_sanity.cpp` | Validado |
| Sumador 1 bit | `hardware/cpu/full_adder.h` | `tests/unit/test_full_adder.cpp` | Validado |
| Sumador 8 bits Ripple | `hardware/cpu/ripple_carry_adder8.h` | `tests/unit/test_ripple_carry_adder8.cpp` | Validado |
| Sumador/Restador 8 bits | `hardware/cpu/adder8.h` | `tests/unit/test_adder8.cpp` | Validado |
| ALU 8 bits | `hardware/cpu/alu8.h` | `tests/unit/test_alu8.cpp` | Validado |
| Banco de Registros | `hardware/cpu/register_bank.h` | `tests/unit/test_register_bank.cpp` | Validado |
| Memoria de Instrucciones | `hardware/memory/instruction_memory.h` | `tests/unit/test_memories.cpp` | Validado |
| Memoria de Datos | `hardware/memory/data_memory.h` | `tests/unit/test_memories.cpp` | Validado |
| Decodificador ISA v2.0 | `hardware/cpu/decoder.h` | `tests/unit/test_decoder.cpp` | Validado |
| Ensamblador de referencia | `hardware/cpu/assembler.h` | `tests/unit/test_decoder.cpp` | Validado |
| Simulador Principal | `sim/sim_main.cpp` | Ejecutable `bytecompress8_sim` | Operativo |

Documentación de referencia en la raíz y en `docs/`:
- `HANDOFF_REPORT.md`: Informe técnico maestro exhaustivo (léelo si requieres detalles profundos de cualquier decisión o bug resuelto).
- `BUILD_AND_TEST_GUIDE.md`: Guía de compilación en Windows y WSL 2.
- `IMPLEMENTATION_STATUS.md`: Matriz de estado de todas las fases.
- `PROJECT_STRUCTURE.md`: Desglose del árbol de archivos.
- `docs/ARCHITECTURE.md`, `docs/ISA.md`, `docs/BC8_FORMAT.md`, `docs/DECISIONS.md`.

---

## 3. Verificación Inmediata del Baseline (Paso 0)

Antes de escribir una sola línea de código, verifica que la suite actual funciona al 100%:

En terminal PowerShell:
```powershell
.\run_tests.ps1
```
O directamente en WSL 2 Ubuntu:
```bash
cd "/mnt/c/Users/herna/c++ projects/Arquitectura/Computador Inicial/build-linux"
ctest --output-on-failure
```
**Resultado esperado:**
```
100% tests passed, 0 tests failed out of 9
```

---

## 4. Estado de la Fase 4 (Completada)

La Fase 4 está implementada y verificada:

- **Archivo**: `hardware/cpu/alu8.h`.
- **Módulo**: `bc8::Alu8` (`SC_MODULE`), puramente combinacional.
- **Entradas**: `operand_a` (8 bits), `operand_b` (8 bits), `alu_op` (4 bits).
- **Salidas**: `result` (8 bits), `flag_z`, `flag_c`, `flag_n`.
- **Operaciones**: `ADD`, `SUB`, `INC`, `DEC`, `AND`, `OR`, `XOR`, `NOT`, `CMP`.
- **Reutilización**: `Adder8::evaluate_logic` para ADD, SUB, INC, DEC y CMP.
- **Convención de Carry**: acarreo sin signo en ADD/INC; préstamo sin signo en SUB/DEC/CMP; `C=0` en operaciones lógicas.
- **Banderas**: `Z=1` si el resultado es `0x00`; `N` es el bit 7; `V` no se genera en esta fase.
- **Prueba**: `tests/unit/test_alu8.cpp` (`Alu8Test`), con 395,776 vectores contra un modelo independiente y 32 casos SystemC reales.
- **Documentación**: ADR-011 en `docs/DECISIONS.md` y convenciones en `docs/ISA.md` (sección 2.4).

> **Advertencia**: `ADC`, `SBC`, `SHL`, `SHR` y la bandera `V` no forman parte de ISA v2.0 ni están implementados en esta ALU. No los añadas sin una nueva decisión explícita.

---

## 4.1 Revisión de Consistencia Previa a la Fase 5 (histórica)

Informe: `docs/REVIEW_BEFORE_PHASE5.md`.

- **Veredicto**: **APTO**.
- **Hardware de las Fases 1–4**: sin defectos funcionales y sin regresiones (8/8 suites).
- **Correcciones aplicadas**: solo documentales en `docs/ISA.md`.
- **Decisiones de esa revisión**: ADR-005 aprobó originalmente 16 bits fijos; ADR-013 lo enmendó después y la ISA normativa es de 1/2/3 bytes. ADR-012 y `SP=0x200` siguen vigentes.
- **No bloqueantes**: `V`, `ADC`, `SBC`, `SHL`, `SHR`; fuera de la ISA v2.0.

> **Riesgo de integración detectado**: `ALU_ADD` es el código `0x0`, que coincide con el valor por defecto de una señal SystemC. Un `alu_op` no asignado ejecuta una **suma**, no un NOP. La unidad de control debe conducir siempre `alu_op` y usar `r_write_en`/`flags_write_en` para inhibir escrituras.

---

## 5. Estado de ISA v2.0 y CPU multiciclo

- **Fase 5**: completada. ISA variable formalizada, decodificador y ensamblador de referencia implementados; `DecoderTest` valida los casos y barridos de codificación.
- **Fase 6**: completada. `bc8::Cpu` integra `RegisterBank` y `Alu8`, ejecuta instrucciones de longitud variable y conserva memorias Harvard externas. `CpuTest` cubre programas controlados; `sim_main.cpp` ejecuta un demo.
- **Fase 7**: completada. Fetch/Decode se solapa con Execute mediante un registro interetapa; stalls e invalidación por control preservan el orden. `CpuPipelineTest` compara el estado final con el modo serial.
- El reset de SP está sincronizado con ADR-012 (`0x200`, pila vacía). La CPU reporta separadamente errores de instrucción, dirección y pila.
- **Todavía pendiente**: cargador independiente, `ByteStreamIO` y ejecución de compresión/descompresión.
- La conversión de subopcode ISA a `bc8::AluOp` se realiza con `bc8::isa::to_hardware_alu_op`; no asumir que sus códigos son iguales.
- La guía normativa de codificación es `docs/ISA.md`; el detalle de etapas, riesgos y temporización del pipeline, `docs/CPU_PHASE7_PIPELINE.md`.