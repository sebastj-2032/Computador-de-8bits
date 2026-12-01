# Formato de contenedor `.bc8` v1.0

## Alcance

Esta versión usa una cabecera fija de 11 bytes y registros independientes por
bloque. El archivo puede ser vacío. No contiene checksum: los validadores
detectan truncamiento, campos incoherentes, tokens RLE malformados y tamaños
incorrectos, pero un cambio de bits que conserve una estructura válida no
siempre es detectable.

El programa ejecutado por la CPU crea o consume el contenedor. Las herramientas
del anfitrión pueden transportarlo y validar su estructura, pero no sustituyen
el algoritmo de compresión/descompresión de la CPU.

## Cabecera (11 bytes)

| Offset | Tamaño | Campo | Valor/representación |
|---:|---:|---|---|
| 0 | 3 | Magic | `42 43 38` (ASCII `BC8`) |
| 3 | 1 | Format Version | `01` |
| 4 | 1 | Algorithm ID | `01` (RLE v1.0) |
| 5 | 1 | Flags | `00`; los demás valores no están definidos |
| 6 | 1 | Block Size | `80` (128 bytes) |
| 7 | 4 | Original Size | Entero sin signo de 32 bits, little-endian |

El tamaño original máximo representable es `0xFFFFFFFF`. Para un archivo
original vacío, la cabecera termina el contenedor: no hay registros.

## Registros de bloque

Después de la cabecera hay registros consecutivos hasta que la suma de sus
longitudes originales es igual a `Original Size`.

| Desplazamiento | Tamaño | Campo | Restricción |
|---:|---:|---|---|
| 0 | 1 | Mode | `00` RAW o `01` RLE |
| 1 | 1 | Original Length | 1–128 bytes |
| 2 | 1 | Metadata Length | 0 en v1.0; cualquier valor distinto de cero se rechaza |
| 3 | 1 | Stored Length | Bytes de payload; no incluye cabecera ni metadatos |
| 4 | variable | Metadata | Vacía en v1.0 |
| 4 + Metadata Length | `Stored Length` | Payload | RAW o RLE según Mode |

La longitud original de cada registro no excede 128. RAW requiere
`Stored Length == Original Length`. En RLE, `Stored Length` debe ser
estrictamente menor que `Original Length`, conforme a la selección de modo
definida abajo. No se admiten registros de longitud original cero.

## RLE v1.0

Cada token comienza con un byte de control:

- Bit 7 = `0`: LITERAL.
- Bit 7 = `1`: RUN.
- Bits 6–0: cantidad de bytes menos uno, rango 0–127 (longitud 1–128).

Un LITERAL contiene inmediatamente después del control esa cantidad de bytes.
Un RUN contiene inmediatamente después del control un único byte, que se
repite la cantidad indicada. Los RUN deben representar al menos 3 bytes;
longitudes 1 o 2 se representan mediante LITERAL.

Cada bloque se codifica y decodifica de manera independiente. Un token no
puede producir bytes más allá de `Original Length`, y la salida de tokens debe
producir exactamente esa longitud. Las secuencias largas se dividen en bloques
originales de hasta 128 bytes; por tanto, un RUN nunca cruza una frontera de
bloque. Ejemplos:

| Original | Codificación RLE |
|---|---|
| `AA AA AA` | `82 AA` (RUN de 3) |
| `41 42 43` | `02 41 42 43` (LITERAL de 3) |
| 128 bytes `AA` | `FF AA` (RUN de 128) |

## Selección RAW/RLE

La selección propuesta es coherente con el registro por bloque: ambos modos
usan la misma cabecera de 4 bytes y no hay metadatos en v1.0, así que basta
comparar el tamaño del payload. Para cada bloque:

1. Construir el payload RLE.
2. Elegir RLE solamente si `rle_size < Original Length`.
3. En igualdad o expansión, elegir RAW y guardar los bytes originales.

La comparación es **estricta** y local a cada bloque; no se elige un único modo
para el archivo completo.

## Validación de estructura

Un contenedor válido cumple todo lo siguiente:

1. Cabecera completa y valores exactos de Magic, versión, algoritmo, flags y
   tamaño de bloque.
2. Cada registro y su payload están completamente presentes.
3. Mode está definido, `Original Length` está en 1–128 y Metadata Length es
   cero.
4. RAW tiene longitudes almacenada y original iguales.
5. RLE cumple la regla de selección estricta, todos los tokens caben en el
   payload y ningún token sobreproduce el bloque.
6. La decodificación de cada bloque produce exactamente `Original Length`.
7. La suma de longitudes originales coincide exactamente con `Original Size`.
8. No quedan bytes sobrantes al final del contenedor.

Esta validación estructural no es una verificación criptográfica ni detecta
todos los cambios posibles del payload. Añadir checksum requeriría una revisión
del formato y no forma parte de v1.0.

## Protocolo de transporte para compresión

La cabecera del contenedor debe preceder a sus registros e incluye el tamaño
original completo. Para que la CPU procese bloques de hasta 128 bytes sin
almacenar el archivo completo en su RAM de 1 KiB, el flujo RX de compresión usa
este encuadre:

1. Tamaño original en 4 bytes, uint32 little-endian.
2. Para cada bloque, un byte de longitud (1–128) seguido por esos bytes
   originales.
3. Un byte de longitud cero que termina los bloques, seguido por EOF.

El anfitrión conoce el tamaño al abrir el archivo y añade solamente este
encuadre de transporte; no comprime, no construye tokens RLE ni elige RAW/RLE.
El firmware comprueba que las longitudes sumen el tamaño declarado y genera la
cabecera `.bc8` y sus registros. La descompresión recibe directamente los bytes
`.bc8` sin encuadre adicional y emite únicamente los bytes reconstruidos.

El runner alimenta las FIFO con backpressure, drena TX durante la simulación y
solo publica el archivo de salida cuando el firmware termina sin error.

## Uso con archivos y expansión posible

El formato almacena bytes, tamaño original, modos y registros de bloque; no
almacena el nombre original, la extensión, la ruta, el tipo MIME ni una
estructura de carpetas. El algoritmo no interpreta formatos de documento: un
PDF, TXT, imagen, ejecutable o archivo ZIP se procesa como una secuencia de
bytes. Para la CLI, la entrada debe ser un archivo regular; no se recorren
directorios. Una carpeta debe empaquetarse primero con otra herramienta
(por ejemplo ZIP o TAR); ByteCompress-8 puede comprimir ese archivo empaquetado,
pero solo devuelve sus bytes, y descomprimirlo no extrae la carpeta.

La decisión RAW/RLE descrita arriba solo limita el tamaño del payload de cada
bloque. Aun si todos los bloques quedan RAW, el contenedor conserva la cabecera
global de 11 bytes y 4 bytes de cabecera por bloque. Por eso archivos pequeños,
datos aleatorios o contenido ya comprimido pueden dar un `.bc8` mayor que el
original. RLE v1.0 busca repeticiones adyacentes de bytes; no suele aportar
mucho a PDF, JPEG, PNG, MP3, MP4, ZIP o formatos equivalentes que ya comprimen
su contenido. Para cifras de casos reales, consulta
[`audits/AUDIT_07_PERFORMANCE_VCD.md`](audits/AUDIT_07_PERFORMANCE_VCD.md).

Aunque Original Size admite hasta `0xFFFFFFFF` bytes, el runner actual lee el
archivo completo y mantiene buffers en memoria del anfitrión. Ese máximo del
campo no garantiza que una operación de varios gigabytes sea práctica o
posible en una máquina concreta.
