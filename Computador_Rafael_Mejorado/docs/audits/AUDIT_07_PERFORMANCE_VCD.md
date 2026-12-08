# Auditoría 7: rendimiento y trazabilidad de ByteCompress-8

Fecha: 19 de noviembre de 2026  
Alcance: medición reproducible de la CLI vigente, inspección de los contadores
del runner y validación estructural de trazas VCD para compresión y
descompresión. No se modificaron código, firmware ni arquitectura.

## 1. Dictamen

La CLI mide ciclos simulados, tiempo simulado, tiempo de pared parcial, tamaños
y ratio de almacenamiento. Los ciclos son repetibles para una entrada
determinista; el tiempo de pared del anfitrión varía y no equivale al tiempo
total del comando. La CLI no informa directamente cuántos bloques procesó ni
la tasa de transferencia.

Las trazas VCD son generadas por señales reales del runner y la CPU: permiten
seguir Fetch, el estado de Execute, PC, buses de registros, ALU, memorias y
ByteStreamIO. No exponen un estado de Decode independiente ni el contenido
completo de los bancos de registros o memorias. Las trazas de compresión y
descompresión tienen cabeceras, declaraciones, marcas de tiempo y cambios de
señal coherentes; se validaron por lectura estructural, pero no se abrieron en
un visor gráfico porque `gtkwave` no está instalado en el entorno.

## 2. Cómo se calculan las métricas

