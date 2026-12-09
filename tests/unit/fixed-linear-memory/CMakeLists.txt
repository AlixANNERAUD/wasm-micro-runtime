# Copyright (C) 2026 WAMR Community.  All rights reserved.
# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

wamr_unit_test_suite_run_modes(fixed-linear-memory MODES classic-interp fast-interp)
if(NOT WAMR_UNIT_TEST_SUITE_ENABLED)
  return()
endif()

set(WAMR_BUILD_ALLOC_WITH_USAGE 1)
set(WAMR_DISABLE_HW_BOUND_CHECK 1)
set(WAMR_BUILD_FIXED_LINEAR_MEMORY 1)
# The fast interpreter does not support memory64.
if(NOT WAMR_BUILD_FAST_INTERP AND WAMR_BUILD_TARGET MATCHES ".*64.*")
  set(WAMR_BUILD_MEMORY64 1)
endif()
set(WAMR_BUILD_CUSTOM_PAGE_SIZES 1)

include(../unit_common.cmake)

file(GLOB_RECURSE source_all ${CMAKE_CURRENT_SOURCE_DIR}/*.cc)

add_executable(fixed_linear_memory_test ${source_all} ${WAMR_RUNTIME_LIB_SOURCE})
target_link_libraries(fixed_linear_memory_test gtest_main)
gtest_discover_tests(fixed_linear_memory_test)
