# Especificación Arquitectónica: ByteCompress-8

## 1. Identidad y Propósito

**ByteCompress-8** es un computador virtual de propósito específico con arquitectura de 8 bits, modelado e implementado a nivel de ciclo y transferencia de registros mediante **SystemC** y C++. Su objetivo primordial es ejecutar algoritmos eficientes de compresión y descompresión de archivos utilizando un formato binario propietario denominado **`.bc8`**.

El sistema está concebido bajo una estricta filosofía mononúcleo:
- **Una sola CPU**: No contempla arquitecturas multinúcleo ni multiprocesador.
- **Enfoque modular**: Hardware, software y herramientas auxiliares desacoplados pero sincronizados.

---

## 2. Parámetros Fundamentales de la Arquitectura

| Parámetro | Valor de Referencia | Justificación Técnica |
| :--- | :--- | :--- |
| **Ancho de Datos** | 8 bits | Procesamiento natural byte a byte para flujos de compresión. |
| **Ancho de Direccionamiento** | 10 bits | Espacio suficiente para indexar exactamente 1 KiB ($2^{10} = 1024$ bytes). |
| **Organización de Memoria** | Harvard Estricta | Buses de datos e instrucciones físicamente desacoplados; previene cuellos de botella de Von Neumann. |
| **Memoria de Instrucciones** | 1 KiB (1024 bytes) | Espacio dedicado al almacenamiento de firmware y rutinas de compresión. |
| **Memoria de Datos** | 1 KiB (1024 bytes) | Búferes de entrada/salida, metadatos, tablas de compresión y pila. |
| **Banco de Registros GPR** | 4 registros (R0 - R3) | Registros de propósito general de 8 bits para cómputo directo. |
| **Registros de Dirección** | 10 bits (AR0, AR1) | Punteros especializados a memoria de datos de 1 KiB. |
| **Puntero de Pila (SP)** | 10 bits | Inicializado en `0x200` (pila vacía); crecimiento descendente sobre `0x180–0x1FF`. |
| **Contador de Programa (PC)**| 10 bits | Puntero de byte; puede iniciar una instrucción entre `0x000` y `0x3FE`, según su longitud. |
| **Formato de Instrucción** | 1, 2 o 3 bytes | `b0[7:6]` codifica la longitud; `0x3FF` es centinela no ejecutable. |
| **Banderas de Estado** | Z, C, N (y V) | Registro de condición de la CPU para bifurcaciones y control. |
| **ALU** | 8 bits | Operaciones aritméticas, lógicas y de comparación; banderas Z, C, N. |
| **Filosofía ISA** | RISC Load-Store | Cómputo aritmético confinado a registros; acceso a memoria restringido a instrucciones explícitas. |
| **Entrada / Salida** | E/S Aislada (Isolated I/O) | Espacio de puertos desacoplado del mapa de memoria de datos principal. |
| **Periférico Principal** | `ByteStreamIO` | Interfaz de transmisión y recepción de secuencias de bytes hacia/desde almacenamiento externo. |

---

## 3. Diagrama de Bloques Arquitectónico

