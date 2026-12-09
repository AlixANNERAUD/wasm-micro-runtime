;; Copyright (C) 2026 WAMR Community.  All rights reserved.
;; SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

;; Each export tail-calls the native import "add", directly or through a
;; table. The "outermost" exports are called by the host: the tail call
;; replaces the only bytecode frame. The "nested" exports call a helper
;; that does the tail call: the result returns to a bytecode caller.
(module
  (type $binary (func (param i32 i32) (result i32)))
  (import "host" "add" (func $add (type $binary)))
  (table 1 funcref)
  (elem (i32.const 0) func $add)

  (func $tail_direct (type $binary)
    (return_call $add (local.get 0) (local.get 1)))

  (func $tail_indirect (type $binary)
    (return_call_indirect (type $binary)
      (local.get 0) (local.get 1) (i32.const 0)))

  (func (export "outermost_direct") (type $binary)
    (return_call $add (local.get 0) (local.get 1)))

  (func (export "outermost_indirect") (type $binary)
    (return_call_indirect (type $binary)
      (local.get 0) (local.get 1) (i32.const 0)))

  (func (export "nested_direct") (type $binary)
    (i32.add
      (call $tail_direct (local.get 0) (local.get 1))
      (i32.const 1000)))

  (func (export "nested_indirect") (type $binary)
    (i32.add
      (call $tail_indirect (local.get 0) (local.get 1))
      (i32.const 1000))))
