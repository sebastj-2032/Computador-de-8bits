# Auditoría 5: integridad, formato y robustez

## Alcance y conclusión

Se contrastó el contenedor `.bc8` v1.0 con
[`../BC8_FORMAT.md`](../BC8_FORMAT.md), el validador del anfitrión,
el firmware descompresor y el runner SystemC. Se probaron contenedores
generados por la CPU y fixtures temporales válidos e inválidos.

No se modificaron el formato, el firmware, el runner ni las pruebas existentes.
Los fixtures y resultados binarios temporales se eliminaron al terminar.

Los casos estructuralmente válidos probados pasaron la validación y se
descomprimieron en la CPU con comparación byte por byte. Los 23 contenedores
malformados fueron rechazados tanto por el validador anfitrión como por la
descompresión en CPU; en esos intentos se conservaron la entrada y un destino
preexistente. Se confirmó también una limitación importante: v1.0 no tiene
checksum, por lo que un cambio de payload que mantenga la estructura válida
puede pasar la validación y producir datos alterados sin error.

## Contraste con la especificación

La implementación de [`bc8_container.h`](../../software/host/bc8_container.h)
coincide con los campos y las restricciones descritos en la especificación:

| Elemento | Formato v1.0 | Resultado de la inspección y pruebas |
|---|---|---|
| Cabecera | 11 bytes: magic `BC8`, versión `01`, algoritmo `01`, flags `00`, tamaño de bloque `80` y tamaño original uint32 little-endian | Coincide. Se rechazaron cabeceras truncadas y valores incorrectos de magic, versión, algoritmo, flags y tamaño de bloque. |
| Archivo vacío | Solo la cabecera con tamaño original cero | Válido; la salida de compresión fue de 11 bytes y la CPU produjo una salida vacía. |
| Registros | Cabecera de 4 bytes; longitud original entre 1 y 128; metadatos de longitud cero | Coincide. Se rechazaron longitudes cero, mayores que 128 y metadatos no soportados. |
| RAW | Payload almacenado igual a la longitud original | Coincide. RAW se ejercitó con datos secuenciales, aleatorios y bloques de 128 bytes. |
| RLE | Payload estrictamente menor que la longitud original; tokens LITERAL/RUN; RUN de al menos 3 bytes | Coincide. Se probaron runs de hasta 128 bytes, literales, tokens truncados y longitudes de salida incorrectas. |
| Longitud total | La suma de los bloques debe igualar el tamaño declarado; no se permiten bytes sobrantes | Coincide en las pruebas de suma insuficiente/excesiva y datos finales adicionales. |
| Orden de bytes | Tamaño original uint32 little-endian | Coincide en los contenedores de distintos tamaños validados y descomprimidos. |

El validador anfitrión comprueba los campos, los límites y los tokens en
`validate_container`. El firmware descompresor interpreta esos mismos datos
mediante instrucciones de la CPU. El runner en
[`bc8_run.cpp`](../../tools/bc8_run.cpp) exige que la CPU termine con estado
correcto; para compresión, valida además el contenedor producido por el
firmware. La orden `bc8 validate` es únicamente una validación anfitriona y no
sustituye a `bc8 decompress`.

## Pruebas ejecutadas

### Suite existente

Se ejecutaron estos selectores CTest desde el directorio del proyecto en
Ubuntu/WSL:

| Comando | Resultado |
|---|---|
| `ctest --test-dir build-linux -R Bc8FormatTest --output-on-failure` | 1/1 aprobado |
| `ctest --test-dir build-linux -R CompressorFirmwareTest --output-on-failure` | 1/1 aprobado |
| `ctest --test-dir build-linux -R DecompressorFirmwareTest --output-on-failure` | 1/1 aprobado |
| `ctest --test-dir build-linux -R CliFileSafetyTest --output-on-failure` | 1/1 aprobado |

