# ByteCompress-8: integración y validación final

> **Actualización documental**: las métricas de los casos de esta validación
> corresponden a ejecuciones de la Fase 10 y siguen siendo resultados medidos.
> La regresión de aquella fase tenía 17 pruebas; tras agregar la prueba de
> seguridad de archivos de la CLI, la suite vigente tiene 18 pruebas. El
> resultado actual se registra en [`IMPLEMENTATION_STATUS.md`](../status/IMPLEMENTATION_STATUS.md)
> y la prueba de CLI en [`AUDIT_04_TERMINAL_USAGE.md`](../audits/AUDIT_04_TERMINAL_USAGE.md).

## Alcance e integración

La demostración usa una sola `bc8::Cpu`, sus memorias Harvard de 1 KiB, el
pipeline F/D–EX y `ByteStreamIO`. `bc8_run` ensambla/carga el firmware en
InstructionMemory, alimenta RX con backpressure, drena TX durante la
simulación y guarda el resultado solo después de una terminación exitosa.

La compresión y descompresión se realizan mediante instrucciones de la ISA
v2.1 ejecutadas por la CPU. El anfitrión abre y lee archivos, encuadra los
bloques de entrada requeridos por el protocolo, transfiere bytes y escribe los
resultados. No calcula RLE ni selecciona los modos RAW/RLE. `bc8_run` usa el
validador anfitrión únicamente para comprobar la estructura del contenedor
generado; el decodificador opcional de referencia de `bc8_validate` no se usa
en la demostración CPU.

## Demostración reproducible

Requisitos: CMake, GCC y SystemC 3.0.2 disponibles en WSL. Desde la raíz del
proyecto:

```bash
cmake -S . -B build-linux
cmake --build build-linux --target bc8_run
./build-linux/bc8 --help
./build-linux/bc8 compress --input entrada.bin --output salida.bc8 \
  --trace build-linux/compress.vcd
./build-linux/bc8 validate salida.bc8
./build-linux/bc8 decompress --input salida.bc8 --output reconstruido.bin \
  --trace build-linux/decompress.vcd
cmp entrada.bin reconstruido.bin
```

Cada ejecución informa el firmware cargado, ciclos de CPU, tiempo simulado,
tiempo de pared de la simulación, bytes de entrada/salida y, para compresión,
la relación `bytes .bc8 / bytes originales`. La salida se escribe únicamente
si el firmware termina con estado de éxito; los errores del firmware se
reflejan como código de salida no cero.

Sin `--output`, compresión añade `.bc8` al nombre de entrada y descompresión
elimina el sufijo `.bc8`; por ejemplo `archivo.bin` produce
`archivo.bin.bc8` y vuelve a `archivo.bin`. Se rechazan destinos existentes y
rutas equivalentes por defecto. `--replace` autoriza reemplazar el destino y
retirar la entrada solo tras validar y publicar el resultado; si la sustitución
no se completa, la entrada se conserva. Los temporales se crean junto al
destino para que la publicación use una operación de reemplazo en el mismo
sistema de archivos.

Para validar la estructura aparte, sin ejecutar descompresión en CPU:

```bash
./build-linux/bc8 validate salida.bc8
```

## Resultados medidos

Ejecuciones reales de `bc8_run` en WSL 2 con SystemC 3.0.2. La comparación
byte por byte con `cmp` pasó en cada caso. El tiempo simulado usa el reloj
configurado de 10 ns; el tiempo de pared de simulación depende del host y no se
usa como métrica arquitectónica.

| Patrón | Original | `.bc8` | Ratio | Ciclos comp./descomp. | Tiempo simulado comp./descomp. |
|---|---:|---:|---:|---:|---:|
| Vacío | 0 B | 11 B | N/A | 767 / 598 | 0.00767 / 0.00598 ms |
| Repetitivo (`A` × 260) | 260 B | 29 B | 0.1115 (11.15%) | 24,987 / 21,008 | 0.24987 / 0.21008 ms |
| Aleatorio determinista | 128 B | 143 B | 1.1172 (111.72%) | 29,519 / 12,575 | 0.29519 / 0.12575 ms |
| Mixto: bloque no compresible, RUN de 128 y bloque final | 260 B | 157 B | 0.6038 (60.38%) | 42,456 / 23,052 | 0.42456 / 0.23052 ms |
| Aleatorio determinista, mayor que RAM | 4,096 B | 4,235 B | 1.0339 (103.39%) | 921,174 / 383,731 | 9.21174 / 3.83731 ms |

