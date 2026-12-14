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

## Test results

### Speed comparision (microseconds per 100000 operations on ESP32C3@160MHz)
Read `ArduinoFixedPointTest/tests.h` to see details.

<table><thead><tr><th>type</th><th>library</th><th>addition</th><th>subtraction</th><th>multiplication</th><th>division</th><th>sin</th><th>sqrt</th><th>asin</th><th>log</th><th>exp</th></tr></thead><tbody>
<tr><th>fixed32_s</th><th>taylormath</th><td>6982</td><td>6917</td><td>13215</td><td>26430</td><td>198355</td><td>142603</td><td>567958</td><td>521494</td><td>304757</td>

</tr>
<tr><th>fixed32_a</th><th>taylormath</th><td>6957</td><td>6923</td><td>15727</td><td>107881</td><td>295897</td><td>478750</td><td>805024</td><td>1166846</td><td>396270</td>

</tr>
<tr><th>fixed64</th><th>taylormath</th><td>13260</td><td>13212</td><td>27053</td><td>116438</td><td>903317</td><td>774309</td><td>2133436</td><td>3323993</td><td>1545616</td>

</tr>
<tr><th>fixed32_s</th><th>polyapprox</th><td>6959</td><td>6923</td><td>13213</td><td>26429</td><td>71387</td><td>70925</td><td>72312</td><td>70916</td><td>71179</td>

</tr>
<tr><th>fixed32_a</th><th>polyapprox</th><td>6942</td><td>6923</td><td>15734</td><td>107880</td><td>77997</td><td>76420</td><td>77969</td><td>76350</td><td>77805</td>

</tr>
<tr><th>fixed64</th><th>polyapprox</th><td>13242</td><td>13212</td><td>27054</td><td>116438</td><td>126479</td><td>126508</td><td>127441</td><td>126302</td><td>127744</td>

</tr>
<tr><th>float</th><th>cmath</th><td>101503</td><td>105844</td><td>87403</td><td>134302</td><td>2047240</td><td>700330</td><td>2695723</td><td>2192977</td><td>2033898</td>

</tr>
<tr><th>double</th><th>cmath</th><td>118831</td><td>121307</td><td>150955</td><td>256260</td><td>3060057</td><td>1248227</td><td>4248766</td><td>3361418</td><td>3023360</td>

</tr>
<tr><th>float</th><th>taylormath</th><td>101475</td><td>105844</td><td>87404</td><td>134310</td><td>2711703</td><td>3679709</td><td>7185581</td><td>12042062</td><td>4210031</td>

</tr>
<tr><th>double</th><th>taylormath</th><td>118855</td><td>121313</td><td>150955</td><td>256262</td><td>5857314</td><td>16481595</td><td>35061913</td><td>48743454</td><td>10263438</td>

</tr>
<tr><th>float</th><th>polyapprox</th><td>101477</td><td>105842</td><td>87399</td><td>134308</td><td>1016911</td><td>972767</td><td>1012667</td><td>995308</td><td>1010235</td>

</tr>
<tr><th>double</th><th>polyapprox</th><td>118815</td><td>121306</td><td>150955</td><td>256260</td><td>1442193</td><td>1389458</td><td>1441949</td><td>1416637</td><td>1432375</td>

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

