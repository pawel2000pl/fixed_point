# AGENTS.md - using the Fixedpoint library

Instructions for AI coding agents that write code *using* this library
(or change it - then also read `../../AGENTS.md`).

## Files

| file | what | how to use |
|---|---|---|
| `fixedpoint.h` | fixed point type | header-only, just include |
| `taylormath.h` + `taylormath.cpp` | sin, cos, sqrt, asin, ln/log, exp | include the header, compile and link the `.cpp` (on Arduino: `#include "lib/taylormath.cpp"` in exactly one file) |
| `polyapprox.h` | piecewise cubic approximation of any function | header-only |

Supported: C++11 - C++23, GCC and clang. Some `constexpr` features need C++14, the fast IEEE754 conversion needs C++20.

## The type

~~~cpp
template<typename T, typename TC = make_fast_int<T>, unsigned frac_bits = sizeof(T)*4 - 1> class fixedpoint;
~~~

* `T` - integer type of the stored value (buffer), `value = buf / 2^frac_bits`.
* `TC` - integer type used for products and quotients. If it is wider than `T`, multiplication and division are exact
  (up to rounding). If it is the same width, operands lose bits (see below).
* `frac_bits` - number of fraction bits. One unit of the buffer (1 ULP) = `2^-frac_bits` = `numeric_limits::epsilon()`.

Predefined types (default `frac_bits = bits/2 - 1`):

| type | format | range | ULP |
|---|---|---|---|
| `fixed8` | Q4.3 | [-16, 16) | 0.125 |
| `fixed16` | Q8.7 | [-256, 256) | 0.0078 |
| `fixed32` | Q16.15 | [-65536, 65536) | 3.05e-5 |
| `fixed64` | Q32.31 | [-2^32, 2^32) | 4.66e-10 |

`ufixedN` - unsigned versions (range from 0, twice as large).
Suffixes: `_a` - `TC` twice as wide as `T` (accurate), `_s` - `TC` the same as `T` (simple, fastest),
no suffix - `TC = int_fastN_t`. `fixed_t`/`ufixed_t` - based on `std::size_t`.

### Which type to choose

* **`fixed32_a`** - the default choice. On RV32IM (ESP32-C3) multiplication is almost as fast as `_s`
  (32x32->64 is `mul`+`mulh`), division is ~4x slower (software 64/32 division).
* **`fixed32_s`** - fastest, but precision depends on magnitude: in multiplication each operand loses ~7-8 lowest bits
  (values below ~2^-8 = 0.004 practically vanish: `0.003 * 1000 == 0`), in division the divisor loses 7 bits
  (`1 / 0.003` saturates as division by zero) and the quotient has only ~7 fraction bits. Use it only when values
  are not small and ~1e-2 relative precision is enough.
* **`fixed64`** - wide range, but no wider `TC` exists, so multiplication/division keep only ~half of its 31 fraction bits.
  `fixed64_a` is the same type.
* **Do not use plain `fixed16`/`fixed32` when results must be reproducible across platforms**: `int_fastN_t` is 64-bit
  on x86-64 Linux (behaves like `_a`) and 32-bit on ESP32 (behaves like `_s`). Pick `_a` or `_s` explicitly.

## Creating values and converting

~~~cpp
fixed32_a a = 1.25;                  // from double / float (constexpr)
fixed32_a b = 3;                     // from integer
constexpr fixed32_a c = 0.5;         // compile time
fixed32_a d = fixed32_a::fraction(1, 3);   // 1/3 from integers
fixed32_a e = fixed32_a::buf_cast(12345);  // raw buffer (value = 12345 / 2^15)
fixed64 f = a;                       // between fixed point types (frac bits are shifted)

float x = a;                         // to floating point
int i = a;                           // to integer: floor (rounds toward minus infinity, -1.5 -> -2)
int r = std::round(a), cl = std::ceil(a), fl = std::floor(a);   // return integers (buffer type)
~~~

* Conversions from float/double truncate toward zero. Do not convert values outside the range (the result is undefined - no saturation).
* Since C++20 float/double are converted by reading IEEE754 bits (no floating point operations - faster on chips without FPU).
  Results are identical to multiplication. `FIXED_POINT_IEEE754_ALWAYS_MULTIPLICATE` forces multiplication.
* `from_float`, `from_double`, `from_ieee754_stable` - explicit conversion functions.

## Arithmetic

* `+ - * / %`, comparisons, unary `-`, compound `+= -= *= /= %=`, shifts `<< >>` (multiply/divide by 2^n, `>>` floors).
* Mixed operands (fixed with fixed of another format, int, float): the result has the larger buffer type, the larger `TC`
  and the larger number of fraction bits. Compound operators keep the type of the left operand.
* **Prefer `fixed * int` and `fixed / int`**: they need no shifting of operands and are exact (up to truncation).
  `fixed * float` first converts the float to fixed point, so with `_s` types even `x * 3.0f` is less precise than `x * 3`.
* Multiplication rounds dropped bits to the nearest value (`FIXED_POINT_MULTIPLICATION_TRUNCATE` = old truncation, faster).
* Division truncates toward zero.
* **Division by zero** returns `max()` (or `lowest()` for a negative dividend) - also when the divisor becomes zero after
  dropping bits in `_s` types. **Modulo by zero** returns the dividend.
