/*
 * Copyright (C) 2026 WAMR Community.  All rights reserved.
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

#include "gtest/gtest.h"
#include "wasm_c_api.h"
#include "wasm_export.h"

#include <algorithm>
#include <initializer_list>
#include <memory>
#include <string>
#include <vector>

/*
 * The WABT release that the unit tests use cannot assemble the "pagesize"
 * keyword, so the modules in this file are written as bytes. The comment above
 * each module shows its text format.
 */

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

/*
 * (module
 *   (memory (export "memory") 5 5 (pagesize 1))
 *   (data $text "AB")
 *   (func (export "load") (param i32) (result i32) (i32.load8_u (local.get 0)))
 *   (func (export "store") (param i32) (i32.store8 (local.get 0) (i32.const
 * 7))) (func (export "store32") (param i32) (i32.store (local.get 0) (i32.const
 * -1))) (func (export "copy_to") (param i32) (memory.copy (local.get 0)
 * (i32.const 0) (i32.const 1))) (func (export "copy_from") (param i32)
 *     (memory.copy (i32.const 0) (local.get 0) (i32.const 1)))
 *   (func (export "fill") (param i32)
 *     (memory.fill (local.get 0) (i32.const 9) (i32.const 1)))
 *   (func (export "init") (param i32)
 *     (memory.init $text (local.get 0) (i32.const 0) (i32.const 1))))
 */
static const std::vector<uint8_t> bulk_module = {
    0x00, 0x61, 0x73, 0x6d, 0x01, 0x00, 0x00, 0x00, 0x01, 0x0a, 0x02, 0x60,
    0x01, 0x7f, 0x01, 0x7f, 0x60, 0x01, 0x7f, 0x00, 0x03, 0x08, 0x07, 0x00,
    0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x05, 0x05, 0x01, 0x09, 0x05, 0x05,
    0x00, 0x07, 0x47, 0x08, 0x06, 0x6d, 0x65, 0x6d, 0x6f, 0x72, 0x79, 0x02,
    0x00, 0x04, 0x6c, 0x6f, 0x61, 0x64, 0x00, 0x00, 0x05, 0x73, 0x74, 0x6f,
    0x72, 0x65, 0x00, 0x01, 0x07, 0x73, 0x74, 0x6f, 0x72, 0x65, 0x33, 0x32,
    0x00, 0x02, 0x07, 0x63, 0x6f, 0x70, 0x79, 0x5f, 0x74, 0x6f, 0x00, 0x03,
    0x09, 0x63, 0x6f, 0x70, 0x79, 0x5f, 0x66, 0x72, 0x6f, 0x6d, 0x00, 0x04,
    0x04, 0x66, 0x69, 0x6c, 0x6c, 0x00, 0x05, 0x04, 0x69, 0x6e, 0x69, 0x74,
    0x00, 0x06, 0x0c, 0x01, 0x01, 0x0a, 0x50, 0x07, 0x07, 0x00, 0x20, 0x00,
    0x2d, 0x00, 0x00, 0x0b, 0x09, 0x00, 0x20, 0x00, 0x41, 0x07, 0x3a, 0x00,
    0x00, 0x0b, 0x09, 0x00, 0x20, 0x00, 0x41, 0x7f, 0x36, 0x02, 0x00, 0x0b,
    0x0c, 0x00, 0x20, 0x00, 0x41, 0x00, 0x41, 0x01, 0xfc, 0x0a, 0x00, 0x00,
    0x0b, 0x0c, 0x00, 0x41, 0x00, 0x20, 0x00, 0x41, 0x01, 0xfc, 0x0a, 0x00,
    0x00, 0x0b, 0x0b, 0x00, 0x20, 0x00, 0x41, 0x09, 0x41, 0x01, 0xfc, 0x0b,
    0x00, 0x0b, 0x0c, 0x00, 0x20, 0x00, 0x41, 0x00, 0x41, 0x01, 0xfc, 0x08,
    0x00, 0x00, 0x0b, 0x0b, 0x05, 0x01, 0x01, 0x02, 0x41, 0x42
};

/*
 * (module
 *   (memory 65534 70000 shared (pagesize 1))
 *   (func (export "size") (result i32) (memory.size))
 *   (func (export "grow") (param i32) (result i32) (memory.grow (local.get 0)))
 *   (func (export "load") (param i32) (result i32) (i32.load8_u (local.get 0)))
 *   (func (export "atomic_load") (param i32) (result i32)
 *     (i32.atomic.load (local.get 0))))
 */
