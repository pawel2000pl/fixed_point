# AGENTS.md - developing the Fixedpoint library

Instructions for AI coding agents working on this repository.
For how to *use* the library (types, pitfalls, accuracy) read `src/lib/AGENTS.md` first -
everything said there is also a requirement for the code you write here.

## Project overview

* `src/lib/fixedpoint.h` - header-only fixed point type `fixedpoint<T, TC, frac_bits>`.
* `src/lib/taylormath.h` + `src/lib/taylormath.cpp` - math functions (sin, cos, sqrt, asin, ln/log, exp)
  for any arithmetic type (fixed point, float, double). The `.cpp` holds the factorial table and must be linked.
* `src/lib/polyapprox.h` - piecewise cubic Hermite approximation of any function.
* `src/test_*.cpp` - test programs (exit code != 0 means failure). `test_2.cpp` writes plot data to `plots/`.
* `src/test_polygon.cpp` - the author's scratch file (git-ignored). Do not rely on it, do not "fix" it.
* `CMakeLists.txt` + `build.sh` - build and test (CMake + CTest; build output in `build/`).
* `ArduinoFixedPointTest/` - speed benchmark for the real target (ESP32-C3). `lib` is a symlink to `../src/lib`
  (`make_link.sh`), the sketch includes `lib/taylormath.cpp` directly.
* `Readme.md` - user documentation including the ESP32-C3 speed table.

The main target is **RISC-V RV32IMC (ESP32-C3, 160 MHz, no FPU)**. There:
* 32x32->64 multiplication is cheap (`mul` + `mulh`),
* 64/32 division is a software call (`__divdi3`) - about 4x slower than a 32-bit division,
* there is no `clz` instruction (no Zbb extension), floating point is emulated in software.

Keep this cost model in mind when choosing algorithms. The PC build is for testing.

## Build and test

`build.sh` can be run from any directory; CTest runs the tests with the repository root as the working
directory, so `test_2` writes plot data to `plots/` exactly as before:

~~~
./build.sh test                    # incremental Debug build (-g -O1) + run all tests
./build.sh rebuild test            # full rebuild + tests
./build.sh release test            # -O3 -Ofast build
./build.sh plots                   # test_2 + plots/plot.py -> plots/*.txt, plots/plot_*.png
./build.sh --std 17 --cxx clang++ test
~~~

Plain CMake works too: `cmake -B build/debug && cmake --build build/debug && (cd build/debug && ctest)`,
`cmake --build build/debug --target plots`. Programs end up in `build/<config>/bin/`.

`FIXEDPOINT_CXX_STANDARD` (default 23, `--std` in `build.sh`) is changed by the author on purpose to test
different standards - do not "fix" its default. The library must work with **C++11, 14, 17, 20 and 23**
and with **GCC and clang**. Before finishing a change also run the matrix
(g++ and clang++ x all standards, `-Werror`, `test_<number>` only - `test_polygon` is skipped):

~~~
./build.sh matrix
~~~

And the sanitizers (`-fsanitize=undefined,address`, C++20, must report nothing):

~~~
./build.sh sanitize
~~~

Requirements: no compilation warnings with `-Wall -Wextra`, all tests pass, sanitizers are clean.
Never make a test pass by loosening its tolerance without telling the author why
(a tolerance below the quantization of the input type is a valid reason - state it explicitly).

Speed can only be measured on the device (`ArduinoFixedPointTest`, results go to the table in `Readme.md`).
PC timings are only a rough hint. If a change may affect speed, say so and ask the author to measure.

## Compatibility rules

* Only the C++ standard library. No external dependencies. The code must compile for Arduino (ESP32):
  no exceptions, no RTTI requirements, no iostream in the library (stream operators are templates),
  no heap allocation in `fixedpoint.h` and `taylormath` (only the dynamic `PolyApprox` uses `std::vector`).
* C++11 `constexpr` functions: a single `return` statement, no `void` return type. Use the
  `FIXED_POINT_CONSTEXPR14` macro for functions that need C++14 `constexpr`.
* `std::round`, `std::sqrt`, `std::log2` in constant expressions are a GCC extension. Clang also defines
  `__GNUC__`, so such code must use `TAYLOR_CMATH_CONSTEXPR` (`defined(__GNUC__) && !defined(__clang__)`).
* Reading IEEE754 bits: only through `std::bit_cast` (`FIXED_POINT_HAS_BIT_CAST`, C++20). Never through a
  union (UB and not `constexpr`). Its results must stay bit-identical to the multiplication path
  (`x * 2^frac_bits` truncated toward zero) - test both with and without `FIXED_POINT_IEEE754_ALWAYS_MULTIPLICATE`.
* Construction from `double` must stay `constexpr` - taylormath uses `constexpr static const T pi2 = M_PI / 2;`.
* Constants come from `<cmath>` `M_*` macros (`M_PI`, `M_LN2`, `M_SQRT2`, ...), stored as `constexpr static const T`.

## Undefined behaviour to avoid

* Left shift of a negative signed value (UB before C++20) - use `fixedpoint_helpers::unsigned_shl`
  or `static_signed_shl` (it shifts the unsigned representation).
* Shift by a count >= the width of the type - check template-computed shift counts, use
  `enable_if`/separate overloads instead of a ternary with a negative constant shift.
* Signed overflow in intermediate results. The arithmetic of `fixedpoint` wraps on overflow of the *result*
  (documented), but internal helpers and algorithms must not overflow.
* Pointers before the beginning of a buffer (`p = buf - 1`), even if never dereferenced.
* Specializations in `namespace std` already exist (`is_arithmetic`, `is_signed`, `numeric_limits`, `hash`, ...).
  Do not add new ones without a reason.

