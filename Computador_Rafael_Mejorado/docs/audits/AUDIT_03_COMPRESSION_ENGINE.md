# Auditoría 3: verificación real de compresión y descompresión

> **Corte de verificación histórico**: las ocho entradas, métricas y resultados
> 17/17 registran ejecuciones reales de esta auditoría. La suite vigente se
> amplió a 18 pruebas; el estado actual está en
> [IMPLEMENTATION_STATUS.md](../status/IMPLEMENTATION_STATUS.md). El flujo
> CPU/firmware descrito sigue siendo el vigente.

Fecha: 19 de noviembre de 2026  
Alcance: inspección del firmware, periférico y runner; ejecuciones independientes
con archivos temporales, trazas VCD y regresión completa. No se modificaron el
firmware, el runner ni el hardware.

## 1. Dictamen

**La compresión y la descompresión sí se ejecutan mediante instrucciones de la
CPU simulada.** `bc8_run` ensambla el firmware, lo carga en la memoria de
instrucciones, conecta una instancia de `Cpu` a `ByteStreamIO` y avanza la
simulación ciclo por ciclo. El programa anfitrión prepara el flujo de entrada,
alimenta/drena las FIFO y guarda los bytes recibidos; no genera los tokens RLE,
no decide el modo RAW/RLE y no decodifica el archivo durante las ejecuciones de
`bc8_run`.

Se probaron ocho archivos temporales. En todos los casos, la salida de
descompresión de la CPU fue idéntica byte por byte al original (`cmp` exitoso).
También se rechazaron mediante la CPU una cabecera inválida, una cabecera
truncada y un modo de bloque inválido. CTest aprobó **17/17** pruebas.

## 2. Flujo real de compresión

1. `bc8_run` abre el archivo y lo lee completo en memoria anfitriona.
2. `frame_compressor_input` antepone el tamaño original uint32 little-endian y
   divide el flujo de transporte en registros de longitud (1–128) y bytes;
   agrega un registro de longitud cero y EOF. Este framing no codifica RLE.
3. El runner llama `assemble_compressor`, carga el código ensamblado en
   `InstructionMemory` y conecta CPU, memorias y `ByteStreamIO`.
4. En ejecución, el firmware consulta el estado de RX y obtiene los bytes con
   `IN`. Copia un bloque original a RAM desde `0x000`, crea el payload candidato
   en RAM desde `0x200`, y mantiene tamaño/estado temporal desde `0x102`.
5. Las rutinas `pending_one`, `pending_two`, `run_state`, `flush_literal` y
   `emit_run` recorren los bytes y construyen tokens RLE. Un literal se emite
   con control y dato; un RUN usa el bit 7 y un único valor repetido.
6. El firmware compara el tamaño candidato con la longitud original del bloque.
   Si el candidato es estrictamente menor emite modo RLE; en otro caso emite
   RAW. Escribe la cabecera `.bc8`, registros y payload mediante `OUT`.
7. El anfitrión drena TX durante cada ciclo y guarda los bytes al terminar. En
   compresión llama a `validate_container` para verificar la estructura y el
   tamaño original; no solicita ni usa la salida decodificada de esa función.

