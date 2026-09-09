# Memory-safety and high-priority bug audit

Scope: C interpreter sources on arm64 macOS. The initial audit was followed by the fixes and validation summarized below. Numbered findings and their source line references describe the **pre-fix** implementation.

## Fix status

- Variable-table lifetime: function parameters are looked up again after expression evaluation (`fn_variable_growth`).
- Program mutation: NEW/LOAD/MERGE/DELETE/RENUM/RUN/CONT reject stored-program use with `ILLEGAL DIRECT` (`program_mutation_guard`). Accepted edits invalidate continuation and saved execution state; failed unchanged edits preserve it (`cont_edit_invalidation`, `cont_failed_edits`).
- DIM: size arithmetic is checked; allocations and string initialization complete before replacing or publishing an array (`dim_transaction`, `tests/dim_fault.c`). The same fault test checks variable/array name-allocation failures.
- Recursion: 64 active user-function calls maximum, plus a shared 512-entry recursive parser budget. The additional parser budget closes the deeply parenthesized function-body case found during integration (`fn_recursion`, `fn_mutual_recursion`, `expression_depth`).
- Integer conversion: shared type/finiteness/range checks precede casts; decimal source line numbers also reject overflow (`numeric_conversion`, `numeric_conversion_ranges`). Rejected random seeds do not advance the generator (`rnd_invalid_seed`).
- Screen drawing: LINE rejects endpoints outside the virtual screen before subtraction or rasterization (`line_bounds`).

Final validation:

- 49 golden cases, allocation-failure checks, and seeded fuzz/stress pass normally and in an isolated UBSan build with `-fno-sanitize-recover=all`.
- All 49 golden cases and allocation-failure checks pass with Guard Malloc verified active in each process.
- `make lint`, an additional Clang analyzer run covering `.inc` files, and `git diff --check` pass. `make test-mem` explicitly skips Darwin.
- Local evidence: `build/audit/integration-{normal,ubsan,guard,lint,analyzer}.log`.

## Initial checks and limitations

- Built with the existing Nix-provided Clang 21.1.8 and `-fsanitize=undefined,float-cast-overflow`, debug information, and frame pointers.
- The full existing golden and seeded fuzz/stress suite passed with the UBSan binary in an isolated workspace.
- All 37 golden cases also passed when invoked directly with macOS Guard Malloc; its activation was verified in each process's stderr. Passing `DYLD_INSERT_LIBRARIES` through the shell harness alone did **not** reliably preserve instrumentation, so those cases were rerun directly.
- `make lint` and a separate Clang analyzer invocation including `.inc` files reported no project findings.
- AddressSanitizer could not be used: a process sample showed recursive ASan initialization deadlocking in `StaticSpinMutex::LockSlow`, through `get_dyld_hdr` and macOS allocation code, before `main`. A basic `PRINT 2+2` completes immediately in the normal binary and UBSan binary.
- This does not establish absence of leaks or memory bugs. No Valgrind/LeakSanitizer result is claimed. Allocation-failure paths have not been exhaustively fault-injected.

Local logs, reproduction inputs, binaries, and the isolated test workspace are in `build/audit/` (untracked build artifacts).

## 1. High: user-function evaluation can use freed variable storage

Locations: `src/basic.c:854–888` (`functions_eval`), `src/basic.c:339` (`vars_get`).

`functions_eval` retains a `Variable *param` across expression evaluation. Evaluating an unknown variable creates it, potentially reallocating `interp->vars`. When the function restores an existing parameter, it accesses the stale pointer. This is a use-after-free, potentially corrupting heap memory.

Reproduction input generator:

```sh
python3 - <<'PY' > build/audit/fn-realloc.in
print("X=99")
for i in range(31):
    print(f"V{i}=0")
print("DEF FNF(X)=Y")
print("PRINT FNF(1)")
print("PRINT X")
PY
DYLD_INSERT_LIBRARIES=/usr/lib/libgmalloc.dylib ./build/basic < build/audit/fn-realloc.in
```

Observed: SIGSEGV with Guard Malloc. The table initially has capacity 32; reading `Y` grows it while the function retains the pointer to `X`.

Suggested fix: reacquire the parameter by name after evaluating the expression, or use stable variable storage. Add a regression that crosses the table-capacity boundary and verifies that `X` is restored to 99.

