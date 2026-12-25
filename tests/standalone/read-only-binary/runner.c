/* SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception */
#include "wasm_export.h"
#ifndef WASM_ENABLE_READ_ONLY_BINARY
#define WASM_ENABLE_READ_ONLY_BINARY 0
#endif
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

int
main(int argc, char **argv)
{
    char error[256] = { 0 };
    struct stat status;
    int file, protection = PROT_READ;
    uint8_t *bytes;
    wasm_module_t module;
    wasm_module_inst_t instance;
    wasm_exec_env_t environment;
    wasm_function_inst_t function;
    uint32_t argument;

    if ((argc != 4 && argc != 5) || !wasm_runtime_init())
        return 1;
    if (!strcmp(argv[1], "copy"))
        protection |= PROT_WRITE;
#if WASM_ENABLE_READ_ONLY_BINARY != 0
    if (!strcmp(argv[1], "mapped"))
        protection |= PROT_WRITE;
#endif
    file = open(argv[2], O_RDONLY);
    if (file < 0 || fstat(file, &status) || status.st_size <= 0
        || (uint64_t)status.st_size > UINT32_MAX)
        return 1;
    bytes = mmap(NULL, status.st_size, protection, MAP_PRIVATE, file, 0);
    close(file);
    if (bytes == MAP_FAILED)
        return 1;
#if WASM_ENABLE_READ_ONLY_BINARY != 0
    if (strcmp(argv[1], "prepared") != 0) {
        if (!wasm_runtime_prepare_binary(bytes, status.st_size, error,
                                         sizeof(error))) {
            puts("rejected");
            goto done;
        }
        if (!strcmp(argv[1], "mapped")
            && mprotect(bytes, status.st_size, PROT_READ))
            return 1;
    }
#endif
    module = wasm_runtime_load(bytes, status.st_size, error, sizeof(error));
    if (!module) {
        puts("rejected");
    }
    else {
        instance = wasm_runtime_instantiate(module, 512 * 1024, 0, error,
                                            sizeof(error));
        if (!instance) {
            fprintf(stderr, "%s\n", error);
            return 1;
        }
        environment = wasm_runtime_get_exec_env_singleton(instance);
        function = wasm_runtime_lookup_function(instance, "run");
        if (!environment || !function)
            return 1;
        argument = strtoul(argv[3], NULL, 10);
#if WASM_ENABLE_INSTRUCTION_METERING != 0
        wasm_runtime_set_instruction_count_limit(
            environment, argc == 5 ? atoi(argv[4]) : INT32_MAX);
#endif
        if (!wasm_runtime_call_wasm(environment, function, 1, &argument)) {
#if WASM_ENABLE_INSTRUCTION_METERING != 0
            if (argc == 5 && wasm_runtime_can_resume_wasm(environment)) {
                puts("suspended");
                wasm_runtime_set_instruction_count_limit(environment, INT32_MAX);
                if (!wasm_runtime_resume_wasm(environment, 1, &argument))
                    return 1;
            }
            else
#endif
            {
                fprintf(stderr, "%s\n", wasm_runtime_get_exception(instance));
                return 1;
            }
        }
        printf("%u\n", argument);
        wasm_runtime_deinstantiate(instance);
        wasm_runtime_unload(module);
    }
#if WASM_ENABLE_READ_ONLY_BINARY != 0
done:
#endif
    munmap(bytes, status.st_size);
    wasm_runtime_destroy();
    return 0;
}
