# Library for fixed point operations with alternative specialized math modules.

Template dedicated for RISC-V 32 IM.<br>

There are two math modules:
* taylormath which is based mostly on taylor series
* polyapprox which is based on cubic Hermite interpolator

## Usage

### Files

All library files can be found in `src/lib/`.
Just copy the files and include them.<br>
Additionally `taylormath` need to be linked with its `cpp` file.
<br>
The library works with C++:
* std-c++23
* std-c++20
* std-c++17
* std-c++14
* std-c++11 if you are not going to use constexpr functionalities (they work but not everywhere)

### Fixedpoint

The fixedpoint template has the following prototype:
~~~
template<typename T, typename TC=typename make_fast_int<T>::type, unsigned frac_bits=sizeof(T)*4-1> class fixedpoint;
~~~

* `T` - integer type for calculations.
* `TC` - integer type for multiplication and division. By default it is `fast` type of the `T` (on 64-bits systems it is usually `int64` / `uint64`)
* `frac_bits` - number - where to put the fraction point.

There are predefinied types:

* Standard types (the fastest TC with at least T size)

    * signed

        * fixed8 - signed 8 bit `T`, fast 8 bit type for `TC`, 3 fraction bits
        * fixed16 - signed 16 bit `T`, fast 16 bit type for `TC`, 7 fraction bits
        * fixed32 - signed 32 bit `T`, fast 32 bit type for `TC`, 15 fraction bits
        * fixed64 - signed 64 bit `T`, fast 64 bit type for `TC`, 31 fraction bits

    * unsigned

        * ufixed8 - unsigned 8 bit `T`, fast 8 bit type for `TC`, 3 fraction bits
        * ufixed16 - unsigned 16 bit `T`, fast 16 bit type for `TC`, 7 fraction bits
        * ufixed32 - unsigned 32 bit `T`, fast 32 bit type for `TC`, 15 fraction bits
        * ufixed64 - unsigned 64 bit `T`, fast 64 bit type for `TC`, 31 fraction bits

* Accurate types (TC two times larger than T - except [u]int64)

    * signed

        * fixed8_a - signed 8 bit `T`, fast 16 bit type for `TC`, 3 fraction bits
        * fixed16_a - signed 16 bit `T`, fast 32 bit type for `TC`, 7 fraction bits
        * fixed32_a - signed 32 bit `T`, fast 64 bit type for `TC`, 15 fraction bits
        * *fixed64_a - signed 64 bit `T`, fast 64 bit type for `TC`, 31 fraction bits*

    * unsigned

        * ufixed8_a - unsigned 8 bit `T`, fast 16 bit type for `TC`, 3 fraction bits
        * ufixed16_a - unsigned 16 bit `T`, fast 32 bit type for `TC`, 7 fraction bits
        * ufixed32_a - unsigned 32 bit `T`, fast 64 bit type for `TC`, 15 fraction bits
        * *ufixed64_a - unsigned 64 bit `T`, fast 64 bit type for `TC`, 31 fraction bits*

* Simple types (same size of T and TC)

    * signed

        * fixed8_s - signed 8 bit `T`, 8 bit type for `TC`, 3 fraction bits
        * fixed16_s - signed 16 bit `T`, 16 bit type for `TC`, 7 fraction bits
        * fixed32_s - signed 32 bit `T`, 32 bit type for `TC`, 15 fraction bits
        * fixed64_s - signed 64 bit `T`, 64 bit type for `TC`, 31 fraction bits

    * unsigned

        * ufixed8_s - unsigned 8 bit `T`, 8 bit type for `TC`, 3 fraction bits
        * ufixed16_s - unsigned 16 bit `T`, 16 bit type for `TC`, 7 fraction bits
        * ufixed32_s - unsigned 32 bit `T`, 32 bit type for `TC`, 15 fraction bits
        * ufixed64_s - unsigned 64 bit `T`, 64 bit type for `TC`, 31 fraction bits

* Other types (based on `std::size_t`)

    * signed

        * fixed_t - signed `std::size_t` for `T`, fast signed `std::size_t` for `TC`, `sizeof(std::size_t) * 4 - 1` fraction bits;

    * unsigned

        * ufixed_t - unsigned `std::size_t` for `T`, fast unsigned `std::size_t` for `TC`, `sizeof(std::size_t) * 4 - 1` fraction bits;

#### Conversions from IEEE754

 Since C++20 (when `std::bit_cast` is available) numbers are converted by reading their IEEE754 bits
 (no floating point operations - faster on targets without FPU). Older standards always multiply.
 Results of conversion from IEEE754 might be incorrect due to reading the numbers binary. 
 Always check results on the new target.
 In case of any errors use FIXED_POINT_IEEE754_ALWAYS_MULTIPLICATE macro.

