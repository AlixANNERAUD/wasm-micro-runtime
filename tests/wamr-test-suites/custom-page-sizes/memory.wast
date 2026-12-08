;; SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

(module
  (memory 0 65537 (pagesize 1))
  (func (export "size") (result i32) (memory.size))
  (func (export "grow") (param i32) (result i32) (memory.grow (local.get 0)))
  (func (export "load") (param i32) (result i32) (i32.load8_u (local.get 0))))

(assert_return (invoke "size") (i32.const 0))
(assert_trap (invoke "load" (i32.const 0)) "out of bounds memory access")
(assert_return (invoke "grow" (i32.const 65537)) (i32.const 0))
(assert_return (invoke "size") (i32.const 65537))
(assert_return (invoke "load" (i32.const 65536)) (i32.const 0))
(assert_trap (invoke "load" (i32.const 65537)) "out of bounds memory access")
(assert_return (invoke "grow" (i32.const 1)) (i32.const -1))

(module
  (memory 1 2 (pagesize 65536))
  (func (export "size") (result i32) (memory.size)))

(assert_return (invoke "size") (i32.const 1))
