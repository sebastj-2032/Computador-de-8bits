# Auditoría 4: interfaz de terminal y gestión segura de archivos

Actualización: 19 de noviembre de 2026  
Alcance: actualización de la auditoría inicial tras incorporar comandos
explícitos y seguridad de publicación de archivos. Las pruebas usan el runner
real y firmware ejecutado por la CPU SystemC.

## 1. Interfaz actual

El ejecutable y el target CMake se llaman `bc8`:

```text
bc8 compress --input <archivo> [--output <archivo.bc8>] [--trace <archivo.vcd>] [--replace]
bc8 decompress --input <archivo.bc8> [--output <archivo>] [--trace <archivo.vcd>] [--replace]
bc8 validate <archivo.bc8>
bc8 --help
bc8 --version
```

La ayuda que imprime `bc8 --help` está en español y describe las acciones y
las opciones:

- **`compress`** ejecuta el firmware compresor en la CPU SystemC. Sin
  `--output`, añade `.bc8` al nombre completo; por ejemplo,
  `foto.png` produce `foto.png.bc8`.
- **`decompress`** ejecuta el firmware descompresor en la CPU. Sin `--output`,
  quita el sufijo final `.bc8`; por ejemplo, `foto.png.bc8` produce
  `foto.png`. Si ese archivo ya existe porque se conservó el original, indica
  otro `--output` o usa `--replace` conscientemente.
- **`validate`** revisa la estructura de un `.bc8` en el anfitrión; no ejecuta
  la descompresión por CPU.
- **`--input`** indica el archivo que se procesa; es obligatorio para
  `compress` y `decompress`. **`--output`** permite elegir el destino.
- **`--trace`** crea una traza VCD en una ruta nueva; no sobrescribe una traza
  existente. El directorio indicado debe existir.
- **`--replace`** permite sustituir un destino existente y elimina la entrada
  solo después de que la CPU termine correctamente y se publique el resultado.
  Sin esta opción, un destino existente se rechaza y el archivo de entrada se
  conserva.

La entrada y la salida siempre deben ser archivos distintos, incluso con
`--replace`. Esta opción es destructiva respecto de la entrada tras una
operación exitosa; no la uses si quieres conservarla. Las rutas con espacios
deben citarse según la terminal.

El ejecutable no se instala como comando global ni se agrega al `PATH`.
En la configuración verificada, el binario Linux está en
`build-linux/bc8`. Desde la raíz del proyecto debe invocarse como
`./build-linux/bc8 --help`; desde el directorio `build-linux`, como
`./bc8 --help`. Por eso, escribir solo `bc8` desde otra carpeta produce
“command not found”.

### 1.1 Elegir terminal y preparar la compilación

Hay dos formas de trabajar desde Windows:

1. **PowerShell con el ejecutable Windows**, si se compiló `build\\bc8.exe` y
   Windows permite ejecutarlo. En este equipo Smart App Control (SAC) bloqueó
   ese ejecutable, por lo que esta opción no se pudo usar para operar.
2. **Ubuntu/WSL**, opción recomendada y verificada. Se puede abrir el perfil
   Ubuntu (WSL) en VS Code o escribir `wsl.exe` en PowerShell para entrar a
   Bash. Una vez que el prompt cambie a uno Linux, ejecutar:

```bash
cd "/mnt/c/Users/herna/c++ projects/Arquitectura/Computador_Rafael_Mejorado/Computador_Rafael_Mejorado"
cmake -S . -B build-linux
cmake --build build-linux --target bc8
```

En Linux nativo, el mismo procedimiento aplica, pero `cd` debe apuntar a la
ruta donde se clonó el proyecto. El target CMake es `bc8`; el archivo
generado es `bc8`. Para ejecutar desde la raíz del proyecto se antepone
`./build-linux/`. No se necesita ni se ha configurado un comando global `bc8`.

En PowerShell nativo, los ejemplos de operación de abajo usan
`.\build\bc8.exe` desde la raíz de Windows. Si se está en `build`, usar
`.\bc8.exe`. La compilación Windows se prepara siguiendo la sección
“Compilación Manual en Windows (MSYS2 MinGW-w64)” de
[`BUILD_AND_TEST_GUIDE.md`](../guides/BUILD_AND_TEST_GUIDE.md). Si SAC muestra un
bloqueo, no es un error de sintaxis de la CLI: entrar en WSL y ejecutar
`./build-linux/bc8` allí. No se puede invocar el ELF Linux directamente desde
PowerShell.

