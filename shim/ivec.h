// In place of Visual C++'s <ivec.h>, which is all MMX: only what its <fvec.h> names. The functions are declared and nowhere: the game does not use them.
#pragma once
#include <xmmintrin.h>
class M64 { protected: __m64 vec; public: M64() {} M64(__m64 v) { vec = v; } operator __m64() const { return vec; } };
#define F4_V(n) class n : public M64 { public: n() {} n(__m64 v) : M64(v) {} };
F4_V(I8vec8) F4_V(Is8vec8) F4_V(I16vec4) F4_V(Is16vec4) F4_V(Iu16vec4) F4_V(I32vec2) F4_V(Is32vec2) F4_V(Iu32vec2) F4_V(I64vec1)
class Iu8vec8 : public I8vec8 { public: Iu8vec8() {} Iu8vec8(__m64 v) : I8vec8(v) {} };
#undef F4_V
#define EXPLICIT explicit
