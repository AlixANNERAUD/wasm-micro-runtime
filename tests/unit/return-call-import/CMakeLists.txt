# Copyright (C) 2026 WAMR Community.  All rights reserved.
# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

wamr_unit_test_suite_run_modes(return-call-import
                               MODES classic-interp fast-interp)
if(NOT WAMR_UNIT_TEST_SUITE_ENABLED)
  return()
endif()

# The cases use return_call and return_call_indirect.
set(WAMR_BUILD_TAIL_CALL 1)

include(../unit_common.cmake)

include_directories(${CMAKE_CURRENT_SOURCE_DIR})

file(GLOB_RECURSE source_all ${CMAKE_CURRENT_SOURCE_DIR}/*.cc)

set(unit_test_sources
  ${source_all}
  ${WAMR_RUNTIME_LIB_SOURCE}
  ${UNCOMMON_SHARED_SOURCE}
)

add_executable(return_call_import_test ${unit_test_sources})
target_link_libraries(return_call_import_test gtest_main)

wamr_unit_test_compile_wat_to_wasm(
  TARGET return_call_import_test
  SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/wasm-apps/return_call_import.wat
  OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/return_call_import.wasm
)

gtest_discover_tests(return_call_import_test)
