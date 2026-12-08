# Resumen de `hardware/cpu/` — Computador ByteCompress-8

> Documento de estudio que describe cada archivo de la carpeta `hardware/cpu/`,
> organizado por capas del computador (de lo más físico a lo más abstracto).
>
> Para cada archivo se indica:
> - **Propósito**
> - **Con qué otros módulos se conecta**
> - **Qué sección del computador es** (compuertas, ALU, registros, ISA, CPU, software, etc.)

---

## Mapa general de dependencias

```
full_adder.h ──► ripple_carry_adder8.h ──► alu8.h ──► cpu.h
        └──────► adder8.h ──────────────► alu8.h
register_bank.h ─────────────────────────► cpu.h
decoder.h ──► cpu.h
   └────────► assembler.h
```

---

## 1. Nivel compuerta (hardware digital básico)

### `full_adder.h`
- **Propósito:** Sumador completo de 1 bit. Implementa
  `sum = a ^ b ^ cin` y `cout = (a&b) | (cin&(a^b))`.
  Incluye el método estático `compute_logic()` reutilizable sin puertos SystemC.
- **Se conecta con:** Es usado por `ripple_carry_adder8.h` (instanciado 8 veces)
  y por `adder8.h` (llamando a `compute_logic`).
- **Sección del computador:** **Hardware digital / nivel compuerta**
  (la celda elemental de la ruta aritmética).

### `ripple_carry_adder8.h`
- **Propósito:** Sumador *estructural* de 8 bits. Instancia 8 `FullAdder`
  en cascada, con señales internas por bit (`a_bits`, `b_bits`, `carry[9]`),
  y expone `sum` + `cout`.
- **Se conecta con:** Usa `full_adder.h`; es instanciado dentro de `alu8.h`
  como el bloque `rca`.
- **Sección del computador:** **Hardware digital / datapath aritmético**
  (sumador real construido con compuertas).

---

## 2. Unidad Aritmético-Lógica (ALU)

### `adder8.h`
- **Propósito:** Sumador/**restador** funcional de 8 bits.
  Con `sub=0` hace `A + B + Cin`; con `sub=1` hace `A - B` (complemento a dos).
  Genera banderas **Z, N, V**, acarreo/préstamo **C** y expone la cadena de
  acarreos interna. Tiene versión SystemC (`compute`) y versión pura
  (`evaluate_logic`).
- **Se conecta con:** Usa `full_adder.h`; es reutilizado por `alu8.h`
  (vía `evaluate_logic` para la ruta aritmética y de banderas).
- **Sección del computador:** **ALU / ruta aritmética**
  (corazón de las operaciones ADD/SUB/CMP).

### `alu8.h`
- **Propósito:** ALU de 8 bits. Implementa **ADD, SUB, INC, DEC, AND, OR, XOR,
  NOT, CMP**, con convención de banderas Z, C (acarreo en suma / préstamo en
  resta) y N. Usa el `RippleCarryAdder8` como sumador estructural
  (`prepare_adder` + `compute`) y `Adder8::evaluate_logic` como modelo funcional.
- **Se conecta con:** Usa `ripple_carry_adder8.h` y `adder8.h`; es instanciada
  dentro de `cpu.h` (`Alu8 alu`).
- **Sección del computador:** **ALU**
  (unidad que ejecuta las operaciones de datos del CPU).

---

## 3. Estado arquitectónico del procesador

### `register_bank.h`
- **Propósito:** Banco de registros completo: **R0–R3** (8 bits),
  **AR0/AR1** (10 bits), **SP** (inicia en `0x200`, pila vacía),
  **PC** (inicia en `0x000`) y **banderas Z, C, N, V**.
  Lectura combinatoria de GPR/AR y escritura síncrona en flanco de reloj.
- **Se conecta con:** Es instanciado y cableado por `cpu.h`
  (`bind_registers()`); usa constantes de `hardware/comun/tipos.h`.
- **Sección del computador:** **Registros / estado del CPU**
  (memoria interna del procesador).

---

## 4. ISA (definición del lenguaje máquina)

### `decoder.h`
- **Propósito:** Decodificador **puro** de la ISA v2.1 de 1/2/3 bytes
  (ADR-013/014). Toma bytes + PC y devuelve un `DecodedInstruction`
  (op, rd, rs, ar, addr10, imm8, port8, alu, writeback, error).
  Valida longitud, canonicidad, rango y destinos de control.
  **No ejecuta ni es sintetizable.**
- **Se conecta con:** Es usado por `cpu.h` (`isa::decode`,
  `instruction_length`) y por `assembler.h`. Se apoya en tipos de
  `hardware/comun/tipos.h`.
- **Sección del computador:** **ISA / decodificación de instrucciones**
  (define el formato del lenguaje máquina).

### `assembler.h`
- **Propósito:** Ensamblador de referencia. Emite la imagen binaria coherente
  con el decoder, resuelve **etiquetas**, valida límites (`0x000–0x3FE`,
  centinela `0x3FF`) y que los saltos apunten al inicio real de una instrucción.
  **Solo produce bytes**, no carga ni ejecuta.
- **Se conecta con:** Depende de `decoder.h`; alimenta a herramientas
  (`tools/ejecutor_bc8.cpp`, `bc8_validate.cpp`), firmware y tests.
- **Sección del computador:** **Software / herramienta de ISA**
  (cadena de compilación, no hardware).

---

## 5. Unidad Central de Proceso (núcleo)

### `cpu.h`
- **Propósito:** Módulo `Cpu` completo. Es la **unidad de control + datapath**:
  - Máquina de estados (`CpuState`: IDLE, EXECUTE, MEMORY_*, PUSH, POP, CALL,
    RETURN, IO, HALTED).
  - Etapa de **fetch** en 3 fases (`FetchState`) con pipeline opcional
    (`pipeline_enabled`).
  - Decodificación vía `isa::decode`.
  - Ejecución sobre la ALU y el banco de registros.
  - Acceso a memoria de instrucciones/datos, E/S aislada, pila (SP),
    CALL/RET, IRQ y bus compartido (`bus_grant`, `bus_fault`).
  - Cuenta instrucciones retiradas y stalls.
- **Se conecta con:** Instancia y cablea `RegisterBank` + `Alu8`; usa
  `decoder.h`; se conecta externamente a memoria de instrucciones
  (`instruction_address/data`), memoria de datos (`data_address/write/read`),
  periféricos E/S (`io_*`) y al `sim_main`/tests.
- **Sección del computador:** **CPU**
  (el procesador propiamente dicho: control, fetch, decode, execute).

---

## Resumen por "sección del computador"

| Sección | Archivos |
|---|---|
| Compuertas / hardware digital | `full_adder.h`, `ripple_carry_adder8.h` |
| ALU y ruta aritmética | `adder8.h`, `alu8.h` |
| Registros / estado | `register_bank.h` |
| ISA (decode + assembler) | `decoder.h`, `assembler.h` |
| Núcleo CPU / control | `cpu.h` |

---

## Idea clave

`cpu.h` es el que **orquesta todo**; los demás son bloques que el CPU usa o que
definen el lenguaje que el CPU entiende.

- `decoder.h` y `assembler.h` son lógica de **ISA/software** (no sintetizable).
- `full_adder.h`, `ripple_carry_adder8.h`, `adder8.h`, `alu8.h` y
  `register_bank.h` sí son **hardware modelado en SystemC**.
