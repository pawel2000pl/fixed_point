/****************************************************************************************

                                       MIT License

            Copyright (c) 2025 - 2026 Pawel Bielecki [pbielecki2000@gmail.com]

       Permission is hereby granted, free of charge, to any person obtaining a copy
      of this software and associated documentation files (the "Software"), to deal
       in the Software without restriction, including without limitation the rights
        to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
          copies of the Software, and to permit persons to whom the Software is
                 furnished to do so, subject to the following conditions:

      The above copyright notice and this permission notice shall be included in all
                     copies or substantial portions of the Software.

        THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
         IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
       FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
          AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
      LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
      OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
                                        SOFTWARE.

****************************************************************************************/


#ifndef TAYLOR_MATH
#define TAYLOR_MATH

#include <cmath>
#include <limits>
#include <utility>
#include <cstdint>
#include <type_traits>

#ifndef __glibc_unlikely
#define __glibc_unlikely
#endif
#ifndef __glibc_likely
#define __glibc_likely
#endif

// std::round / std::sqrt / std::log2 in constant expressions is a GCC extension.
// Clang also defines __GNUC__, so it has to be excluded explicitly.
#if __cplusplus >= 201402 && defined(__GNUC__) && !defined(__clang__)
#define TAYLOR_CMATH_CONSTEXPR constexpr
#else
#define TAYLOR_CMATH_CONSTEXPR
#endif

namespace taylor {

    extern std::size_t gamma_tab_size;
    extern std::uint64_t gamma_tab[];

    // upper limit of series terms in asin (the loop ends earlier when the result stops changing)
    constexpr unsigned asin_max_terms = 20;
    // upper limit of series terms in ln (atanh series)
    constexpr unsigned atanh_max_terms = 64;

    extern bool constants_initilized;
    extern std::size_t loop_counter;

    #ifdef TAYLOR_LOOP_COUNTER
        #define TAYLOR_INCREMENT_LOOP_COUNTER {loop_counter++;}
    #else
        #define TAYLOR_INCREMENT_LOOP_COUNTER {}
    #endif

    template<typename T>
    struct has_shift_left {
    private:
        template<typename U>
        static auto test(int) -> decltype(std::declval<U>() << std::declval<int>(), std::true_type());

        template<typename>
        static std::false_type test(...);

    public:
        static constexpr const bool value = decltype(test<T>(0))::value;
    };

    template<typename T>
    struct has_shift_right {
    private:
        template<typename U>
        static auto test(int) -> decltype(std::declval<U>() >> std::declval<int>(), std::true_type());

        template<typename>
        static std::false_type test(...);

    public:
        static constexpr const bool value = decltype(test<T>(0))::value;
    };

    template<typename T>
    constexpr typename std::enable_if<has_shift_left<T>::value, T>::type mul_by_pow2(T x, unsigned n=1) {
        return x << n;
    }

    template<typename T>
    constexpr typename std::enable_if<!has_shift_left<T>::value, T>::type mul_by_pow2(T x, unsigned n=1) {
        return x * ((std::size_t)1 << n);
    }

    template<typename T>
    constexpr typename std::enable_if<has_shift_right<T>::value, T>::type div_by_pow2(T x, unsigned n=1) {
        return x >> n;
    }

    template<typename T>
    constexpr typename std::enable_if<!has_shift_right<T>::value, T>::type div_by_pow2(T x, unsigned n=1) {
        return x / ((std::size_t)1 << n);
    }


    // x / 2^n rounded to the nearest value for exact types (fixed point),
    // floating point types are divided exactly anyway
    template<typename T>
    constexpr typename std::enable_if<std::numeric_limits<T>::is_exact, T>::type div_by_pow2_round(T x, unsigned n) {
        return (n == 0) ? x : div_by_pow2<T>(x + mul_by_pow2<T>(std::numeric_limits<T>::epsilon(), n - 1), n);
    }

    template<typename T>
    constexpr typename std::enable_if<!std::numeric_limits<T>::is_exact, T>::type div_by_pow2_round(T x, unsigned n) {
        return div_by_pow2<T>(x, n);
    }


    // The largest k (at most 30) for which 2^k <= max()/2.
    // Used to scale up small dividends: in types with a narrow TC (e.g. fixed32_s)
    // a quotient keeps only a few fraction bits, so (a * 2^k / b) / 2^k is much more accurate than a / b.
    template<typename T>
    constexpr unsigned max_pow2_exponent(T p = 1, unsigned k = 0) {
        return (k < 30 && p < div_by_pow2<T>(std::numeric_limits<T>::max(), 2)) ? max_pow2_exponent<T>(mul_by_pow2<T>(p, 1), k + 1) : k;
    }