La prueba de formato existente cubre contenedor vacío, RAW, RLE, run máximo,
varios bloques y distintos errores estructurales. Las pruebas de firmware
comprueban compresión y descompresión mediante CPU. La prueba de seguridad de
CLI incluye la conservación de la entrada y la ausencia de salida publicable
cuando falla una descompresión inválida con `--replace`.

No se ejecutó la suite CTest completa durante esta auditoría.

### Casos válidos y límites de bloque

Para cada caso se ejecutaron `compress`, `validate` y `decompress` con el
ejecutable real. La salida reconstruida se comparó byte por byte con la
entrada. Las operaciones de compresión y descompresión se ejecutaron mediante
el runner SystemC y el firmware en CPU.

| Entrada temporal | Bytes originales | Bytes `.bc8` | Bloques observados | Resultado |
|---|---:|---:|---|---|
| Vacía | 0 | 11 | Sin bloques | Correcto |
| Un byte | 1 | 16 | RAW | Correcto |
| Tres bytes repetidos | 3 | 17 | RLE | Correcto |
| 127 bytes repetidos | 127 | 17 | RLE | Correcto |
| 128 bytes repetidos | 128 | 17 | RLE | Correcto |
| 129 bytes repetidos | 129 | 22 | RLE, RAW | Correcto |
| Secuencia de 127 bytes | 127 | 142 | RAW | Correcto |
| Secuencia de 128 bytes | 128 | 143 | RAW | Correcto |
| Secuencia de 129 bytes | 129 | 148 | RAW, RAW | Correcto |
| Secuencia de 256 bytes | 256 | 275 | RAW, RAW | Correcto |
| Aleatoria determinista | 1.024 | 1.067 | 8 bloques RAW | Correcto |
| Mixta | 513 | 416 | RLE, RAW, RLE, RAW, RAW | Correcto |
| Aleatoria determinista, mayor que 1 KiB | 1.025 | 1.072 | Round-trip CPU | Correcto |
| Aleatoria determinista, mayor que 1 KiB | 4.097 | 4.240 | Round-trip CPU | Correcto |

Los ejemplos reproducibles usados por la matriz siguieron esta forma, con
rutas temporales nuevas:

```bash
./build-linux/bc8 compress --input "<temporal>/entrada" \
  --output "<temporal>/archivo.bc8"
./build-linux/bc8 validate "<temporal>/archivo.bc8"
./build-linux/bc8 decompress --input "<temporal>/archivo.bc8" \
  --output "<temporal>/recuperado"
cmp "<temporal>/entrada" "<temporal>/recuperado"
```

Los archivos de 1.025 y 4.097 bytes demuestran que la operación puede
procesar entradas mayores que los 1 KiB de RAM de datos al transmitirlas por
bloques; no implica que la CPU almacene el archivo completo en esa RAM.

### Casos inválidos y publicación segura

Se fabricaron 23 contenedores temporales con estos defectos:

- Cabecera truncada; magic incorrecto; versión o algoritmo no soportados;
  flags distintos de cero y tamaño de bloque inválido.
- Cabecera de bloque truncada; modo desconocido; longitud original cero o
  superior a 128; metadatos no soportados.
- Longitud RAW almacenada incoherente y payload RAW truncado.
- Longitudes de bloques que exceden el tamaño total declarado o no alcanzan
  ese tamaño.
- RLE que no reduce el payload, RUN menor de tres bytes, valor de RUN ausente,
  LITERAL truncado, token que sobreproduce y salida RLE que no alcanza la
  longitud del bloque.
- Byte sobrante después de un archivo vacío y cabecera que declara
  `0xFFFFFFFF` bytes sin registros.

Para cada fixture se ejecutó `bc8 validate "<fixture>"` y
`bc8 decompress --input "<fixture>" --output "<temporal>/destino" --replace`;
ambos recorridos rechazaron el archivo. Se comparó la entrada antes y después
y se comprobó que un destino existente con contenido centinela permaneciera
intacto. Ninguno de los 23 casos produjo aceptación de la CPU ni del validador
anfitrión.

