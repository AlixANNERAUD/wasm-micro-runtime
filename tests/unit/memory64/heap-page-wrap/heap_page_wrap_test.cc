/*
 * Copyright (C) 2026 WAMR Community.  All rights reserved.
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

#include "gtest/gtest.h"
#include "wasm_export.h"

#include <cstdint>
#include <string>
#include <vector>

namespace {

constexpr uint32_t kHostHeapSize = 128u * 1024u;

/*
 * The memory limits are near UINT32_MAX pages. The function that calls
 * memory.grow keeps the runtime from shrinking the maximum of the memory to
 * its initial size.
 *
 * (module
 *   (memory i64 0xfffffffe 0xffffffff)
 *   (func (export "grow") (param i64) (result i64) (memory.grow (local.get
 * 0))))
 */
static const std::vector<uint8_t> large_initial_module = {
    0x00, 0x61, 0x73, 0x6d, 0x01, 0x00, 0x00, 0x00, 0x01, 0x06, 0x01,
    0x60, 0x01, 0x7e, 0x01, 0x7e, 0x03, 0x02, 0x01, 0x00, 0x05, 0x0c,
    0x01, 0x05, 0xfe, 0xff, 0xff, 0xff, 0x0f, 0xff, 0xff, 0xff, 0xff,
    0x0f, 0x07, 0x08, 0x01, 0x04, 0x67, 0x72, 0x6f, 0x77, 0x00, 0x00,
    0x0a, 0x08, 0x01, 0x06, 0x00, 0x20, 0x00, 0x40, 0x00, 0x0b
};

/*
 * (module
 *   (memory i64 1 0xffffffff)
 *   (func (export "grow") (param i64) (result i64) (memory.grow (local.get
 * 0))))
 */
static const std::vector<uint8_t> large_maximum_module = {
    0x00, 0x61, 0x73, 0x6d, 0x01, 0x00, 0x00, 0x00, 0x01, 0x06,
    0x01, 0x60, 0x01, 0x7e, 0x01, 0x7e, 0x03, 0x02, 0x01, 0x00,
    0x05, 0x08, 0x01, 0x05, 0x01, 0xff, 0xff, 0xff, 0xff, 0x0f,
    0x07, 0x08, 0x01, 0x04, 0x67, 0x72, 0x6f, 0x77, 0x00, 0x00,
    0x0a, 0x08, 0x01, 0x06, 0x00, 0x20, 0x00, 0x40, 0x00, 0x0b
};

class Memory64HeapPageWrapTest : public testing::Test
{
  protected:
    void SetUp() override
    {
        RuntimeInitArgs init_args = {};
        init_args.mem_alloc_type = Alloc_With_System_Allocator;
        ASSERT_TRUE(wasm_runtime_full_init(&init_args));
    }

    void TearDown() override
    {
        if (environment)
            wasm_runtime_destroy_exec_env(environment);
        if (instance)
            wasm_runtime_deinstantiate(instance);
        if (module)
            wasm_runtime_unload(module);
        wasm_runtime_destroy();
    }

    bool load_and_instantiate(const std::vector<uint8_t> &bytes,
                              uint32_t heap_size = kHostHeapSize)
    {
        binary = bytes;
        module = wasm_runtime_load(binary.data(),
                                   static_cast<uint32_t>(binary.size()), error,
                                   sizeof(error));
        if (!module)
            return false;

        instance = wasm_runtime_instantiate(module, 8192, heap_size, error,
                                            sizeof(error));
        if (!instance)
            return false;

        environment = wasm_runtime_create_exec_env(instance, 8192);
        return environment != nullptr;
    }

    std::vector<uint8_t> binary;
    char error[128] = {};
    wasm_module_t module = nullptr;
    wasm_module_inst_t instance = nullptr;
    wasm_exec_env_t environment = nullptr;
};

/* The host heap adds 2 pages to the initial 0xfffffffe pages. The sum must not
   wrap to 0. The runtime must refuse the host heap instead of it computing the
   heap address from a memory block of size 0. */
TEST_F(Memory64HeapPageWrapTest, initial_page_count_does_not_wrap)
{
    EXPECT_FALSE(load_and_instantiate(large_initial_module));
    EXPECT_NE(std::string(error).find("failed to insert app heap"),
              std::string::npos)
        << error;
}

/* A host heap size near UINT32_MAX wraps the 32-bit sum
   heap_size + num_bytes_per_page - 1. The page increment became 0 and the
   host heap was dropped silently. The sum is computed in 64 bits, so the
   runtime now sees the real increment and refuses the host heap. */
TEST_F(Memory64HeapPageWrapTest, huge_host_heap_size_does_not_wrap)
{
    EXPECT_FALSE(load_and_instantiate(large_initial_module, 0xFFFFFFF0u));
    EXPECT_NE(std::string(error).find("failed to insert app heap"),
              std::string::npos)
        << error;
}

/* The host heap adds 2 pages to the maximum of 0xffffffff pages. The sum must
   saturate. If it wraps to 1, the maximum is smaller than the 3 initial pages
   and memory.grow fails. */
TEST_F(Memory64HeapPageWrapTest, maximum_page_count_saturates)
{
    ASSERT_TRUE(load_and_instantiate(large_maximum_module)) << error;

    wasm_memory_inst_t memory = wasm_runtime_get_default_memory(instance);
    ASSERT_NE(memory, nullptr);
    EXPECT_EQ(wasm_memory_get_cur_page_count(memory), 3u);
    EXPECT_EQ(wasm_memory_get_max_page_count(memory), UINT32_MAX);

    auto function = wasm_runtime_lookup_function(instance, "grow");
    ASSERT_NE(function, nullptr);
    uint32_t arguments[4] = { 1, 0 };
    ASSERT_TRUE(wasm_runtime_call_wasm(environment, function, 2, arguments))
        << wasm_runtime_get_exception(instance);
    EXPECT_EQ(arguments[0], 3u);
    EXPECT_EQ(arguments[1], 0u);
}

} // namespace
