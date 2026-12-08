/*
 * Copyright (C) 2026 WAMR Community.  All rights reserved.
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

#include "gtest/gtest.h"
#include "wasm_c_api.h"
#include "wasm_export.h"

#include <algorithm>
#include <memory>

/*
 * (module
 *   (memory (export "memory") 3 65540 (pagesize 1))
 *   (func (export "size") (result i32) (memory.size))
 *   (func (export "grow") (param i32) (result i32) (memory.grow (local.get 0)))
 *   (func (export "load") (param i32) (result i32) (i32.load8_u (local.get 0)))
 *   (func (export "load32") (param i32) (result i32) (i32.load (local.get 0)))
 *   (data (i32.const 2) "A"))
 */
static constexpr uint8_t byte_page_module[] = {
    0x00, 0x61, 0x73, 0x6d, 0x01, 0x00, 0x00, 0x00, 0x01, 0x0a, 0x02, 0x60,
    0x00, 0x01, 0x7f, 0x60, 0x01, 0x7f, 0x01, 0x7f, 0x03, 0x05, 0x04, 0x00,
    0x01, 0x01, 0x01, 0x05, 0x07, 0x01, 0x09, 0x03, 0x84, 0x80, 0x04, 0x00,
    0x07, 0x28, 0x05, 0x06, 0x6d, 0x65, 0x6d, 0x6f, 0x72, 0x79, 0x02, 0x00,
    0x04, 0x73, 0x69, 0x7a, 0x65, 0x00, 0x00, 0x04, 0x67, 0x72, 0x6f, 0x77,
    0x00, 0x01, 0x04, 0x6c, 0x6f, 0x61, 0x64, 0x00, 0x02, 0x06, 0x6c, 0x6f,
    0x61, 0x64, 0x33, 0x32, 0x00, 0x03, 0x0a, 0x1d, 0x04, 0x04, 0x00, 0x3f,
    0x00, 0x0b, 0x06, 0x00, 0x20, 0x00, 0x40, 0x00, 0x0b, 0x07, 0x00, 0x20,
    0x00, 0x2d, 0x00, 0x00, 0x0b, 0x07, 0x00, 0x20, 0x00, 0x28, 0x02, 0x00,
    0x0b, 0x0b, 0x07, 0x01, 0x00, 0x41, 0x02, 0x0b, 0x01, 0x41,
};

