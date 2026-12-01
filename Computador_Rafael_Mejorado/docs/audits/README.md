# Auditorías

| Informe | Alcance y vigencia |
|---|---|
| [Auditoría 1: inventario](AUDIT_01_PROJECT_INVENTORY.md) | Inventario inicial previo a las mejoras de CLI; sus conteos y clasificación son una captura histórica. |
| [Auditoría 2: arquitectura](AUDIT_02_COMPUTER_ARCHITECTURE.md) | Trazado de CPU/pipeline y pruebas ejecutadas en esa fecha; los resultados 17/17 son históricos. |
| [Auditoría 3: motor de compresión](AUDIT_03_COMPRESSION_ENGINE.md) | Demuestra que el firmware RLE/RAW se ejecuta en CPU; pruebas y métricas de los casos temporales auditados. |
| [Auditoría 4: uso de terminal](AUDIT_04_TERMINAL_USAGE.md) | Guía vigente de CLI, comandos PowerShell/WSL/Linux y comportamiento de archivos. |
| [Auditoría 5: formato y robustez](AUDIT_05_FORMAT_ROBUSTNESS.md) | Contraste de `.bc8` v1.0, round-trips por CPU, rechazos de entradas malformadas y límites de integridad. |
| [Auditoría 6: cumplimiento académico](AUDIT_06_ACADEMIC_COMPLIANCE.md) | Matriz de 58 requisitos, evidencia técnica, integración binúcleo y aspectos académicos no verificables. |
| [Auditoría 7: rendimiento y VCD](AUDIT_07_PERFORMANCE_VCD.md) | Ciclos, tiempos simulados y del anfitrión, benchmarks repetibles y validación de señales registradas en VCD. |

Para el estado actual del código y la suite, consulta
[`../status/IMPLEMENTATION_STATUS.md`](../status/IMPLEMENTATION_STATUS.md).
Las auditorías 1–3 preservan observaciones reales de su momento; no reemplazan
el estado actual ni deben leerse como resultados de una regresión reciente.
