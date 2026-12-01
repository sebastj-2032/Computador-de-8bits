# ==============================================================================
# Suite de pruebas automatizadas para ByteCompress-8
# ==============================================================================

# ------------------------------------------------------------------------------
# Fase 1: Pruebas de Infraestructura y Kernel SystemC
# ------------------------------------------------------------------------------
# Prueba unitaria de tipos y especificaciones basicas
add_executable(test_sanity unit/test_sanity.cpp)
target_link_libraries(test_sanity PRIVATE SystemC::systemc)
target_include_directories(test_sanity PRIVATE ${CMAKE_SOURCE_DIR})
add_test(NAME SanityTest COMMAND test_sanity)

# Prueba de integracion de simulacion y kernel SystemC
add_executable(test_systemc_env integration/test_systemc_env.cpp)
target_link_libraries(test_systemc_env PRIVATE SystemC::systemc)
target_include_directories(test_systemc_env PRIVATE ${CMAKE_SOURCE_DIR})
add_test(NAME SystemCEnvIntegrationTest COMMAND test_systemc_env)

# ------------------------------------------------------------------------------
# Fase 2: Fundamentos Digitales y Componentes Aritmeticos
# ------------------------------------------------------------------------------
# Prueba unitaria de FullAdder de 1 bit
add_executable(test_full_adder unit/test_full_adder.cpp)
target_link_libraries(test_full_adder PRIVATE SystemC::systemc)
target_include_directories(test_full_adder PRIVATE ${CMAKE_SOURCE_DIR})
add_test(NAME FullAdderTest COMMAND test_full_adder)

# Prueba unitaria de RippleCarryAdder8 estructural (8 celdas FullAdder)
add_executable(test_ripple_carry_adder8 unit/test_ripple_carry_adder8.cpp)
target_link_libraries(test_ripple_carry_adder8 PRIVATE SystemC::systemc)
target_include_directories(test_ripple_carry_adder8 PRIVATE ${CMAKE_SOURCE_DIR})
add_test(NAME RippleCarryAdder8Test COMMAND test_ripple_carry_adder8)

# Prueba unitaria de Adder8 (unidad funcional y banderas Z, C, N, V)
add_executable(test_adder8 unit/test_adder8.cpp)
target_link_libraries(test_adder8 PRIVATE SystemC::systemc)
target_include_directories(test_adder8 PRIVATE ${CMAKE_SOURCE_DIR})
add_test(NAME Adder8Test COMMAND test_adder8)

# ------------------------------------------------------------------------------
# Fase 3: Sistema de Almacenamiento (Registros y Memorias Harvard)
# ------------------------------------------------------------------------------
# Prueba unitaria del Banco de Registros (R0-R3, AR0, AR1, SP, PC, Flags)
add_executable(test_register_bank unit/test_register_bank.cpp)
target_link_libraries(test_register_bank PRIVATE SystemC::systemc)
target_include_directories(test_register_bank PRIVATE ${CMAKE_SOURCE_DIR})
add_test(NAME RegisterBankTest COMMAND test_register_bank)

# Prueba unitaria de Memorias Harvard (1 KiB Instr / 1 KiB Datos)
add_executable(test_memories unit/test_memories.cpp)
target_link_libraries(test_memories PRIVATE SystemC::systemc)
target_include_directories(test_memories PRIVATE ${CMAKE_SOURCE_DIR})
add_test(NAME MemoriesTest COMMAND test_memories)

# ------------------------------------------------------------------------------
# Fase 4: Unidad Aritmetico-Logica (ALU de 8 bits)
# ------------------------------------------------------------------------------
# Prueba unitaria de Alu8 (aritmetica, logica, comparacion y banderas Z, C, N)
add_executable(test_alu8 unit/test_alu8.cpp)
target_link_libraries(test_alu8 PRIVATE SystemC::systemc)
target_include_directories(test_alu8 PRIVATE ${CMAKE_SOURCE_DIR})
add_test(NAME Alu8Test COMMAND test_alu8)

