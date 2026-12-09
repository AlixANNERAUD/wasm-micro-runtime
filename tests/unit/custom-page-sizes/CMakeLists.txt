# Copyright (C) 2026 WAMR Community.  All rights reserved.
# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

wamr_unit_test_suite_run_modes(custom-page-sizes MODES classic-interp fast-interp)
if(NOT WAMR_UNIT_TEST_SUITE_ENABLED)
  return()
endif()

set(WAMR_BUILD_CUSTOM_PAGE_SIZES 1)
# Imports between modules, memory.copy and friends, and atomic accesses
set(WAMR_BUILD_MULTI_MODULE 1)
set(WAMR_BUILD_BULK_MEMORY 1)
set(WAMR_BUILD_SHARED_MEMORY 1)

include(../unit_common.cmake)

file(GLOB_RECURSE source_all ${CMAKE_CURRENT_SOURCE_DIR}/*.cc)

add_executable(custom_page_sizes_test ${source_all} ${WAMR_RUNTIME_LIB_SOURCE})
target_link_libraries(custom_page_sizes_test gtest_main)
gtest_discover_tests(custom_page_sizes_test)
