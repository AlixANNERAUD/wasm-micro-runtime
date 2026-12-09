/*
 * Copyright (C) 2026 WAMR Community.  All rights reserved.
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

#include "gtest/gtest.h"
#include "wasm_export.h"

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

namespace {

constexpr uint32_t kPageSize = 65536u;
constexpr char kOutOfBounds[] = "Exception: out of bounds memory access";

struct AllocatorState {
    size_t linear_malloc_calls = 0;
    size_t linear_realloc_calls = 0;
    size_t linear_free_calls = 0;
    unsigned int last_linear_malloc_size = 0;
    void *last_linear_ptr = nullptr;
    void *last_freed_linear_ptr = nullptr;
    bool poison_tail = false;
    unsigned int poison_offset = 0;
};

AllocatorState g_allocator;

void *
usage_malloc(mem_alloc_usage_t usage, unsigned int size)
{
    size_t alloc_size = size == 0 ? 1u : static_cast<size_t>(size);
    void *ptr = calloc(1, alloc_size);

    if (usage == Alloc_For_LinearMemory) {
        g_allocator.linear_malloc_calls++;
        g_allocator.last_linear_malloc_size = size;
        g_allocator.last_linear_ptr = ptr;
        if (ptr && g_allocator.poison_tail
            && size > g_allocator.poison_offset) {
            memset(static_cast<uint8_t *>(ptr) + g_allocator.poison_offset,
                   0xA5, size - g_allocator.poison_offset);
        }
    }
    return ptr;
}

void *
usage_realloc(mem_alloc_usage_t usage, bool full_size_mmaped, void *ptr,
              unsigned int size)
{
    (void)full_size_mmaped;
    if (usage == Alloc_For_LinearMemory) {
        g_allocator.linear_realloc_calls++;
    }
    size_t alloc_size = size == 0 ? 1u : static_cast<size_t>(size);
    return realloc(ptr, alloc_size);
}

void
usage_free(mem_alloc_usage_t usage, void *ptr)
{
    if (usage == Alloc_For_LinearMemory) {
        g_allocator.linear_free_calls++;
        g_allocator.last_freed_linear_ptr = ptr;
    }
    free(ptr);
}

/*
 * (module
 *   (memory (export "memory") 1 8)
 *   (func (export "size") (result i32) (memory.size))
 *   (func (export "grow") (param i32) (result i32) (memory.grow (local.get 0)))
 *   (func (export "load32") (param i32) (result i32) (i32.load (local.get 0)))
 *   (func (export "store32") (param i32 i32)
 *     (i32.store (local.get 0) (local.get 1))))
 */
static const std::vector<uint8_t> bounded_module = {
    0x00, 0x61, 0x73, 0x6d, 0x01, 0x00, 0x00, 0x00, 0x01, 0x0f, 0x03, 0x60,
    0x00, 0x01, 0x7f, 0x60, 0x01, 0x7f, 0x01, 0x7f, 0x60, 0x02, 0x7f, 0x7f,
    0x00, 0x03, 0x05, 0x04, 0x00, 0x01, 0x01, 0x02, 0x05, 0x04, 0x01, 0x01,
    0x01, 0x08, 0x07, 0x2b, 0x05, 0x06, 0x6d, 0x65, 0x6d, 0x6f, 0x72, 0x79,
    0x02, 0x00, 0x04, 0x73, 0x69, 0x7a, 0x65, 0x00, 0x00, 0x04, 0x67, 0x72,
    0x6f, 0x77, 0x00, 0x01, 0x06, 0x6c, 0x6f, 0x61, 0x64, 0x33, 0x32, 0x00,
    0x02, 0x07, 0x73, 0x74, 0x6f, 0x72, 0x65, 0x33, 0x32, 0x00, 0x03, 0x0a,
    0x1f, 0x04, 0x04, 0x00, 0x3f, 0x00, 0x0b, 0x06, 0x00, 0x20, 0x00, 0x40,
    0x00, 0x0b, 0x07, 0x00, 0x20, 0x00, 0x28, 0x02, 0x00, 0x0b, 0x09, 0x00,
    0x20, 0x00, 0x20, 0x01, 0x36, 0x02, 0x00, 0x0b
};

/*
 * (module
 *   (memory (export "memory") 1)
 *   (func (export "size") (result i32) (memory.size))
 *   (func (export "grow") (param i32) (result i32) (memory.grow (local.get 0)))
 *   (func (export "load32") (param i32) (result i32) (i32.load (local.get 0)))
 *   (func (export "store32") (param i32 i32)
 *     (i32.store (local.get 0) (local.get 1))))
 */