    template<typename T, bool sine>
    T base_trig_pos(T x) {
        T result = 0;
        T poly = sine ? x : (T)1;
        T x2 = x*x;
        for (unsigned i=sine;i<gamma_tab_size;i+=2) {
            TAYLOR_INCREMENT_LOOP_COUNTER;
            if (__glibc_unlikely(poly <= 0)) break;
            T part = poly / gamma_tab[i];
            T new_result = (i & 2) ? (result - part) : (result + part);
            if (__glibc_unlikely(result == new_result)) break;
            result = new_result;
            poly *= x2;
        }
        return result;
    }


    template<typename T>
    T base_cos(T x) {
        if (x < 0) x = -x;
        constexpr static const T pi2 = M_PI / 2;
        constexpr static const T pi4 = M_PI / 4;
        unsigned n = std::floor(x / pi2);
        T rest = x - n * pi2;
        n &= 3;
        if (n & 1) rest = pi2 - rest;
        T result = (rest > pi4) ? base_trig_pos<T, true>(pi2 - rest) : base_trig_pos<T, false>(rest);
        return (n == 1 || n == 2) ? -result : result;
    }


    template<typename T>
    T sin(T x) {
        constexpr static const T pi2 = M_PI / 2;
        return base_cos<T>(x - pi2);
    }


    template<typename T>
    T cos(T x) {
        return base_cos<T>(x);
    }


    // Newton's method started above the root, so it decreases monotonically
    // and the divisor x is never smaller than sqrt(s).
    template<typename T>
    T sqrt_newton_from_above(T s, T x) {
        TAYLOR_CMATH_CONSTEXPR static const unsigned max_iter = std::round(std::sqrt(
            (std::log2((double)std::numeric_limits<T>::max()) - std::log2((double)std::numeric_limits<T>::min())) / 2
        )) + 1;
        for (unsigned i=0;i<max_iter;i++) {
            TAYLOR_INCREMENT_LOOP_COUNTER;
            T nx = div_by_pow2<T>(x + s / x, 1);
            if (__glibc_unlikely(nx >= x)) break;
            x = nx;
        }
        return x;
    }


    template<typename T>
    T sqrt(T s) {
        if (s < 0) return std::numeric_limits<T>::quiet_NaN();
        if (s == 0 || s == 1) return T(s);
        if (s < 1) {
            // sqrt(s) = sqrt(s * 4^k) / 2^k, where s * 4^k is in [1/4, 1)
            // Newton then works on numbers >= 1/2 (no precision loss on small divisors).
            constexpr static const T quarter = 0.25;
            unsigned k = 0;
            T r = s;
            while (r < quarter) {
                TAYLOR_INCREMENT_LOOP_COUNTER;
                r = mul_by_pow2<T>(r, 2);
                k++;
            }
            return div_by_pow2_round<T>(sqrt_newton_from_above<T>(r, 1), k);
        }
        // start from the power of 2: x >= sqrt(s) > x/2
        T x = 1;
        T q = s;
        while (q > 1) {
            TAYLOR_INCREMENT_LOOP_COUNTER;
            q = div_by_pow2<T>(q, 2);
            x = mul_by_pow2<T>(x, 1);
        }
        return sqrt_newton_from_above<T>(s, x);
    }


    template<typename T>
    T base_asin1(T x) {
        // asin(x) = sum part_i, part_i = (2i-1)!! / (2i)!! * x^(2i+1) / (2i+1)
        // part_(i+1) = part_i * x^2 * (2i+1)^2 / ((2i+2)(2i+3))
        // Every part is computed from the previous one - no large integers, no overflow.
        T result = 0;
        T part = x;
        T x2 = x*x;
        for (unsigned i=0;i<asin_max_terms;i++) {
            TAYLOR_INCREMENT_LOOP_COUNTER;
            T new_result = result + part;
            if (__glibc_unlikely(result == new_result)) break;
            result = new_result;
            part = part * ((2*i+1) * (2*i+1)) * x2 / ((2*i+2) * (2*i+3));
        }
        return result;
    }


    template<typename T>
    T base_asin2(T x) {
        constexpr static const T pi2 = M_PI / 2;
        x = 1-x;
        // asin(1-x) = pi/2 - sqrt(2x) * sum part_i, part_i = (2i-1)!! / (2i)!! / 2^i * x^i / (2i+1)
        // part_(i+1) = part_i * x * (2i+1)^2 / (2(2i+2)(2i+3))
        T result = 0;
        T coeff = sqrt<T>(mul_by_pow2<T>(x, 1));
        T part = 1;
        for (unsigned i=0;i<asin_max_terms;i++) {
            TAYLOR_INCREMENT_LOOP_COUNTER;
            T new_result = result + part;
            if (__glibc_unlikely(result == new_result)) break;
            result = new_result;
            part = part * ((2*i+1) * (2*i+1)) * x / (2 * (2*i+2) * (2*i+3));
        }
        return pi2 - coeff * result;
    }