#### Multiplication rounding

 Bits dropped during multiplication are rounded to the nearest value (it halves the error compared to truncation).
 It costs a few additional shifts and additions.
 To get the old behaviour (truncation) define FIXED_POINT_MULTIPLICATION_TRUNCATE macro before including the library.

#### Division and modulo by zero

 Division by zero (also by a divisor which becomes zero after dropping its lower bits in `_s` types) 
 returns `max()` or `lowest()` depending on the sign of the dividend - for all types.
 Modulo by zero returns the dividend.

#### Text conversions

 `toCharBuf` / `fromCharBuf` (and `toString`, `fromString`, stream operators) support bases 2 - 36 for both
 the integer and the fraction part. `fromCharBuf` uses all fraction digits and rounds to the nearest value,
 so `fromCharBuf(toCharBuf(x, base), base) == x`.

### Taylormath

Each template takes a type which is used for calculations. 
It can be deduced by a compiler, but to avoid mistakes and calculating on too accuracy (and slower) type 
it is advised to fill the template parameter, f.e:
~~~~
std::cout << taylor::exp<fixed32_f>(x) << "\n";
std::cout << taylor::asin<fixed32_f>(x) << "\n";
std::cout << taylor::cos<fixed32_f>(x) << "\n";
std::cout << taylor::sqrt<fixed32_f>(x) << "\n";
~~~~

Taylormath calculates until increasing accuracy is not possible, so the more accurate type, the more time is needed to calculate a function result.

* `sqrt` and `ln` of a negative number return `quiet_NaN()` (0 for fixed point types), `ln(0)` returns `-infinity()` (or `lowest()`).
* `exp` saturates: arguments above `ln(max())` return `max()` (infinity for floating point types), very small arguments return 0.
* `ln` reduces the argument to [1/sqrt(2), sqrt(2)) by powers of 2 and uses the atanh series.

More details for developers and AI agents: `AGENTS.md` (development) and `src/lib/AGENTS.md` (usage).

### Polyapprox

This is a class which allows to create an approximation (functional). 
There is required at least one template parameter (`Storable`) which is used for storage parameters and calculating the value of the approximation.<br>
The second (optional) template parameter `static_part_count` is a number of parts of the approximation. 
For `0` the class uses `std::vector` and number of parts can be set dynamically.
For values greater than `0` the class uses `std::array` and the number of parts cannot be changed.
The constructor / `fit` method / `create` static function takes the following parameters:
* `src` - functional of a source function
* `part_count` - number of divisions of the source function on a given range - parameter exists only if `static_part_count > 0` 
* `range_min` - minimal value of the range
* `range_max` - maximal value of the range
* `dx` - step for deriverates (default 1e-3)

The constructor, `fit` method and `create` static function are templates. 
The only parameter is a type which will be used for calculating parameters for the approximation.

## Building and running tests

The tests and plots are built with CMake. Requirements:
* CMake 3.16 or newer and `g++` or `clang++` (Ninja is used automatically if installed),
* Python 3 with `numpy` and `matplotlib` - only for generating plots.

The easiest way is the `build.sh` script (it can be run from any directory):

~~~
chmod +x build.sh                  # only once
./build.sh test                    # incremental Debug build (-g -O1) + run all tests
./build.sh rebuild test            # full rebuild + tests
./build.sh release test            # Release build (-O3 -Ofast) + tests
./build.sh plots                   # regenerate plot data and images in plots/
./build.sh --std 17 --cxx clang++ test   # another C++ standard / compiler
./build.sh sanitize                # tests with -fsanitize=undefined,address
./build.sh matrix                  # g++ and clang++ x C++11/14/17/20/23 with -Werror
./build.sh clean                   # remove the build/ directory
./build.sh -h                      # all commands and options
~~~

Commands can be combined (e.g. `./build.sh rebuild release test`), `-v` shows the output of all tests.
Compiled programs are placed in `build/<configuration>/bin/` (e.g. `build/debug/bin/test_0`).

The same with plain CMake:

~~~
cmake -B build/debug -DCMAKE_BUILD_TYPE=Debug -DFIXEDPOINT_CXX_STANDARD=23
cmake --build build/debug
cd build/debug && ctest --output-on-failure
cmake --build build/debug --target plots
~~~

Available CMake options: `FIXEDPOINT_CXX_STANDARD` (11, 14, 17, 20, 23; default 23),
`FIXEDPOINT_SANITIZE` (default `OFF`), `FIXEDPOINT_WERROR` (default `OFF`).

Every `.cpp` file in `src/` with a `main()` function becomes a program, and those with `test` in the name
are registered as tests (non-zero exit code means failure). New test files are picked up automatically.
Tests are run from the repository root, so `test_2` writes its data to `plots/*.txt`;
the `plots` target additionally runs `plots/plot.py`, which saves the images shown below (`plots/plot_*.png`).

The speed benchmark for ESP32-C3 is an Arduino sketch in `ArduinoFixedPointTest/`
(run `make_link.sh` there once to link `src/lib` as `lib`).