# ------------------------------------------------------------------------------
# Fase 5: ISA v2.0 de 1/2/3 bytes y decodificador de referencia
# ------------------------------------------------------------------------------
# Prueba del decodificador y del ensamblador de referencia (sin CPU completa)
add_executable(test_decoder unit/test_decoder.cpp)
target_link_libraries(test_decoder PRIVATE SystemC::systemc)
target_include_directories(test_decoder PRIVATE ${CMAKE_SOURCE_DIR})
add_test(NAME DecoderTest COMMAND test_decoder)

# ------------------------------------------------------------------------------
# Fase 6: CPU multiciclo y ejecucion de programas ISA v2.0
# ------------------------------------------------------------------------------
add_executable(test_cpu unit/test_cpu.cpp)
target_link_libraries(test_cpu PRIVATE SystemC::systemc)
target_include_directories(test_cpu PRIVATE ${CMAKE_SOURCE_DIR})
add_test(NAME CpuTest COMMAND test_cpu)

add_executable(test_cpu_inc_ar unit/test_cpu_inc_ar.cpp)
target_link_libraries(test_cpu_inc_ar PRIVATE SystemC::systemc)
target_include_directories(test_cpu_inc_ar PRIVATE ${CMAKE_SOURCE_DIR})
add_test(NAME CpuAddressRegisterIncrementTest COMMAND test_cpu_inc_ar)

add_executable(test_bc8_format unit/test_bc8_format.cpp)
target_include_directories(test_bc8_format PRIVATE ${CMAKE_SOURCE_DIR})
add_test(NAME Bc8FormatTest COMMAND test_bc8_format)

add_executable(test_compressor_firmware unit/test_compressor_firmware.cpp)
target_link_libraries(test_compressor_firmware PRIVATE SystemC::systemc)
target_include_directories(test_compressor_firmware PRIVATE ${CMAKE_SOURCE_DIR})
add_test(NAME CompressorFirmwareTest COMMAND test_compressor_firmware)

add_executable(test_decompressor_firmware unit/test_decompressor_firmware.cpp)
target_link_libraries(test_decompressor_firmware PRIVATE SystemC::systemc)
target_include_directories(test_decompressor_firmware PRIVATE ${CMAKE_SOURCE_DIR})
add_test(NAME DecompressorFirmwareTest COMMAND test_decompressor_firmware)

# ------------------------------------------------------------------------------
# Fase 7: Pipeline Fetch/Decode - Execute
# ------------------------------------------------------------------------------
add_executable(test_cpu_pipeline unit/test_cpu_pipeline.cpp)
target_link_libraries(test_cpu_pipeline PRIVATE SystemC::systemc)
target_include_directories(test_cpu_pipeline PRIVATE ${CMAKE_SOURCE_DIR})
add_test(NAME CpuPipelineTest COMMAND test_cpu_pipeline)

# ------------------------------------------------------------------------------
# Fase 8: ByteStreamIO y E/S aislada
# ------------------------------------------------------------------------------
add_executable(test_byte_stream_io unit/test_byte_stream_io.cpp)
target_link_libraries(test_byte_stream_io PRIVATE SystemC::systemc)
target_include_directories(test_byte_stream_io PRIVATE ${CMAKE_SOURCE_DIR})
add_test(NAME ByteStreamIOTest COMMAND test_byte_stream_io)

add_executable(test_byte_stream_cpu unit/test_byte_stream_cpu.cpp)
target_link_libraries(test_byte_stream_cpu PRIVATE SystemC::systemc)
target_include_directories(test_byte_stream_cpu PRIVATE ${CMAKE_SOURCE_DIR})
add_test(NAME ByteStreamIOCpuIntegrationTest COMMAND test_byte_stream_cpu)

add_test(
    NAME CliFileSafetyTest
    COMMAND ${CMAKE_COMMAND}
        "-DBC8_EXECUTABLE=$<TARGET_FILE:bc8_run>"
        "-DTEST_DIR=${CMAKE_CURRENT_BINARY_DIR}/cli file safety"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/integration/test_cli_files.cmake")