static const std::vector<uint8_t> shared_module = {
    0x00, 0x61, 0x73, 0x6d, 0x01, 0x00, 0x00, 0x00, 0x01, 0x0a, 0x02, 0x60,
    0x00, 0x01, 0x7f, 0x60, 0x01, 0x7f, 0x01, 0x7f, 0x03, 0x05, 0x04, 0x00,
    0x01, 0x01, 0x01, 0x05, 0x09, 0x01, 0x0b, 0xfe, 0xff, 0x03, 0xf0, 0xa2,
    0x04, 0x00, 0x07, 0x24, 0x04, 0x04, 0x73, 0x69, 0x7a, 0x65, 0x00, 0x00,
    0x04, 0x67, 0x72, 0x6f, 0x77, 0x00, 0x01, 0x04, 0x6c, 0x6f, 0x61, 0x64,
    0x00, 0x02, 0x0b, 0x61, 0x74, 0x6f, 0x6d, 0x69, 0x63, 0x5f, 0x6c, 0x6f,
    0x61, 0x64, 0x00, 0x03, 0x0a, 0x1e, 0x04, 0x04, 0x00, 0x3f, 0x00, 0x0b,
    0x06, 0x00, 0x20, 0x00, 0x40, 0x00, 0x0b, 0x07, 0x00, 0x20, 0x00, 0x2d,
    0x00, 0x00, 0x0b, 0x08, 0x00, 0x20, 0x00, 0xfe, 0x10, 0x02, 0x00, 0x0b
};

/*
 * (module (memory 1 2 (pagesize 65536)))
 */
static const std::vector<uint8_t> standard_page_module = {
    0x00, 0x61, 0x73, 0x6d, 0x01, 0x00, 0x00, 0x00,
    0x05, 0x05, 0x01, 0x09, 0x01, 0x02, 0x10
};

/*
 * (module
 *   (memory 3 (pagesize 1))
 *   (func (export "malloc") (param i32) (result i32) (i32.const 0))
 *   (func (export "free") (param i32)))
 */
static const std::vector<uint8_t> allocator_module = {
    0x00, 0x61, 0x73, 0x6d, 0x01, 0x00, 0x00, 0x00, 0x01, 0x0a, 0x02,
    0x60, 0x01, 0x7f, 0x01, 0x7f, 0x60, 0x01, 0x7f, 0x00, 0x03, 0x03,
    0x02, 0x00, 0x01, 0x05, 0x04, 0x01, 0x08, 0x03, 0x00, 0x07, 0x11,
    0x02, 0x06, 0x6d, 0x61, 0x6c, 0x6c, 0x6f, 0x63, 0x00, 0x00, 0x04,
    0x66, 0x72, 0x65, 0x65, 0x00, 0x01, 0x0a, 0x09, 0x02, 0x04, 0x00,
    0x41, 0x00, 0x0b, 0x02, 0x00, 0x0b
};

/*
 * (module (memory (export "memory") 1 2))
 */
static const std::vector<uint8_t> standard_provider = {
    0x00, 0x61, 0x73, 0x6d, 0x01, 0x00, 0x00, 0x00, 0x05,
    0x04, 0x01, 0x01, 0x01, 0x02, 0x07, 0x0a, 0x01, 0x06,
    0x6d, 0x65, 0x6d, 0x6f, 0x72, 0x79, 0x02, 0x00
};

/*
 * (module (memory (export "memory") 3 4 (pagesize 1)))
 */
static const std::vector<uint8_t> byte_provider = {
    0x00, 0x61, 0x73, 0x6d, 0x01, 0x00, 0x00, 0x00, 0x05,
    0x05, 0x01, 0x09, 0x03, 0x04, 0x00, 0x07, 0x0a, 0x01,
    0x06, 0x6d, 0x65, 0x6d, 0x6f, 0x72, 0x79, 0x02, 0x00
};

/*
 * (module (import "provider" "memory" (memory 1 2)))
 */
