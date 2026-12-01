# Informe histórico de transferencia tras la Fase 8

> **Documento histórico**: este informe se emitió el 16 de noviembre de 2026,
> tras la Fase 8 y antes del firmware `.bc8`, el runner de archivos y la CLI
> segura. Las afirmaciones de pendientes que aparecen en el cuerpo eran
> correctas para ese corte, pero no describen el programa actual. Consulta el
> [índice de documentación](../README.md), el
> [estado vigente](../status/IMPLEMENTATION_STATUS.md) y la
> [validación final](../guides/FINAL_VALIDATION.md).

> **Destinatario**: Agente de Inteligencia Artificial / Gestor de Desarrollo en **OpenCode**  
> **Fecha de Emisión**: 16 de Noviembre de 2026  
> **Proyecto**: ByteCompress-8 (Computador Virtual de Propósito Específico de 8 bits)  
> **Autor/Responsable Técnico Saliente**: Antigravity (Google DeepMind Agent)  
> **Propósito del Documento**: Transferencia técnica integral y exhaustiva del código fuente, arquitectura, componentes implementados, pruebas verificadas, entorno de compilación, problemas resueltos y guía de continuidad sin pérdida de información.

---

## ÍNDICE DE CONTENIDOS

1. [SECCIÓN 1. Resumen General del Proyecto](#sección-1-resumen-general-del-proyecto)
2. [SECCIÓN 2. Entorno de Desarrollo y Configuración del Sistema](#sección-2-entorno-de-desarrollo-y-configuración-del-sistema)
3. [SECCIÓN 3. Estructura Completa del Proyecto](#sección-3-estructura-completa-del-proyecto)
4. [SECCIÓN 4. Componentes Implementados (Fases 1, 2, 3 y 4)](#sección-4-componentes-implementados)
5. [SECCIÓN 5. Arquitectura e Implementación Real](#sección-5-arquitectura-e-implementación-real)
6. [SECCIÓN 6. Configuración de Memorias y Registros](#sección-6-configuración-de-memorias-y-registros)
7. [SECCIÓN 7. Pruebas y Validación](#sección-7-pruebas-y-validación)
8. [SECCIÓN 8. Historial de Correcciones y Problemas Técnicos](#sección-8-historial-de-correcciones-y-problemas-técnicos)
9. [SECCIÓN 9. Decisiones Arquitectónicas y Desviaciones](#sección-9-decisiones-arquitectónicas-y-desviaciones)
10. [SECCIÓN 10. Estado de las Fases del Proyecto](#sección-10-estado-de-las-fases-del-proyecto)
11. [SECCIÓN 11. Pendientes y Problemas Abiertos](#sección-11-pendientes-y-problemas-abiertos)
12. [SECCIÓN 12. Guía para Continuar en OpenCode](#sección-12-guía-para-continuar-en-opencode)
13. [SECCIÓN 13. Prompt de Continuidad para OpenCode](#sección-13-prompt-de-continuidad-para-opencode)

---

## SECCIÓN 1. RESUMEN GENERAL DEL PROYECTO

### 1.1 ¿Qué es ByteCompress-8?
**ByteCompress-8** es un computador virtual de propósito específico con arquitectura de 8 bits, modelado a nivel de ciclo de reloj y transferencia de registros (RTL/behavioral) mediante **SystemC** y C++ moderno.

### 1.2 Propósito Funcional
El computador no es de propósito general; está específicamente concebido para ejecutar algoritmos de compresión y descompresión de datos basados en una variante mejorada de **RLE (Run-Length Encoding)** y secuencias adaptativas, operando sobre un formato binario propietario denominado **`.bc8`**.

### 1.3 Principios Arquitectónicos Inmutables (Regla de Oro)
- **Monoprocesador Estricto**: Cuenta con **UNA SOLA CPU**. No existe ni debe implementarse un segundo núcleo, procesador auxiliar ni soporte multiprocesador. La futura integración con otro computador es una actividad externa y posterior que no debe anticiparse.
- **Ancho de Datos de 8 bits**: Datos, registros generales (GPR) y operaciones aritmético-lógicas operan sobre bytes ($0\text{x}00 - 0\text{xFF}$).
- **Organización Harvard Estricta**: Dos espacios de memoria completamente independientes:
  - Memoria de Instrucciones de 1 KiB (1024 bytes).
  - Memoria de Datos (RAM) de 1 KiB (1024 bytes).
- **Direccionamiento de 10 bits**: Ambas memorias se indexan mediante direcciones de 10 bits ($2^{10} = 1024$, rango `0x000` a `0x3FF`).
- **Filosofía RISC Load-Store**: La ALU opera exclusivamente sobre registros; el acceso a la RAM se limita a instrucciones explícitas de carga (`LOAD`) y almacenamiento (`STORE`).
- **Entrada/Salida Aislada**: Periférico dedicado `ByteStreamIO` accesible vía puertos e instrucciones dedicadas (`IN`, `OUT`), sin solapar la memoria RAM.

### 1.4 Estado Real Actual del Desarrollo
Se han completado y verificado de manera formal las cuatro primeras fases del plan de trabajo:
- **Fase 1 (Preparación y Auditoría)**: Entorno configurado, SystemC 3.0.2 instalado, compilación dual CMake (C++20/C++17), arnés de simulación mínima y suite CTest funcional.
- **Fase 2 (Fundamentos Digitales y Aritmética)**: Sumador de 1 bit (`FullAdder`), sumador estructural de 8 bits (`RippleCarryAdder8`) y unidad funcional aritmética `Adder8` (suma, resta y banderas Z, C, N, V verificadas en 262,144 vectores exhaustivos).
- **Fase 3 (Sistema de Almacenamiento)**: Banco de registros (`RegisterBank` con R0-R3 de 8 bits, AR0-AR1 de 10 bits, SP y PC de 10 bits, Flags Z, C, N, V) y dos memorias Harvard de 1 KiB (`InstructionMemory` con cargador y `DataMemory` con mapa segmentado en 5 regiones).
- **Fase 4 (ALU)**: Unidad aritmético-lógica `Alu8` (`hardware/cpu/alu8.h`) con ADD, SUB, INC, DEC, AND, OR, XOR, NOT y CMP; reutiliza `Adder8`, genera Z, C y N, y verifica 395,776 vectores más 32 casos SystemC.

Las Fases 6–8 añadieron `bc8::Cpu`, el pipeline Fetch/Decode–Execute y `ByteStreamIO`; la CPU ejecuta programas de ISA v2.0 al conectarse a las memorias Harvard y el periférico mediante E/S aislada. El cargador ejecutable independiente, el anfitrión de archivos y el algoritmo de compresión siguen pendientes. Consulta `IMPLEMENTATION_STATUS.md`, `docs/CPU_PHASE7_PIPELINE.md` y `docs/BYTESTREAMIO_PHASE8.md`; las descripciones anteriores de una CPU aún no implementada son históricas.

---

## SECCIÓN 2. ENTORNO DE DESARROLLO Y CONFIGURACIÓN DEL SISTEMA

### 2.1 Herramientas y Versiones Verificadas en el Host
- **Sistema Operativo Host**: Windows 11 (64-bit).
- **Compilador Nativo Windows**: MinGW-w64 GCC 16.1.0 (`C:\msys64\mingw64\bin\g++.exe`).
- **Entorno de Ejecución Dual**: WSL 2 con distribución Ubuntu (GCC 15.2.0).
- **Biblioteca SystemC**: Accellera SystemC versión **3.0.2**.
  - En Windows (MSYS2): `mingw-w64-x86_64-systemc 3.0.2-1` (`C:\msys64\mingw64\include`, `C:\msys64\mingw64\lib\libsystemc.a`). Compilada originalmente con estándar **C++20** (`__cplusplus = 202002L`).
  - En WSL Ubuntu: `libsystemc-dev 3.0.2-1` (`/usr/include`, `/usr/lib/x86_64-linux-gnu/libsystemc.so`). Compilada con estándar **C++17** (`__cplusplus = 201703L`).
- **Sistema de Construcción**: CMake versión **4.4.3** (Windows) y **4.2.3** (WSL).
- **Generadores de Compilación**: Ninja 1.13.2 / GNU Make 4.4.1.

### 2.2 Configuración CMake Dinámica
El archivo `CMakeLists.txt` raíz resuelve dinámicamente la compatibilidad de ABI de SystemC entre sistemas operativos:
```cmake
if (WIN32)
    set(CMAKE_CXX_STANDARD 20)
else()
    set(CMAKE_CXX_STANDARD 17)
endif()
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
```

### 2.3 Módulo de Localización Personalizado (`cmake/FindSystemC.cmake`)
Para evitar errores con archivos `.dll.a` faltantes en el paquete oficial de MSYS2, se desarrolló un módulo robusto que:
1. Localiza cabeceras (`systemc.h`) y biblioteca (`libsystemc.a` o `libsystemc.so`).
2. Crea el target importado `SystemC::systemc`.
3. Vincula `Threads::Threads` (requerido por las corrutinas de SystemC).
4. Aplica `-Wl,--allow-multiple-definition` en MinGW para mitigar la mezcla de objetos estáticos y stubs DLL dentro del archivo `libsystemc.a` de MSYS2.

### 2.4 Comandos de Compilación y Ejecución Verificados

#### En Windows Nativo (Compilación):
```powershell
cmake -B build -G "Ninja"
cmake --build build
```

#### En WSL 2 (Compilación y Ejecución de Pruebas CTest):
```bash
cmake -B build-linux
cmake --build build-linux
ctest --test-dir build-linux --output-on-failure
```

#### Mediante Scripts Automatizados:
- `.\run_tests.ps1` (o `.\run_tests.ps1 -Wsl`): Ejecuta toda la suite de pruebas automatizadas.
- `.\run_sim.ps1` (o `.\run_sim.ps1 -Wsl`): Ejecuta la simulación principal.

---

## SECCIÓN 3. ESTRUCTURA COMPLETA DEL PROYECTO

El árbol de archivos existente en disco es el siguiente (excluyendo carpetas de compilación `build/` y `build-linux/`):

```
c:\Users\herna\c++ projects\Arquitectura\Computador Inicial\
│
├── .gitignore                      # Exclusión de artefactos de compilación, temporales y trazas
├── CMakeLists.txt                  # Configuración CMake raíz (proyectos, C++ standard, SystemC, CTest)
├── README.md                       # Documentación rápida y guía de compilación del proyecto
├── run_sim.ps1                     # Script de lanzamiento de la simulación
├── run_tests.ps1                   # Script de ejecución de pruebas CTest
├── HANDOFF_REPORT.md               # [Este documento] Informe exhaustivo de transferencia
│
├── cmake/
│   └── FindSystemC.cmake           # Módulo CMake de búsqueda y enlace de SystemC
│
├── docs/
│   ├── ARCHITECTURE.md             # Especificación arquitectónica de referencia de ByteCompress-8
│   ├── ISA.md                      # Especificación del conjunto de instrucciones RISC Load-Store
│   ├── BC8_FORMAT.md               # Especificación del formato de compresión binario .bc8
│   └── DECISIONS.md                # Registro de Decisiones de Arquitectura (ADR-001 al ADR-011)
│
├── hardware/
│   ├── common/
│   │   └── types.h                 # Tipos fundamentales (data_t, addr_t), enums y DataMemoryMap
│   ├── cpu/
│   │   ├── full_adder.h            # Módulo SystemC: Sumador completo de 1 bit
│   │   ├── ripple_carry_adder8.h   # Módulo SystemC: Sumador estructural de 8 bits (8 x FullAdder)
│   │   ├── adder8.h                # Módulo SystemC: Unidad aritmética de 8 bits (suma/resta + banderas)
│   │   ├── alu8.h                  # Módulo SystemC: ALU de 8 bits (Fase 4)
│   │   └── register_bank.h         # Módulo SystemC: Banco de Registros (R0-R3, AR0-AR1, SP, PC, Flags)
│   ├── memory/
│   │   ├── instruction_memory.h    # Módulo SystemC: Memoria de Instrucciones de 1 KiB (Harvard)
│   │   └── data_memory.h           # Módulo SystemC: Memoria de Datos de 1 KiB con segmentación
│   └── peripherals/                # [Reservado para ByteStreamIO en fases posteriores]
│
├── sim/
│   ├── minimal_smoke_module.h      # Módulo SystemC arnés de verificación de infraestructura
│   └── sim_main.cpp                # Punto de entrada sc_main de la simulación
│
├── software/
│   ├── asm/                        # [Reservado para programas ensamblador .asm de la CPU]
│   └── roms/                       # [Reservado para imágenes binarias de memoria .bin/.hex]
│
├── tools/                          # [Reservado para herramientas auxiliares: ensamblador, visor .bc8]
│
└── tests/
    ├── CMakeLists.txt              # Configuración CTest con registro de las 10 suites de prueba
    ├── integration/
    │   └── test_systemc_env.cpp    # Integración del planificador SystemC y ciclos de reloj
    └── unit/
        ├── test_sanity.cpp         # Comprobación de tipos fundamentales, enums y truncados
        ├── test_full_adder.cpp     # Tabla de verdad y simulación de eventos del FullAdder
        ├── test_ripple_carry_adder8.cpp # Cascada de propagación de acarreo de 8 bits
        ├── test_adder8.cpp         # 262,144 vectores exhaustivos de suma, resta y banderas Z,C,N,V
        ├── test_alu8.cpp           # ALU: 395,776 vectores de 9 operaciones y banderas Z,C,N
        ├── test_register_bank.cpp  # Lectura/escritura de R0-R3, AR0, AR1, SP, PC, flags y truncamiento
        └── test_memories.cpp       # Memorias Harvard: extremos, límites, mapa de memoria, aislamiento y carga
```

---

## SECCIÓN 4. COMPONENTES IMPLEMENTADOS (FASES 1, 2, 3 Y 4)

### 4.1 Tipos Comunes y Constantes (`hardware/common/types.h`)
- **Responsabilidad**: Punto único de verdad para tipos de datos, anchos de bits y segmentación de memoria.
- **Definiciones clave**:
  - `data_t`: `sc_dt::sc_uint<8>` (ancho de datos estándar de 8 bits).
  - `byte_t` / `sbyte_t`: `uint8_t` / `int8_t`.
  - `addr_t`: `sc_dt::sc_uint<10>` (ancho de direcciones de 10 bits: $0\text{x}000$ a $0\text{x}3\text{FF}$).
  - `raw_addr_t`: `uint16_t`.
  - `reg_id_t`: `sc_dt::sc_uint<2>` (índice de 2 bits para registros R0–R3).
  - `RegisterIndex`: enum `{ REG_R0 = 0, REG_R1 = 1, REG_R2 = 2, REG_R3 = 3 }`.
  - `AddrRegisterIndex`: enum `{ REG_AR0 = 0, REG_AR1 = 1 }`.
  - `Flags`: struct `{ bool zero; bool carry; bool negative; bool overflow; }`.
  - `DataMemoryMap`: constantes de límites de los 5 segmentos de memoria RAM.

### 4.2 Sumador Completo de 1 bit (`hardware/cpu/full_adder.h`)
- **Nombre**: `bc8::FullAdder` (`sc_module`).
- **Puertos**:
  - Entradas: `sc_in<bool> a`, `sc_in<bool> b`, `sc_in<bool> cin`.
  - Salidas: `sc_out<bool> sum`, `sc_out<bool> cout`.
- **Ecuaciones booleanas**:
  $$\text{sum} = a \oplus b \oplus c_{in}$$
  $$c_{out} = (a \land b) \lor (c_{in} \land (a \oplus b))$$
- **Métodos**: `compute()` (SC_METHOD sensible a entradas) y método estático puro `compute_logic(...)`.

### 4.3 Sumador Estructural de 8 bits (`hardware/cpu/ripple_carry_adder8.h`)
- **Nombre**: `bc8::RippleCarryAdder8` (`sc_module`).
- **Estructura interna**: Instancia 8 objetos `FullAdder` (`fa[0]` a `fa[7]`), conectados mediante 8 señales de acarreo intermedias `sc_signal<bool> carry[9]`.
- **Puertos**:
  - Entradas: `sc_in<data_t> a`, `sc_in<data_t> b`, `sc_in<bool> cin`.
  - Salidas: `sc_out<data_t> sum`, `sc_out<bool> cout`.
- **Funcionamiento**: Un método `split_inputs` descompone los buses de 8 bits a señales de 1 bit; los 8 sumadores propagan el acarreo a lo largo de ciclos delta; `merge_outputs` consolida las salidas.

### 4.4 Unidad Funcional Aritmética de 8 bits (`hardware/cpu/adder8.h`)
- **Nombre**: `bc8::Adder8` (`sc_module`).
- **Objetivo**: Núcleo aritmético de alto rendimiento listo para integrarse en la ALU de ByteCompress-8.
- **Puertos**:
  - Entradas:
    - `sc_in<data_t> a`: Operando A (8 bits).
    - `sc_in<data_t> b`: Operando B (8 bits).
    - `sc_in<bool> cin`: Acarreo o préstamo entrante (1 bit).
    - `sc_in<bool> sub`: Control de operación (0 = Suma, 1 = Resta).
  - Salidas:
    - `sc_out<data_t> sum`: Resultado aritmético de 8 bits.
    - `sc_out<bool> cout`: Acarreo sin signo saliente ($C_7$) o préstamo de resta ($!C_7$).
    - `sc_out<bool> zero`: Bandera $Z$ ($1$ si $\text{sum} == 0$).
    - `sc_out<bool> negative`: Bandera $N$ (refleja el bit 7).
    - `sc_out<bool> overflow`: Bandera $V$ ($C_6 \oplus C_7$, desbordamiento en complemento a 2).
    - `sc_out<data_t> carries`: Observabilidad de los 8 acarreos generados etapa por etapa.
- **Lógica unificada de suma/resta**:
  - Inversión condicional del operando B: $B_{\text{eff}} = \text{sub} \ ? \ \sim B \ : \ B$.
  - Acarreo inicial efectivo: $C_{\text{in\_eff}} = \text{sub} \ ? \ !\text{cin} \ : \ \text{cin}$.
  - Para suma ($sub=0, cin=0$): $A + B + 0$.
  - Para suma con acarreo ($sub=0, cin=1$): $A + B + 1$.
  - Para resta normal ($sub=1, cin=0$): $A + \sim B + 1 = A - B$.
  - Para resta con préstamo previo ($sub=1, cin=1$): $A + \sim B + 0 = A - B - 1$.

### 4.5 Banco de Registros (`hardware/cpu/register_bank.h`)
- **Nombre**: `bc8::RegisterBank` (`sc_module`).
- **Registros internos**:
  - `gpr[4]`: 4 registros GPR de 8 bits (R0, R1, R2, R3).
  - `ar[2]`: 2 registros de dirección de 10 bits (AR0, AR1).
  - `sp`: Puntero de Pila de 10 bits (inicializado a $0\text{x}1\text{FF}$).
  - `pc`: Contador de Programa de 10 bits (inicializado a $0\text{x}000$).
  - `flags`: Banderas de estado estructuradas (`Flags`: Z, C, N, V).
- **Puertos**:
  - Control global: `clk` (pos edge), `reset` (activo alto).
  - GPR lectura dual: `r_read1_idx`, `r_read1_data`, `r_read2_idx`, `r_read2_data`.
  - GPR escritura síncrona: `r_write_idx`, `r_write_data`, `r_write_en`.
  - AR lectura/escritura: `ar_read_idx`, `ar_read_data`, `ar_write_idx`, `ar_write_data`, `ar_write_en`.
  - SP: `sp_out`, `sp_in`, `sp_write_en`, `sp_inc` (+1 para POP), `sp_dec` (-1 para PUSH).
  - PC: `pc_out`, `pc_in`, `pc_write_en`, `pc_inc` (+1 secuencial).
  - Banderas: `flag_z_out`, `flag_c_out`, `flag_n_out`, `flag_v_out`, entradas correspondientes y `flags_write_en`.
- **Desacoplamiento de procesos SystemC**:
  - `sync_update`: Síncrono a `clk.pos()`, maneja escrituras y salidas síncronas (`sp_out`, `pc_out`, flags). Emite `reg_updated_event`.
  - `comb_read`: Combinacional, maneja exclusivamente las lecturas indexadas (`r_read1_data`, `r_read2_data`, `ar_read_data`), sensible a los índices y a `reg_updated_event`.

### 4.6 Memoria de Instrucciones de 1 KiB (`hardware/memory/instruction_memory.h`)
- **Nombre**: `bc8::InstructionMemory` (`sc_module`).
- **Capacidad**: 1024 bytes ($0\text{x}000$ a $0\text{x}3\text{FF}$), direccionamiento por byte.
- **Puertos**:
  - `sc_in<addr_t> addr`: Dirección de 10 bits.
  - `sc_out<data_t> data_out`: Byte de instrucción leído de forma combinacional.
  - `sc_out<bool> error_out_of_range`: Activo si la dirección es $\ge 1024$.
- **Mecanismos de carga**: Métodos `load_program(vector<uint8_t>)`, `load_program(const uint8_t*, size_t)`, `write_byte` y `clear()`, que emiten `mem_update_event` para refrescar los puertos sin esperar cambios espurios de reloj.

### 4.7 Memoria de Datos de 1 KiB (`hardware/memory/data_memory.h`)
- **Nombre**: `bc8::DataMemory` (`sc_module`).
- **Capacidad**: 1024 bytes ($0\text{x}000$ a $0\text{x}3\text{FF}$), direccionable por byte.
- **Puertos**:
  - `sc_in<bool> clk`, `sc_in<bool> reset`.
  - `sc_in<addr_t> addr`: Dirección de 10 bits.
  - `sc_in<data_t> data_in`: Byte a escribir (8 bits).
  - `sc_in<bool> write_en`: Habilitador síncrono de escritura.
  - `sc_in<bool> read_en`: Habilitador de lectura.
  - `sc_out<data_t> data_out`: Byte leído (8 bits).
  - `sc_out<bool> error_out_of_range`: Activo si la dirección es $\ge 1024$.
- **Segmentación**: Integra `DataMemoryMap::get_region(addr)` para clasificar accesos en las 5 regiones del mapa de memoria.

### 4.8 ALU de 8 bits (`hardware/cpu/alu8.h`)
- **Nombre**: `bc8::Alu8` (`SC_MODULE`).
- **Entradas**:
  - `sc_in<data_t> operand_a`, `operand_b`: operandos de 8 bits.
  - `sc_in<alu_op_t> alu_op`: selector de 4 bits (`AluOp` definido en `types.h`).
- **Salidas**:
  - `sc_out<data_t> result`: resultado de 8 bits.
  - `sc_out<bool> flag_z`, `flag_c`, `flag_n`.
- **Operaciones**: ADD, SUB, INC, DEC, AND, OR, XOR, NOT y CMP (códigos `0x0` a `0x8`). Los códigos `0x9` a `0xF` producen un NOP determinista (`0x00`, Z=1, C=0, N=0).
- **Reutilización**: ADD, SUB, INC, DEC y CMP invocan `Adder8::evaluate_logic`, conservando la aritmética de complemento a dos ya validada.
- **Banderas**:
  - `Z`: 1 si el resultado es `0x00`.
  - `N`: bit 7 del resultado.
  - `C`: acarreo sin signo en ADD/INC; préstamo sin signo en SUB/DEC/CMP (`A < B`, o `A = 0` en DEC); 0 en AND/OR/XOR/NOT.
  - No se genera `V` en esta fase; el desbordamiento con signo no se expone.
- **CMP**: produce el mismo resultado que SUB; la CPU debe inhibir la escritura del registro destino.
- **SystemC**: un único `SC_METHOD(compute)` sensible a `operand_a`, `operand_b` y `alu_op`; todas las salidas se asignan en cada ejecución.
- **Verificación**: `tests/unit/test_alu8.cpp` (`Alu8Test`) con 395,776 vectores contra un modelo de referencia C++ independiente y 32 casos dirigidos a través de los puertos SystemC.
- **Limitación deliberada**: `ADC`, `SBC`, `SHL`, `SHR` y `V` no forman parte de la Fase 4 y quedan pendientes de decisión para la Fase 5.

---

## SECCIÓN 5. ARQUITECTURA E IMPLEMENTACIÓN REAL

### 5.1 Jerarquía Histórica de Módulos (antes de implementar la CPU)
Actualmente, los módulos están implementados y verificados como bloques independientes altamente cohesivos y desacoplados:
- **No existe aún un módulo `CPU` unificado**: La integración de la CPU es el objetivo central de la Fase 5.
- Los bloques construidos están listos para ser instanciados dentro del futuro `CpuCore`:
  - `RegisterBank` proporcionará los operandos a la ALU y las direcciones a las memorias.
  - `Alu8` implementa el núcleo aritmético-lógico y reutiliza `Adder8` para suma/resta; se conectará a `r_read1_data`/`r_read2_data` y a las banderas.
  - `InstructionMemory` recibirá `pc_out` del banco de registros.
  - `DataMemory` recibirá `ar_read_data` o `sp_out` del banco de registros.

### 5.2 Diagrama de Interconexión Previsto para la CPU

```
+---------------------------------------------------------------------------------------+
|                                    ByteCompress-8 CPU                                 |
|                                                                                       |
|  +--------------------+                   +--------------------+                      |
|  |    RegisterBank    |                   |        Alu8        |                      |
|  |                    |                   | (usa Adder8)       |                      |
|  |  R0-R3 (8b) -------+--- r_read1_data ->| operand_a (8b)     |                      |
|  |                    |--- r_read2_data ->| operand_b (8b)     |                      |
|  |                    |<-- r_write_data --| result (8b)        |                      |
|  |                    |                   | flag_z -> flags.Z  |                      |
|  |                    |                   | flag_c -> flags.C  |                      |
|  |                    |                   | flag_n -> flags.N  |                      |
|  |  AR0, AR1 (10b) ---+--+                +--------------------+                      |
|  |  SP (10b) ---------+--+                +--------------------+                      |
|  |  PC (10b) ---------+--+                                                            |
|  +--------------------+  |                                                            |
+--------------------------|------------------------------------------------------------+
                           |
       +-------------------+--------------------+
       |                                        |
       v [addr: 10b]                            v [addr: 10b]
+------------------------------+     +------------------------------+
|      InstructionMemory       |     |          DataMemory          |
|            (1 KiB)           |     |            (1 KiB)           |
|                              |     |                              |
|   data_out [8/16 bits] ----> |     |   data_in [8b] <--- GPR      |
|   (Hacia Unidad de Control)  |     |   data_out [8b] ---> GPR     |
+------------------------------+     +------------------------------+
```

---

## SECCIÓN 6. CONFIGURACIÓN DE MEMORIAS Y REGISTROS

### 6.1 Detalle Exhaustivo del Mapa de Memoria de Datos (RAM de 1 KiB)

| Rango Hex | Rango Decimal | Tamaño | Nombre de Región | Propósito Técnico |
| :---: | :---: | :---: | :--- | :--- |
| `0x000` – `0x080` | 0 – 128 | 129 bytes | **Buffer de Entrada** | Recepción de flujos de bytes crudos desde el periférico `ByteStreamIO`. |
| `0x081` – `0x101` | 129 – 257 | 129 bytes | **Buffer de Salida** | Almacenamiento temporal del payload comprimido `.bc8`. |
| `0x102` – `0x17F` | 258 – 383 | 126 bytes | **Metadatos y Variables** | Cabecera `.bc8`, contadores de frecuencias, longitud de bloques. |
| `0x180` – `0x1FF` | 384 – 511 | 128 bytes | **Pila de Ejecución** | Direcciones de retorno (`CALL`/`RET`) y salvaguarda de registros. |
| `0x200` – `0x3FF` | 512 – 1023 | 512 bytes | **Espacio Libre** | Búferes circulares, diccionarios de ventana y datos del usuario. |
| **Total** | | **1024 bytes** | | **100% de la capacidad de 1 KiB cubierta sin solapes ni huecos.** |

### 6.2 Comportamiento de la Pila (Stack)
- **Puntero de Pila (`SP`)**: Registro de 10 bits.
- **Estado vacío**: `SP=0x200` (centinela un byte por encima de `0x1FF`).
- **Estado lleno**: `SP=0x180` (128 bytes ocupados).
- **Región**: `0x180–0x1FF`.
- **Disciplina**: pila descendente llena; decremento antes de escribir en `PUSH`/`CALL` (`sp_dec`); lectura antes de incrementar en `POP`/`RET` (`sp_inc`).
- **`CALL`/`RET`**: retorno de 2 bytes little-endian (alto y luego bajo al empujar; bajo y luego alto al leer); `CALL` valida espacio, destino y retorno antes de escribir; `RET` valida el byte alto antes de modificar `SP`/`PC`.
- **Límites**: `PUSH` si `SP≥0x181`; `POP` si `SP≤0x1FF`; `CALL` si `SP≥0x182`; `RET` si `SP≤0x1FE`. Violación → `stack_error` + `HALT`.
- **Estado del código**: estado histórico al redactarse el informe; la sincronización a `0x200` se completó durante la Fase 6.

### 6.3 Diferenciación Estricta entre 8 y 10 Bits
El diseño prohíbe asumir intercambiabilidad entre registros de 8 y 10 bits:
- **GPRs (R0–R3)**: Truncamiento forzado a 8 bits mediante máscara `0x00FF` / tipo `sc_uint<8>`. Un valor como `0x155` se convierte en `0x55`.
- **ARs, SP, PC**: Truncamiento forzado a 10 bits mediante máscara `0x03FF` / tipo `sc_uint<10>`. Un valor como `0x7FF` se convierte en `0x3FF`. Un valor `0x400` se convierte en `0x000`.

---

## SECCIÓN 7. PRUEBAS Y VALIDACIÓN

### 7.1 Resumen de CTest actualizado (13/13 suites pasadas - 100%)

| Test # | Nombre del Test | Archivo Fuente | Qué Verifica | Estado |
| :---: | :--- | :--- | :--- | :---: |
| 1 | `SanityTest` | `tests/unit/test_sanity.cpp` | Tipos base `data_t` (8b), `addr_t` (10b), enums de registros y capacidades Harvard. | **PASÓ** |
| 2 | `SystemCEnvIntegrationTest` | `tests/integration/test_systemc_env.cpp` | Arranque del kernel SystemC, conteo síncrono de ciclos y parada con `sc_stop()`. | **PASÓ** |
| 3 | `FullAdderTest` | `tests/unit/test_full_adder.cpp` | Las 8 combinaciones de la tabla de verdad en lógica booleana pura y en simulación con eventos. | **PASÓ** |
| 4 | `RippleCarryAdder8Test` | `tests/unit/test_ripple_carry_adder8.cpp` | Sumador estructural de 8 bits, cascada de 8 celdas y propagación de acarreos por deltas. | **PASÓ** |
| 5 | `Adder8Test` | `tests/unit/test_adder8.cpp` | Casos límite, desbordamiento con signo ($V$), resta en complemento a dos y **262,144 vectores exhaustivos**. | **PASÓ** |
| 6 | `RegisterBankTest` | `tests/unit/test_register_bank.cpp` | R0-R3, AR0, AR1, SP (push/pop), PC (inc/jump), banderas y truncamiento estricto 8 vs 10 bits. | **PASÓ** |
| 7 | `MemoriesTest` | `tests/unit/test_memories.cpp` | Posiciones extremas ($0\text{x}000$ y $0\text{x}3\text{FF}$), fuera de rango ($\ge 1024$), mapa de 5 regiones, independencia Harvard y carga de programa. | **PASÓ** |
| 8 | `Alu8Test` | `tests/unit/test_alu8.cpp` | 9 operaciones de la ALU, convención C = préstamo, banderas Z/C/N y **395,776 vectores** contra un modelo de referencia independiente. | **PASÓ** |
| 9 | `DecoderTest` | `tests/unit/test_decoder.cpp` | ISA v2.0, longitudes, operandos, codificaciones inválidas, límites y ensamblador/decodificador. | **PASÓ** |
| 10 | `CpuTest` | `tests/unit/test_cpu.cpp` | Ejecución multiciclo de programas: ALU, memoria, saltos, pila, subrutinas, E/S, HALT y errores. | **PASÓ** |
| 11 | `CpuPipelineTest` | `tests/unit/test_cpu_pipeline.cpp` | Comparación de estado arquitectónico y ciclos entre pipeline y modo serial. | **PASÓ** |
| 12 | `ByteStreamIOTest` | `tests/unit/test_byte_stream_io.cpp` | FIFO RX/TX, polling, backpressure, EOF y errores. | **PASÓ** |
| 13 | `ByteStreamIOCpuIntegrationTest` | `tests/unit/test_byte_stream_cpu.cpp` | IN/OUT de CPU segmentada conectada al periférico. | **PASÓ** |

### 7.2 Comprobaciones Numéricas Clave Verificadas
- **$0 + 0 = 0$** con $Z=1, C=0, N=0, V=0$.
- **$255 + 255 = 254$** con $C=1, Z=0, N=1, V=0$.
- **$255 + 1 = 0$** con $C=1, Z=1, N=0, V=0$.
- **Desbordamiento positivo**: $(+127) + (+1) = -128$ ($0\text{x}80$) con $V=1, N=1, C=0$.
- **Desbordamiento negativo**: $(-128) + (-1) = +127$ ($0\text{x}7\text{F}$) con $V=1, N=0, C=1$.
- **Resta normal**: $10 - 4 = 6$ con $\text{Borrow}=0, Z=0$.
- **Resta con préstamo**: $4 - 10 = 250$ ($-6$ en C2) con $\text{Borrow}=1, N=1$.
- **Verificación exhaustiva matemática de `Adder8`**:
  - $131,072$ vectores de suma ($256 \times 256$ pares de operandos con $C_{in}=0$ y $C_{in}=1$).
  - $131,072$ vectores de resta ($256 \times 256$ pares de operandos con $\text{BorrowIn}=0$ y $\text{BorrowIn}=1$).
  - Coincidencia del 100% contra el modelo matemático formal en 0.09 segundos.
- **Verificación de `Alu8`**:
  - ADD, SUB, CMP, AND, OR y XOR: 65,536 vectores cada una.
  - INC, DEC y NOT: 256 vectores cada una.
  - Códigos reservados `0x9`-`0xF`: 1,792 vectores.
  - Total: **395,776 vectores** contra un modelo de referencia C++ independiente.
  - 32 casos dirigidos a través de los puertos SystemC reales.
  - Casos verificados: $255+1=0$ con $C=1,Z=1$; $4-10=250$ con $C=1,N=1$; $7-7=0$ con $Z=1$; `INC 0xFF = 0` con $C=1,Z=1$; `DEC 0x00 = 0xFF` con $C=1,N=1$; `CMP` igual/mayor/menor sin signo; operaciones lógicas con $C=0$.

---

## SECCIÓN 8. HISTORIAL DE CORRECCIONES Y PROBLEMAS TÉCNICOS

### 8.1 Problema 1: Bloqueo de Ejecución por Windows 11 Smart App Control (SAC)
- **Síntoma**: Al ejecutar cualquier `.exe` compilado localmente en Windows 11, PowerShell reportaba: `Una directiva de Control de aplicaciones bloqueó este archivo` (código `STATUS_IMAGE_BLOCKED_BY_POLICY` / `0xC0E90002`).
- **Causa**: Windows 11 tiene activo Smart App Control en modo forzado (`VerifiedAndReputablePolicyState = 1`). SAC intercepta en el kernel NT cualquier binario sin reputación en la nube de Microsoft y sin firma comercial de una CA reconocida.
- **Solución implementada**:
  1. Se verificó que MinGW-w64 (`g++ 16.1.0`) compila y genera los `.exe` al 100% de forma limpia y válida.
  2. Se configuró el entorno dual verificado en WSL 2 Ubuntu, donde los binarios ELF de Linux se ejecutan de manera inmediata y sin restricciones de SAC.
  3. Se crearon los scripts `run_tests.ps1` y `run_sim.ps1`, los cuales intentan la ejecución en Windows nativo y, ante la presencia de la política de bloqueo, recurren automáticamente a WSL 2 con el parámetro `-Wsl`.

### 8.2 Problema 2: Inclusión de Símbolos Estáticos y DLL en `libsystemc.a` de MSYS2
- **Síntoma**: Durante el enlace en Windows MinGW, `ld.exe` generaba cientos de errores del tipo: `multiple definition of sc_dt::sc_uint_base::concat_get_ctrl...`.
- **Causa**: El empaquetado de MSYS2 MinGW-w64 incluye dentro del mismo archivo `libsystemc.a` tanto los objetos estáticos (`.cpp.obj`) como los stubs de importación de la DLL (`libsystemc_3_0_2_dll_d*.o`).
- **Solución implementada**: Se configuró en `cmake/FindSystemC.cmake` la opción de enlace `-Wl,--allow-multiple-definition` para MinGW, permitiendo un enlace limpio.

### 8.3 Problema 3: Error de Múltiples Drivers (`E115`) en `RegisterBank` y `DataMemory`
- **Síntoma**: Error en tiempo de ejecución de SystemC: `Error: (E115) sc_signal<T> cannot have more than one driver`.
- **Causa**: En `RegisterBank`, el proceso síncrono `sync_update` llamaba directamente a `comb_read()`, causando que dos métodos distintos escribieran en la señal `r_read1_data`. En `DataMemory`, `write_process` llamaba a `read_process`.
- **Solución implementada**: Desacoplamiento estricto de procesos:
  - `sync_update` conduce únicamente las salidas síncronas (`sp_out`, `pc_out`, banderas).
  - `comb_read` conduce únicamente las salidas de lectura indexadas (`r_read*_data`, `ar_read_data`), sincronizándose con `sync_update` mediante el evento `reg_updated_event.notify(SC_ZERO_TIME)`.
  - En `DataMemory`, `write_process` notifica `mem_update_event.notify(SC_ZERO_TIME)`, y `read_process` se encarga en exclusiva de conducir `data_out` y `error_out_of_range`.

### 8.4 Problema 4: Refresco de Lecturas ante Carga Estática de Memorias
- **Síntoma**: En `test_memories.cpp`, tras cargar datos en memoria con `write_byte` o `load_program`, al leer la dirección `0x000` el puerto `data_out` mantenía el valor inicial `0x00` en lugar del byte recién cargado.
- **Causa**: La señal `addr` ya tenía el valor `0x000` por defecto. Al llamar a `write_byte(0x000, 0xC3)` y luego `addr.write(0x000)`, SystemC detecta que el valor no ha cambiado y no despierta a `read_process`.
- **Solución implementada**: Se añadió el evento interno `mem_update_event` en `InstructionMemory` y `DataMemory`. Cualquier operación de carga (`load_program`, `write_byte`, `clear`) notifica `mem_update_event`, forzando la evaluación inmediata de `read_process`.

---

## SECCIÓN 9. DECISIONES ARQUITECTÓNICAS Y DESVIACIONES

### 9.1 Decisiones Originales Conservadas
- Arquitectura de 8 bits estricta (datos y ALU de 8 bits).
- Una sola CPU (monoprocesador).
- Organización Harvard (1 KiB Instrucciones, 1 KiB Datos, buses separados).
- Direccionamiento de 10 bits ($0\text{x}000$ a $0\text{x}3\text{FF}$).
- Banco de 4 GPRs (R0–R3).
- Registros de dirección (AR0, AR1, SP, PC).
- ISA RISC Load-Store y E/S aislada.

### 9.2 Decisiones Modificadas o Precisadas
- **Registros de Dirección**: El documento inicial mencionaba en un apartado "registros de dirección de 10 bits" de forma general y luego en Fase 3 precisó la existencia de dos registros dedicados: **`AR0` y `AR1`**, además de `SP` y `PC`. La implementación incorporó exactamente `AR0` y `AR1`.
- **Banderas de la CPU**: En la especificación original se contemplaban Z, C, N y V. En Fase 3 el usuario indicó que "la CPU tendrá banderas Z, C y N". Para preservar la compatibilidad con el sumador de la Fase 2 y permitir detección de desbordamiento con signo, se mantuvo `Flags` con Z, C, N y V disponibles.

### 9.3 Decisiones Nuevas
- **ADR-007 / ADR-008**: Modelado dual de sumadores (`RippleCarryAdder8` estructural y `Adder8` funcional con suma y resta unificadas).
- **ADR-009 / ADR-010**: Manejo de eventos de ciclo delta `reg_updated_event` y `mem_update_event` para garantizar lectura inmediata en SystemC sin violar la regla de driver único.
- **Mapa de Datos Formal**: Segmentación exacta en 5 regiones contiguas sumando exactamente 1024 bytes.

---

## SECCIÓN 10. ESTADO DE LAS FASES DEL PROYECTO

> El informe original utilizaba otra asignación para las fases 5–7. Las filas siguientes reflejan el estado y la secuencia actuales de `IMPLEMENTATION_STATUS.md`.

| Fase | Nombre | Estado Real | Qué se ha Realizado | Qué Falta por Hacer | Dependencias |
| :---: | :--- | :---: | :--- | :--- | :--- |
| **Fase 1** | Preparación y Auditoría del Entorno | **TERMINADA** | Entorno auditado, SystemC 3.0.2 instalado, CMake configurado, smoke test y suite CTest inicial. | Ninguna tarea pendiente. | Ninguna |
| **Fase 2** | Fundamentos Digitales y Aritmética | **TERMINADA** | FullAdder (1b), RippleCarryAdder8 (8b), Adder8 con suma, resta y banderas Z,C,N,V (262,144 vectores OK). | Ninguna tarea pendiente. | Fase 1 |
| **Fase 3** | Memorias y Banco de Registros | **TERMINADA** | RegisterBank (R0-R3, AR0-AR1, SP, PC, Flags), InstructionMemory (1 KiB con loader), DataMemory (1 KiB con mapa de 5 regiones). | Ninguna tarea pendiente. | Fase 1, Fase 2 |
| **Fase 4** | Unidad Aritmético-Lógica (ALU) | **TERMINADA** | `Alu8` con ADD, SUB, INC, DEC, AND, OR, XOR, NOT y CMP; reutiliza `Adder8`; banderas Z, C, N con C = préstamo; 395,776 vectores y 32 casos SystemC verificados. | Ninguna tarea pendiente para el alcance de la fase. | Fase 2, Fase 3 |
| **Fase 5** | Definición formal de ISA y decodificador | **COMPLETADA** | ISA v2.0 variable, decodificador y ensamblador de referencia probados. | Cargador ejecutable independiente. | Fase 4 |
| **Fase 6** | CPU multiciclo y fetch-decode-execute | **COMPLETADA** | `bc8::Cpu`, CpuTest y demo SystemC ejecutable. | Ninguna para el alcance de esta fase. | Fase 5 |
| **Fase 7** | Pipeline CPU Fetch/Decode–Execute | **COMPLETADA** | Interlock, flush de control y comparación diferencial; `CpuPipelineTest`. | Ninguna dentro del alcance. | Fase 6 |
| **Fase 8** | ByteStreamIO e integración de E/S aislada | **COMPLETADA** | FIFO RX/TX, puertos, EOF/errores y prueba CPU-periférico. | Controlador de archivos anfitrión y aplicación `.bc8` (fases posteriores). | Fase 7 |
| **Fase 9** | Compresión/descompresión `.bc8` | **PENDIENTE** | Formato especificado en `docs/BC8_FORMAT.md`. | Software RLE y pruebas end-to-end. | Fases 5–8 |

---

## SECCIÓN 11. PENDIENTES Y PROBLEMAS ABIERTOS

### 11.1 Problemas Importantes (No Bloqueantes)
- **Windows 11 Smart App Control**: Si el usuario desea compilar y ejecutar directamente desde PowerShell nativo de Windows (sin WSL), deberá desactivar Smart App Control en la configuración de seguridad de Windows (`Configuración > Privacidad y seguridad > Seguridad de Windows > Control de aplicaciones y explorador > Configuración del Control inteligente de aplicaciones > Desactivado`). Actualmente, los scripts `run_tests.ps1` y `run_sim.ps1` resuelven esto ejecutando en WSL 2 con 100% de éxito.

### 11.2 Decisiones Arquitectónicas Cerradas
- **Formato de instrucciones**: ADR-013 aprueba longitud variable de 1/2/3 bytes y enmienda ADR-005. La especificación normativa está en `docs/ISA.md`; el formato fijo de 16 bits se conserva como histórico.
- **Pila y `CALL`/`RET` (ADR-012)**: **aprobado**. Pila descendente llena, `SP=0x200` vacía, retorno de 2 bytes little-endian, atomicidad y límites en la CU. Ver `docs/ISA.md` §6.
- **ADR-009 enmendado**: `SP` inicial pasa de `0x1FF` a `0x200`. La sincronización en código y su prueba se completaron durante la Fase 6.
- **Límite de memoria de instrucciones**: cada instrucción debe terminar en o antes de `0x3FE`; `0x3FF` es centinela; imagen máxima 1023 bytes. El cargador está pendiente.

---

## SECCIÓN 12. GUÍA PARA CONTINUAR EN OPENCODE

Esta guía está redactada específicamente para el **nuevo Agente de IA en OpenCode**:

> **Guía histórica, no usar como estado actual**: fue escrita para implementar la CPU con la ISA fija de 16 bits. ADR-013 y el trabajo de Fases 5–7 la supersedieron. Para el estado actual consultar `IMPLEMENTATION_STATUS.md`, `docs/ISA.md` y `docs/CPU_PHASE7_PIPELINE.md`.

### 1. Estado de Partida
Este informe conserva instrucciones históricas de inicio de la Fase 5. El estado vigente es Fases 5 y 6 completadas; la verificación actual está registrada en `IMPLEMENTATION_STATUS.md`.

### 2. Qué NO debes hacer
- **NO reconstruyas el proyecto desde cero.**
- **NO alteres la arquitectura monoprocesador de 8 bits con organización Harvard.**
- **NO modifiques los componentes que ya funcionan** (`full_adder.h`, `ripple_carry_adder8.h`, `adder8.h`, `alu8.h`, `register_bank.h`, `instruction_memory.h`, `data_memory.h`) a menos que encuentres un defecto técnico demostrable.
- **NO reimplementes la ALU**: `bc8::Alu8` ya está validada con 395,776 vectores.
- **NO añadas** `ADC`, `SBC`, `SHL`, `SHR` ni la bandera `V` sin una decisión explícita de la Fase 5.
- **NO inventes funcionalidades no solicitadas.**

### 3. Qué componentes debes reutilizar
- `bc8::Alu8` (`hardware/cpu/alu8.h`) como unidad aritmético-lógica completa de la Fase 4.
- `bc8::Adder8` (`hardware/cpu/adder8.h`) si necesitas aritmética de 8 bits fuera de la ALU.
- `bc8::data_t` (8 bits), `bc8::addr_t` (10 bits) y `bc8::alu_op_t` (4 bits) de `hardware/common/types.h`.
- `bc8::RegisterBank` (`hardware/cpu/register_bank.h`) para operandos, PC, SP, AR y flags.
- `InstructionMemory` y `DataMemory` para el espacio Harvard de 1 KiB.

### 4. Paso a paso para iniciar la Fase 5 (guía histórica; completada)
1. **Comprobar el entorno antes de modificar nada**:
   ```bash
   cd "/mnt/c/Users/herna/c++ projects/Arquitectura/Computador Inicial"
   cmake --build build-linux
   ctest --test-dir build-linux --output-on-failure
   ```
   (Deben pasar las 8 pruebas al 100%).
2. **Sincronizar `SP` y aplicar la ISA aprobada**: cambiar `STACK_INIT_SP` a `0x200` en `hardware/common/types.h`, el reset de `RegisterBank` y `tests/unit/test_register_bank.cpp:121`. Usar `docs/ISA.md` como fuente de verdad del formato, opcodes y pila.
3. **Diseñar la Unidad de Control**: decodificador, FSM multiciclo (Fetch, Decode, Execute, Memory, Writeback) y señales de control para `RegisterBank`, `Alu8` y las memorias.
4. **Integrar sin duplicar drivers**: conectar `pc_out` a `InstructionMemory`, `r_read1_data`/`r_read2_data` a `Alu8`, `result` a `r_write_data`, y `flag_z`/`flag_c`/`flag_n` a `flag_*_in` con `flags_write_en`.
5. **Bandera `V`**: la ISA v1 no la usa; ligar `flag_v_in` del `RegisterBank` a `0`. No añadir `ADC`, `SBC`, `SHL` o `SHR` sin una nueva decisión.
6. **Crear la prueba de integración de la CPU** (por ejemplo `tests/unit/test_cpu.cpp`) con programas pequeños y verificar instrucciones individuales antes de un programa completo.
7. **Verificar que no haya regresiones**: CTest debe pasar las 8 pruebas existentes más las nuevas.

---

## SECCIÓN 13. PROMPT DE CONTINUIDAD PARA OPENCODE (histórico)

El siguiente prompt está archivado como evidencia del estado previo a las Fases 5–6. No describe el estado actual ni debe usarse para iniciar trabajo. Consulta `IMPLEMENTATION_STATUS.md`.

```markdown
# INSTRUCCIÓN DE CONTINUIDAD PARA BYTECOMPRESS-8 (OPENCODE)

Actúa como ingeniero de arquitectura de computadores y desarrollador especializado en C++ y SystemC.
Estamos desarrollando ByteCompress-8, un computador virtual de 8 bits, monoprocesador (UNA SOLA CPU), con organización Harvard (1 KiB Memoria de Instrucciones y 1 KiB Memoria de Datos, direccionamiento de 10 bits), orientado a la compresión y descompresión de archivos en formato propio `.bc8`.

## 1. Regla Fundamental de Continuidad
NO reconstruyas el proyecto desde cero ni borres archivos existentes. El proyecto ya cuenta con las Fases 1, 2, 3 y 4 completamente desarrolladas, probadas y verificadas con 100% de éxito en 8 suites de pruebas automatizadas con CTest.
Tu tarea es continuar el desarrollo incremental a partir del estado real alcanzado.

## 2. Documentación que Debes Leer Antes de Modificar Código
Lee atentamente los siguientes documentos ubicados en el repositorio:
1. `HANDOFF_REPORT.md`: Informe técnico de transferencia con todos los detalles de implementación, problemas resueltos y decisiones.
2. `docs/ARCHITECTURE.md`: Especificación arquitectónica de referencia.
3. `docs/ISA.md`: ISA v1 **aprobada** — formato de 16 bits, mapa de opcodes, pila, `CALL`/`RET` y política de inválidos.
4. `docs/DECISIONS.md`: Registro de Decisiones de Arquitectura (ADR-001 a ADR-012, incluida la enmienda de ADR-009).

## 3. Estado de los Componentes Existentes
- `hardware/common/types.h`: Tipos fundamentales (`data_t` 8b, `addr_t` 10b, `alu_op_t` 4b), enums de registros, `AluOp` y segmentación de memoria RAM (`DataMemoryMap`).
- `hardware/cpu/full_adder.h`: Sumador completo de 1 bit.
- `hardware/cpu/ripple_carry_adder8.h`: Sumador estructural de 8 bits con cascada de 8 celdas `FullAdder`.
- `hardware/cpu/adder8.h`: Unidad aritmética de 8 bits con suma, resta en complemento a dos y banderas completas ($Z, C, N, V$), probada exhaustivamente en 262,144 vectores.
- `hardware/cpu/alu8.h`: ALU de 8 bits (`Alu8`) con ADD, SUB, INC, DEC, AND, OR, XOR, NOT y CMP; banderas Z, C, N; 395,776 vectores verificados.
- `hardware/cpu/register_bank.h`: Banco de registros (R0-R3 de 8 bits, AR0-AR1 de 10 bits, SP de 10 bits con push/pop, PC de 10 bits con inc/jump y Flags).
- `hardware/memory/instruction_memory.h`: Memoria de Instrucciones de 1 KiB con mecanismo de carga de programas (`load_program`).
- `hardware/memory/data_memory.h`: Memoria de Datos de 1 KiB con mapa de 5 regiones contiguas ($0x000$ a $0x3FF$).

## 4. Verificación Obligatoria de Inicio
Antes de realizar cualquier cambio, ejecuta las pruebas existentes mediante el script:
```powershell
.\run_tests.ps1 -Wsl
```
o mediante CMake en WSL:
```bash
cmake --build build-linux
ctest --test-dir build-linux --output-on-failure
```
Verifica que las 8 pruebas pasen con 100% de éxito.

## 5. Próxima Tarea: FASE 5 - UNIDAD DE CONTROL Y CPU (AUTORIZADA)
Tu primer objetivo técnico es integrar los bloques existentes en una CPU mononúcleo con decodificador y FSM. La fase está autorizada y el diseño está cerrado:
- **Primera acción obligatoria**: sincronizar `STACK_INIT_SP` a `0x200` en `types.h`, el reset de `RegisterBank` y `test_register_bank.cpp:121`; verificar las 8 suites.
- Usa `docs/ISA.md` como fuente de verdad del formato de 16 bits, opcodes, `PUSH`/`POP`, `CALL`/`RET` y errores.
- Integra `Alu8`, `RegisterBank`, `InstructionMemory` y `DataMemory` sin duplicar drivers.
- Implementa el ciclo Fetch (2 ciclos) / Decode / Execute / Memory / Writeback.
- Conecta `flag_z`, `flag_c` y `flag_n` de `Alu8` a `flag_*_in` del `RegisterBank` con `flags_write_en`; `flag_v_in = 0`.
- Implementa la comprobación `PC ≤ 0x3FC`, la canonicidad de opcodes y los límites de pila antes de cada acceso.
- NO añadas `V`, `ADC`, `SBC`, `SHL` o `SHR` sin una nueva decisión.
- NO implementes todavía el software de compresión ni el periférico `ByteStreamIO`.
```