static const std::vector<uint8_t> unbounded_module = {
    0x00, 0x61, 0x73, 0x6d, 0x01, 0x00, 0x00, 0x00, 0x01, 0x0f, 0x03, 0x60,
    0x00, 0x01, 0x7f, 0x60, 0x01, 0x7f, 0x01, 0x7f, 0x60, 0x02, 0x7f, 0x7f,
    0x00, 0x03, 0x05, 0x04, 0x00, 0x01, 0x01, 0x02, 0x05, 0x03, 0x01, 0x00,
    0x01, 0x07, 0x2b, 0x05, 0x06, 0x6d, 0x65, 0x6d, 0x6f, 0x72, 0x79, 0x02,
    0x00, 0x04, 0x73, 0x69, 0x7a, 0x65, 0x00, 0x00, 0x04, 0x67, 0x72, 0x6f,
    0x77, 0x00, 0x01, 0x06, 0x6c, 0x6f, 0x61, 0x64, 0x33, 0x32, 0x00, 0x02,
    0x07, 0x73, 0x74, 0x6f, 0x72, 0x65, 0x33, 0x32, 0x00, 0x03, 0x0a, 0x1f,
    0x04, 0x04, 0x00, 0x3f, 0x00, 0x0b, 0x06, 0x00, 0x20, 0x00, 0x40, 0x00,
    0x0b, 0x07, 0x00, 0x20, 0x00, 0x28, 0x02, 0x00, 0x0b, 0x09, 0x00, 0x20,
    0x00, 0x20, 0x01, 0x36, 0x02, 0x00, 0x0b
};

/*
 * (module
 *   (memory (export "memory") 0 4)
 *   (func (export "size") (result i32) (memory.size))
 *   (func (export "grow") (param i32) (result i32) (memory.grow (local.get 0)))
 *   (func (export "load32") (param i32) (result i32) (i32.load (local.get 0)))
 *   (func (export "store32") (param i32 i32)
 *     (i32.store (local.get 0) (local.get 1))))
 */
static const std::vector<uint8_t> zero_init_module = {
    0x00, 0x61, 0x73, 0x6d, 0x01, 0x00, 0x00, 0x00, 0x01, 0x0f, 0x03, 0x60,
    0x00, 0x01, 0x7f, 0x60, 0x01, 0x7f, 0x01, 0x7f, 0x60, 0x02, 0x7f, 0x7f,
    0x00, 0x03, 0x05, 0x04, 0x00, 0x01, 0x01, 0x02, 0x05, 0x04, 0x01, 0x01,
    0x00, 0x04, 0x07, 0x2b, 0x05, 0x06, 0x6d, 0x65, 0x6d, 0x6f, 0x72, 0x79,
    0x02, 0x00, 0x04, 0x73, 0x69, 0x7a, 0x65, 0x00, 0x00, 0x04, 0x67, 0x72,
    0x6f, 0x77, 0x00, 0x01, 0x06, 0x6c, 0x6f, 0x61, 0x64, 0x33, 0x32, 0x00,
    0x02, 0x07, 0x73, 0x74, 0x6f, 0x72, 0x65, 0x33, 0x32, 0x00, 0x03, 0x0a,
    0x1f, 0x04, 0x04, 0x00, 0x3f, 0x00, 0x0b, 0x06, 0x00, 0x20, 0x00, 0x40,
    0x00, 0x0b, 0x07, 0x00, 0x20, 0x00, 0x28, 0x02, 0x00, 0x0b, 0x09, 0x00,
    0x20, 0x00, 0x20, 0x01, 0x36, 0x02, 0x00, 0x0b
};

/*
 * (module
 *   (memory (export "memory") 1 65536)
 *   (func (export "grow") (param i32) (result i32) (memory.grow (local.get 0)))
 *   (func (export "load32") (param i32) (result i32) (i32.load (local.get 0)))
 *   (func (export "store32") (param i32 i32)
 *     (i32.store (local.get 0) (local.get 1))))
 */
static const std::vector<uint8_t> max_4g_module = {
    0x00, 0x61, 0x73, 0x6d, 0x01, 0x00, 0x00, 0x00, 0x01, 0x0b, 0x02, 0x60,
    0x01, 0x7f, 0x01, 0x7f, 0x60, 0x02, 0x7f, 0x7f, 0x00, 0x03, 0x04, 0x03,
    0x00, 0x00, 0x01, 0x05, 0x06, 0x01, 0x01, 0x01, 0x80, 0x80, 0x04, 0x07,
    0x24, 0x04, 0x06, 0x6d, 0x65, 0x6d, 0x6f, 0x72, 0x79, 0x02, 0x00, 0x04,
    0x67, 0x72, 0x6f, 0x77, 0x00, 0x00, 0x06, 0x6c, 0x6f, 0x61, 0x64, 0x33,
    0x32, 0x00, 0x01, 0x07, 0x73, 0x74, 0x6f, 0x72, 0x65, 0x33, 0x32, 0x00,
    0x02, 0x0a, 0x1a, 0x03, 0x06, 0x00, 0x20, 0x00, 0x40, 0x00, 0x0b, 0x07,
    0x00, 0x20, 0x00, 0x28, 0x02, 0x00, 0x0b, 0x09, 0x00, 0x20, 0x00, 0x20,
    0x01, 0x36, 0x02, 0x00, 0x0b
};

/* Offset of the limits of the memory type in bounded_module: the minimum, then
   the maximum. */
static std::vector<uint8_t>
bounded_module_with_limits(uint8_t minimum, uint8_t maximum)
{
    static const uint8_t memory_section[] = { 0x05, 0x04, 0x01, 0x01 };
    std::vector<uint8_t> binary = bounded_module;
    auto section =
        std::search(binary.begin(), binary.end(), std::begin(memory_section),
                    std::end(memory_section));

    EXPECT_NE(section, binary.end());
    if (section != binary.end()) {
        section[4] = minimum;
        section[5] = maximum;
    }
    return binary;
}