### 1.2 Comandos detallados en PowerShell de Windows

Primero abre PowerShell y sitúate en la carpeta del proyecto. `-LiteralPath`
preserva los espacios y caracteres especiales de la ruta:

```powershell
Set-Location -LiteralPath 'C:\Users\herna\c++ projects\Arquitectura\Computador_Rafael_Mejorado/Computador_Rafael_Mejorado'
```

Los siguientes comandos asumen que `entrada.bin` ya existe en esa carpeta.
Usa `&` (operador de invocación de PowerShell) antes de la ruta del ejecutable:

```powershell
# Ayuda y versión
& '.\build\bc8.exe' --help
& '.\build\bc8.exe' --version

# Comprimir; crea entrada.bin.bc8 y conserva entrada.bin
& '.\build\bc8.exe' compress --input '.\entrada.bin'

# Comprimir indicando destino y una traza VCD nueva
& '.\build\bc8.exe' compress --input '.\entrada.bin' `
  --output '.\salida.bc8' --trace '.\build\compresion.vcd'

# Validar el contenedor (un único argumento posicional, sin --input)
& '.\build\bc8.exe' validate '.\salida.bc8'

# Descomprimir a otro nombre para conservar el original y el contenedor
& '.\build\bc8.exe' decompress --input '.\salida.bc8' `
  --output '.\reconstruido.bin' --trace '.\build\descompresion.vcd'

# Comparar los bytes reconstruidos con el archivo original (Windows)
cmd.exe /c 'fc /b ".\entrada.bin" ".\reconstruido.bin"'

# Reemplazar: usar solo si se autoriza retirar la entrada tras el éxito
& '.\build\bc8.exe' compress --input '.\entrada.bin' --replace
& '.\build\bc8.exe' decompress --input '.\salida.bc8' `
  --output '.\reconstruido.bin' --replace
```

En PowerShell, una ruta con espacios también se encierra entre comillas:

```powershell
& '.\build\bc8.exe' compress --input '.\mis archivos\entrada original.bin' `
  --output '.\mis archivos\salida.bc8'
```

Los destinos (`salida.bc8`, `reconstruido.bin`) y las trazas deben ser nuevos
si no se usa `--replace` para los destinos. El directorio indicado debe existir.
La traza debe tener una ruta que todavía no exista. `--replace` no significa
“solo sobrescribir”: autoriza sustituir el destino **y**, tras completar y
publicar correctamente el resultado, eliminar el archivo de entrada.

### 1.3 Comandos detallados en Ubuntu/WSL o Linux

En Ubuntu/WSL, primero entra a la carpeta del proyecto (en WSL, la unidad
`C:` se encuentra bajo `/mnt/c`):

```bash
cd "/mnt/c/Users/herna/c++ projects/Arquitectura/Computador_Rafael_Mejorado/Computador_Rafael_Mejorado"
```

En Linux nativo reemplaza esa ruta por la ruta real del proyecto. Desde la raíz,
usa `./build-linux/bc8` como prefijo del ejecutable:

```bash
# Ayuda y versión
./build-linux/bc8 --help
./build-linux/bc8 --version

# Comprimir; crea entrada.bin.bc8 y conserva entrada.bin
./build-linux/bc8 compress --input "./entrada.bin"

# Comprimir indicando destino y una traza VCD nueva
./build-linux/bc8 compress --input "./entrada.bin" \
  --output "./salida.bc8" --trace "./build-linux/compresion.vcd"

# Validar el contenedor (un único argumento posicional, sin --input)
./build-linux/bc8 validate "./salida.bc8"

# Descomprimir a otro nombre para conservar el original y el contenedor
./build-linux/bc8 decompress --input "./salida.bc8" \
  --output "./reconstruido.bin" --trace "./build-linux/descompresion.vcd"

# Comparar byte por byte en Linux/WSL
cmp "./entrada.bin" "./reconstruido.bin"

# Reemplazar: usar solo si se autoriza retirar la entrada tras el éxito
./build-linux/bc8 compress --input "./entrada.bin" --replace
./build-linux/bc8 decompress --input "./salida.bc8" \
  --output "./reconstruido.bin" --replace
```

Los espacios se protegen con comillas dobles en Bash:

```bash
./build-linux/bc8 compress \
  --input "./mis archivos/entrada original.bin" \
  --output "./mis archivos/salida.bc8"
```