static const std::vector<uint8_t> standard_importer = {
    0x00, 0x61, 0x73, 0x6d, 0x01, 0x00, 0x00, 0x00, 0x02, 0x15, 0x01,
    0x08, 0x70, 0x72, 0x6f, 0x76, 0x69, 0x64, 0x65, 0x72, 0x06, 0x6d,
    0x65, 0x6d, 0x6f, 0x72, 0x79, 0x02, 0x01, 0x01, 0x02
};

/*
 * (module (import "provider" "memory" (memory 1 4 (pagesize 1))))
 */
static const std::vector<uint8_t> byte_importer = {
    0x00, 0x61, 0x73, 0x6d, 0x01, 0x00, 0x00, 0x00, 0x02, 0x16, 0x01,
    0x08, 0x70, 0x72, 0x6f, 0x76, 0x69, 0x64, 0x65, 0x72, 0x06, 0x6d,
    0x65, 0x6d, 0x6f, 0x72, 0x79, 0x02, 0x09, 0x01, 0x04, 0x00
};

/*
 * (module
 *   (memory 0 (pagesize 1))
 *   (func (export "size") (result i32) (memory.size))
 *   (func (export "grow") (param i32) (result i32) (memory.grow (local.get
 * 0))))
 */
static const std::vector<uint8_t> unbounded_module = {
    0x00, 0x61, 0x73, 0x6d, 0x01, 0x00, 0x00, 0x00, 0x01, 0x0a, 0x02,
    0x60, 0x00, 0x01, 0x7f, 0x60, 0x01, 0x7f, 0x01, 0x7f, 0x03, 0x03,
    0x02, 0x00, 0x01, 0x05, 0x04, 0x01, 0x08, 0x00, 0x00, 0x07, 0x0f,
    0x02, 0x04, 0x73, 0x69, 0x7a, 0x65, 0x00, 0x00, 0x04, 0x67, 0x72,
    0x6f, 0x77, 0x00, 0x01, 0x0a, 0x0d, 0x02, 0x04, 0x00, 0x3f, 0x00,
    0x0b, 0x06, 0x00, 0x20, 0x00, 0x40, 0x00, 0x0b
};

/*
 * (module (memory 0xffffffff (pagesize 1)))
 */
static const std::vector<uint8_t> huge_initial_module = {
    0x00, 0x61, 0x73, 0x6d, 0x01, 0x00, 0x00, 0x00, 0x05,
    0x08, 0x01, 0x08, 0xff, 0xff, 0xff, 0xff, 0x0f, 0x00
};

/*
 * (module (memory 0 0xffffffff shared (pagesize 1)))
 */