#if WASM_ENABLE_MEMORY64 != 0
/*
 * The function that calls memory.grow keeps the runtime from shrinking the
 * maximum of the memory to its initial size.
 *
 * (module
 *   (memory i64 1 0xffffffff)
 *   (func (export "grow") (param i64) (result i64) (memory.grow (local.get
 * 0))))
 */
static const std::vector<uint8_t> memory64_large_maximum_module = {
    0x00, 0x61, 0x73, 0x6d, 0x01, 0x00, 0x00, 0x00, 0x01, 0x06,
    0x01, 0x60, 0x01, 0x7e, 0x01, 0x7e, 0x03, 0x02, 0x01, 0x00,
    0x05, 0x08, 0x01, 0x05, 0x01, 0xff, 0xff, 0xff, 0xff, 0x0f,
    0x07, 0x08, 0x01, 0x04, 0x67, 0x72, 0x6f, 0x77, 0x00, 0x00,
    0x0a, 0x08, 0x01, 0x06, 0x00, 0x20, 0x00, 0x40, 0x00, 0x0b
};

/*
 * (module
 *   (memory i64 1 4)
 *   (func (export "grow") (param i64) (result i64) (memory.grow (local.get
 * 0))))
 */
static const std::vector<uint8_t> memory64_small_maximum_module = {
    0x00, 0x61, 0x73, 0x6d, 0x01, 0x00, 0x00, 0x00, 0x01, 0x06, 0x01, 0x60,
    0x01, 0x7e, 0x01, 0x7e, 0x03, 0x02, 0x01, 0x00, 0x05, 0x04, 0x01, 0x05,
    0x01, 0x04, 0x07, 0x08, 0x01, 0x04, 0x67, 0x72, 0x6f, 0x77, 0x00, 0x00,
    0x0a, 0x08, 0x01, 0x06, 0x00, 0x20, 0x00, 0x40, 0x00, 0x0b
};
#endif

/*
 * (module
 *   (memory (export "memory") 100 600000 (pagesize 1))
 *   (func (export "size") (result i32) (memory.size))
 *   (func (export "grow") (param i32) (result i32) (memory.grow (local.get 0)))
 *   (func (export "load32") (param i32) (result i32) (i32.load (local.get 0)))
 *   (func (export "store32") (param i32 i32)
 *     (i32.store (local.get 0) (local.get 1))))
 */
static const std::vector<uint8_t> bounded_byte_module = {
    0x00, 0x61, 0x73, 0x6d, 0x01, 0x00, 0x00, 0x00, 0x01, 0x0f, 0x03, 0x60,
    0x00, 0x01, 0x7f, 0x60, 0x01, 0x7f, 0x01, 0x7f, 0x60, 0x02, 0x7f, 0x7f,
    0x00, 0x03, 0x05, 0x04, 0x00, 0x01, 0x01, 0x02, 0x05, 0x07, 0x01, 0x09,
    0x64, 0xc0, 0xcf, 0x24, 0x00, 0x07, 0x2b, 0x05, 0x06, 0x6d, 0x65, 0x6d,
    0x6f, 0x72, 0x79, 0x02, 0x00, 0x04, 0x73, 0x69, 0x7a, 0x65, 0x00, 0x00,
    0x04, 0x67, 0x72, 0x6f, 0x77, 0x00, 0x01, 0x06, 0x6c, 0x6f, 0x61, 0x64,
    0x33, 0x32, 0x00, 0x02, 0x07, 0x73, 0x74, 0x6f, 0x72, 0x65, 0x33, 0x32,
    0x00, 0x03, 0x0a, 0x1f, 0x04, 0x04, 0x00, 0x3f, 0x00, 0x0b, 0x06, 0x00,
    0x20, 0x00, 0x40, 0x00, 0x0b, 0x07, 0x00, 0x20, 0x00, 0x28, 0x02, 0x00,
    0x0b, 0x09, 0x00, 0x20, 0x00, 0x20, 0x01, 0x36, 0x02, 0x00, 0x0b
};

/*
 * (module
 *   (memory (export "memory") 100 (pagesize 1))
 *   (func (export "size") (result i32) (memory.size))
 *   (func (export "grow") (param i32) (result i32) (memory.grow (local.get 0)))
 *   (func (export "load32") (param i32) (result i32) (i32.load (local.get 0)))
 *   (func (export "store32") (param i32 i32)
 *     (i32.store (local.get 0) (local.get 1))))
 */
static const std::vector<uint8_t> unbounded_byte_module = {
    0x00, 0x61, 0x73, 0x6d, 0x01, 0x00, 0x00, 0x00, 0x01, 0x0f, 0x03, 0x60,
    0x00, 0x01, 0x7f, 0x60, 0x01, 0x7f, 0x01, 0x7f, 0x60, 0x02, 0x7f, 0x7f,
    0x00, 0x03, 0x05, 0x04, 0x00, 0x01, 0x01, 0x02, 0x05, 0x04, 0x01, 0x08,
    0x64, 0x00, 0x07, 0x2b, 0x05, 0x06, 0x6d, 0x65, 0x6d, 0x6f, 0x72, 0x79,
    0x02, 0x00, 0x04, 0x73, 0x69, 0x7a, 0x65, 0x00, 0x00, 0x04, 0x67, 0x72,
    0x6f, 0x77, 0x00, 0x01, 0x06, 0x6c, 0x6f, 0x61, 0x64, 0x33, 0x32, 0x00,
    0x02, 0x07, 0x73, 0x74, 0x6f, 0x72, 0x65, 0x33, 0x32, 0x00, 0x03, 0x0a,
    0x1f, 0x04, 0x04, 0x00, 0x3f, 0x00, 0x0b, 0x06, 0x00, 0x20, 0x00, 0x40,
    0x00, 0x0b, 0x07, 0x00, 0x20, 0x00, 0x28, 0x02, 0x00, 0x0b, 0x09, 0x00,
    0x20, 0x00, 0x20, 0x01, 0x36, 0x02, 0x00, 0x0b
};

