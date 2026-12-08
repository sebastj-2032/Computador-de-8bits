# CPU pipeline de ByteCompress-8: etapas y riesgos

**Estado**: implementado y validado en WSL 2 Ubuntu.
**Modulo**: `hardware/cpu/cpu.h` (`bc8::Cpu`).
**Pruebas**: `tests/unit/prueba_cpu.cpp` y `tests/unit/prueba_cpu_pipeline.cpp`.
**CPU multiciclo previa (histórica)**: [`history/CPU_PHASE6.md`](history/CPU_PHASE6.md).

## Organizacion

La CPU conserva un solo banco de registros, una ALU de 8 bits y memorias
Harvard externas. El pipeline es de dos etapas:

1. **Fetch/Decode (F/D)**: usa un PC de bus interno independiente del PC
   arquitectonico, obtiene el primer byte, determina la longitud variable,
   obtiene los bytes restantes y decodifica la instruccion. El paquete
   `{PC, longitud, bytes, instruccion}` queda en un registro interetapa de una
   entrada.
2. **Execute (EX)**: consume el paquete en orden y ejecuta la instruccion con
   la FSM multiciclo existente. Lecturas/escrituras de RAM, pila, subrutinas y
   E/S conservan sus estados dedicados. El PC arquitectonico se actualiza al
   completar la instruccion, no al prefetchear.

F/D puede buscar la instruccion siguiente mientras EX ejecuta la actual.
Cuando el registro interetapa esta ocupado, F/D se detiene hasta que EX acepte
el paquete. Las instrucciones no se ejecutan fuera de orden ni hay dos
instrucciones simultaneas en EX.

## Sincronizacion y riesgos

- **Longitud variable**: F/D obtiene un byte por ciclo y solo publica el
  paquete cuando tiene todos los bytes y el decodificador lo acepta (o cuando
  detecta un error que debe notificarse en orden).
- **Dependencias de datos**: el paquete interetapa conserva identificadores,
  no operandos leidos anticipadamente. EX no acepta la instruccion siguiente
  hasta que la actual completa sus escrituras; sus operandos se leen entonces
  del banco actualizado. Este interlock evita forwarding y stalls adicionales
  por registro.
- **Riesgos estructurales**: la organizacion Harvard separa fetch de accesos
  a RAM. EX serializa los accesos de datos, por lo que no hay contienda entre
  instrucciones de memoria.
- **Saltos**: los saltos condicionales se resuelven en EX. Si se toman, se
  invalida el paquete y cualquier fetch parcial secuencial, y F/D se reinicia
  en el destino. `CALL` y `RET` hacen lo mismo cuando el destino queda
  validado. No se usa prediccion.
- **HALT y errores**: detienen EX y descartan el estado prefetched; los
  errores conservan el PC de la instruccion que los produjo.

No se requiere forwarding ni un scoreboard general: la emision es en orden y
EX no admite una nueva instruccion hasta que la anterior haya comprometido
sus resultados. El modo serial, seleccionable al construir `Cpu` con
`pipeline_enabled=false`, desactiva el solapamiento y se usa solo como
referencia diferencial de pruebas; el modo normal es pipeline habilitado.

## Verificacion

`CpuTest` conserva la cobertura funcional de la Fase 6 y ahora ejecuta la CPU
con el pipeline habilitado: PC, ALU, LOAD/STORE, saltos, pila, CALL/RET, E/S,
errores y HALT.

`CpuPipelineTest` ejecuta el mismo programa con pipeline habilitado y
deshabilitado. Comprueba igualdad de registros, AR, SP, PC, banderas y RAM,
incluyendo dependencias consecutivas, LOAD seguido de CMP, salto tomado con
instruccion prefetched en la ruta descartada y STORE. En WSL 2 Ubuntu, el
programa de comparacion termino en 38 ciclos con pipeline y 62 ciclos en modo
serial.

## Limitaciones

- Es un pipeline de dos etapas con una sola entrada interetapa; no busca
  maximizar una instruccion por ciclo.
- Un salto vacia el paquete y los bytes parciales prefetched; no hay
  prediccion de saltos ni ejecucion especulativa de instrucciones.
- La CPU valida rangos y codificacion, pero no puede detectar por si sola un
  destino permitido que caiga dentro de otra instruccion. El ensamblador o un
  cargador futuro deben validar los inicios de instruccion.
- Los firmware de compresion/descompresion y el runner de archivos se integran
  sobre la CPU y `ByteStreamIO`; ver `guides/FINAL_VALIDATION.md`.
