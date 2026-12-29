// The Windows 8 SDK's <winnt.h> defines _InterlockedAdd itself; clang has it built in for ARM.
#pragma once
#include <intrin.h>
#define _InterlockedAdd f4_winnt_InterlockedAdd
#define _InterlockedAdd64 f4_winnt_InterlockedAdd64
#include_next <winnt.h>
#undef _InterlockedAdd
#undef _InterlockedAdd64
