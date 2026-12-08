# Byte-sized memory pages

Build the classic or fast interpreter with `WAMR_BUILD_CUSTOM_PAGE_SIZES=1` and
`WAMR_BUILD_AOT=0`.
Use a version of wasm-tools that supports custom page sizes.

```sh
wasm-tools parse memory.wat -o memory.wasm
iwasm --heap-size=0 -f grow_by_one_byte memory.wasm
```

The function returns 4. The memory starts at 3 bytes and grows by 1 byte.
