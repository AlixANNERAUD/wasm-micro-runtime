# Copyright (C) 2026 WAMR Community.  All rights reserved.
# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

wamr_unit_test_suite_run_modes(memory64/heap-page-wrap MODES classic-interp)
if(NOT WAMR_UNIT_TEST_SUITE_ENABLED)
  return()
endif()

# Feature under test.
set(WAMR_BUILD_MEMORY64 1)

include(../../unit_common.cmake)

file(GLOB_RECURSE source_all ${CMAKE_CURRENT_SOURCE_DIR}/*.cc)

add_executable(memory64_heap_page_wrap_test ${source_all} ${WAMR_RUNTIME_LIB_SOURCE})
target_link_libraries(memory64_heap_page_wrap_test gtest_main)
gtest_discover_tests(memory64_heap_page_wrap_test)