También se puede entrar al directorio de compilación con
`cd build-linux` y usar `./bc8` en lugar de `./build-linux/bc8`. Si se está en
PowerShell, primero ejecutar `wsl.exe`; después de entrar a Bash, usar las
rutas y comandos Linux anteriores. No mezclar rutas PowerShell como
`C:\...` dentro de Bash ni rutas Linux como `/mnt/c/...` en el ejecutable
nativo de Windows.

### 1.4 Si aparece “bc8 no se reconoce” o “command not found”

- En **PowerShell**, comprueba que la carpeta actual sea la raíz del proyecto
  con `Get-Location` y que exista el binario con
  `Test-Path '.\build\bc8.exe'`. Invócalo como
  `& '.\build\bc8.exe' --help`; `bc8 --help` por sí solo no funcionará porque
  no se instaló en el `PATH`.
- En **Bash**, comprueba la carpeta actual con `pwd` y el binario con
  `ls -l build-linux/bc8`. Desde la raíz usa
  `./build-linux/bc8 --help`; desde `build-linux` usa `./bc8 --help`.
- Si en Windows aparece un mensaje de bloqueo de SAC al intentar
  `.\build\bc8.exe`, abre WSL con `wsl.exe`, navega a
  `/mnt/c/Users/herna/c++ projects/Arquitectura/Computador_Rafael_Mejorado/Computador_Rafael_Mejorado` y usa el
  comando Linux `./build-linux/bc8 --help`.
- Si el archivo ejecutable no existe, configura y compila el target siguiendo
  los comandos WSL de la sección 1.1. Para compilar el binario nativo Windows,
  sigue la sección “Compilación Manual en Windows (MSYS2 MinGW-w64)” de
  [`BUILD_AND_TEST_GUIDE.md`](../guides/BUILD_AND_TEST_GUIDE.md).

Sin `--output`, compresión añade `.bc8` al nombre completo de entrada:
`archivo.bin` → `archivo.bin.bc8`. Descompresión requiere que el nombre termine
en `.bc8` y elimina ese sufijo: `archivo.bin.bc8` → `archivo.bin`.

Los directorios de destino deben existir. La opción de traza crea un VCD que
contiene señales de CPU, memoria y ByteStreamIO.

`bc8 validate` ejecuta la validación estructural en el anfitrión; no es una
descompresión en CPU. Para descomprimir con firmware, se debe usar `bc8
decompress`.

## 2. Semántica de salida y protección de datos

- Sin `--replace`, se rechaza cualquier destino existente. El archivo de
  entrada se conserva.
- La entrada y la salida equivalentes se rechazan siempre, incluso con
  `--replace`.
- Con `--replace`, el usuario autoriza reemplazar un destino existente. El
  resultado se escribe primero en un temporal exclusivo en el mismo directorio,
  se completa y valida, y se publica mediante reemplazo/movimiento atómico del
  mismo sistema de archivos. Solo después se vuelve a leer el original para
  verificar que no cambió y se elimina.
- Si la simulación, validación, escritura, publicación o comprobación de la
  entrada falla antes de eliminarla, el original no se borra. Si no puede
  eliminarse después de publicar, la operación informa que el resultado quedó
  creado y que la entrada no fue retirada.
- Los temporales de salida y traza se eliminan al fallar la operación. Una
  traza ya publicada puede quedar si posteriormente falla la publicación del
  resultado; ese caso se informa.
- Se rechazan destinos simbólicos y las entradas simbólicas no se procesan con
  `--replace`. La ruta de traza debe ser nueva y no puede aliasar entrada o
  salida.
- Un archivo bloqueado, permisos insuficientes o un sistema de archivos que no
  admita la operación atómica causan error; la entrada se mantiene.

Las operaciones del SO son atómicas dentro del mismo directorio en POSIX
(`link` exclusivo para no reemplazar y `rename` para reemplazo) y se usan
operaciones de movimiento/reemplazo del sistema en Windows. No se promete
transaccionalidad ante fallos físicos del almacenamiento ni ante manipulación
concurrente del directorio por otro proceso; antes de retirar la entrada se
detecta al menos un cambio de contenido ocurrido durante la simulación.

## 3. Responsabilidad del runner y ejecución de CPU

`bc8` conserva la división funcional previa:

- La CPU ejecuta los programas firmware que reciben bytes, procesan RLE/RAW y
  producen o consumen el contenedor.
