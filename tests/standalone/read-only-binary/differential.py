# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
"""Run with the stock and read-only builds of runner.c, in that order."""

from pathlib import Path
import subprocess
import sys
import tempfile


def unsigned(value):
    result = bytearray()
    while value >= 128:
        result.append((value & 127) | 128)
        value >>= 7
    return bytes(result) + bytes([value])


def sized(data):
    return unsigned(len(data)) + data


def module(body, helpers=()):
    # Type 0 is (i32) -> i32. Type 64 needs a two-byte signed block index.
    functions = [*helpers, body]
    types = b"\x41" + b"\x60\x01\x7f\x01\x7f" * 65
    count = unsigned(len(functions))
    code = count + b"".join(sized(b"\0" + f + b"\x0b") for f in functions)
    return (
        b"\0asm\x01\0\0\0"
        + b"\x01" + sized(types)
        + b"\x03" + sized(count + bytes(len(functions)))
        + b"\x06" + sized(b"\x01\x7e\x01\x42\0\x0b")
        + b"\x07" + sized(b"\x01\x03run\0" + unsigned(len(helpers)))
        + b"\x0a" + sized(code)
    )


def cases():
    argument = b"\x20\0"
    one = b"\x41\x01"
    wide = b"\x42\x01\x42\x02" + argument + b"\x1b"
    for value in (0, 1, 17, 0xffffffff):
        yield module(wide + b"\xa7"), value, 1 if value else 2
        yield module(one + wide + b"\x1a"), value, 1
        yield module(argument + b"\xad\x24\0\x23\0\xa7"), value, value
        yield module(argument + b"\x22\0\x21\0" + argument), value, value
        yield module(argument + b"\x02\xc0\0\x03\0\x0b\x0b"), value, value
        yield module(one + argument + b"\x04\xc0\0\x05\x0b"), value, 1
        yield module(one + b"\x42\0\x1a" * 5000 + wide + b"\x1a"), value, 1
        yield module(one + b"\x42\0" * 4096 + b"\x1a" * 4096), value, 1
        yield module(wide + b"\xa7", [one + b"\x42\0\x1a" * 4096]), value, 1 if value else 2
        # Exercise both widths in the same function.
        narrow = one + one + argument + b"\x1b\x1a"
        yield module(narrow + wide + b"\xa7"), value, 1 if value else 2
        yield module(wide + b"\x1a" + narrow + argument), value, value
        yield module(one + b"\x42\0\x1a" * 65 + narrow), value, 1
        yield module(one + b"\x44" + bytes(8) + b"\x1a"), value, 1
        typed = b"\x42\x01\x42\x02" + argument + b"\x1c\x01\x7e\xa7"
        yield module(typed), value, 1 if value else 2
    for depth in (0, 1, 127, 128, 255, 256, 5000):
        # The outer if forces the scanner to skip all the encoded depths.
        table = argument + b"\x0e\x02" + unsigned(depth) + b"\0" + unsigned(depth)
        nested = b"\x02\x40" * (depth + 1) + table + b"\x0b"
        # Only a branch to the innermost block executes the assignment.
        nested += b"\x41\x03\x21\0" + b"\x0b" * depth
        body = one + b"\x04\x40" + nested + b"\x0b" + argument
        for index in (0, 1, 2, 0xffffffff):
            yield module(body), index, 3 if index == 1 or depth == 0 else index
    # Unknown operands after an unconditional branch stay plain.
    for dead in (b"\x1a", b"\x1b\x1a", b"\x42\0\x1a", b"\x42\0\x41\0\x1b\x1a"):
        yield module(one + b"\x0f" + dead), 0, 1
    for invalid in (
        one + b"\x42\0\xc5", b"\x42\0\x42\0" + one + b"\xc6\xa7",
        b"", b"\x1a", b"\x1b", b"\x42\0", b"\x23\x01", b"\x20\x01",
        one + b"\x24\0", b"\x02\x40", b"\x02\xc1\0\x0b",
        one + b"\x0e\x01\0\x80\x01", one + b"\x0e\x80",
        b"\x42\0" + one + one + b"\x1b", wide + b"\x1a\xff",
    ):
        yield module(invalid), 0, "rejected"
    yield module(one)[:-1], 0, "rejected"
    yield module(one).replace(b"run", b"ru\xff"), 0, "rejected"


def prepared_cases():
    one = b"\x41\x01"
    wide = b"\x42\x01"
    yield one + wide + b"\xc5", 1
    yield wide + wide + one + b"\xc6\xa7", 1
    for invalid in (
        one + wide + b"\x1a", wide + wide + one + b"\x1b\xa7",
        one + one + b"\xc5", one + one + one + b"\xc6",
        one + b"\x0f\xc5", one + b"\x0f\xc6\x1a",
        one + b"\x0f\x1b\xc5", one + b"\x0f" + wide + b"\x1a",
        wide + one + one + b"\xc6", wide + wide + wide + b"\xc6\xa7",
    ):
        yield invalid, "rejected"


def main(stock, patched):
    with tempfile.TemporaryDirectory() as directory:
        path = Path(directory) / "case.wasm"
        for number, (data, argument, expected) in enumerate(cases(), 1):
            path.write_bytes(data)
            for program, mode in ((stock, "copy"), (patched, "copy"), (patched, "mapped")):
                output = subprocess.check_output(
                    [program, mode, path, str(argument)], text=True, timeout=10
                ).strip()
                if output != str(expected):
                    raise SystemExit(f"case {number}, {program} {mode}: {output}, expected {expected}")
        print(f"{number} cases passed in all three modes")
        for number, (body, expected) in enumerate(prepared_cases(), 1):
            path.write_bytes(module(body))
            output = subprocess.check_output(
                [patched, "prepared", path, "0"], text=True, timeout=10
            ).strip()
            if output != str(expected):
                raise SystemExit(f"prepared case {number}: {output}, expected {expected}")
        print(f"{number} prepared cases passed")
        # Take the default branch twice. A small table fits the same budget.
        for count in (15, 100000):
            body = b"\x03\x40\x02\x40\x41\x7f\x0e" + unsigned(count)
            body += bytes(count + 1) + b"\x0b\x20\0\x41\x01\x6b\x22\0\x0d\0\x0b\x20\0"
            path.write_bytes(module(body))
            for program, mode in ((stock, "copy"), (patched, "mapped")):
                output = subprocess.check_output(
                    [program, mode, path, "2", "64"], text=True, timeout=10
                ).splitlines()
                expected = ["suspended", "0"] if count > 15 and mode == "mapped" else ["0"]
                if output != expected:
                    raise SystemExit(f"budget {count}, {mode}: {output}, expected {expected}")
        print("branch table budgets and resume passed")


if __name__ == "__main__":
    main(*sys.argv[1:])
