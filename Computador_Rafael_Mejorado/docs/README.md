# Documentación de ByteCompress-8

Este directorio es la fuente de documentación del proyecto. El
[`README.md`](../README.md) de la raíz es la entrada rápida; este índice separa
la especificación vigente, el uso, el estado, las auditorías y los registros
históricos.

## Para comenzar

- [Guía de compilación y pruebas](guides/BUILD_AND_TEST_GUIDE.md): Windows
  nativo, PowerShell, Ubuntu/WSL y Linux.
- [Estado actual de implementación](status/IMPLEMENTATION_STATUS.md):
  componentes, pruebas, limitaciones y capacidades ausentes.
- [Guía de incorporación para desarrollo](development/OPENCODE_START_HERE.md).
- [Estructura actual del proyecto](reference/PROJECT_STRUCTURE.md).

## Especificación y diseño vigentes

- [Arquitectura](ARCHITECTURE.md): CPU, buses, memorias y organización general.
- [ISA](ISA.md) y [especificación completa de ISA variable](ISA_PHASE5_VARIABLE.md).
- [Registro de decisiones arquitectónicas](DECISIONS.md).
- [Formato `.bc8` v1.0](BC8_FORMAT.md).
- [Pipeline de CPU](CPU_PHASE7_PIPELINE.md).
- [Periférico ByteStreamIO](BYTESTREAMIO_PHASE8.md).

## Guías y validación

- [Validación e integración final](guides/FINAL_VALIDATION.md): resultados
  medidos, casos probados, procedimiento de demostración y limitaciones.

## Auditorías

El [índice de auditorías](audits/README.md) distingue los informes históricos
de los documentos actualizados para la CLI actual.

## Historial

Los documentos de fases cerradas, decisiones supersedidas y transferencias
antiguas están en [`history/`](history/). Son evidencia del estado en la fecha
indicada, no especificaciones vigentes. En caso de contradicción, prevalecen
los documentos de diseño actuales, el estado actual y el código/pruebas.