- ByteStreamIO transporta las FIFO con backpressure.
- El anfitrión lee/escribe archivos, prepara el framing de entrada de
  compresión, alimenta/drena las FIFO, valida estructura y publica los
  resultados temporales.
- El anfitrión no comprime ni descomprime el payload.

La escritura temporal y el manejo de rutas están en
[`bc8_cli_files.h`](../../tools/cli_archivos.h). El ensamblado y la simulación
continúan en [`ejecutor_bc8.cpp`](../../tools/ejecutor_bc8.cpp), que crea la CPU,
InstructionMemory, DataMemory y ByteStreamIO y avanza SystemC por ciclos.
`bc8 validate` comparte el validador de formato, pero no sustituye al firmware.

## 4. Pruebas ejecutadas

La prueba CTest `CliFileSafetyTest` usa rutas con espacios y verifica:

- `--help`, `--version` y `validate`.
- Compresión normal con destino deducido, traza VCD, ciclos reportados y
  conservación de la entrada.
- Descompresión normal con destino deducido y comparación byte por byte.
- Rechazo de destino existente sin `--replace`, comprobando que su contenido
  no cambie.
- Rechazo de entrada y salida equivalentes, incluso con `--replace`.
- Compresión `--replace`: publica `.bc8` y retira la entrada solo tras éxito.
- Descompresión `--replace`: reemplaza el destino autorizado, compara el
  contenido reconstruido y retira el `.bc8` solo tras éxito.
- Round-trip de archivo vacío y archivo de 2 KiB, mayor que la RAM de datos.
- Rechazo de `.bc8` inválido durante la ejecución de CPU, verificando que el
  contenedor de entrada sobrevive y no se publica el resultado.
- Error de directorio de salida ausente, archivo de entrada inexistente y
  limpieza de temporales.

El comando focalizado fue:

```bash
ctest --test-dir build-linux -R CliFileSafetyTest --output-on-failure
```

Resultado: **1/1 aprobada**. La prueba ejecuta `bc8 compress` y `bc8 decompress`
reales; comprueba el informe de ciclos de CPU y compara los resultados. La
regresión completa posterior a esta actualización aprobó **18/18** pruebas.

Además, se ejecutó manualmente el round-trip en WSL con una ruta de directorio
y nombres con espacios, generando también una traza:

- Entrada repetitiva: 40 bytes.
- Compresión por CPU: 4.781 ciclos; contenedor de 17 bytes; ratio 0,425.
- Descompresión por CPU: 4.042 ciclos; salida de 40 bytes.
- `cmp` terminó sin diferencias; `bc8 validate` informó un bloque válido.

El target `bc8` compiló también con MinGW/Windows. La ejecución de
`bc8.exe --version` fue bloqueada por la directiva de Control de Aplicaciones
de Windows (SAC) de este entorno; por ello, el comportamiento de ejecución
nativa Windows no se certifica aquí.

## 5. Errores y resultados que ve el usuario

En éxito, la CLI informa modo, tamaño del firmware, ciclos, tiempo simulado,
tiempo de pared, bytes de entrada/salida, destino y si la entrada se conservó
o se eliminó. Si se pidió VCD, indica también su ubicación.

En fallo, emite una razón en `stderr` y un código distinto de cero. Para
`--replace`, las rutas de fallo notifican que la entrada no fue retirada. Los
destinos existentes, equivalencia de rutas, entradas inválidas, errores de
permisos/publicación y operaciones de CPU fallidas se distinguen con mensajes
descriptivos.

Ejemplo reproducible desde la raíz del proyecto en WSL/Linux:

```bash
cmake -S . -B build-linux
cmake --build build-linux --target bc8
./build-linux/bc8 --help
./build-linux/bc8 compress --input "entrada con espacios.bin" \
  --trace "build-linux/compress trace.vcd"
./build-linux/bc8 validate "entrada con espacios.bin.bc8"
./build-linux/bc8 decompress --input "entrada con espacios.bin.bc8" \
  --output "reconstruido.bin"
cmp "entrada con espacios.bin" "reconstruido.bin"
```

Si existe el destino `entrada con espacios.bin.bc8`, compresión sin `--replace`
se detiene sin cambiarlo. Para reemplazar el archivo original después de una
compresión correcta:

```bash
./build-linux/bc8 compress --input "entrada con espacios.bin" --replace
```

En ese último caso se crea `entrada con espacios.bin.bc8`; el original se
elimina únicamente después de publicar el contenedor validado.

