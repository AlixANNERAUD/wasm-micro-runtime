/*
 * Copyright (C) 2026 WAMR Community.  All rights reserved.
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

#include "gtest/gtest.h"
#include "wasm_export.h"

#include <cstring>
#include <string>
#include <vector>

/*
 * The WABT release that the unit tests use cannot assemble the "pagesize"
 * keyword, so these modules are written as bytes.
 */

/*
 * (module (memory 3 4 (pagesize 1)))
 */
static const std::vector<uint8_t> byte_page_module = {
    0x00, 0x61, 0x73, 0x6d, 0x01, 0x00, 0x00, 0x00,
    0x05, 0x05, 0x01, 0x09, 0x03, 0x04, 0x00,
};

/*
 * (module (memory 1 2 (pagesize 65536)))
 * The page size flag is present, but the page size is the standard one.
 */
static const std::vector<uint8_t> explicit_standard_page_module = {
    0x00, 0x61, 0x73, 0x6d, 0x01, 0x00, 0x00, 0x00,
    0x05, 0x05, 0x01, 0x09, 0x01, 0x02, 0x10,
};

/*
 * (module (memory (export "memory") 1 2))
 */
static const std::vector<uint8_t> standard_module = {
    0x00, 0x61, 0x73, 0x6d, 0x01, 0x00, 0x00, 0x00, 0x05,
    0x04, 0x01, 0x01, 0x01, 0x02, 0x07, 0x0a, 0x01, 0x06,
    0x6d, 0x65, 0x6d, 0x6f, 0x72, 0x79, 0x02, 0x00,
};

class CustomPageSizesDisabledTest : public testing::Test
{
  protected:
    void SetUp() override { ASSERT_TRUE(wasm_runtime_init()); }

    void TearDown() override { wasm_runtime_destroy(); }

    wasm_module_t load(const std::vector<uint8_t> &source)
    {
        binary = source;
        return wasm_runtime_load(binary.data(), (uint32_t)binary.size(), error,
                                 sizeof(error));
    }

    std::vector<uint8_t> binary;
    char error[128] = {};
};

TEST_F(CustomPageSizesDisabledTest, rejects_one_byte_pages)
{
    EXPECT_EQ(load(byte_page_module), nullptr);
    EXPECT_NE(std::string(error).find("custom page sizes require "
                                      "WAMR_BUILD_CUSTOM_PAGE_SIZES"),
              std::string::npos)
        << error;
}

TEST_F(CustomPageSizesDisabledTest, rejects_explicit_standard_page_size)
{
    EXPECT_EQ(load(explicit_standard_page_module), nullptr);
    EXPECT_NE(std::string(error).find("custom page sizes require "
                                      "WAMR_BUILD_CUSTOM_PAGE_SIZES"),
              std::string::npos)
        << error;
}

TEST_F(CustomPageSizesDisabledTest, standard_pages_still_work)
{
    wasm_module_t module = load(standard_module);
    ASSERT_NE(module, nullptr) << error;
    wasm_module_inst_t instance =
        wasm_runtime_instantiate(module, 8192, 0, error, sizeof(error));
    ASSERT_NE(instance, nullptr) << error;

    wasm_memory_inst_t memory = wasm_runtime_get_default_memory(instance);
    ASSERT_NE(memory, nullptr);
    EXPECT_EQ(wasm_memory_get_bytes_per_page(memory), 65536u);
    EXPECT_EQ(wasm_memory_get_cur_page_count(memory), 1u);

    wasm_runtime_deinstantiate(instance);
    wasm_runtime_unload(module);
}