## Design of `fixedpoint` arithmetic (do not break these invariants)

All logic is in `fixedpoint_helpers::fixed_operations<A, B, C>` and is computed at compile time.

* `result_type<A, B>`: the larger buffer type, the larger `TC`, `max(frac_bits)`. Non-fixed operands
  (int, float) are converted to the format of the other operand. Compound operators (`+=`, ...) keep the
  type of the left operand (`result_type_base`).
* **Multiplication**: the raw product has `a_acc + b_acc` fraction bits, the result `c_acc`. The excess is a
  "shift budget": first it uses the extra width of `TC` over `T` (shift after multiplying),
  the rest is split between the operands proportionally to their fraction bits (shift before multiplying,
  `value_splitter`). The sum of all shifts equals exactly the needed change of scale, so **the intermediate
  value never exceeds the scale of the result** - an overflow happens only when the result itself overflows.
* Dropped bits are **rounded** (`static_signed_shl_round`, `(x >> s) + ((x >> (s-1)) & 1)` - cannot overflow,
  unlike `(x + half) >> s`). `FIXED_POINT_MULTIPLICATION_TRUNCATE` switches back to truncation.
  Rounding costs ~6 instructions for `_s` types (measured on ESP32: multiplication +24%).
* **Division**: the dividend is shifted left as much as `TC` allows, the rest is split between dropping
  divisor bits and shifting the quotient. Division by zero (including a divisor that becomes zero after
  dropping bits) saturates to `max()`/`lowest()` by the sign of the dividend - for every type.
  Modulo by zero returns the dividend.
* Integer operands have 0 fraction bits, so `fixed * int` and `fixed / int` need no pre-shift - they are exact
  (up to truncation). Prefer them in algorithms.

When you change `fixed_operations`, verify on random data that the maximum and mean error (in ULP) did not get
worse for `fixed32_s`, `fixed32_a`, `fixed64`, and that `constexpr` evaluation still works.

## Writing taylormath functions

* Generic `T`: every function must work for fixed point types (`_s`, `_a`, `fixed64`), `float` and `double`.
  Test at least `fixed32_s`, `fixed32_a`, `fixed64`, `float`, `double`.
* Every loop iteration calls `TAYLOR_INCREMENT_LOOP_COUNTER` (iteration counts are plotted).
* Series loops stop when the result stops changing, with a hard limit constant
  (`asin_max_terms`, `atanh_max_terms`, `max_iter`).
* Multiply/divide by powers of 2 with `mul_by_pow2` / `div_by_pow2` / `div_by_pow2_round`
  (shifts for fixed point, exact scaling for floating point).
* **Never compute big integers times small values** (e.g. `factorial * x^n / factorial2`) - it overflows.
  Compute each term from the previous one (recurrence) - see `base_asin1`/`base_asin2`.
* **Precision of `_s` types**: a product of two numbers below 1 loses ~8 bits of each operand and a quotient keeps
  only ~7 fraction bits. So:
  * keep operands of products large (multiply by the integer factor first: `part * ((2i+1)*(2i+1)) * x2`),
  * scale small dividends: `div_by_pow2_round(mul_by_pow2(a, k) / b, k)` with `k = max_pow2_exponent<T>()`,
  * never divide by a value that can be small (Newton's sqrt starts *above* the root, ln reduces its argument
    to [1/sqrt(2), sqrt(2)) by powers of two).
* Saturate instead of overflowing (see `exp`: `x >= ln(max())` returns `max()`/infinity).
* Domain errors: `quiet_NaN()` (0 for fixed point), `ln(0)` returns `-infinity()` or `lowest()`.
* Functions that use static locals (`max_arg` in `exp`, `half` in `asin`) initialize them on the first call.
* To check for overflows, temporarily instrument `fixed_operations` (`__builtin_add_overflow`,
  `__builtin_mul_overflow`, narrowing from `TC` to `T`, guarded by `std::is_constant_evaluated()`), run the functions
  over their whole ranges and map `__builtin_return_address(0)` to source lines with `addr2line -i`.
  UBSan alone is not enough: the narrowing overflow of `_a` types is not UB.

## Known limitations (do not "fix" silently - discuss with the author)

* The default `TC` of `fixed16`/`fixed32` is `int_fastN_t`: 64-bit on x86-64 glibc (behaves like `_a`),
  32-bit on ESP32 (behaves like `_s`). PC tests of `fixed32` do not test the device arithmetic.
* `fixed64` has no wider `TC` (no `__int128` on RV32): multiplication/division keep only ~half of its fraction bits.
  `fixed64_a` is the same type as `fixed64`.
* Overflow of a result wraps silently (no saturation, no flags).
* `lowest() / -1`-like divisions in `_s` types trap on x86 (not on RISC-V).
* `toCharBuf` prints `-inf` for the buffer value `lowest()`. `fromCharBuf(toCharBuf(x))` is exact up to
  62 fraction bits.
* `calculate_asin_half` chooses the switching point between the two asin series with a signed (not absolute)
  difference criterion; changes in the series move this point and change speed.
* `PolyApprox` must be evaluated only inside `[range_min, range_max]`.
* Possible future work discussed with the author: 32-bit long division for `_a` types (avoids `__divdi3`),
  hi/lo split multiplication for `fixed64`.

## Style

* 4 spaces, no tabs in library code. Comments and identifiers in English.
* Keep the existing naming (`fixedpoint`, `fixed32_a`, `PolyApprox`, `taylor::`).
* New files in `src/lib/` get the MIT license header like the existing ones.
* Do not commit `build/`, `plots/*.txt`, `logs.txt` (git-ignored).
* When behaviour changes, update `Readme.md` and `src/lib/AGENTS.md`, and add or extend a test.