## Test results

### Speed comparision (microseconds per 100000 operations on ESP32C3@160MHz)
Read `ArduinoFixedPointTest/tests.h` to see details.

<table><thead><tr><th>type</th><th>library</th><th>addition</th><th>subtraction</th><th>multiplication</th><th>division</th><th>sin</th><th>sqrt</th><th>asin</th><th>log</th><th>exp</th></tr></thead><tbody>
<tr><th>fixed32_s</th><th>taylormath</th><td>6985</td><td>6917</td><td>13221</td><td>26430</td><td>198113</td><td>142178</td><td>527222</td><td>164539</td><td>745116</td>

</tr>
<tr><th>fixed32_a</th><th>taylormath</th><td>6961</td><td>6924</td><td>15728</td><td>107881</td><td>299346</td><td>501898</td><td>780760</td><td>264145</td><td>839767</td>

</tr>
<tr><th>fixed64</th><th>taylormath</th><td>13245</td><td>13215</td><td>27054</td><td>116444</td><td>901994</td><td>657673</td><td>1525169</td><td>824855</td><td>2034377</td>

</tr>
<tr><th>fixed32_s</th><th>polyapprox</th><td>6974</td><td>6924</td><td>13214</td><td>26436</td><td>71155</td><td>70577</td><td>72306</td><td>70568</td><td>70845</td>

</tr>
<tr><th>fixed32_a</th><th>polyapprox</th><td>6961</td><td>6923</td><td>15734</td><td>107881</td><td>78632</td><td>77046</td><td>78602</td><td>76982</td><td>78431</td>

</tr>
<tr><th>fixed64</th><th>polyapprox</th><td>13250</td><td>13213</td><td>27054</td><td>116445</td><td>127735</td><td>127773</td><td>128697</td><td>127561</td><td>129001</td>

</tr>
<tr><th>float</th><th>cmath</th><td>101456</td><td>105847</td><td>87409</td><td>134305</td><td>2049091</td><td>683045</td><td>2685889</td><td>2191146</td><td>2035180</td>

</tr>
<tr><th>double</th><th>cmath</th><td>118838</td><td>121309</td><td>150957</td><td>256264</td><td>3055518</td><td>1245488</td><td>4238246</td><td>3364241</td><td>3024288</td>

</tr>
<tr><th>float</th><th>taylormath</th><td>101489</td><td>105845</td><td>87404</td><td>134306</td><td>2709955</td><td>1892142</td><td>4502882</td><td>2648648</td><td>4706054</td>

</tr>
<tr><th>double</th><th>taylormath</th><td>118833</td><td>121308</td><td>150958</td><td>256262</td><td>5851041</td><td>3598626</td><td>12577932</td><td>6380016</td><td>10751869</td>

</tr>
<tr><th>float</th><th>polyapprox</th><td>101494</td><td>105845</td><td>87403</td><td>134303</td><td>1019439</td><td>975293</td><td>1015191</td><td>997838</td><td>1012759</td>

</tr>
<tr><th>double</th><th>polyapprox</th><td>118827</td><td>121308</td><td>150955</td><td>256271</td><td>1437892</td><td>1385150</td><td>1437647</td><td>1412336</td><td>1428072</td>

</tr>
</tbody></table>

</tr>
</tbody></table>


### Taylormath and Polyapprox accuracy 

Differences with double and cmath as reference.<br>
Polyapprox uses 31-points in test cases.<br>

Taylormath                 |  Polyapprox
:-------------------------:|:-------------------------:
![asin taylor plot](plots/plot_taylor_asin.png) | ![asin polyapprox plot](plots/plot_approx_asin.png)
![cos taylor plot](plots/plot_taylor_cos.png) | ![cos polyapprox plot](plots/plot_approx_cos.png)
![sin taylor plot](plots/plot_taylor_sin.png) | ![sin polyapprox plot](plots/plot_approx_sin.png)
![log taylor plot](plots/plot_taylor_log.png) | ![log polyapprox plot](plots/plot_approx_log.png)
![exp taylor plot](plots/plot_taylor_exp.png) | ![exp polyapprox plot](plots/plot_approx_exp.png)
![sqrt taylor plot](plots/plot_taylor_sqrt.png) | ![sqrt polyapprox plot](plots/plot_approx_sqrt.png)

### Taylormath iterations 

![asin taylor iterations plot](plots/plot_taylor_asin_iterations.png)
![cos taylor iterations plot](plots/plot_taylor_cos_iterations.png)
![sin taylor iterations plot](plots/plot_taylor_sin_iterations.png)
![log taylor iterations plot](plots/plot_taylor_log_iterations.png)
![exp taylor iterations plot](plots/plot_taylor_exp_iterations.png)
![sqrt taylor iterations plot](plots/plot_taylor_sqrt_iterations.png)