```mermaid
flowchart TB
    subgraph CPU ["Unidad Central de Procesamiento (ByteCompress-8 CPU)"]
        direction TB
        subgraph RegBank ["Banco de Registros"]
            direction LR
            subgraph GPR ["Propósito General (8 bits)"]
                R0["R0"]
                R1["R1"]
                R2["R2"]
                R3["R3"]
            end
            subgraph AddrRegs ["Direccionamiento (10 bits)"]
                AR0["AR0"]
                AR1["AR1"]
                SP["SP (0x200)"]
                PC["PC (0x000)"]
            end
        end

        ALU["ALU (8 bits)<br/>ADD, SUB, INC, DEC<br/>AND, OR, XOR, NOT, CMP"]
        FLAGS["Banderas [Z, C, N]<br/>(V reservada)"]
        CU["Unidad de Control & Decodificador"]
    end

    subgraph MemorySystem ["Sistema de Memoria Harvard (1 KiB c/u)"]
        IMEM["Memoria de Instrucciones (1 KiB)<br/>1024 x 8 bits (0x000 - 0x3FF)<br/>Instrucciones de 1/2/3 bytes"]
        DMEM["Memoria de Datos (RAM 1 KiB)<br/>1024 x 8 bits (0x000 - 0x3FF)<br/>Accedida por AR0, AR1, SP o dir inmediata"]
    end

    subgraph IOSystem ["Subsistema de E/S Aislada"]
        PORT_CTRL["Controlador de Puertos I/O"]
        BSIO["Periférico ByteStreamIO<br/>(Flujo de entrada/salida para .bc8)"]
    end

    PC -->|Bus Dir Instr: 10b| IMEM
    IMEM -->|Bytes de instrucción (1–3)| CU

    AR0 & AR1 & SP -->|Bus Dir Datos: 10b| DMEM
    DMEM <-->|Bus Datos RAM: 8b| GPR

    CU --> ALU
    CU --> RegBank
    GPR <--> ALU
    ALU --> FLAGS

    CU -->|Instrucciones IN / OUT| PORT_CTRL
    PORT_CTRL <--> BSIO
```

---

## 4. Organización Harvard y Espacio de Direccionamiento

### 4.1 Memoria de Instrucciones (1 KiB)
- **Capacidad**: 1024 bytes (`0x000` a `0x3FF`), direccionables byte a byte.
- **Direccionamiento**: 10 bits a través del `PC`.
- **Instrucciones**: longitud variable de 1, 2 o 3 bytes. Los dos bits superiores del primer byte codifican la longitud (`11` es inválido); no hay alineación.
- **Límite ejecutable**: una instrucción debe terminar como máximo en `0x3FE`. `0x3FF` es centinela, no puede iniciar ni integrar una instrucción. El PC avanza según la longitud y no debe envolver.
- **Capacidad máxima de imagen**: **1023 bytes** (`0x000–0x3FE`); el número de instrucciones depende de su mezcla de longitudes. El ensamblador valida los inicios de instrucción de los destinos. Un cargador futuro deberá mantener esa validación.
- **Relleno**: si se llena una imagen no utilizada, el byte `HALT` de un byte es `0x1C`, no `0x00` (que es `INC R0`).
- **Aislamiento**: solo lectura para el ciclo de fetch de la CPU; protegida contra escrituras en tiempo de ejecución. Dispone de un mecanismo de carga previo a la simulación (`load_program`).

### 4.2 Memoria de Datos (1 KiB) y Mapa de Memoria
- **Capacidad**: 1024 bytes (`0x000` a `0x3FF`).
- **Direccionamiento**: 10 bits a través de `AR0`, `AR1`, `SP` o inmediatos directos.
- **Segmentación del Mapa de Datos**:

| Rango de Direcciones | Tamaño | Nombre de Región | Propósito Funcional |
| :---: | :---: | :--- | :--- |
| `0x000` – `0x080` | 129 bytes | **Buffer de Entrada** | Recepción de flujos de bytes crudos desde `ByteStreamIO`. |
| `0x081` – `0x101` | 129 bytes | **Buffer de Salida** | Almacenamiento temporal de datos comprimidos `.bc8`. |
| `0x102` – `0x17F` | 126 bytes | **Metadatos y Variables** | Cabecera `.bc8`, tablas de conteo de frecuencias, variables del programa. |
| `0x180` – `0x1FF` | 128 bytes | **Pila de Ejecución (Stack)** | Direcciones de retorno (`CALL`/`RET`) y preservación de registros (`PUSH`/`POP`). `SP=0x200` vacía; `SP=0x180` llena. |
| `0x200` – `0x3FF` | 512 bytes | **Espacio Libre** | Búferes auxiliares de compresión, diccionarios de ventana deslizante y datos de usuario. `0x200` es el centinela de pila vacía y no se accede en operaciones válidas. |
| **Total** | **1024 bytes (1 KiB)** | | Cobertura exacta y continua sin solapamientos. |

### 4.3 Formato de Instrucción y Búsqueda