El caso repetitivo generó:

- `build-linux/phase10-validation/final_compress.vcd`
- `build-linux/phase10-validation/final_decompress.vcd`

La traza incluye reloj/reset, direcciones y datos de instrucción, estado de
Fetch/Decode y Execute, PC, actividad de lectura/escritura de registros,
operación/resultado de ALU, bus de datos y señales/puertos de ByteStreamIO.
Los VCD son evidencia de la simulación del firmware en la CPU, no una
estimación del comportamiento.

Además, `DecompressorFirmwareTest` ejecuta en CPU un contenedor multi-bloque
RAW/RLE de 260 bytes y verifica la salida byte por byte; cubre archivo vacío,
cabecera/payload truncados, metadatos inválidos, RUN menor que tres,
sobreproducción de token y bytes sobrantes. La ejecución de `bc8_run` rechazó
igualmente un `.bc8` truncado y no publicó un archivo de salida.
`CompressorFirmwareTest` cubre RAW/RLE, RUN de 3 y 128 bytes, bloques
múltiples y tramas cuyo total declarado es demasiado corto o largo.

La suite CTest de la validación original de Fase 10 pasó **17/17**. Esos
resultados son la medición histórica de esa fase; la suite vigente, que además
incluye `CliFileSafetyTest`, se informa por separado en el estado actual:

```bash
ctest --test-dir build-linux --output-on-failure
```

## Comportamiento y decisiones de formato

- BC8 v1.0 conserva cabecera de 11 bytes, registros de 4 bytes, bloques
  originales de hasta 128 bytes y metadatos de longitud cero.
- RLE se escoge por bloque solo cuando el payload RLE es estrictamente menor
  que `Original Length`; si no, se guarda RAW. La regla es coherente porque
  ambos modos comparten el mismo encabezado de registro.
- El anfitrión envía a compresión el tamaño uint32 LE, tramas de
  `[longitud 1–128][bytes originales]`, una longitud cero final y EOF. Este es
  framing de transporte, no compresión; la CPU verifica el total declarado.
- Descompresión recibe los bytes `.bc8` directamente. El firmware valida
  campos, longitudes, modos, límites de token/bloque, total original y
  truncamiento/sobrantes antes de declarar éxito.
- `INC ARx` (ISA v2.1, ADR-014 autorizada anteriormente) permite recorrer
  buffers en RAM. Esta extensión no cambia el ancho de datos ni el número de
  CPUs.

## Limitaciones conocidas

1. El formato v1.0 no tiene checksum. Se detectan errores estructurales y
   truncamientos, pero no toda alteración de payload que siga siendo válida.
2. El encoder actual puede emitir literales pequeños sin agruparlos; es
   correcto, pero puede elegir RAW aunque una segmentación literal más
   eficiente hubiera permitido RLE. La razón de compresión no es óptima para
   todos los patrones.
3. La cabecera limita el original a `0xFFFFFFFF` bytes. La velocidad de
   simulación es baja frente a una implementación nativa; las métricas de
   ciclos sirven para comparar cargas, no para inferir rendimiento físico.
4. El protocolo de transporte de compresión requiere que el anfitrión conozca
   el tamaño del archivo para anteponerlo al flujo.
5. El runner actual usa archivos binarios y vectores en memoria anfitriona;
   no pretende ser una herramienta de streaming de archivos ilimitados.

## Recomendación de la Fase 10

La integración satisface el criterio funcional principal: la CPU recibe datos,
ejecuta compresión y descompresión, produce `.bc8` y reconstruye los originales
idénticamente en los casos medidos. Las fases 9 y 10 están listas para una
demostración académica, manteniendo explícitas las limitaciones de integridad,
ratio y velocidad de simulación.
