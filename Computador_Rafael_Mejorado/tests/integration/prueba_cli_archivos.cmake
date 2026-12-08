if(NOT DEFINED BC8_EXECUTABLE OR NOT DEFINED TEST_DIR)
    message(FATAL_ERROR "BC8_EXECUTABLE and TEST_DIR are required")
endif()

file(REMOVE_RECURSE "${TEST_DIR}")
file(MAKE_DIRECTORY "${TEST_DIR}")

function(run_success label)
    execute_process(
        COMMAND "${BC8_EXECUTABLE}" ${ARGN}
        RESULT_VARIABLE result
        OUTPUT_VARIABLE output
        ERROR_VARIABLE error)
    if(NOT "${result}" STREQUAL "0")
        message(FATAL_ERROR
            "${label} failed (${result})\nstdout:\n${output}\nstderr:\n${error}")
    endif()
    if(NOT output MATCHES "ByteCompress-8 CPU")
        if(NOT label MATCHES "help|version|validate")
            message(FATAL_ERROR "${label} did not report CPU execution:\n${output}")
        endif()
    endif()
    set(LAST_OUTPUT "${output}" PARENT_SCOPE)
endfunction()

function(run_failure label expected_error)
    execute_process(
        COMMAND "${BC8_EXECUTABLE}" ${ARGN}
        RESULT_VARIABLE result
        OUTPUT_VARIABLE output
        ERROR_VARIABLE error)
    if("${result}" STREQUAL "0")
        message(FATAL_ERROR "${label} unexpectedly succeeded:\n${output}")
    endif()
    if(NOT "${error}" MATCHES "${expected_error}")
        message(FATAL_ERROR
            "${label} did not report '${expected_error}'\nstderr:\n${error}")
    endif()
    set(LAST_ERROR "${error}" PARENT_SCOPE)
endfunction()

run_success(help --help)
if(NOT LAST_OUTPUT MATCHES "Uso:")
    message(FATAL_ERROR "--help did not print command usage")
endif()
if(NOT LAST_OUTPUT MATCHES "Que hace cada comando:" OR
   NOT LAST_OUTPUT MATCHES "Sin --output" OR
   LAST_OUTPUT MATCHES "Without --output")
    message(FATAL_ERROR "--help is missing Spanish command and safety guidance")
endif()
run_success(version --version)
if(NOT LAST_OUTPUT MATCHES "ByteCompress-8")
    message(FATAL_ERROR "--version did not print the product version")
endif()

set(source "${TEST_DIR}/original file.bin")
set(archive "${source}.bc8")
set(trace "${TEST_DIR}/trace with spaces.vcd")
string(REPEAT "R" 40 sample_data)
file(WRITE "${source}" "${sample_data}")

run_success(compress
    compress --input "${source}" --trace "${trace}")
if(NOT LAST_OUTPUT MATCHES "cycles:")
    message(FATAL_ERROR "Compression did not report measured CPU cycles")
endif()
if(NOT EXISTS "${source}" OR NOT EXISTS "${archive}" OR NOT EXISTS "${trace}")
    message(FATAL_ERROR "Normal compression did not preserve/create expected files")
endif()
if(NOT LAST_OUTPUT MATCHES "preserved input")
    message(FATAL_ERROR "Normal compression did not report input preservation")
endif()
run_success(validate validate "${archive}")
if(NOT LAST_OUTPUT MATCHES "original_size=40 blocks=1")
    message(FATAL_ERROR "validate did not report the generated container")
endif()

set(copy_archive "${TEST_DIR}/copy archive.bc8")
set(recovered "${TEST_DIR}/copy archive")
configure_file("${archive}" "${copy_archive}" COPYONLY)
run_success(decompress decompress --input "${copy_archive}")
execute_process(
    COMMAND "${CMAKE_COMMAND}" -E compare_files "${source}" "${recovered}"
    RESULT_VARIABLE compare_result)
if(NOT "${compare_result}" STREQUAL "0" OR NOT EXISTS "${copy_archive}")
    message(FATAL_ERROR "Normal decompression mismatch or removed its input")
endif()

set(existing_output "${TEST_DIR}/existing output.bc8")
file(WRITE "${existing_output}" "KEEP THIS FILE")
file(READ "${existing_output}" before_existing)
run_failure(existing_destination "already exists"
    compress --input "${source}" --output "${existing_output}")
file(READ "${existing_output}" after_existing)
if(NOT before_existing STREQUAL after_existing)
    message(FATAL_ERROR "Existing output changed without --replace")
endif()

