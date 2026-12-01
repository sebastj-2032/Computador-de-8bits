# Estado actual de ByteCompress-8

**Verificado:** 19 de noviembre de 2026  
**Entorno de ejecución verificado:** Ubuntu/WSL 2, GCC y SystemC 3.0.2  
**Versión de la CLI:** 0.1.0

## Resumen

ByteCompress-8 es una computadora virtual SystemC de 8 bits con **una sola
CPU**, organización Harvard, memorias de instrucciones y datos de 1 KiB,
direcciones de 10 bits, ISA variable v2.1, pipeline F/D–EX y periférico
ByteStreamIO. La CLI `bc8` carga firmware de compresión/descompresión y lo
ejecuta en la CPU; el anfitrión gestiona archivos, transporte, validación
estructural y publicación segura de resultados.

## Estado de componentes

| Componente | Estado actual | Evidencia / límite |
|---|---|---|
| CPU `bc8::Cpu` y control | Implementado y probado | Una instancia; FSM multiciclo en Execute. |
| Pipeline | Implementado y probado | Dos etapas lógicas F/D–EX, buffer inter-etapa; sin forwarding ni predicción. La prueba comparativa observó 38 ciclos segmentados y 62 seriales para su programa de referencia. |
| Registros y ALU | Implementados y probados | R0–R3 de 8 bits, AR0–AR1/SP/PC de 10 bits. ALU genera Z/C/N; V está reservado y no se genera en la ruta efectiva. |
| Memorias | Implementadas y probadas | Harvard, 1 KiB de instrucciones y 1 KiB de datos. El mapa de regiones no es una MMU ni impone protección por permisos. |
| ISA y ensamblador | Implementados y probados | ISA v2.1, instrucciones de 1/2/3 bytes, decodificador y validación de destinos por el ensamblador. |
| ByteStreamIO | Implementado y probado | FIFO RX/TX de 16 bytes, polling, EOF, errores y backpressure. |
| Firmware `.bc8` | Implementado y probado en CPU | Compresión RLE/RAW y descompresión por bloques. El host no calcula tokens ni elige RAW/RLE. |
| Formato `.bc8` | Implementado y validado | Formato v1.0. No incluye checksum. |
| CLI y runner | Implementados y probados | `compress`, `decompress`, `validate`, `--help`, `--version`, trazas VCD y gestión segura con `--replace`. |
| Cargador general de imágenes | No disponible como CLI independiente | El runner ensambla y carga sus firmware integrados; no ofrece un comando para cargar cualquier imagen de usuario. |
| Interrupciones, MMU, caché y DMA | Ausentes | No forman parte de la implementación actual. |
| Arbitraje multi-maestro y multiprocesador | Ausentes por diseño | La arquitectura conserva una CPU y memorias Harvard sin múltiples maestros. |

## Verificación más reciente

Se ejecutaron desde WSL, en la raíz del proyecto:

```bash
cmake --build build-linux -j2
ctest --test-dir build-linux --output-on-failure
./build-linux/bc8 --version
```

La compilación terminó correctamente y CTest aprobó **18/18**:

1. `SanityTest`
2. `SystemCEnvIntegrationTest`
3. `FullAdderTest`
4. `RippleCarryAdder8Test`
5. `Adder8Test`
6. `RegisterBankTest`
7. `MemoriesTest`
8. `Alu8Test`
9. `DecoderTest`
10. `CpuTest`
11. `CpuAddressRegisterIncrementTest`
12. `Bc8FormatTest`
13. `CompressorFirmwareTest`
14. `DecompressorFirmwareTest`
15. `CpuPipelineTest`
16. `ByteStreamIOTest`
17. `ByteStreamIOCpuIntegrationTest`
18. `CliFileSafetyTest`

La CLI respondió `ByteCompress-8 0.1.0`. La prueba de seguridad de archivos
cubre round-trip ejecutado por CPU, destinos existentes, `--replace`,
entradas/salidas equivalentes, rutas con espacios, archivos vacíos y grandes,
y conservación de la entrada ante fallos.

La ejecución nativa de `bc8.exe` en Windows no está certificada en este equipo:
Smart App Control bloqueó el binario local. La ruta comprobada para ejecutar
la CLI en Windows es Ubuntu/WSL. La guía ofrece también la sintaxis nativa
condicionada a que Windows permita ejecutar el `.exe`.

## Límites conocidos

- El runner lee el archivo completo en memoria anfitriona; no proporciona un
  servicio de archivo streaming.
- La RAM simulada de datos es de 1 KiB; el firmware procesa por bloques, con
  buffers de hasta 128 bytes.
- `.bc8` v1.0 detecta errores estructurales y truncamientos, pero no toda
  alteración de payload que siga siendo estructuralmente válida.
- La codificación RLE es correcta, pero la agrupación de literales no es óptima
  para todos los patrones.
- La simulación es mucho más lenta que una implementación nativa; los ciclos
  miden trabajo simulado, no rendimiento físico.
- La operación `--replace` conserva el original si hay un fallo antes de
  publicar; no sustituye una copia de respaldo frente a fallos físicos del
  almacenamiento o cambios concurrentes externos.

## Fuentes de detalle

- [Validación final y métricas](../guides/FINAL_VALIDATION.md).
- [Auditoría del flujo de compresión](../audits/AUDIT_03_COMPRESSION_ENGINE.md).
- [CLI por plataforma](../audits/AUDIT_04_TERMINAL_USAGE.md).
- [Arquitectura](../ARCHITECTURE.md), [ISA](../ISA.md) y
  [formato `.bc8`](../BC8_FORMAT.md).