## 2. High: program mutation during execution frees live tokens

Locations: `src/basic_runtime.inc:1684` (`handle_stmt_new`), `:1930` (`basic_new`), `:549` (`execute_statement_list`); `src/basic.c:490` (`tokenizer_next`).

```basic
10 NEW:PRINT "AFTER"
RUN
```

Observed: SIGSEGV with Guard Malloc. The active tokenizer borrows the stored line's token array. `NEW` frees that array, and processing the following colon-separated statement reads freed tokens.

Suggested fix: define safe semantics for program-mutating commands during `RUN` (for example, reject them, or stop execution before discarding borrowed source/tokens). Audit `LOAD`, `MERGE`, `RENUM`, and `DELETE` under the same ownership rule; do not assume fixing `NEW` alone covers them.

## 3. High: failed DIM leaves a dereferenceable null array

Locations: `src/basic_runtime.inc:1327–1342` (`execute_dim`), `src/basic.c:409` (`array_resolve_index`).

```basic
DIM A(2147483520,2147483520)
PRINT A(0,0)
```

Observed: `OUT OF MEMORY`, then UBSan reports member access through a null `Value` pointer. Replacing the second command with `DIM A(1)` also triggers a null-pointer diagnostic.

`DIM` destroys old storage and publishes the new dimensions/size before checking whether `calloc` succeeds. Failed allocation leaves nonzero bounds with `values == NULL`. Array access accepts the bounds; redimensioning tries to free elements through the null pointer. The example's dimensions are representable as both float and int, so this does not depend on the numeric-conversion bug below.

Suggested fix: validate dimensions and allocation-size arithmetic, allocate/initialize replacement storage first, and commit only on success. Preserve the original array on failure. Add deterministic allocator-failure tests rather than relying only on enormous dimensions.

## 4. High robustness: recursive user functions overflow the C stack

Locations: `src/basic_parser.inc:244–261`, `src/basic.c:854–874`.

```basic
DEF FNF(X)=FNF(X)
PRINT FNF(1)
```

Observed: UBSan stack-overflow report and process termination. There is no function-call depth limit or recursion rejection.

Suggested fix: enforce a bounded evaluation/call depth and return a BASIC error, including for mutual recursion. Ensure error unwinding restores parameters and releases temporary values.

## 5. High hardening priority: unchecked float-to-integer conversions

Examples confirmed by UBSan (run separately):

```basic
PRINT CHR$(1E30)
```

```basic
DIM A(1E30)
```

```basic
RANDOMIZE 1E30
```

Locations: `src/basic_parser.inc:75`, `src/basic_runtime.inc:1298`, `src/basic.c:892`. UBSan reports that `1e+30` is outside the representable range of `int`.

The same unchecked conversion pattern occurs in string lengths, array indices, screen coordinates, line targets, and other commands. Checking after the cast is too late; NaN and infinities also need handling.

Suggested fix: centralize checked conversion, validate numeric type, finiteness, and range before casting, and define fractional-value semantics per command. Be careful that converting `INT_MAX` to float rounds upward on this platform; use a wider comparison type or a safe exclusive bound. Test boundary values, huge literals, and non-finite expression results.

## Other observations

- Continuation is not consistently invalidated by program edits. Inserting line 25 between a stopped line 20 and line 30 makes `CONT` execute the newly inserted line because it saves an array index, not a stable execution position. The earlier documentation claiming that every edit invalidates continuation was incorrect; use `RUN` after editing until this is addressed.
- `LINE` iterates over the supplied coordinates without clipping to the 80-by-25 screen. Extreme off-screen coordinates exceeded bounded two/three-second probes. Reject or clip coordinates before rasterization, and review subtraction/absolute-value arithmetic for overflow.
- `vars_get` and `arrays_get` do not check their name `strdup` results before publishing entries. An allocation failure can leave a null name for subsequent `strcmp`. These paths need fault-injection coverage.

## Suggested fix order

1. Variable-table pointer lifetime and live-program mutation.
2. Transactional array allocation and allocation-failure handling.
3. Checked numeric conversions and bounded screen drawing.
4. Function recursion limits and continuation-state rules.

Use failing regression cases first, then rerun the full suite, UBSan, and direct Guard Malloc tests. Add an ASan/LSan run on a working runtime (such as Linux CI); this macOS startup failure is not an interpreter diagnostic.
