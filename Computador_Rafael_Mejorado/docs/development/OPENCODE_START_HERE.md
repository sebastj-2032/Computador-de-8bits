# Guía actual de incorporación y desarrollo

## Estado real

ByteCompress-8 ya integra una CPU SystemC, ISA v2.1, pipeline de dos etapas
lógicas, memorias Harvard, ByteStreamIO, firmware `.bc8` y CLI. No reconstruyas
componentes existentes ni supongas que una característica planificada está
implementada. El estado y las limitaciones se mantienen en
[`../status/IMPLEMENTATION_STATUS.md`](../status/IMPLEMENTATION_STATUS.md).

## Invariantes de arquitectura

- Una sola CPU; no crear un segundo núcleo ni preparar multiprocesamiento.
- Datos de 8 bits, direcciones de 10 bits, memorias Harvard separadas de 1 KiB.
- GPR R0–R3, AR0/AR1, SP y PC conforme a la ISA vigente.
- Mantener RLE/RAW en firmware ejecutado por la CPU; el anfitrión gestiona
  archivos y transporte.
- No cambiar ISA ni decisiones arquitectónicas aprobadas sin autorización.

## Fuentes de verdad

- [Índice de documentación](../README.md).
- [Arquitectura](../ARCHITECTURE.md), [ISA](../ISA.md) y
  [registro de decisiones](../DECISIONS.md).
- [Pipeline](../CPU_PHASE7_PIPELINE.md),
  [ByteStreamIO](../BYTESTREAMIO_PHASE8.md) y
  [formato `.bc8`](../BC8_FORMAT.md).
- [Guía de compilación y pruebas](../guides/BUILD_AND_TEST_GUIDE.md).
- [Auditorías](../audits/README.md).

Los documentos bajo [`../history/`](../history/) son registros de fases
anteriores; no deben tratarse como descripciones del estado actual.

## Verificación

En Ubuntu/WSL, desde la raíz del proyecto:

```bash
cmake -S . -B build-linux
cmake --build build-linux -j2
ctest --test-dir build-linux --output-on-failure
./build-linux/bc8 --help
```

La suite vigente tiene 18 pruebas CTest. En Windows, usa WSL para ejecutar la
CLI si Smart App Control bloquea `build\bc8.exe`. La guía de compilación
documenta las dos sintaxis.
