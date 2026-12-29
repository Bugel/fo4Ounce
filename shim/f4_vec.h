// Microsoft's vector types for ARM: the same names (so C++ names stay the game's), size and members, holding NEON registers.
#pragma once
#include <arm_neon.h>
#ifdef __cplusplus
#define F4V __forceinline
typedef union __declspec(align(16)) __m128 {
    float32x4_t v; float m128_f32[4]; unsigned __int64 m128_u64[2]; __int8 m128_i8[16]; __int16 m128_i16[8]; __int32 m128_i32[4]; __int64 m128_i64[2];
    unsigned __int8 m128_u8[16]; unsigned __int16 m128_u16[8]; unsigned __int32 m128_u32[4];
    __m128() = default; F4V __m128(float32x4_t x) : v(x) {} F4V operator float32x4_t() const { return v; }
    constexpr __m128(float a, float b = 0, float c = 0, float d = 0) : m128_f32{a, b, c, d} {}
} __m128;
typedef struct __declspec(align(16)) __m128d {
    union { float64x2_t v; double m128d_f64[2]; };
    __m128d() = default; F4V __m128d(float64x2_t x) : v(x) {} F4V operator float64x2_t() const { return v; }
    constexpr __m128d(double a, double b) : m128d_f64{a, b} {}
} __m128d;
typedef union __declspec(align(16)) __m128i {
    int64x2_t v; __int8 m128i_i8[16]; __int16 m128i_i16[8]; __int32 m128i_i32[4]; __int64 m128i_i64[2];
    unsigned __int8 m128i_u8[16]; unsigned __int16 m128i_u16[8]; unsigned __int32 m128i_u32[4]; unsigned __int64 m128i_u64[2];
    __m128i() = default; F4V __m128i(int64x2_t x) : v(x) {} F4V operator int64x2_t() const { return v; }
} __m128i;
#undef F4V
#else
typedef float32x4_t __m128; typedef float64x2_t __m128d; typedef int64x2_t __m128i;
#endif