- `b0[7:6]`: `00`=1 byte, `01`=2 bytes, `10`=3 bytes, `11`=inválido. `b0[5:2]` selecciona un opcode dentro del espacio de esa longitud; no existen colisiones entre esos espacios.
- El payload de 2 bytes es `{b0[1:0], b1}` (10 bits); el de 3 bytes es `{b0[1:0], b1, b2}` (18 bits).
- La unidad de control debe leer primero `b0`, determinar la longitud, verificar que toda la instrucción cabe en memoria y leer los bytes restantes. El PC avanza por la longitud decodificada; saltos y errores inhiben el avance secuencial.
- La especificación normativa de campos, opcodes, semántica, límites y errores está en `docs/ISA.md` y `docs/ISA_PHASE5_VARIABLE.md`.

---

## 5. Modelo de Registros de la CPU

1. **Registros de Propósito General (GPR - 8 bits)**:
   - `R0`: Acumulador primario, destino por defecto y retorno de subrutinas.
   - `R1`: Registro de trabajo secundario y contador de bucles.
   - `R2`: Búfer temporal de procesamiento de bytes.
   - `R3`: Registro auxiliar y control de longitud de flujo.
2. **Registros de Dirección (10 bits)**:
   - `AR0`: Puntero primario a datos en memoria RAM (indexación indirecta).
   - `AR1`: Puntero secundario a datos en memoria RAM (origen/destino en transferencias).
3. **Punteros Especiales (10 bits)**:
   - `SP` (Stack Pointer): Inicializado en **`0x200`** (pila vacía; centinela un byte por encima de `0x1FF`). Se decrementa antes de escribir en `PUSH`/`CALL` y se incrementa después de leer en `POP`/`RET`. Pila llena en `0x180`.
   - `PC` (Program Counter): Inicializado en `0x000`. Avanza de uno a tres bytes según la instrucción o se carga mediante instrucciones de salto. `0x3FF` es el centinela; `0x3FE` puede iniciar una instrucción de un byte.
4. **Banderas de Estado (`FLAGS`)**:
   - `Z` (Zero): Activa si el resultado de una operación aritmética/lógica es 0.
   - `C` (Carry / Borrow): Acarreo saliente sin signo o préstamo en resta.
   - `N` (Negative): Refleja el bit más significativo (bit 7) del resultado.
   - `V` (Overflow): Desbordamiento en complemento a dos ($C_6 \oplus C_7$).

> **Estado actual**: una sola CPU `bc8::Cpu` integra el `RegisterBank`, `Alu8`, la ISA v2.1 y el pipeline de dos etapas. Genera `Z`, `C` y `N`; `V` permanece reservado. `ByteStreamIO` conecta el bus aislado `IN`/`OUT` con el entorno anfitrión. Los firmware RLE/.bc8 se ejecutan en la CPU; `bc8` gestiona archivos, transporte, métricas y trazas. Los resultados reproducibles y las limitaciones se documentan en [FINAL_VALIDATION.md](./guides/FINAL_VALIDATION.md) y el estado de regresión en [IMPLEMENTATION_STATUS.md](./status/IMPLEMENTATION_STATUS.md).

## 6. CPU y unidad de control

La CPU es un unico modulo `bc8::Cpu` que instancia un solo banco de registros y una ALU. Las memorias de instrucciones y datos permanecen como modulos externos con buses Harvard independientes. Su etapa Fetch/Decode obtiene y decodifica instrucciones de longitud variable mientras Execute procesa la instruccion anterior con una FSM multiciclo.

La CPU implementa el repertorio de ISA v2.1, incluidos `IN`/`OUT` mediante un bus de puertos aislados conectado a `ByteStreamIO`. Las etapas, el manejo de riesgos y la temporización están detallados en [CPU_PHASE7_PIPELINE.md](./CPU_PHASE7_PIPELINE.md); el periférico y su API anfitrión se documentan en [BYTESTREAMIO_PHASE8.md](./BYTESTREAMIO_PHASE8.md). El software de compresión/descompresión y el protocolo de archivos se describen en [BC8_FORMAT.md](./BC8_FORMAT.md); la validación final está en [guides/FINAL_VALIDATION.md](./guides/FINAL_VALIDATION.md).