* **Overflow wraps silently.** There is no saturation and no flag - keep values inside the range. The library guarantees
  that intermediate values never exceed the scale of the result, so an overflow happens only when the result itself
  does not fit.
* `std::abs`, `std::sign`, `std::hash`, `std::numeric_limits` are specialized:
  `min()` = `epsilon()` = `denorm_min()` = 1 ULP, `lowest()`, `max()`;
  `infinity()` and `quiet_NaN()` are 0 for fixed point types (`has_infinity == false`).
* Member helpers: `getBuf()`, `getfrac()`, `fmod1()` (fraction part, always non-negative), `isNeg()`, `isPos()`, `isZero()`.

## Text

~~~cpp
char buf[fixed32_a::stream_buf_size::value];
a.toCharBuf(buf);                         // "1.25", returns length
a.toCharBuf(buf, 16, 4);                  // base 16, at most 4 fraction digits
fixed32_a v = fixed32_a::fromCharBuf("-12.375");
unsigned n = 100; fixed32_a w = fixed32_a::fromCharBuf("3.5xyz", 10, &n);  // n = 3 (characters read)
std::string s = a.toString<std::string>();
std::cout << a;  std::cin >> a;           // any stream type with operator<< / peek / get
~~~

* Bases 2-36, both parts (integer and fraction) in the given base. Odd bases print at most `frac_bits` fraction digits.
* `fromCharBuf` uses all fraction digits and rounds to the nearest value: `fromCharBuf(toCharBuf(x, base), base) == x`.
* The buffer must have at least `stream_buf_size::value` characters.
* The buffer value `lowest()` prints as `-inf`.

## taylormath

~~~cpp
#include "lib/fixedpoint.h"
#include "lib/taylormath.h"
fixed32_a y = taylor::sin<fixed32_a>(x);   // always give the type explicitly
~~~

Functions: `sin`, `cos`, `sqrt`, `asin`, `ln` (= `log`), `exp`. They work for fixed point types, `float` and `double`.

* Give the template argument explicitly - a deduced type may be more precise (and slower) than needed.
* `sqrt(x < 0)` and `ln(x < 0)` return `quiet_NaN()` (0 for fixed point), `ln(0)` returns `-infinity()` or `lowest()`.
* `exp` saturates: `x >= ln(max())` returns `max()` (infinity for floating point), very negative `x` returns 0.
* `asin` expects `[-1, 1]`.
* Static locals are initialized on the first call (the first `asin` of a type is slow - it computes its switching point).
  The factorial table is initialized by a static initializer in `taylormath.cpp`: do not call taylormath functions from
  constructors of other global/static objects (initialization order is not defined).
* `#define TAYLOR_LOOP_COUNTER` before including counts loop iterations in `taylor::loop_counter` (global, not thread-safe).

Measured maximum errors (PC, the same arithmetic as on the device for `_s`/`_a`):

| type | sin [-10,10] abs | sqrt [0,100] abs | asin (-1,1) abs | log [0.01,100] abs | exp [0,10] rel | exp [-10,0] abs |
|---|---|---|---|---|---|---|
| fixed32_s | 2.8e-03 | 3.9e-03 | 7.8e-03 | 8.8e-04 | 6.9e-03 | 4.4e-03 |
| fixed32_a | 1.8e-04 | 6.1e-05 | 1.8e-04 | 1.0e-04 | 3.4e-04 | 6.0e-05 |
| fixed64 | 8.4e-06 | 1.5e-05 | 2.8e-05 | 4.1e-06 | 3.0e-05 | 2.0e-05 |
| float | 9.8e-07 | 7.2e-07 | 4.8e-07 | 3.1e-07 | 9.8e-07 | 1.8e-07 |
| double | 1.1e-15 | 1.8e-15 | 4.2e-15 | 8.9e-16 | 1.7e-15 | 5.6e-16 |

Speed on ESP32-C3: see the table in `Readme.md` (`polyapprox` is usually several times faster than `taylormath`).

## polyapprox

~~~cpp
#include "lib/polyapprox.h"
// fit with double precision, store and evaluate as fixed32_a; 10 parts on [-1, 1]
PolyApprox<fixed32_a> f = PolyApprox<fixed32_a>::create<double>([](double x){ return std::sin(x); }, 10, -1, 1);
PolyApprox<fixed32_a, 10> g = PolyApprox<fixed32_a, 10>::create<double>(sin_fn, -1, 1);   // static size (std::array)
fixed32_a y = f(x);
double err = f.getMaxError<double>(sin_fn);
~~~

* `Storable` (first template argument) - type of stored coefficients and of evaluation.
  `Calculable` (template argument of `create`/`fit`) - type used for fitting (use `double`).
* `static_part_count = 0` uses `std::vector` (heap), `> 0` uses `std::array` (no heap - preferred on microcontrollers).
* **Evaluate only inside `[range_min, range_max]`** - outside it the result is meaningless (no extrapolation, no clamping).
* More parts = better accuracy, the same speed, more memory (5 values per part).
* `dx` (default 1e-3) is the step for numerical derivatives of the source function.