    template<typename T>
    T calculate_asin_half() {
        T test = div_by_pow2<T>(1, 1);
        T half = test;
        while (test > 0) {
            test = div_by_pow2<T>(test, 1);
            T test_half1 = half + test;
            T test_half2 = half - test;
            T diff1 = base_asin2<T>(test_half1) - base_asin1<T>(test_half1);
            T diff2 = base_asin2<T>(test_half2) - base_asin1<T>(test_half2);
            half = (diff1 < diff2) ? test_half1 : test_half2;
        }
        return half;
    }


    template<typename T>
    T base_asin_pos(T x) {
        static const T half = calculate_asin_half<T>();
        return (x < half) ? base_asin1<T>(x) : base_asin2<T>(x);
    }


    template<typename T>
    T asin(T x) {
        return (x < 0) ? -base_asin_pos(-x) : base_asin_pos(x);
    }


    // ln(x) = ln(m) + e * ln(2), x = m * 2^e, m in [1/sqrt(2), sqrt(2))
    // ln(m) = 2 * atanh(t) = 2t + 2t^3/3 + 2t^5/5 + ..., t = (m - 1) / (m + 1), |t| <= 0.172 - the series converges fast
    template<typename T>
    T ln(T x) {
        if (x <= 0) {
            if (x < 0) return std::numeric_limits<T>::quiet_NaN();
            return std::numeric_limits<T>::has_infinity ? -std::numeric_limits<T>::infinity() : std::numeric_limits<T>::lowest();
        }
        constexpr static const T sqrt2 = M_SQRT2;
        constexpr static const T sqrt1_2 = M_SQRT1_2;
        constexpr static const T ln2 = M_LN2;
        constexpr static const unsigned k = max_pow2_exponent<T>();
        int e = 0;
        while (x >= sqrt2) {
            TAYLOR_INCREMENT_LOOP_COUNTER;
            x = div_by_pow2<T>(x, 1);
            e++;
        }
        while (x < sqrt1_2) {
            TAYLOR_INCREMENT_LOOP_COUNTER;
            x = mul_by_pow2<T>(x, 1);
            e--;
        }
        // u = 2t is calculated directly (one rounding instead of rounding t and doubling the error)
        const T u = div_by_pow2_round<T>(mul_by_pow2<T>(x - 1, k) / (x + 1), k - 1);
        const T t2 = div_by_pow2<T>(u * u, 2);
        T poly = u;
        T result = 0;
        for (unsigned i=0;i<atanh_max_terms;i++) {
            TAYLOR_INCREMENT_LOOP_COUNTER;
            T new_result = result + poly / (2*i+1);
            if (__glibc_unlikely(result == new_result)) break;
            result = new_result;
            poly *= t2;
        }
        return result + e * ln2;
    }


    template<typename T>
    T log(T x) {
        return ln<T>(x);
    }


    template<typename T>
    T exp_small_pos(T x) {
        T poly = 1;
        T result = 0;
        for (unsigned i=0;i<gamma_tab_size;i++) {
            TAYLOR_INCREMENT_LOOP_COUNTER;
            T part = poly / gamma_tab[i];
            if (__glibc_unlikely(part <= 0)) return result;
            T new_result = result + part;
            if (__glibc_unlikely(result == new_result)) return result;
            result = new_result;
            poly *= x;
        }
        return result;
    }


    template<typename T>
    T pown(T x, unsigned n) {
        T ans = 1;
        while (n > 0) {
            TAYLOR_INCREMENT_LOOP_COUNTER;
            int last_bit = (n & 1);
            if (last_bit) {
                ans = ans * x;
            }
            n = n >> 1;
            if (n) x = x * x; // the last square would be unused (and could overflow)
        }
        return ans;
    }


    template<typename T>
    T exp(T x) {
        if (x == 0) return 1;
        // e^x does not fit in T above ln(max()) - saturate instead of overflowing
        static const T max_arg = ln<T>(std::numeric_limits<T>::max());
        if (x >= max_arg) return std::numeric_limits<T>::has_infinity ? std::numeric_limits<T>::infinity() : std::numeric_limits<T>::max();
        if (x <= -max_arg) return 0;
        if (x < 0) {
            // 1 / e^(-x) computed as (2^k / e^(-x)) / 2^k - keeps fraction bits in types with a narrow TC
            constexpr static const unsigned k = max_pow2_exponent<T>();
            return div_by_pow2_round<T>(mul_by_pow2<T>(T(1), k) / exp<T>(-x), k);
        }
        if (x <= 1) return exp_small_pos<T>(x);
        unsigned long long int n = std::floor(x);
        T rest = x - n;
        static T exp1 = 0;
        if (__glibc_unlikely(exp1 == 0)) exp1 = exp_small_pos<T>(1);
        return exp_small_pos<T>(rest) * pown<T>(exp1, n);
    }


}

#endif
