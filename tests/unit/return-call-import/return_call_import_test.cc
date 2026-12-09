/*
 * Copyright (C) 2026 WAMR Community.  All rights reserved.
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

#include <string.h>
#include <string>
#include "gtest/gtest.h"
#include "bh_platform.h"
#include "bh_read_file.h"
#include "wasm_export.h"

static int native_call_count;

static int32_t
native_add(wasm_exec_env_t exec_env, int32_t a, int32_t b)
{
    (void)exec_env;
    native_call_count++;
    return a + b;
}

static NativeSymbol native_symbols[] = {
    { "add", (void *)native_add, "(ii)i", NULL },
};

class ReturnCallImportTest : public testing::Test
{
  protected:
    void SetUp() override
    {
        memset(&init_args, 0, sizeof(RuntimeInitArgs));
        init_args.mem_alloc_type = Alloc_With_Pool;
        init_args.mem_alloc_option.pool.heap_buf = global_heap_buf;
        init_args.mem_alloc_option.pool.heap_size = sizeof(global_heap_buf);

        native_call_count = 0;
        ASSERT_TRUE(wasm_runtime_full_init(&init_args));
        ASSERT_TRUE(wasm_runtime_register_natives("host", native_symbols,
                                                  sizeof(native_symbols)
                                                      / sizeof(NativeSymbol)));

        buffer =
            (uint8_t *)bh_read_file_to_buffer("return_call_import.wasm", &size);
        ASSERT_NE(nullptr, buffer);
        module = wasm_runtime_load(buffer, size, error_buf, sizeof(error_buf));
        ASSERT_NE(nullptr, module) << error_buf;
        instance = wasm_runtime_instantiate(module, 16 * 1024, 0, error_buf,
                                            sizeof(error_buf));
        ASSERT_NE(nullptr, instance) << error_buf;
        exec_env = wasm_runtime_create_exec_env(instance, 16 * 1024);
        ASSERT_NE(nullptr, exec_env);
    }

    void TearDown() override
    {
        if (exec_env)
            wasm_runtime_destroy_exec_env(exec_env);
        if (instance)
            wasm_runtime_deinstantiate(instance);
        if (module)
            wasm_runtime_unload(module);
        if (buffer)
            wasm_runtime_free(buffer);
        wasm_runtime_destroy();
    }

    /* Call the export with the arguments 3 and 4. The call must succeed and
       the native function must run once. Return the result. */
    uint32_t call_export(const char *name)
    {
        wasm_function_inst_t function =
            wasm_runtime_lookup_function(instance, name);
        EXPECT_NE(nullptr, function);
        if (!function)
            return 0;

        uint32_t argv[2] = { 3, 4 };
        bool ok = wasm_runtime_call_wasm(exec_env, function, 2, argv);
        const char *exception = wasm_runtime_get_exception(instance);
        EXPECT_TRUE(ok) << (exception ? exception : "");
        EXPECT_EQ(1, native_call_count);
        return argv[0];
    }

  public:
    char global_heap_buf[512 * 1024];
    RuntimeInitArgs init_args;
    uint8_t *buffer = nullptr;
    uint32_t size = 0;
    char error_buf[128] = { 0 };
    wasm_module_t module = nullptr;
    wasm_module_inst_t instance = nullptr;
    wasm_exec_env_t exec_env = nullptr;
};

TEST_F(ReturnCallImportTest, outermost_return_call)
{
    EXPECT_EQ(7u, call_export("outermost_direct"));
}

TEST_F(ReturnCallImportTest, outermost_return_call_indirect)
{
    EXPECT_EQ(7u, call_export("outermost_indirect"));
}

TEST_F(ReturnCallImportTest, nested_return_call)
{
    EXPECT_EQ(1007u, call_export("nested_direct"));
}

TEST_F(ReturnCallImportTest, nested_return_call_indirect)
{
    EXPECT_EQ(1007u, call_export("nested_indirect"));
}

/* The host can call the same export again after the first call returned. */
TEST_F(ReturnCallImportTest, outermost_return_call_twice)
{
    EXPECT_EQ(7u, call_export("outermost_direct"));
    native_call_count = 0;
    EXPECT_EQ(7u, call_export("outermost_direct"));
}