struct Guest {
    explicit Guest(const std::vector<uint8_t> &bytes)
      : binary(bytes)
    {
        module = wasm_runtime_load(binary.data(),
                                   static_cast<uint32_t>(binary.size()), error,
                                   sizeof(error));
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

    bool instantiate(uint32_t max_memory_pages = 0,
                     uint32_t host_managed_heap_size = 0)
    {
        if (!module)
            return false;

        struct InstantiationArgs2 *args = nullptr;
        if (!wasm_runtime_instantiation_args_create(&args))
            return false;

        wasm_runtime_instantiation_args_set_default_stack_size(args, 8192);
        wasm_runtime_instantiation_args_set_host_managed_heap_size(
            args, host_managed_heap_size);
        wasm_runtime_instantiation_args_set_max_memory_pages(args,
                                                             max_memory_pages);

        instance =
            wasm_runtime_instantiate_ex2(module, args, error, sizeof(error));
        wasm_runtime_instantiation_args_destroy(args);
        if (!instance)
            return false;

        environment = wasm_runtime_create_exec_env(instance, 8192);
        if (!environment)
            return false;

        memory = wasm_runtime_get_default_memory(instance);
        return memory != nullptr;
    }

    bool call(const char *name, std::initializer_list<uint32_t> inputs,
              uint32_t *result = nullptr)
    {
        auto function = wasm_runtime_lookup_function(instance, name);
        if (!function)
            return false;

        uint32_t arguments[4] = {};
        uint32_t count = static_cast<uint32_t>(inputs.size());
        std::copy(inputs.begin(), inputs.end(), arguments);
        if (!wasm_runtime_call_wasm(environment, function, count, arguments))
            return false;
        if (result)
            *result = arguments[0];
        return true;
    }

    std::string exception()
    {
        const char *text = wasm_runtime_get_exception(instance);
        std::string message = text ? text : "";
        wasm_runtime_clear_exception(instance);
        return message;
    }

    std::vector<uint8_t> binary;
    char error[128] = {};
    wasm_module_t module = nullptr;
    wasm_module_inst_t instance = nullptr;
    wasm_exec_env_t environment = nullptr;
    wasm_memory_inst_t memory = nullptr;
};

class FixedLinearMemoryTest : public testing::Test
{
  protected:
    void SetUp() override
    {
        g_allocator = AllocatorState();

        RuntimeInitArgs init_args = {};
        init_args.mem_alloc_type = Alloc_With_Allocator;
        init_args.mem_alloc_option.allocator.malloc_func =
            reinterpret_cast<void *>(usage_malloc);
        init_args.mem_alloc_option.allocator.realloc_func =
            reinterpret_cast<void *>(usage_realloc);
        init_args.mem_alloc_option.allocator.free_func =
            reinterpret_cast<void *>(usage_free);

        ASSERT_TRUE(wasm_runtime_full_init(&init_args));
    }

