// Stub file for prim_assert macros when compiling with Verilator standalone.
// The real prim_assert.sv is preferred; use this only as a fallback.

`ifndef PRIM_ASSERT_STUBS_SVH
`define PRIM_ASSERT_STUBS_SVH

`ifndef PRIM_ASSERT_STANDARD_MACROS
`define ASSERT(name, prop)
`define ASSERT_IF(name, prop, en)
`define ASSERT_KNOWN(name, sig)
`define ASSERT_KNOWN_IF(name, sig, en)
`define ASSERT_INIT(name, prop)
`endif

`endif