Referencias: el ciclo principal y su cronómetro están en
[`ejecutor_bc8.cpp`](../../tools/ejecutor_bc8.cpp#L304), la ventana de medida en
[`ejecutor_bc8.cpp`](../../tools/ejecutor_bc8.cpp#L317), la impresión de resultados en
[`ejecutor_bc8.cpp`](../../tools/ejecutor_bc8.cpp#L395) y el periodo de reloj de 10 ns
(100 MHz simulados) en [`types.h`](../../hardware/comun/tipos.h#L125).

| Métrica mostrada | Cálculo y significado |
|---|---|
| `cycles` | Un incremento por cada `sc_start(DEFAULT_CLOCK_PERIOD_NS, SC_NS)` del bucle hasta que la CPU se detiene. Son ticks de simulación, **no** instrucciones retiradas; incluyen esperas y actividad de E/S. |
| `simulated time` | `cycles × 10 ns`. Es solo la duración del bucle de trabajo: no incluye los 20 ns de reset ni el `sc_start(1 ns)` previo al bucle. |
| `simulation wall time` | Diferencia de `steady_clock` alrededor del bucle y el drenaje final de TX, truncada a milisegundos. Incluye la simulación y las transferencias FIFO anfitrión-periférico. Excluye lectura del archivo, armado/carga del firmware, reset, cierre de VCD, validación, escritura/publicación del resultado y el resto de la CLI. **No es el tiempo de pared total del comando.** |
| `input bytes` / `output bytes` | En compresión son el original y el contenedor completo; en descompresión son el contenedor de entrada y los bytes reconstruidos. |
| `stored/original ratio` | `output.size() / file_input.size()` en compresión; el numerador incluye cabecera y registros `.bc8`. Un valor menor que 1 significa que el contenedor ocupa menos que el original. Para entrada vacía el runner imprime 0 como valor de reemplazo, aunque el ratio matemático no está definido. No se imprime ratio de descompresión. |
| Bloques | No se imprime como métrica de la operación. Se obtuvo ejecutando `bc8 validate` sobre cada contenedor y leyendo el conteo del validador anfitrión; no es un contador instrumentado del firmware. |

El tiempo total que aparece en el VCD incluye el arranque de simulación. Por
ejemplo, para 6.869 ciclos el runner muestra 68.690 ns, mientras que la última
marca de tiempo de la traza fue 68.711.000 ps: la diferencia de 21 ns
corresponde a los dos avances previos de reset.

## 3. Procedimiento reproducible

Se usó el binario existente `build-linux/bc8` desde Ubuntu/WSL: versión
ByteCompress-8 **0.1.0**, SystemC **3.0.2**. Los archivos se generaron en un
directorio temporal del build; cada caso se comprimió, se validó, se
descomprimió y se comparó byte por byte. La comparación se hizo en el script
con igualdad de bytes (`recovered.read_bytes() == input_bytes`), equivalente a
`cmp`. Se ejecutaron **tres rondas** por caso. Las entradas aleatorias se
generaron con `random.Random(seed)` y `randrange(256)`; las semillas están
indicadas en la tabla. El patrón mixto fue exactamente
`AAAAABBBBBCCCCCDDDDDEEEEEFFFFFxyz`.

Comandos equivalentes a los ejecutados por cada ronda:

```bash
./build-linux/bc8 compress --input "$tmp/input.bin" \
  --output "$tmp/sample.bc8"
./build-linux/bc8 validate "$tmp/sample.bc8"
./build-linux/bc8 decompress --input "$tmp/sample.bc8" \
  --output "$tmp/recovered.bin"
cmp "$tmp/input.bin" "$tmp/recovered.bin"
```

Para generar las trazas se añadió `--trace "$tmp/compress.vcd"` o
`--trace "$tmp/decompress.vcd"` a la operación correspondiente. En la prueba
de trazas se usó la entrada determinista de 64 bytes repetidos. El script de
prueba y los archivos fueron temporales y se retiraron al terminar.

## 4. Benchmark

Los ciclos y tiempos simulados de la tabla se mantuvieron iguales en las tres
repeticiones de cada entrada. Los rangos de tiempo real corresponden a esas
tres ejecuciones sin VCD; están en milisegundos y muestran la variación
observada en el anfitrión WSL sobre la unidad Windows montada.

| Caso (semilla aleatoria) | Original B | `.bc8` B | Bloques RAW/RLE | Compresión ciclos / simulado | Descompresión ciclos / simulado | Pared compresión / descompresión (ms, min–máx) | Ratio |
|---|---:|---:|---:|---:|---:|---:|---:|
| Vacío | 0 | 11 | 0 / 0 | 767 / 7.670 ns | 598 / 5.980 ns | 0–2 / 0–1 | No definido¹ |
| Un byte | 1 | 16 | 1 / 0 | 1.349 / 13.490 ns | 1.021 / 10.210 ns | 4–4 / 2–4 | 16,00000 |
| Repetido, `A` × 64 | 64 | 17 | 0 / 1 | 6.869 / 68.690 ns | 5.770 / 57.700 ns | 17–47 / 14–50 | 0,26563 |
| Aleatorio, semilla 7301 | 73 | 88 | 1 / 0 | 17.333 / 173.330 ns | 7.573 / 75.730 ns | 39–55 / 16–26 | 1,20548 |
| Mixto de 33 bytes | 33 | 33 | 0 / 1 | 5.667 / 56.670 ns | 5.159 / 51.590 ns | 17–23 / 15–27 | 1,00000 |
| Cruza límite de bloque, semilla 13001 | 130 | 149 | 2 / 0 | 30.341 / 303.410 ns | 13.089 / 130.890 ns | 78–138 / 33–55 | 1,14615 |
| Varios bloques, semilla 51701 | 517 | 548 | 5 / 0 | 117.306 / 1.173.060 ns | 49.288 / 492.880 ns | 286–453 / 123–146 | 1,05996 |
| Mayor que RAM, semilla 204801 | 2.048 | 2.123 | 16 / 0 | 460.980 / 4.609.800 ns | 192.171 / 1.921.710 ns | 1.163–1.533 / 529–790 | 1,03662 |

¹ La implementación representa el ratio vacío como 0,0; se informa como “no
definido” aquí para evitar interpretarlo como compresión perfecta.

Las entradas de 130, 517 y 2.048 bytes demuestran respectivamente el cruce del
límite de 128 bytes, varios bloques y procesamiento mayor que la RAM de datos
de 1 KiB. La entrada de 2.048 bytes ocupó 2.123 bytes como contenedor y no
obtuvo compresión, pero completó el round-trip. En total, los **24 de 24
round-trips** (ocho entradas por tres rondas) terminaron con igualdad byte por
byte.

### Comparación con Auditoría 3

Las cifras publicadas coinciden en estos casos comparables por tamaño y tipo:
vacío (767/598), un byte (1.349/1.021), 64 bytes repetidos (6.869/5.770), 73
bytes aleatorios (17.333/7.573) y 130 bytes (30.341/13.089). Para los bloques
grandes, la descompresión coincide, pero la compresión difiere: 517 bytes,
117.306 frente a 117.312; 2.048 bytes, 460.980 frente a 442.040. El caso
mixto también difiere ligeramente: 5.667/5.159 frente a 5.712/5.154.

La [Auditoría 3](AUDIT_03_COMPRESSION_ENGINE.md) no conserva los archivos
temporales ni documenta bytes, hashes o semillas para esas muestras. Por ello
no se puede atribuir esas diferencias a una regresión: la secuencia concreta
de bytes afecta las decisiones y ramas del firmware. En esta auditoría, cada
fixture nuevo quedó definido y sus tres repeticiones dieron ciclos idénticos.

## 5. Validación y utilidad de VCD

`bc8` registra 25 señales con `sc_trace` en
[`add_trace_signals`](../../tools/ejecutor_bc8.cpp#L84). Las declaraciones
corresponden a señales reales del reloj, puertos conectados o `sc_signal` de
la CPU:

- **Temporización y Fetch:** `clock`, `reset`, `imem_address`, `imem_data`,
  `pipeline_fetch_state`, `pipeline_fetch_pc`.
- **Execute y PC:** `cpu_execute_state`, `cpu_pc`.
- **Banco de registros:** índices/datos de lectura y escritura, y
  `register_write_enable`.
- **ALU:** `alu_operation`, `alu_result`.
- **Memorias:** dirección, habilitaciones de lectura/escritura y buses de
  datos; se observan los accesos, no el contenido completo de cada memoria.
- **ByteStreamIO:** puerto, habilitaciones y buses RX/TX.

Se comprobó en ambas trazas la cabecera SystemC, escala de 1 ps, 25
declaraciones, bloque `$dumpvars`, marcas de tiempo monótonas y registros de
cambio que solo hacen referencia a identificadores declarados.

| Señal/categoría | Compresión: registros / valores distintos | Descompresión: registros / valores distintos |
|---|---:|---:|
| `pipeline_fetch_state` | 5.941 / 4 | 5.134 / 4 |
| `cpu_execute_state` | 5.264 / 18 | 4.427 / 18 |
| `pipeline_fetch_pc` | 2.684 / 203 | 2.090 / 188 |
| `cpu_pc` | 2.033 / 187 | 1.609 / 178 |
| `imem_data` | 6.075 / 76 | 5.137 / 65 |
| `register_write_enable` | 1.593 / 2 | 1.301 / 2 |
| `alu_result` | 1.294 / 138 | 1.179 / 134 |
| Dirección de datos | 1.829 / 80 | 1.877 / 16 |
| `io_read_enable` / `io_write_enable` | 317 / 35 | 199 / 129 |

| Traza | Tamaño | Marcas de tiempo | Última marca |
|---|---:|---:|---:|
| Compresión | 758.528 B | 13.743 | 68.711.000 ps |
| Descompresión | 655.522 B | 11.545 | 57.721.000 ps |

El pipeline existente combina Fetch/Decode en la etapa `F/D`. La traza permite
observar el FSM de fetch y el FSM de execute, y correlacionar dirección y bytes
de instrucción; **no** registra un estado de Decode independiente, el paquete
interetapa ni el opcode ya decodificado. Tampoco registra todas las celdas del
banco de registros, flags, SP/AR, señales de error o el contenido interno de
RAM. Por tanto, es útil para seguir actividad y transferencias, pero no es un
volcado completo del estado arquitectónico. La creación del paquete y la
decodificación están en [`cpu.h`](../../hardware/cpu/cpu.h#L624).

En la entrada de 64 bytes, el bucle medido tardó 268 ms al comprimir con traza
y 233 ms al descomprimir con traza; sin traza, las medianas de tres rondas
fueron 26 ms y 15 ms. Esto equivale aproximadamente a 10× y 16× en este caso
pequeño. Son tiempos del bucle bajo esta configuración, no un factor universal
de ralentización; además, el cronómetro termina antes de cerrar y publicar el
VCD.

## 6. Comandos y pruebas

Identificación del ejecutable:

```bash
./build-linux/bc8 --version
# ByteCompress-8 0.1.0
```

Suite CTest ejecutada desde el directorio de pruebas configurado:

```bash
ctest --test-dir build-linux/tests --output-on-failure
# 100% tests passed, 0 tests failed out of 18
```

Se intentó primero filtrar con `-R CLIFileSafetyTest`; el filtro no encontró
pruebas porque el nombre registrado es sensible a mayúsculas y se llama
`CliFileSafetyTest`. La ejecución completa posterior sí incluyó esa prueba y
aprobó las 18.

## 7. Limitaciones y conclusiones

- Los ciclos y tiempo simulado son reproducibles para una entrada exacta; no
  son contadores de instrucciones y no deben confundirse con tiempo real.
- `simulation wall time` es parcial, entero en milisegundos y variable; en
  muestras pequeñas llega a 0 ms por truncamiento. No ofrece una tasa de
  bytes/s fiable ni el tiempo completo del comando.
- La medición del anfitrión se hizo en WSL con el proyecto en una ruta
  montada de Windows; no es directamente comparable con otro disco, sistema
  operativo o máquina.
- La CLI no presenta bloques procesados ni ratio de descompresión. Los bloques
  de la tabla se contaron después con el validador `.bc8` del anfitrión.
- El ratio usa el contenedor completo y puede superar 1; para archivos vacíos
  la salida 0,0 es solo un convenio del runner.
- Una traza tiene sobrecarga considerable para entradas pequeñas y no muestra
  el Decode explícito ni el contenido completo de registros y memorias.
- Las métricas históricas de Auditoría 3 no son totalmente repetibles sin sus
  fixtures originales; esta matriz aporta tamaños, patrones y semillas
  reproducibles, sin modificar el algoritmo.

**Conclusión:** las métricas de ciclos reflejan avances reales del kernel
SystemC y son estables para entradas idénticas. Las trazas muestran ejecución
real de Fetch/Execute, ALU, registros, buses de memoria y ByteStreamIO en
ambos sentidos. El tiempo de pared publicado es una medición parcial y ruidosa,
y el VCD es una vista útil pero incompleta de la CPU.