Referencias: [`bc8_run.cpp`](../../tools/bc8_run.cpp#L51) prepara framing;
[`compress_program.h`](../../software/firmware/compress_program.h#L55) recibe
bloques, [`compress_program.h`](../../software/firmware/compress_program.h#L98)
recorre los datos y forma tokens,
[`compress_program.h`](../../software/firmware/compress_program.h#L157) decide
el modo, y [`compress_program.h`](../../software/firmware/compress_program.h#L165)
emite los registros. La carga del programa y el enlace con CPU están en
[`bc8_run.cpp`](../../tools/bc8_run.cpp#L148) y
[`bc8_run.cpp`](../../tools/bc8_run.cpp#L221).

## 3. Flujo real de descompresión

1. El anfitrión lee el `.bc8` y lo envía sin reencuadre por RX. El firmware
   `assemble_decompressor` se carga y ejecuta en la CPU.
2. El firmware compara los bytes de Magic, versión, algoritmo, flags y tamaño
   de bloque con los valores admitidos. Lee el Original Size y luego cada
   registro.
3. Valida el modo RAW/RLE, longitud original de 1–128, metadata igual a cero,
   consistencia de Stored Length y que los bloques no excedan el tamaño total.
4. Para RAW lee y transmite los bytes directamente. Para RLE lee cada control,
   deriva la longitud, valida RUN mínimo de tres y los límites del bloque, y
   envía los literales o repeticiones por TX.
5. Al completar el tamaño original, el firmware comprueba EOF; datos sobrantes,
   incompletos o campos inválidos terminan con estado de error en R0.
6. El runner recoge TX en memoria anfitriona, comprueba el estado de la CPU y
   que la longitud recibida coincida con Original Size; solo entonces escribe
   el archivo reconstruido.

Referencias: validación de la cabecera y registros en
[`decompress_program.h`](../../software/firmware/decompress_program.h#L38) y
[`decompress_program.h`](../../software/firmware/decompress_program.h#L61);
copiado RAW en [`decompress_program.h`](../../software/firmware/decompress_program.h#L122);
decodificación de tokens en
[`decompress_program.h`](../../software/firmware/decompress_program.h#L136),
[`decompress_program.h`](../../software/firmware/decompress_program.h#L178) y
[`decompress_program.h`](../../software/firmware/decompress_program.h#L200).
La recogida y escritura final del runner están en
[`bc8_run.cpp`](../../tools/bc8_run.cpp#L264) y
[`bc8_run.cpp`](../../tools/bc8_run.cpp#L313).

## 4. Responsabilidades comprobadas

| Componente | Responsabilidad efectiva |
|---|---|
| CPU | Ejecuta instrucciones de recepción, recorrido de bloques, detección de runs, creación de tokens, selección RAW/RLE, construcción/interpretación de registros y emisión de datos. |
| Firmware | Programas ISA generados por `assemble_compressor` y `assemble_decompressor`; contienen los algoritmos y validaciones. |
| ByteStreamIO | FIFO RX/TX de 16 bytes, estado RX/TX, EOF y backpressure; no comprime ni descomprime. |
| Runner anfitrión | Lee/escribe archivos, prepara el framing de entrada de compresión, carga firmware, alimenta y drena las FIFO, controla ciclos/timeout y genera VCD opcional. |
| Validador anfitrión | En la ruta de compresión de `bc8_run`, valida la estructura del `.bc8` sin pedir salida decodificada. El ejecutable independiente `bc8_validate` sí ofrece decodificación opcional para comprobaciones fuera del runner. |

El framing por bloques de la entrada de compresión se implementa en
[`bc8_run.cpp`](../../tools/bc8_run.cpp#L51); el límite y backpressure de las
FIFO se implementan en [`byte_stream_io.h`](../../hardware/peripherals/byte_stream_io.h#L13)
y [`byte_stream_io.h`](../../hardware/peripherals/byte_stream_io.h#L70).
`bc8_run` no llama al validador para decodificar al comprimir, ni al validador
ni a otro decodificador anfitrión al descomprimir.

## 5. Evidencia de ejecución en la CPU

- En [`bc8_run.cpp`](../../tools/bc8_run.cpp#L148), el runner ensambla uno de
  los programas de firmware; después lo carga en InstructionMemory.
- La instancia real de CPU y sus conexiones a memoria y ByteStreamIO se crean
  en el runner; el ciclo principal llama `sc_start` repetidamente, mientras
  transfiere datos con `host_push_rx` y `host_pop_tx`.
- Para 64 bytes repetidos, el runner informó **529 bytes de firmware y 6.869
  ciclos** para comprimir, y **521 bytes de firmware y 5.770 ciclos** para
  descomprimir. No son resultados de una función RLE anfitriona.
- Se generaron VCD de ambos recorridos. La traza de compresión contiene reloj,
  dirección/dato de instrucción, PC de fetch y PC arquitectónico, estado de
  ejecución, ALU, registros, memoria y señales de E/S. En la traza de esa
  muestra se observaron 2.033 actualizaciones de `cpu_pc`, 6.075 de
  `imem_data`, 317 de `io_read_enable` y 35 de `io_write_enable`. Esto, junto
  con el contador de ciclos, demuestra fetch y transacciones de periférico
  durante el programa de firmware. En la traza de descompresión se observaron
  1.609 actualizaciones de `cpu_pc`, 5.137 de `imem_data`, 199 de
  `io_read_enable` y 129 de `io_write_enable`.

Los VCD fueron temporales y se retiraron al concluir las comprobaciones; la
interfaz para reproducirlos es el argumento opcional `[trace.vcd]` de
`bc8_run`.

## 6. Pruebas independientes de archivos

Los archivos se crearon en una carpeta temporal bajo `build-linux`, se
procesaron con `bc8_run compress` y `bc8_run decompress`, y se compararon con
`cmp`. Se ejecutó también `bc8_validate` sobre cada contenedor. Los modos se
leyeron de los registros generados.

| Caso | Original | `.bc8` | Bloques/modos | Ciclos compresión / descompresión | Resultado `cmp` |
|---|---:|---:|---|---:|---|
| Vacío | 0 B | 11 B | 0 | 767 / 598 | Idéntico |
| Un byte | 1 B | 16 B | 1 RAW | 1.349 / 1.021 | Idéntico |
| Repetitivo | 64 B | 17 B | 1 RLE | 6.869 / 5.770 | Idéntico |
| Aleatorio pequeño | 73 B | 88 B | 1 RAW | 17.333 / 7.573 | Idéntico |
| Mixto | 33 B | 33 B | 1 RLE | 5.712 / 5.154 | Idéntico |
| Sobre un bloque | 130 B | 149 B | 2 RAW | 30.341 / 13.089 | Idéntico |
| Mayor que RAM de datos | 2.048 B | 2.123 B | 16 RAW | 442.040 / 192.171 | Idéntico |
| Bloques consecutivos | 517 B | 548 B | 5 RAW | 117.312 / 49.288 | Idéntico |

El tamaño de RAM de datos es 1 KiB; el caso de 2 KiB demuestra procesamiento
por bloques sin requerir que el archivo entero quepa en esa RAM. La prueba
registrada `CompressorFirmwareTest` también aprobó casos dirigidos de RUN de
3 y 128 bytes, entrada repetitiva de 260 bytes y selección de RAW/RLE.
`DecompressorFirmwareTest` aprobó casos RAW/RLE, bloques y errores.

### Entradas malformadas

Ejecutadas contra `bc8_run decompress`:

- Magic inválido: rechazado por firmware, R0 = 1.
- Cabecera truncada: rechazada por firmware, R0 = 1.
- Modo de bloque inválido: rechazado por firmware, R0 = 1.

La prueba de firmware existente incluye además metadata no permitida, RUN
menor que tres, token que sobreproduce el bloque, payload truncado y bytes
sobrantes. Esos casos se rechazaron en `DecompressorFirmwareTest`.

**Fallos funcionales observados en esta matriz: ninguno.** El modo RAW en datos
aleatorios y bloques grandes no es un fallo: es la selección esperada cuando
el payload RLE candidato no resulta menor. `bc8_validate` aceptó todos los
contenedores generados.

## 7. Comandos y regresión

Comandos de validación ejecutados desde el entorno Linux/WSL:

```bash
cmake --build build-linux -j2
ctest --test-dir build-linux --output-on-failure
./build-linux/bc8_run compress input.bin output.bc8
./build-linux/bc8_validate output.bc8
./build-linux/bc8_run decompress output.bc8 recovered.bin
cmp input.bin recovered.bin
```

Resultado de la compilación: todos los targets al día. Resultado CTest:
**17/17 aprobadas**. Los ocho archivos temporales terminaron correctamente y
las ocho comparaciones `cmp` fueron exitosas.

## 8. Limitaciones y conclusiones

- El runner carga el archivo original completo y crea además un buffer completo
  de framing en RAM anfitriona. El procesamiento del algoritmo es por bloques
  en la CPU, pero el runner todavía no ofrece lectura/escritura anfitriona
  estrictamente streaming.
- Para establecer el límite de ciclos, el runner también lee Original Size
  directamente de la cabecera recibida. Esto solo dimensiona el timeout y la
  comprobación de longitud final; el firmware vuelve a leer y validar la
  cabecera y dirige la decodificación.
- El firmware conserva un bloque de hasta 128 bytes y un candidato RLE en la
  RAM simulada. Se probó 2 KiB, no archivos cercanos al límite uint32 ni casos
  que agoten memoria/tiempo del anfitrión.
- Los literales del compresor se emiten como tokens literales de un byte, en
  vez de agrupar secuencias contiguas. Es válido según RLE v1.0 y se mantiene
  correcta la selección basada en el payload que construye, pero puede perder
  compresibilidad o escoger RAW cuando una agrupación de literales más
  eficiente habría permitido RLE.
- El formato no incluye checksum; una corrupción que conserve una estructura
  válida puede pasar la validación.
- El runner comprueba que la salida de descompresión tenga el tamaño declarado,
  pero la comparación byte por byte fue una prueba externa con `cmp`, no una
  función de comparación implementada por `bc8_run`.

**Conclusión:** queda demostrada la ejecución real de compresión y
descompresión en una CPU SystemC mediante el firmware, incluida la selección
RAW/RLE, el transporte por ByteStreamIO, el procesamiento por bloques mayores
que la RAM y el rechazo de entradas corruptas seleccionadas. La auditoría no
modificó firmware ni runner. El sistema está funcional para los casos probados,
con las limitaciones de eficiencia de literales, memoria anfitriona y ausencia
de checksum indicadas arriba.

## 9. Explicación funcional para usuarios

ByteCompress-8 aplica **RLE (Run-Length Encoding)** a bloques de hasta 128
bytes. El firmware, ejecutado como instrucciones por la CPU SystemC, busca
secuencias de al menos tres bytes consecutivos idénticos. En vez de escribir
cada repetición, genera un token RUN con el valor y su longitud. Los bytes que
no forman esos runs se emiten como literales; en la implementación actual,
cada literal tiene su propio token, por lo que no se agrupan tramos de bytes
distintos. No es un compresor de diccionario ni reconoce palabras, frases,
formatos PDF o estructuras de imágenes.

La entrada completa se lee en memoria del anfitrión y se encuadra para
transportarla. Después, el algoritmo de compresión/descompresión se ejecuta en
el firmware de la CPU; el anfitrión se ocupa de archivos, transporte,
validación estructural y publicación del resultado. Para el formato y la
selección de modo, consulta [`BC8_FORMAT.md`](../BC8_FORMAT.md).

La elección RAW/RLE es **por bloque**, no por archivo: el firmware usa RLE
solo si el payload candidato de ese bloque es estrictamente menor que sus
bytes originales; de lo contrario, guarda ese bloque en RAW. Esto evita que
la codificación RLE expanda el payload de un bloque, pero no garantiza que el
`.bc8` completo sea menor. El contenedor añade una cabecera de 11 bytes y una
cabecera de 4 bytes por bloque. Por ejemplo, en pruebas recientes:

- Un byte pasó a un contenedor de 16 bytes.
- 73 bytes aleatorios pasaron a 88 bytes.
- 64 bytes iguales pasaron a 17 bytes.
- Un patrón mixto de 33 bytes quedó en 33 bytes: su bloque RLE ahorró lo
  suficiente para compensar exactamente las cabeceras.

La selección no omite las cabeceras ni abandona el contenedor cuando el archivo
entero crece. Los resultados reproducibles y sus límites están en
[`AUDIT_07_PERFORMANCE_VCD.md`](AUDIT_07_PERFORMANCE_VCD.md).