    void TearDown() override { wasm_runtime_destroy(); }
};

TEST_F(FixedLinearMemoryTest, growth_keeps_address_and_zeroes_new_bytes)
{
    g_allocator.poison_tail = true;
    g_allocator.poison_offset = kPageSize;

    {
        Guest guest(bounded_module);
        ASSERT_TRUE(guest.instantiate()) << guest.error;

        EXPECT_EQ(g_allocator.linear_malloc_calls, 1u);
        EXPECT_EQ(g_allocator.linear_realloc_calls, 0u);
        EXPECT_EQ(g_allocator.last_linear_malloc_size, 8u * kPageSize);

        void *initial_base = wasm_memory_get_base_address(guest.memory);
        ASSERT_NE(initial_base, nullptr);
        EXPECT_EQ(initial_base, g_allocator.last_linear_ptr);
        EXPECT_EQ(wasm_memory_get_cur_page_count(guest.memory), 1u);
        EXPECT_EQ(wasm_memory_get_max_page_count(guest.memory), 8u);
        EXPECT_EQ(wasm_memory_get_bytes_per_page(guest.memory), kPageSize);
        EXPECT_TRUE(
            wasm_runtime_validate_app_addr(guest.instance, kPageSize - 1, 1));
        EXPECT_FALSE(
            wasm_runtime_validate_app_addr(guest.instance, kPageSize, 1));
        wasm_runtime_clear_exception(guest.instance);

        ASSERT_TRUE(guest.call("store32", { 0, 0x12345678u }))
            << guest.exception();
        ASSERT_TRUE(guest.call("store32", { kPageSize - 4, 0xCAFEBABEu }))
            << guest.exception();

        uint32_t value = 0;
        ASSERT_TRUE(guest.call("grow", { 5 }, &value)) << guest.exception();
        EXPECT_EQ(value, 1u);
        EXPECT_EQ(g_allocator.linear_realloc_calls, 0u);
        EXPECT_EQ(wasm_memory_get_base_address(guest.memory), initial_base);
        EXPECT_EQ(wasm_memory_get_cur_page_count(guest.memory), 6u);
        EXPECT_TRUE(wasm_runtime_validate_app_addr(guest.instance,
                                                   6u * kPageSize - 1, 1));
        EXPECT_FALSE(
            wasm_runtime_validate_app_addr(guest.instance, 6u * kPageSize, 1));
        wasm_runtime_clear_exception(guest.instance);

        /* Previously written data must survive and newly exposed pages must be
         * zero. */
        ASSERT_TRUE(guest.call("load32", { 0 }, &value)) << guest.exception();
        EXPECT_EQ(value, 0x12345678u);
        ASSERT_TRUE(guest.call("load32", { kPageSize - 4 }, &value))
            << guest.exception();
        EXPECT_EQ(value, 0xCAFEBABEu);

        const uint8_t *bytes = static_cast<const uint8_t *>(initial_base);
        for (uint32_t offset = kPageSize; offset < 6u * kPageSize; offset++) {
            ASSERT_EQ(bytes[offset], 0u)
                << "non-zero byte at offset " << offset;
        }

        EXPECT_FALSE(guest.call("load32", { 6u * kPageSize - 3 }));
        EXPECT_EQ(guest.exception(), kOutOfBounds);

        ASSERT_TRUE(guest.call("store32", { 6u * kPageSize - 4, 0x0BADF00Du }))
            << guest.exception();

        ASSERT_TRUE(guest.call("grow", { 2 }, &value)) << guest.exception();
        EXPECT_EQ(value, 6u);
        EXPECT_EQ(g_allocator.linear_realloc_calls, 0u);
        EXPECT_EQ(wasm_memory_get_base_address(guest.memory), initial_base);
        EXPECT_EQ(wasm_memory_get_cur_page_count(guest.memory), 8u);
        EXPECT_TRUE(wasm_runtime_validate_app_addr(guest.instance,
                                                   8u * kPageSize - 1, 1));
        EXPECT_FALSE(
            wasm_runtime_validate_app_addr(guest.instance, 8u * kPageSize, 1));
        wasm_runtime_clear_exception(guest.instance);

        for (uint32_t offset = 6u * kPageSize; offset < 8u * kPageSize;
             offset++) {
            ASSERT_EQ(bytes[offset], 0u)
                << "non-zero byte at offset " << offset;
        }
        ASSERT_TRUE(guest.call("load32", { 6u * kPageSize - 4 }, &value))
            << guest.exception();
        EXPECT_EQ(value, 0x0BADF00Du);

        /* Growing beyond the declared maximum fails and preserves the block. */
        ASSERT_TRUE(guest.call("grow", { 1 }, &value)) << guest.exception();
        EXPECT_EQ(value, UINT32_MAX);
        EXPECT_EQ(g_allocator.linear_realloc_calls, 0u);
        EXPECT_EQ(wasm_memory_get_base_address(guest.memory), initial_base);
        EXPECT_EQ(wasm_memory_get_cur_page_count(guest.memory), 8u);
        ASSERT_TRUE(guest.call("size", {}, &value)) << guest.exception();
        EXPECT_EQ(value, 8u);
        ASSERT_TRUE(guest.call("load32", { 0 }, &value)) << guest.exception();
        EXPECT_EQ(value, 0x12345678u);
        ASSERT_TRUE(guest.call("load32", { 6u * kPageSize - 4 }, &value))
            << guest.exception();
        EXPECT_EQ(value, 0x0BADF00Du);
    }

    EXPECT_EQ(g_allocator.linear_free_calls, 1u);
    EXPECT_EQ(g_allocator.last_freed_linear_ptr, g_allocator.last_linear_ptr);
}

TEST_F(FixedLinearMemoryTest, unbounded_memory_requires_limit)
{
    Guest guest(unbounded_module);
    EXPECT_FALSE(guest.instantiate());
    EXPECT_EQ(g_allocator.linear_malloc_calls, 0u);
    EXPECT_NE(std::string(guest.error)
                  .find("fixed linear memory needs a declared maximum or "
                        "max_memory_pages"),
              std::string::npos)
        << guest.error;
}

TEST_F(FixedLinearMemoryTest, max_memory_pages_caps_reservation_and_growth)
{
    {
        Guest guest(unbounded_module);
        ASSERT_TRUE(guest.instantiate(8)) << guest.error;

        EXPECT_EQ(g_allocator.linear_malloc_calls, 1u);
        EXPECT_EQ(g_allocator.last_linear_malloc_size, 8u * kPageSize);
        EXPECT_EQ(wasm_memory_get_max_page_count(guest.memory), 8u);

        void *initial_base = wasm_memory_get_base_address(guest.memory);
        uint32_t value = 0;

        ASSERT_TRUE(guest.call("store32", { 4, 0x11223344u }))
            << guest.exception();
        ASSERT_TRUE(guest.call("grow", { 5 }, &value)) << guest.exception();
        EXPECT_EQ(value, 1u);
        EXPECT_EQ(wasm_memory_get_base_address(guest.memory), initial_base);

        ASSERT_TRUE(guest.call("grow", { 2 }, &value)) << guest.exception();
        EXPECT_EQ(value, 6u);
        EXPECT_EQ(wasm_memory_get_base_address(guest.memory), initial_base);

        ASSERT_TRUE(guest.call("grow", { 1 }, &value)) << guest.exception();
        EXPECT_EQ(value, UINT32_MAX);
        EXPECT_EQ(wasm_memory_get_base_address(guest.memory), initial_base);
        EXPECT_EQ(g_allocator.linear_realloc_calls, 0u);

        ASSERT_TRUE(guest.call("load32", { 4 }, &value)) << guest.exception();
        EXPECT_EQ(value, 0x11223344u);
    }

    EXPECT_EQ(g_allocator.linear_free_calls, 1u);
    EXPECT_EQ(g_allocator.last_freed_linear_ptr, g_allocator.last_linear_ptr);
}

TEST_F(FixedLinearMemoryTest, zero_initial_pages_reserves_and_grows_in_place)
{
    g_allocator.poison_tail = true;
    g_allocator.poison_offset = 0;

    Guest guest(zero_init_module);
    ASSERT_TRUE(guest.instantiate()) << guest.error;

    EXPECT_EQ(g_allocator.linear_malloc_calls, 1u);
    EXPECT_EQ(g_allocator.last_linear_malloc_size, 4u * kPageSize);

    void *initial_base = wasm_memory_get_base_address(guest.memory);
    ASSERT_NE(initial_base, nullptr);
    EXPECT_EQ(wasm_memory_get_cur_page_count(guest.memory), 0u);
    EXPECT_FALSE(guest.call("load32", { 0 }));
    EXPECT_EQ(guest.exception(), kOutOfBounds);

    uint32_t value = 0;
    ASSERT_TRUE(guest.call("grow", { 2 }, &value)) << guest.exception();
    EXPECT_EQ(value, 0u);
    EXPECT_EQ(wasm_memory_get_base_address(guest.memory), initial_base);
    EXPECT_EQ(g_allocator.linear_realloc_calls, 0u);
    ASSERT_TRUE(guest.call("load32", { 0 }, &value)) << guest.exception();
    EXPECT_EQ(value, 0u);
    ASSERT_TRUE(guest.call("load32", { 2u * kPageSize - 4 }, &value))
        << guest.exception();
    EXPECT_EQ(value, 0u);

    ASSERT_TRUE(guest.call("grow", { 3 }, &value)) << guest.exception();
    EXPECT_EQ(value, UINT32_MAX);
    EXPECT_EQ(wasm_memory_get_cur_page_count(guest.memory), 2u);
}

TEST_F(FixedLinearMemoryTest, four_gib_declared_maximum_fails_without_alloc)
{
    Guest guest(max_4g_module);
    EXPECT_FALSE(guest.instantiate());
    EXPECT_EQ(g_allocator.linear_malloc_calls, 0u);
    EXPECT_NE(std::string(guest.error).find("allocate linear memory failed"),
              std::string::npos)
        << guest.error;
}

/* The host heap pages come on top of the host cap: with (memory 1 4), a cap of
   2 pages and a 16 KiB host heap, the runtime reserves 3 pages. */
TEST_F(FixedLinearMemoryTest, host_heap_pages_come_on_top_of_the_cap)
{
    constexpr uint32_t kHeapSize = 16 * 1024;

    {
        Guest guest(bounded_module_with_limits(1, 4));
        ASSERT_TRUE(guest.instantiate(2, kHeapSize)) << guest.error;

        EXPECT_EQ(g_allocator.linear_malloc_calls, 1u);
        EXPECT_EQ(g_allocator.last_linear_malloc_size, 3u * kPageSize);
        EXPECT_EQ(wasm_memory_get_cur_page_count(guest.memory), 2u);
        EXPECT_EQ(wasm_memory_get_max_page_count(guest.memory), 3u);

        /* The host heap is inside the reserved block. Writing to all of it
           must not touch memory outside the block. */
        void *native = nullptr;
        uint64_t offset =
            wasm_runtime_module_malloc(guest.instance, 8 * 1024, &native);
        ASSERT_NE(offset, 0u);
        memset(native, 0x5A, 8 * 1024);
        EXPECT_GE(offset, kPageSize);
        EXPECT_LT(offset + 8 * 1024, 3u * kPageSize);

        void *base = wasm_memory_get_base_address(guest.memory);
        uint32_t value = 0;

        ASSERT_TRUE(guest.call("grow", { 1 }, &value)) << guest.exception();
        EXPECT_EQ(value, 2u);
        EXPECT_EQ(wasm_memory_get_base_address(guest.memory), base);
        ASSERT_TRUE(guest.call("grow", { 1 }, &value)) << guest.exception();
        EXPECT_EQ(value, UINT32_MAX);
        EXPECT_EQ(g_allocator.linear_realloc_calls, 0u);
        wasm_runtime_module_free(guest.instance, offset);
    }

    EXPECT_EQ(g_allocator.linear_free_calls, 1u);
}

TEST_F(FixedLinearMemoryTest, host_heap_pages_come_on_top_of_the_maximum)
{
    Guest guest(bounded_module_with_limits(1, 4));
    ASSERT_TRUE(guest.instantiate(0, 16 * 1024)) << guest.error;

    EXPECT_EQ(g_allocator.last_linear_malloc_size, 5u * kPageSize);
    EXPECT_EQ(wasm_memory_get_cur_page_count(guest.memory), 2u);
    EXPECT_EQ(wasm_memory_get_max_page_count(guest.memory), 5u);
}

/* WebAssembly requires zeroed linear memory. The allocator in this test fills
   every block with a pattern. The runtime must zero the initial guest bytes and
   must not touch the rest of the reservation. */
TEST_F(FixedLinearMemoryTest, initial_bytes_are_zero_with_a_dirty_allocator)
{
    g_allocator.poison_tail = true;
    g_allocator.poison_offset = 0;

    Guest guest(bounded_module);
    ASSERT_TRUE(guest.instantiate()) << guest.error;
    ASSERT_EQ(g_allocator.last_linear_malloc_size, 8u * kPageSize);

    uint32_t value = UINT32_MAX;
    ASSERT_TRUE(guest.call("load32", { 0 }, &value)) << guest.exception();
    EXPECT_EQ(value, 0u);
    ASSERT_TRUE(guest.call("load32", { kPageSize - 4 }, &value))
        << guest.exception();
    EXPECT_EQ(value, 0u);

    const uint8_t *bytes = static_cast<const uint8_t *>(
        wasm_memory_get_base_address(guest.memory));
    ASSERT_NE(bytes, nullptr);
    for (uint32_t offset = 0; offset < kPageSize; offset++) {
        ASSERT_EQ(bytes[offset], 0u) << "non-zero byte at offset " << offset;
    }
    EXPECT_EQ(bytes[kPageSize], 0xA5u);
    EXPECT_EQ(bytes[8u * kPageSize - 1], 0xA5u);

    /* The bytes that memory.grow adds are zero too. */
    ASSERT_TRUE(guest.call("grow", { 1 }, &value)) << guest.exception();
    EXPECT_EQ(value, 1u);
    for (uint32_t offset = kPageSize; offset < 2u * kPageSize; offset++) {
        ASSERT_EQ(bytes[offset], 0u) << "non-zero byte at offset " << offset;
    }
    EXPECT_EQ(bytes[2u * kPageSize], 0xA5u);
}

/* A cap below the initial size does not shrink the memory. The runtime logs a
   warning and keeps the initial size as the maximum. */
TEST_F(FixedLinearMemoryTest, cap_below_initial_size_is_ignored)
{
    Guest guest(bounded_module_with_limits(2, 4));
    ASSERT_TRUE(guest.instantiate(1)) << guest.error;

    EXPECT_EQ(g_allocator.linear_malloc_calls, 1u);
    EXPECT_EQ(g_allocator.last_linear_malloc_size, 2u * kPageSize);
    EXPECT_EQ(wasm_memory_get_cur_page_count(guest.memory), 2u);
    EXPECT_EQ(wasm_memory_get_max_page_count(guest.memory), 2u);

    uint32_t value = 0;
    ASSERT_TRUE(guest.call("grow", { 1 }, &value)) << guest.exception();
    EXPECT_EQ(value, UINT32_MAX);
}

#if WASM_ENABLE_MEMORY64 != 0
/* The memory64 maximum 0xffffffff plus the host heap pages does not fit in 32
   bits. The sum must not wrap to a small value: the reservation would be
   smaller than the initial size and the host heap setup would write outside the
   block. The instantiation fails before the allocator is called. */
TEST_F(FixedLinearMemoryTest, memory64_maximum_does_not_wrap_with_host_heap)
{
    /* A 128 KiB heap adds 2 pages: the sum wraps to 1. A 16 KiB heap adds 1
       page: the sum wraps to 0. */
    for (uint32_t heap_size : { 128u * 1024u, 16u * 1024u }) {
        Guest guest(memory64_large_maximum_module);
        ASSERT_NE(guest.module, nullptr) << guest.error;
        EXPECT_FALSE(guest.instantiate(0, heap_size)) << heap_size;
        EXPECT_NE(
            std::string(guest.error).find("allocate linear memory failed"),
            std::string::npos)
            << guest.error;
        EXPECT_EQ(g_allocator.linear_malloc_calls, 0u) << heap_size;
    }
}

TEST_F(FixedLinearMemoryTest, memory64_reserves_the_maximum_and_the_host_heap)
{
    Guest guest(memory64_small_maximum_module);
    ASSERT_TRUE(guest.instantiate(0, 128 * 1024)) << guest.error;

    EXPECT_EQ(g_allocator.linear_malloc_calls, 1u);
    EXPECT_EQ(g_allocator.last_linear_malloc_size, 6u * kPageSize);
    EXPECT_EQ(wasm_memory_get_cur_page_count(guest.memory), 3u);
    EXPECT_EQ(wasm_memory_get_max_page_count(guest.memory), 6u);
}
#endif

TEST_F(FixedLinearMemoryTest, byte_pages_grow_to_600000_in_place_and_zero)
{
    g_allocator.poison_tail = true;
    g_allocator.poison_offset = 100;

    {
        Guest guest(bounded_byte_module);
        ASSERT_TRUE(guest.instantiate()) << guest.error;

        EXPECT_EQ(g_allocator.linear_malloc_calls, 1u);
        EXPECT_EQ(g_allocator.last_linear_malloc_size, 600000u);
        EXPECT_EQ(wasm_memory_get_bytes_per_page(guest.memory), 1u);
        EXPECT_EQ(wasm_memory_get_cur_page_count(guest.memory), 100u);
        EXPECT_EQ(wasm_memory_get_max_page_count(guest.memory), 600000u);

        void *initial_base = wasm_memory_get_base_address(guest.memory);
        ASSERT_NE(initial_base, nullptr);
        ASSERT_TRUE(guest.call("store32", { 0, 0xAABBCCDDu }))
            << guest.exception();
        ASSERT_TRUE(guest.call("store32", { 96, 0x55667788u }))
            << guest.exception();
        EXPECT_FALSE(guest.call("load32", { 97 }));
        EXPECT_EQ(guest.exception(), kOutOfBounds);

        uint32_t value = 0;
        ASSERT_TRUE(guest.call("grow", { 599900 }, &value))
            << guest.exception();
        EXPECT_EQ(value, 100u);
        EXPECT_EQ(g_allocator.linear_realloc_calls, 0u);
        EXPECT_EQ(wasm_memory_get_base_address(guest.memory), initial_base);
        EXPECT_EQ(wasm_memory_get_cur_page_count(guest.memory), 600000u);

        const uint8_t *bytes = static_cast<const uint8_t *>(initial_base);
        for (uint32_t offset = 100; offset < 600000u; offset++) {
            ASSERT_EQ(bytes[offset], 0u)
                << "non-zero byte at offset " << offset;
        }
        ASSERT_TRUE(guest.call("load32", { 0 }, &value)) << guest.exception();
        EXPECT_EQ(value, 0xAABBCCDDu);
        ASSERT_TRUE(guest.call("load32", { 96 }, &value)) << guest.exception();
        EXPECT_EQ(value, 0x55667788u);
        EXPECT_FALSE(guest.call("load32", { 599997 }));
        EXPECT_EQ(guest.exception(), kOutOfBounds);

        ASSERT_TRUE(guest.call("grow", { 1 }, &value)) << guest.exception();
        EXPECT_EQ(value, UINT32_MAX);
        EXPECT_EQ(wasm_memory_get_base_address(guest.memory), initial_base);
        EXPECT_EQ(g_allocator.linear_realloc_calls, 0u);
    }

    EXPECT_EQ(g_allocator.linear_free_calls, 1u);
    EXPECT_EQ(g_allocator.last_freed_linear_ptr, g_allocator.last_linear_ptr);
}

TEST_F(FixedLinearMemoryTest, unbounded_byte_pages_require_limit_or_cap)
{
    {
        Guest uncapped(unbounded_byte_module);
        EXPECT_FALSE(uncapped.instantiate());
        EXPECT_EQ(g_allocator.linear_malloc_calls, 0u);
        EXPECT_NE(std::string(uncapped.error)
                      .find("fixed linear memory needs a declared maximum or "
                            "max_memory_pages"),
                  std::string::npos)
            << uncapped.error;
    }

    {
        Guest capped(unbounded_byte_module);
        ASSERT_TRUE(capped.instantiate(600000)) << capped.error;
        EXPECT_EQ(g_allocator.linear_malloc_calls, 1u);
        EXPECT_EQ(g_allocator.last_linear_malloc_size, 600000u);

        void *initial_base = wasm_memory_get_base_address(capped.memory);
        uint32_t value = 0;
        ASSERT_TRUE(capped.call("grow", { 599900 }, &value))
            << capped.exception();
        EXPECT_EQ(value, 100u);
        EXPECT_EQ(wasm_memory_get_base_address(capped.memory), initial_base);
        ASSERT_TRUE(capped.call("grow", { 1 }, &value)) << capped.exception();
        EXPECT_EQ(value, UINT32_MAX);
        EXPECT_EQ(g_allocator.linear_realloc_calls, 0u);
    }

    EXPECT_EQ(g_allocator.linear_free_calls, 1u);
}

/* With 1-byte pages, the cap counts bytes. */
TEST_F(FixedLinearMemoryTest, byte_pages_cap_counts_bytes)
{
    {
        Guest guest(unbounded_byte_module);
        ASSERT_TRUE(guest.instantiate(150)) << guest.error;

        EXPECT_EQ(g_allocator.linear_malloc_calls, 1u);
        EXPECT_EQ(g_allocator.last_linear_malloc_size, 150u);
        EXPECT_EQ(wasm_memory_get_max_page_count(guest.memory), 150u);

        uint32_t value = 0;
        ASSERT_TRUE(guest.call("grow", { 50 }, &value)) << guest.exception();
        EXPECT_EQ(value, 100u);
        ASSERT_TRUE(guest.call("grow", { 1 }, &value)) << guest.exception();
        EXPECT_EQ(value, UINT32_MAX);
        EXPECT_EQ(g_allocator.linear_realloc_calls, 0u);
    }

    /* A cap below the initial size of 100 bytes is ignored. */
    Guest ignored(unbounded_byte_module);
    ASSERT_TRUE(ignored.instantiate(50)) << ignored.error;
    EXPECT_EQ(g_allocator.last_linear_malloc_size, 100u);
    EXPECT_EQ(wasm_memory_get_max_page_count(ignored.memory), 100u);
}

} // namespace
