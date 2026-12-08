(module
  (memory 3 4 (pagesize 1))
  (func (export "grow_by_one_byte") (result i32)
    (drop (memory.grow (i32.const 1)))
    (memory.size)))
