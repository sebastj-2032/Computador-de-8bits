# ==============================================================================
# Suite de pruebas automatizadas para ByteCompress-8
# ==============================================================================

# ------------------------------------------------------------------------------
# Fase 1: Pruebas de Infraestructura y Kernel SystemC
# ------------------------------------------------------------------------------
# Prueba unitaria de tipos y especificaciones basicas
add_executable(prueba_tipos unit/prueba_tipos.cpp)
target_link_libraries(prueba_tipos PRIVATE SystemC::systemc)
target_include_directories(prueba_tipos PRIVATE ${CMAKE_SOURCE_DIR})
add_test(NAME SanityTest COMMAND prueba_tipos)

# Prueba de integracion de simulacion y kernel SystemC
add_executable(prueba_entorno_systemc integration/prueba_entorno_systemc.cpp)
target_link_libraries(prueba_entorno_systemc PRIVATE SystemC::systemc)
target_include_directories(prueba_entorno_systemc PRIVATE ${CMAKE_SOURCE_DIR})
add_test(NAME SystemCEnvIntegrationTest COMMAND prueba_entorno_systemc)

# ------------------------------------------------------------------------------
# Fase 2: Fundamentos Digitales y Componentes Aritmeticos
# ------------------------------------------------------------------------------
# Prueba unitaria del sumador completo de 1 bit
add_executable(prueba_sumador_completo unit/prueba_sumador_completo.cpp)
target_link_libraries(prueba_sumador_completo PRIVATE SystemC::systemc)
target_include_directories(prueba_sumador_completo PRIVATE ${CMAKE_SOURCE_DIR})
add_test(NAME FullAdderTest COMMAND prueba_sumador_completo)

# Prueba unitaria del sumador estructural de 8 bits (8 celdas)
add_executable(prueba_sumador_acarreo unit/prueba_sumador_acarreo.cpp)
target_link_libraries(prueba_sumador_acarreo PRIVATE SystemC::systemc)
target_include_directories(prueba_sumador_acarreo PRIVATE ${CMAKE_SOURCE_DIR})
add_test(NAME RippleCarryAdder8Test COMMAND prueba_sumador_acarreo)

# Prueba unitaria del sumador funcional y banderas Z, C, N, V
add_executable(prueba_sumador_8bits unit/prueba_sumador_8bits.cpp)
target_link_libraries(prueba_sumador_8bits PRIVATE SystemC::systemc)
target_include_directories(prueba_sumador_8bits PRIVATE ${CMAKE_SOURCE_DIR})
add_test(NAME Adder8Test COMMAND prueba_sumador_8bits)

# ------------------------------------------------------------------------------
# Fase 3: Sistema de Almacenamiento (Registros y Memorias Harvard)
# ------------------------------------------------------------------------------
# Prueba unitaria del banco de registros (R0-R3, AR0, AR1, SP, PC, banderas)
add_executable(prueba_banco_registros unit/prueba_banco_registros.cpp)
target_link_libraries(prueba_banco_registros PRIVATE SystemC::systemc)
target_include_directories(prueba_banco_registros PRIVATE ${CMAKE_SOURCE_DIR})
add_test(NAME RegisterBankTest COMMAND prueba_banco_registros)

# Prueba unitaria de memorias Harvard (1 KiB Instr / 1 KiB Datos)
add_executable(prueba_memorias unit/prueba_memorias.cpp)
target_link_libraries(prueba_memorias PRIVATE SystemC::systemc)
target_include_directories(prueba_memorias PRIVATE ${CMAKE_SOURCE_DIR})
add_test(NAME MemoriesTest COMMAND prueba_memorias)

# ------------------------------------------------------------------------------
# Fase 4: Unidad Aritmetico-Logica (ALU de 8 bits)
# ------------------------------------------------------------------------------
# Prueba unitaria de la ALU (aritmetica, logica, comparacion y banderas Z, C, N)
add_executable(prueba_alu unit/prueba_alu.cpp)
target_link_libraries(prueba_alu PRIVATE SystemC::systemc)
target_include_directories(prueba_alu PRIVATE ${CMAKE_SOURCE_DIR})
add_test(NAME Alu8Test COMMAND prueba_alu)