## 6. Herramientas y límites de plataforma

- El target CMake y el ejecutable generado se llaman `bc8` (o `bc8.exe` en
  Windows).
- La validación estructural se realiza con `bc8 validate <archivo.bc8>`; el
  antiguo ejecutable independiente `bc8_validate` se retiró.
- `simulacion_bc8` sigue siendo una demo fija sin operaciones de archivos.
- Se comprobó la ejecución de CLI en WSL/Linux. La compilación Windows puede
  producir `bc8.exe`; esa ruta nativa no se validó en esta modificación.
- El runner carga el archivo completo en memoria anfitriona; no implementa
  entrada/salida streaming.
- No hay copia de respaldo de un destino preexistente reemplazado con
  `--replace`. La opción constituye autorización explícita para sustituirlo.
- Las garantías de durabilidad frente a pérdida súbita de energía dependen del
  sistema de archivos y no equivalen a una transacción con backup.

## 7. Conclusión

La CLI ahora ofrece los comandos explícitos solicitados y protege por defecto
contra sobrescrituras, rutas equivalentes y temporales incompletos. `--replace`
publica el resultado antes de retirar el original, y los tests verifican la
supervivencia de entradas frente a fallos de CPU y rutas. La compresión y
descompresión siguen ejecutándose mediante firmware en la CPU SystemC; no se
alteraron ISA, firmware ni hardware.

## 8. Tipos de archivos y carpetas

`compress` acepta **archivos regulares** y procesa sus bytes sin comprobar la
extensión ni interpretar el formato. Esto incluye `.txt`, PDF, imágenes,
audio, video, ejecutables, bases de datos y otros archivos legibles. Que el
archivo sea aceptado no significa que vaya a reducirse: el algoritmo vigente
es RLE por runs de bytes repetidos, no un compresor general para texto,
documentos o formatos multimedia.

| Entrada | ¿Se puede procesar? | Qué esperar |
|---|---|---|
| `.txt`, código, CSV o JSON | Sí | Se comprime si tiene suficientes bytes consecutivos repetidos. Palabras repetidas separadas por otros caracteres no son detectadas como runs; lo habitual es que el bloque se almacene RAW. |
| PDF | Sí | Se trata como bytes, no se parsean páginas ni objetos. Muchos PDF ya contienen streams comprimidos; pueden quedar RAW y el `.bc8` crecer por sus cabeceras. Un PDF con contenido repetitivo sin comprimir sí podría beneficiarse. |
| `.jpg`, `.png`, `.mp3`, `.mp4`, `.zip`, `.7z`, `.gz` u otro archivo ya comprimido | Sí | No se vuelve a entender ni descomprimir ese formato. Normalmente habrá pocos runs útiles y el contenedor puede ser mayor. También se puede comprimir un `.bc8`, pero normalmente no aporta beneficio. |
| Archivo vacío | Sí | Produce un `.bc8` de 11 bytes, mayor que la entrada de cero bytes. |
| Carpeta, incluso con subcarpetas | **No, directamente** | La CLI comprueba que la entrada sea un archivo regular y rechaza directorios; no recorre, no empaqueta ni conserva jerarquías. |
| Dispositivo, FIFO o entrada no regular | **No** | La verificación de ruta de la CLI requiere un archivo regular legible. |

Para procesar una carpeta, primero crea un archivo ZIP/TAR con una herramienta
externa y luego comprime ese archivo, por ejemplo:

```bash
zip -r "proyecto.zip" "proyecto/"
./build-linux/bc8 compress --input "proyecto.zip"
```

La descompresión por CPU recupera el archivo `proyecto.zip`; la extracción de
sus archivos y subcarpetas es un paso separado. `.bc8` no conserva el nombre ni
la ruta de la entrada, solo los bytes y metadatos de su propio formato. Al
descomprimir, el destino se deduce quitando `.bc8` o se elige con `--output`.
Para más detalle sobre RAW/RLE y por qué el resultado puede crecer, consulta
[`BC8_FORMAT.md`](../BC8_FORMAT.md) y
[`AUDIT_03_COMPRESSION_ENGINE.md`](AUDIT_03_COMPRESSION_ENGINE.md).

El formato limita Original Size a 4.294.967.295 bytes, pero no es una promesa
de que un archivo de ese tamaño pueda procesarse: el runner actual carga la
entrada completa y crea buffers en memoria del anfitrión. La memoria disponible
y el sistema operativo imponen límites prácticos adicionales.