La implementación del runner escribe primero a un temporal junto al destino
y solo publica después de que la CPU haya terminado y las comprobaciones de
salida hayan pasado. La prueba `CliFileSafetyTest` verifica también que una
descompresión inválida no cree el destino deducido ni elimine la entrada con
`--replace`.

La cabecera máxima de 32 bits se probó solo como un contenedor inválido sin
bloques; no se creó un archivo real de 4 GiB. Por tanto, el límite superior
representable del formato no equivale a una prueba práctica de procesamiento
de un archivo de ese tamaño.

### Corrupción estructuralmente válida

Se creó un contenedor RAW válido de un byte (`0x5A`) y se cambió su byte de
payload a `0x5B`, sin alterar longitudes ni cabeceras. `bc8 validate` lo aceptó
y la CPU lo descomprimió correctamente desde el punto de vista estructural,
emitiendo `0x5B`. Esto demuestra que `.bc8` v1.0 **no detecta toda corrupción
de contenido**: no hay checksum ni mecanismo de integridad equivalente.

## Hallazgos y limitaciones

1. Los casos probados confirman la estructura y los límites por bloque
   especificados, así como la ejecución del firmware descompresor en la CPU.
2. No existe checksum en v1.0. Una alteración del payload compatible con la
   estructura puede producir una salida distinta y aun así válida para el
   formato. La validación no es una garantía de integridad criptográfica ni
   una comparación contra el original.
3. El tamaño máximo `0xFFFFFFFF` es el límite del campo de formato; no se
   verificó el procesamiento de un archivo físico de ese tamaño.
4. `tools/bc8_validate.cpp` es una herramienta auxiliar distinta de la CLI
   `bc8 validate`. Su modo opcional
   `bc8_validate input.bc8 decoded-output` decodifica en el anfitrión y abre
   directamente el destino con truncado. Ese modo no se utilizó en estas
   pruebas ni corresponde a la ruta de descompresión segura por CPU; debe
   tratarse con cuidado si se usa manualmente.
5. No se modificó ninguna implementación ni el formato durante la auditoría.

## Aclaración práctica añadida: tipos de entrada y tamaño final

`.bc8` es un contenedor de bytes, no un formato que interprete PDF, texto,
imágenes ni directorios. La CLI acepta archivos regulares; una carpeta con
archivos o subcarpetas no se recorre directamente. Para conservar una
estructura de carpetas, el usuario debe crear primero un ZIP/TAR por separado
y comprimir ese archivo empaquetado.

La selección RAW/RLE reduce el payload por bloque solo cuando el candidato RLE
es estrictamente menor que los bytes originales de ese bloque. No compara el
tamaño total del contenedor con el archivo original ni elimina la cabecera
global (11 bytes) o las cabeceras de bloque (4 bytes cada una). Así, por
ejemplo, un archivo de un byte produce 16 bytes `.bc8`, y un archivo vacío
produce 11. Datos PDF o ZIP ya comprimidos pueden almacenarse como RAW y crecer
por esa sobrecarga; los archivos de texto también pueden crecer si no contienen
runs suficientes. El algoritmo se basa en repeticiones de bytes adyacentes,
no en el tipo o la extensión del archivo.

El campo de tamaño original permite como máximo 4.294.967.295 bytes, pero el
runner lee el archivo completo en memoria anfitriona; el límite del formato no
es una garantía de que ese tamaño se pueda procesar en una máquina concreta.
La explicación funcional y la matriz actual de casos están en
[`AUDIT_03_COMPRESSION_ENGINE.md`](AUDIT_03_COMPRESSION_ENGINE.md),
[`AUDIT_04_TERMINAL_USAGE.md`](AUDIT_04_TERMINAL_USAGE.md) y
[`AUDIT_07_PERFORMANCE_VCD.md`](AUDIT_07_PERFORMANCE_VCD.md).