run_failure(equivalent_paths "same file"
    compress --input "${source}" --output "${source}" --replace)
if(NOT EXISTS "${source}")
    message(FATAL_ERROR "Same-path rejection removed the input")
endif()

set(replace_source "${TEST_DIR}/replace me.txt")
set(replace_archive "${replace_source}.bc8")
set(replace_expected "${TEST_DIR}/replace expected.bin")
file(WRITE "${replace_source}" "${sample_data}")
file(WRITE "${replace_expected}" "${sample_data}")
run_success(replace_compress
    compress --input "${replace_source}" --replace)
if(EXISTS "${replace_source}" OR NOT EXISTS "${replace_archive}")
    message(FATAL_ERROR "Compression --replace did not replace the input")
endif()
if(NOT LAST_OUTPUT MATCHES "removed input")
    message(FATAL_ERROR "Compression --replace did not report input removal")
endif()

set(replace_recovered "${TEST_DIR}/replace me.txt")
file(WRITE "${replace_recovered}" "stale output")
run_success(replace_decompress
    decompress --input "${replace_archive}" --replace)
execute_process(
    COMMAND "${CMAKE_COMMAND}" -E compare_files "${replace_expected}"
            "${replace_recovered}"
    RESULT_VARIABLE replace_compare)
if(NOT "${replace_compare}" STREQUAL "0" OR EXISTS "${replace_archive}")
    message(FATAL_ERROR "Decompression --replace did not restore/remove files")
endif()
if(NOT LAST_OUTPUT MATCHES "removed input")
    message(FATAL_ERROR "Decompression --replace did not report input removal")
endif()

set(empty_source "${TEST_DIR}/empty file")
file(WRITE "${empty_source}" "")
run_success(empty_compress compress --input "${empty_source}")
set(empty_archive "${empty_source}.bc8")
set(empty_copy "${TEST_DIR}/empty copy.bc8")
configure_file("${empty_archive}" "${empty_copy}" COPYONLY)
run_success(empty_decompress decompress --input "${empty_copy}")
execute_process(
    COMMAND "${CMAKE_COMMAND}" -E compare_files
            "${TEST_DIR}/empty copy" "${empty_source}"
    RESULT_VARIABLE empty_compare)
if(NOT "${empty_compare}" STREQUAL "0")
    message(FATAL_ERROR "Empty-file round trip failed")
endif()

set(large_source "${TEST_DIR}/large file.bin")
string(REPEAT "0123456789abcdef" 128 large_data)
file(WRITE "${large_source}" "${large_data}")
run_success(large_compress compress --input "${large_source}")
set(large_archive "${large_source}.bc8")
set(large_recovered "${TEST_DIR}/large recovered.bin")
run_success(large_decompress
    decompress --input "${large_archive}" --output "${large_recovered}")
execute_process(
    COMMAND "${CMAKE_COMMAND}" -E compare_files "${large_source}"
            "${large_recovered}"
    RESULT_VARIABLE large_compare)
if(NOT "${large_compare}" STREQUAL "0")
    message(FATAL_ERROR "Large-file round trip failed")
endif()

set(bad_archive "${TEST_DIR}/damaged file.bc8")
set(bad_archive_contents "not a BC8 container")
file(WRITE "${bad_archive}" "${bad_archive_contents}")
run_failure(invalid_bc8 "CPU did not complete successfully"
    decompress --input "${bad_archive}" --replace)
file(READ "${bad_archive}" bad_archive_after)
if(NOT EXISTS "${bad_archive}" OR
   NOT bad_archive_after STREQUAL bad_archive_contents OR
   EXISTS "${TEST_DIR}/damaged file")
    message(FATAL_ERROR "Invalid BC8 failure did not preserve the source")
endif()
if(NOT LAST_ERROR MATCHES "Input was not removed")
    message(FATAL_ERROR "Failed --replace did not report input preservation")
endif()

run_failure(output_directory "Output directory"
    compress --input "${source}"
    --output "${TEST_DIR}/missing directory/output.bc8" --replace)
if(NOT EXISTS "${source}")
    message(FATAL_ERROR "Output-directory failure removed the input")
endif()

run_failure(missing_input "Input"
    compress --input "${TEST_DIR}/missing file.bin" --replace)

file(GLOB temporary_files "${TEST_DIR}/.*.bc8-tmp.*")
if(temporary_files)
    message(FATAL_ERROR "Temporary files were not cleaned: ${temporary_files}")
endif()

message(STATUS "CLI file safety tests passed")
file(REMOVE_RECURSE "${TEST_DIR}")
