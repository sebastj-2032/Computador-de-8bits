# Fase 8: periférico ByteStreamIO

> **Alcance de fase**: esta página documenta el diseño y las pruebas propias
> del periférico en la Fase 8. La afirmación histórica de la sección final sobre
> la ausencia del runner/firmware ya no aplica; la integración actual está en
> [FINAL_VALIDATION.md](guides/FINAL_VALIDATION.md) y el estado vigente en
> [IMPLEMENTATION_STATUS.md](status/IMPLEMENTATION_STATUS.md).

## Alcance e implementación

`bc8::ByteStreamIO` implementa un periférico de E/S aislada para transportar
bytes entre la CPU y un anfitrión. No abre archivos ni ejecuta compresión: el
anfitrión es responsable de leer/escribir archivos y alimentar/recoger los
bytes. La CPU accede al periférico mediante las instrucciones `IN` y `OUT` ya
definidas por la ISA; el mapa de puertos usa el campo inmediato `port8`.

El periférico tiene FIFO RX y TX independientes de 16 bytes. La CPU consulta
el estado mediante polling. Las transferencias no esperan: una lectura RX
vacía devuelve cero y marca error; una escritura TX llena no encola el byte y
marca error. El anfitrión puede consultar capacidad disponible mediante el
resultado de `host_push_rx` y `host_pop_tx`, que permite aplicar backpressure
sin descartar bytes.

## Mapa de puertos

| Puerto | Nombre | `IN` | `OUT` |
|---|---|---|---|
| `0x00` | RX_DATA | Lee y consume el byte frontal; si RX está vacía, devuelve `0` y activa RX_ERROR. | Puerto inválido: activa TX_ERROR. |
| `0x01` | TX_DATA | Puerto inválido: devuelve `0` y activa RX_ERROR. | Encola un byte si hay espacio; si está llena, descarta esa transferencia y activa TX_ERROR. |
| `0x02` | STATUS | Devuelve el estado; no altera las colas. | Escribe unos para limpiar RX_ERROR (bit 3) y/o TX_ERROR (bit 4). |

Bits devueltos por `IN STATUS`:

| Bit | Nombre | Significado |
|---:|---|---|
| 0 | RX_READY | Hay al menos un byte disponible en RX. |
| 1 | TX_READY | TX tiene al menos una posición libre. |
| 2 | RX_EOF | El anfitrión indicó EOF y RX ya no contiene bytes. |
| 3 | RX_ERROR | Error sticky de lectura/puerto RX; se limpia escribiendo `1` en este bit. |
| 4 | TX_ERROR | Error sticky de escritura/puerto TX; se limpia escribiendo `1` en este bit. |

RX_EOF no se activa mientras queden bytes pendientes. EOF impide nuevas
inyecciones RX hasta reset. Los errores se conservan hasta que el software los
limpia explícitamente o se reinicia el periférico. El reset activo alto vacía
ambas FIFO y limpia EOF y errores.

## Contrato temporal

La lectura del bus de CPU es combinacional durante `IN`: RX_DATA presenta el
byte frontal antes del flanco de confirmación, y el periférico consume ese byte
en el flanco de subida en que `cpu_read_enable` está activo. STATUS también se
presenta combinacionalmente y no consume datos. Las escrituras `OUT` se
muestrean y aplican en el flanco de subida. La CPU conserva el dato leído para
su etapa de commit; el resto del comportamiento multiciclo/pipeline permanece
sin cambios.

## Interfaz anfitrión

La API síncrona del módulo ofrece:

- `host_push_rx(byte)`: encola un byte si RX tiene espacio y no se ha marcado
  EOF; devuelve `false` sin descartarlo si no puede aceptarlo. El anfitrión
  debe conservar el byte y reintentar después.
- `host_end_input()`: marca EOF; STATUS notificará RX_EOF cuando la cola se
  vacíe.
- `host_pop_tx(byte&)`: extrae un byte TX, o devuelve `false` si TX está vacía.
- `host_report_rx_error()` / `host_report_tx_error()`: notifican errores
  originados en el anfitrión; se reflejan en los bits sticky correspondientes.
- `rx_size()` / `tx_size()` y `status()`: consultan ocupación y estado para
  coordinación del entorno de simulación.

El anfitrión debe drenar TX y alimentar RX entre avances del kernel de
simulación (por ejemplo, entre llamadas a `sc_start`). La API no gestiona
archivos, hilos concurrentes ni un event loop externo.

## Verificación y límites

`ByteStreamIOTest` cubre bytes individuales y secuencias, estados vacía/llena,
backpressure, lectura/escritura alternadas, transferencias mayores que la
capacidad, EOF y errores RX/TX. `ByteStreamIOCpuIntegrationTest` verifica
`IN`/`OUT`, el mapa de puertos y el estado leído por la CPU segmentada.

En la Fase 8 el programa de demostración aún era aritmético y no existía el
runner de archivos. En las fases posteriores se añadieron `bc8`, los
firmware `.bc8` ejecutados por la CPU y la transferencia anfitrión
ByteStreamIO descrita en [la validación final](guides/FINAL_VALIDATION.md).
