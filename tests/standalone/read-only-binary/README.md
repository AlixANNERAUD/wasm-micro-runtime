# Read-only binaries

Set `WAMR_BUILD_READ_ONLY_BINARY=1` to keep the bytes of a WebAssembly
module immutable. The option is off by default. It requires the classic
interpreter and the full loader. Disable ahead-of-time compilation,
just-in-time compilation, the debugger, garbage collection and exception
handling. Keep the whole input readable until unload.

Call `wasm_runtime_prepare_binary` once with a writable standard binary.
Discard it on failure. Save the result with a runtime format identifier.
The size stays the same. Preparation rejects internal opcodes. It changes
only untyped `drop` and `select` with a known 64-bit operand to 0xc5 and
0xc6. An unknown operand on an unreachable path keeps its plain opcode.
A typed select already carries its type.

With the option on, `wasm_runtime_load` takes the prepared bytes. It
validates each width again and rejects a mismatch in either direction.
The loader interns names with a trailing zero. Code and data segments stay
in the input. The interpreter reads block types and branch depths in their
original encoding. Selecting branch N scans the preceding N depths.

## Differential test on Linux

Build twice from this directory. Use the same compiler and target for both.

```sh
cmake -S . -B writable -DWAMR_BUILD_READ_ONLY_BINARY=0
cmake --build writable
cmake -S . -B immutable -DWAMR_BUILD_READ_ONLY_BINARY=1
cmake --build immutable
python3 differential.py writable/runner immutable/runner
```

The test gives the stock loader and the patched loader a private writable
copy. It also runs the patched loader on a private `PROT_READ` mapping.
Each run must produce the expected result or reject the malformed input
at load time. A crash or an instantiation failure fails the test.
The test also supplies prepared binaries directly to check width errors.