static const std::vector<uint8_t> huge_shared_module = {
    0x00, 0x61, 0x73, 0x6d, 0x01, 0x00, 0x00, 0x00, 0x05, 0x09,
    0x01, 0x0b, 0x00, 0xff, 0xff, 0xff, 0xff, 0x0f, 0x00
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
    /* The final field of the memory type is the page size exponent. Only 0
       (1 byte) and 16 (64 KiB) are valid. */
    for (uint8_t exponent : { 1, 2, 15, 17, 32, 63 }) {
        binary[32] = exponent;
        module =
            wasm_runtime_load(binary, sizeof(binary), error, sizeof(error));
        EXPECT_EQ(module, nullptr) << (int)exponent;
        EXPECT_STREQ(error, "WASM module load failed: invalid custom page size")
            << (int)exponent;
        if (module) {
            wasm_runtime_unload(module);
            module = nullptr;
        }
    }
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

/* A loaded module and, optionally, one instance of it */
class Guest
{
  public:
    explicit Guest(const std::vector<uint8_t> &source)
      : binary(source)
    {
        module = wasm_runtime_load(binary.data(), (uint32_t)binary.size(),
                                   error, sizeof(error));
    }

    ~Guest()
    {
        if (environment)
            wasm_runtime_destroy_exec_env(environment);
        if (instance)
            wasm_runtime_deinstantiate(instance);
        if (module)
            wasm_runtime_unload(module);
    }

    bool instantiate(uint32_t heap_size = 0)
    {
        if (!module)
            return false;
        instance = wasm_runtime_instantiate(module, 8192, heap_size, error,
                                            sizeof(error));
        if (instance)
            environment = wasm_runtime_create_exec_env(instance, 8192);
        return environment != nullptr;
    }

    bool call(const char *name, std::initializer_list<uint32_t> arguments,
              uint32_t *result = nullptr)
    {
        auto function = wasm_runtime_lookup_function(instance, name);
        std::vector<uint32_t> cells(arguments);

        cells.resize(std::max<size_t>(cells.size(), 1));
        wasm_runtime_clear_exception(instance);
        if (!function
            || !wasm_runtime_call_wasm(environment, function,
                                       (uint32_t)arguments.size(),
                                       cells.data()))
            return false;
        if (result)
            *result = cells[0];
        return true;
    }

    std::string exception()
    {
        auto message = wasm_runtime_get_exception(instance);
        return message ? message : "";
    }

    std::vector<uint8_t> binary;
    char error[128] = {};
    wasm_module_t module = nullptr;
    wasm_module_inst_t instance = nullptr;
    wasm_exec_env_t environment = nullptr;
};

static const char *out_of_bounds = "Exception: out of bounds memory access";

class CustomPageSizesBoundaryTest : public testing::Test
{
  protected:
    void SetUp() override { ASSERT_TRUE(wasm_runtime_init()); }

    void TearDown() override { wasm_runtime_destroy(); }
};

TEST_F(CustomPageSizesBoundaryTest, writes_stop_at_the_last_byte)
{
    Guest guest(bulk_module);
    ASSERT_TRUE(guest.instantiate()) << guest.error;

    /* The memory has 5 bytes: offset 4 is the last one */
    for (auto name : { "store", "copy_to", "copy_from", "fill", "init" }) {
        EXPECT_TRUE(guest.call(name, { 4 })) << name << guest.exception();
        EXPECT_FALSE(guest.call(name, { 5 })) << name;
        EXPECT_EQ(guest.exception(), out_of_bounds) << name;
    }
    EXPECT_TRUE(guest.call("store32", { 1 })) << guest.exception();
    EXPECT_FALSE(guest.call("store32", { 2 }));
    EXPECT_EQ(guest.exception(), out_of_bounds);
}

TEST_F(CustomPageSizesBoundaryTest, host_address_validation)
{
    Guest guest(bulk_module);
    ASSERT_TRUE(guest.instantiate()) << guest.error;
    auto instance = guest.instance;

    EXPECT_TRUE(wasm_runtime_validate_app_addr(instance, 0, 5));
    EXPECT_TRUE(wasm_runtime_validate_app_addr(instance, 4, 1));
    EXPECT_FALSE(wasm_runtime_validate_app_addr(instance, 0, 6));
    wasm_runtime_clear_exception(instance);
    EXPECT_FALSE(wasm_runtime_validate_app_addr(instance, 4, 2));
    wasm_runtime_clear_exception(instance);
    EXPECT_FALSE(wasm_runtime_validate_app_addr(instance, 5, 1));
    wasm_runtime_clear_exception(instance);

    auto base =
        (uint8_t *)wasm_runtime_addr_app_to_native(instance, (uint64_t)0);
    ASSERT_NE(base, nullptr);
    EXPECT_EQ(wasm_runtime_addr_app_to_native(instance, 4), base + 4);
    EXPECT_EQ(wasm_runtime_addr_app_to_native(instance, 5), nullptr);
    EXPECT_EQ(wasm_runtime_addr_native_to_app(instance, base + 4), 4u);

    EXPECT_TRUE(wasm_runtime_validate_native_addr(instance, base + 4, 1));
    EXPECT_FALSE(wasm_runtime_validate_native_addr(instance, base + 4, 2));
    wasm_runtime_clear_exception(instance);
    EXPECT_FALSE(wasm_runtime_validate_native_addr(instance, base + 5, 1));
    wasm_runtime_clear_exception(instance);

    uint64_t app_end = 0;
    EXPECT_TRUE(
        wasm_runtime_get_app_addr_range(instance, 4, nullptr, &app_end));
    EXPECT_EQ(app_end, 5u);
    EXPECT_FALSE(
        wasm_runtime_get_app_addr_range(instance, 5, nullptr, nullptr));
    uint8_t *native_end = nullptr;
    EXPECT_TRUE(wasm_runtime_get_native_addr_range(instance, base + 4, nullptr,
                                                   &native_end));
    EXPECT_EQ(native_end, base + 5);
    EXPECT_FALSE(wasm_runtime_get_native_addr_range(instance, base + 5, nullptr,
                                                    nullptr));

    /* A string must end inside the memory */
    base[3] = 'a';
    base[4] = 'b';
    EXPECT_FALSE(wasm_runtime_validate_app_str_addr(instance, 3));
    wasm_runtime_clear_exception(instance);
    base[4] = '\0';
    EXPECT_TRUE(wasm_runtime_validate_app_str_addr(instance, 3));
}

TEST_F(CustomPageSizesBoundaryTest, shared_memory_atomics_and_growth)
{
    Guest guest(shared_module);
    ASSERT_TRUE(guest.instantiate()) << guest.error;
    uint32_t result = 0;

    EXPECT_TRUE(guest.call("atomic_load", { 65528 })) << guest.exception();
    EXPECT_FALSE(guest.call("atomic_load", { 65532 }));
    EXPECT_EQ(guest.exception(), out_of_bounds);

    /* Grow across a host page boundary: 65534 to 65736 bytes */
    EXPECT_TRUE(guest.call("grow", { 202 }, &result)) << guest.exception();
    EXPECT_EQ(result, 65534u);
    EXPECT_TRUE(guest.call("size", {}, &result));
    EXPECT_EQ(result, 65736u);
    EXPECT_TRUE(guest.call("load", { 65735 })) << guest.exception();
    EXPECT_FALSE(guest.call("load", { 65736 }));
    EXPECT_EQ(guest.exception(), out_of_bounds);
    EXPECT_TRUE(guest.call("atomic_load", { 65732 })) << guest.exception();
    EXPECT_FALSE(guest.call("atomic_load", { 65736 }));
    EXPECT_EQ(guest.exception(), out_of_bounds);
}

TEST_F(CustomPageSizesBoundaryTest, host_managed_heap)
{
    Guest standard(standard_page_module);
    EXPECT_TRUE(standard.instantiate(32 * 1024)) << standard.error;

    Guest bytes(bulk_module);
    EXPECT_FALSE(bytes.instantiate(32 * 1024));
    EXPECT_NE(std::string(bytes.error).find("1-byte pages require"),
              std::string::npos)
        << bytes.error;

    Guest allocator(allocator_module);
    EXPECT_TRUE(allocator.instantiate(32 * 1024)) << allocator.error;
}

TEST_F(CustomPageSizesBoundaryTest, import_page_size_must_match)
{
    const struct {
        const std::vector<uint8_t> &provider, &importer;
        bool links;
    } cases[] = {
        { standard_provider, standard_importer, true },
        { byte_provider, byte_importer, true },
        { standard_provider, byte_importer, false },
        { byte_provider, standard_importer, false },
    };

    for (const auto &test : cases) {
        Guest provider(test.provider);
        ASSERT_NE(provider.module, nullptr) << provider.error;
        ASSERT_TRUE(wasm_runtime_register_module("provider", provider.module,
                                                 provider.error,
                                                 sizeof(provider.error)))
            << provider.error;

        Guest importer(test.importer);
        EXPECT_EQ(importer.module != nullptr, test.links) << importer.error;
        if (!test.links) {
            EXPECT_NE(
                std::string(importer.error).find("incompatible import type"),
                std::string::npos)
                << importer.error;
        }
    }
}

/* A 64-bit host can allocate these sizes, a 32-bit host must refuse them */
TEST_F(CustomPageSizesBoundaryTest, refuses_sizes_near_4_gib_on_32_bit_hosts)
{
    if (sizeof(void *) != 4)
        GTEST_SKIP() << "needs a 32-bit host";

    Guest guest(unbounded_module);
    ASSERT_TRUE(guest.instantiate()) << guest.error;
    uint32_t result = 0;

    for (uint32_t delta : { 0xFFFFFFFFu, 0xFFFFFFF8u, 0xFFFF0001u }) {
        ASSERT_TRUE(guest.call("grow", { delta }, &result))
            << guest.exception();
        EXPECT_EQ(result, UINT32_MAX) << delta;
    }
    EXPECT_TRUE(guest.call("size", {}, &result));
    EXPECT_EQ(result, 0u);

    Guest initial(huge_initial_module);
    EXPECT_FALSE(initial.instantiate());
    EXPECT_NE(initial.module, nullptr) << initial.error;

    Guest shared(huge_shared_module);
    EXPECT_FALSE(shared.instantiate());
    EXPECT_NE(shared.module, nullptr) << shared.error;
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