# ------------------------------------------------------------------------------
# Fase 5: ISA v2.1 de 1/2/3 bytes y decodificador de referencia
# ------------------------------------------------------------------------------
# Prueba del decodificador y del ensamblador de referencia (sin CPU completa)
add_executable(prueba_decodificador unit/prueba_decodificador.cpp)
target_link_libraries(prueba_decodificador PRIVATE SystemC::systemc)
target_include_directories(prueba_decodificador PRIVATE ${CMAKE_SOURCE_DIR})
add_test(NAME DecoderTest COMMAND prueba_decodificador)

# ------------------------------------------------------------------------------
# Fase 6: CPU multiciclo y ejecucion de programas ISA v2.1
# ------------------------------------------------------------------------------
add_executable(prueba_cpu unit/prueba_cpu.cpp)
target_link_libraries(prueba_cpu PRIVATE SystemC::systemc)
target_include_directories(prueba_cpu PRIVATE ${CMAKE_SOURCE_DIR})
add_test(NAME CpuTest COMMAND prueba_cpu)

add_executable(prueba_cpu_inc_ar unit/prueba_cpu_inc_ar.cpp)
target_link_libraries(prueba_cpu_inc_ar PRIVATE SystemC::systemc)
target_include_directories(prueba_cpu_inc_ar PRIVATE ${CMAKE_SOURCE_DIR})
add_test(NAME CpuAddressRegisterIncrementTest COMMAND prueba_cpu_inc_ar)

add_executable(prueba_formato_bc8 unit/prueba_formato_bc8.cpp)
target_include_directories(prueba_formato_bc8 PRIVATE ${CMAKE_SOURCE_DIR})
add_test(NAME Bc8FormatTest COMMAND prueba_formato_bc8)

add_executable(prueba_firmware_compresor unit/prueba_firmware_compresor.cpp)
target_link_libraries(prueba_firmware_compresor PRIVATE SystemC::systemc)
target_include_directories(prueba_firmware_compresor PRIVATE ${CMAKE_SOURCE_DIR})
add_test(NAME CompressorFirmwareTest COMMAND prueba_firmware_compresor)

add_executable(prueba_firmware_descompresor unit/prueba_firmware_descompresor.cpp)
target_link_libraries(prueba_firmware_descompresor PRIVATE SystemC::systemc)
target_include_directories(prueba_firmware_descompresor PRIVATE ${CMAKE_SOURCE_DIR})
add_test(NAME DecompressorFirmwareTest COMMAND prueba_firmware_descompresor)

# ------------------------------------------------------------------------------
# Fase 7: Pipeline Fetch/Decode - Execute
# ------------------------------------------------------------------------------
add_executable(prueba_cpu_pipeline unit/prueba_cpu_pipeline.cpp)
target_link_libraries(prueba_cpu_pipeline PRIVATE SystemC::systemc)
target_include_directories(prueba_cpu_pipeline PRIVATE ${CMAKE_SOURCE_DIR})
add_test(NAME CpuPipelineTest COMMAND prueba_cpu_pipeline)

# ------------------------------------------------------------------------------
# Fase 8: ByteStreamIO y E/S aislada
# ------------------------------------------------------------------------------
add_executable(prueba_flujo_bytes_io unit/prueba_flujo_bytes_io.cpp)
target_link_libraries(prueba_flujo_bytes_io PRIVATE SystemC::systemc)
target_include_directories(prueba_flujo_bytes_io PRIVATE ${CMAKE_SOURCE_DIR})
add_test(NAME ByteStreamIOTest COMMAND prueba_flujo_bytes_io)

add_executable(prueba_flujo_bytes_cpu unit/prueba_flujo_bytes_cpu.cpp)
target_link_libraries(prueba_flujo_bytes_cpu PRIVATE SystemC::systemc)
target_include_directories(prueba_flujo_bytes_cpu PRIVATE ${CMAKE_SOURCE_DIR})
add_test(NAME ByteStreamIOCpuIntegrationTest COMMAND prueba_flujo_bytes_cpu)

add_test(
    NAME CliFileSafetyTest
    COMMAND ${CMAKE_COMMAND}
        "-DBC8_EXECUTABLE=$<TARGET_FILE:bc8>"
        "-DTEST_DIR=${CMAKE_CURRENT_BINARY_DIR}/cli file safety"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/integration/prueba_cli_archivos.cmake")