class CustomPageSizesTest : public testing::Test
{
  protected:
    void SetUp() override
    {
        ASSERT_TRUE(wasm_runtime_init());
        std::copy(std::begin(byte_page_module), std::end(byte_page_module),
                  binary);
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

    void instantiate(uint32_t maximum_pages)
    {
        module =
            wasm_runtime_load(binary, sizeof(binary), error, sizeof(error));
        ASSERT_NE(module, nullptr) << error;

        struct InstantiationArgs2 *arguments = nullptr;
        ASSERT_TRUE(wasm_runtime_instantiation_args_create(&arguments));
        wasm_runtime_instantiation_args_set_default_stack_size(arguments, 8192);
        wasm_runtime_instantiation_args_set_max_memory_pages(arguments,
                                                             maximum_pages);
        instance = wasm_runtime_instantiate_ex2(module, arguments, error,
                                                sizeof(error));
        wasm_runtime_instantiation_args_destroy(arguments);
        ASSERT_NE(instance, nullptr) << error;
        environment = wasm_runtime_create_exec_env(instance, 8192);
        ASSERT_NE(environment, nullptr);
        memory = wasm_runtime_get_default_memory(instance);
        ASSERT_NE(memory, nullptr);
    }

    void expect_result(const char *name, uint32_t argument_count,
                       uint32_t argument, uint32_t result)
    {
        auto function = wasm_runtime_lookup_function(instance, name);
        ASSERT_NE(function, nullptr);
        ASSERT_TRUE(wasm_runtime_call_wasm(environment, function,
                                           argument_count, &argument))
            << wasm_runtime_get_exception(instance);
        EXPECT_EQ(argument, result);
    }

    void expect_trap(const char *name, uint32_t address)
    {
        auto function = wasm_runtime_lookup_function(instance, name);
        ASSERT_NE(function, nullptr);
        ASSERT_FALSE(
            wasm_runtime_call_wasm(environment, function, 1, &address));
        EXPECT_STREQ(wasm_runtime_get_exception(instance),
                     "Exception: out of bounds memory access");
        wasm_runtime_clear_exception(instance);
    }

    uint8_t binary[sizeof(byte_page_module)];
    char error[128] = {};
    wasm_module_t module = nullptr;
    wasm_module_inst_t instance = nullptr;
    wasm_exec_env_t environment = nullptr;
    wasm_memory_inst_t memory = nullptr;
};

TEST_F(CustomPageSizesTest, byte_bounds_and_host_limit)
{
    ASSERT_NO_FATAL_FAILURE(instantiate(5));
    EXPECT_EQ(wasm_memory_get_bytes_per_page(memory), 1u);
    EXPECT_EQ(wasm_memory_get_cur_page_count(memory), 3u);
    EXPECT_EQ(wasm_memory_get_max_page_count(memory), 5u);
    expect_result("size", 0, 0, 3u);
    expect_result("load", 1, 2, 'A');
    expect_trap("load", 3);
    expect_trap("load32", 0);
    expect_result("grow", 1, 2, 3u);
    EXPECT_EQ(wasm_memory_get_cur_page_count(memory), 5u);
    expect_result("load", 1, 2, 'A');
    expect_result("load", 1, 4, 0u);
    expect_trap("load", 5);
    expect_trap("load32", 2);
    expect_result("grow", 1, 1, UINT32_MAX);
    expect_result("size", 0, 0, 5u);
}

TEST_F(CustomPageSizesTest, module_maximum_above_standard_page_limit)
{
    ASSERT_NO_FATAL_FAILURE(instantiate(65541));
    EXPECT_EQ(wasm_memory_get_max_page_count(memory), 65540u);
    expect_result("grow", 1, 65537, 3u);
    expect_result("size", 0, 0, 65540u);
    expect_result("grow", 1, 1, UINT32_MAX);
    expect_result("grow", 1, UINT32_MAX, UINT32_MAX);
    expect_result("size", 0, 0, 65540u);
}

TEST_F(CustomPageSizesTest, invalid_page_size)
{
    /* The final field of the memory type is the page size exponent. */
    binary[32] = 2;
    module = wasm_runtime_load(binary, sizeof(binary), error, sizeof(error));
    EXPECT_EQ(module, nullptr);
    EXPECT_STREQ(error, "WASM module load failed: invalid custom page size");
}

TEST_F(CustomPageSizesTest, rejects_page_count_above_memory32_limit)
{
    /* (module (memory 0x100000000 (pagesize 1))) */
    uint8_t oversized[] = { 0x00, 0x61, 0x73, 0x6d, 0x01, 0x00,
                            0x00, 0x00, 0x05, 0x08, 0x01, 0x08,
                            0x80, 0x80, 0x80, 0x80, 0x10, 0x00 };
    module =
        wasm_runtime_load(oversized, sizeof(oversized), error, sizeof(error));
    EXPECT_EQ(module, nullptr);
    EXPECT_STREQ(error, "WASM module load failed: memory size must be at most "
                        "4,294,967,295 pages");
}

TEST(CustomPageSizes, c_api_reports_pages_and_bytes)
{
    std::unique_ptr<wasm_engine_t, decltype(&wasm_engine_delete)> engine(
        wasm_engine_new(), wasm_engine_delete);
    ASSERT_NE(engine, nullptr);
    std::unique_ptr<wasm_store_t, decltype(&wasm_store_delete)> store(
        wasm_store_new(engine.get()), wasm_store_delete);
    ASSERT_NE(store, nullptr);

    wasm_byte_vec_t binary;
    wasm_byte_vec_new(&binary, sizeof(byte_page_module),
                      reinterpret_cast<const wasm_byte_t *>(byte_page_module));
    auto module = wasm_module_new(store.get(), &binary);
    wasm_byte_vec_delete(&binary);
    ASSERT_NE(module, nullptr);

    auto instance = wasm_instance_new_with_args(store.get(), module, nullptr,
                                                nullptr, 8192, 0);
    ASSERT_NE(instance, nullptr);
    wasm_extern_vec_t exports;
    wasm_instance_exports(instance, &exports);
    auto memory = wasm_extern_as_memory(exports.data[0]);
    EXPECT_NE(memory, nullptr);
    if (memory) {
        EXPECT_EQ(wasm_memory_size(memory), 3u);
        EXPECT_EQ(wasm_memory_data_size(memory), 3u);
        auto type = wasm_memory_type(memory);
        EXPECT_NE(type, nullptr);
        if (type) {
            EXPECT_EQ(wasm_memorytype_limits(type)->max, 65540u);
            wasm_memorytype_delete(type);
        }
    }
    wasm_extern_vec_delete(&exports);
}
