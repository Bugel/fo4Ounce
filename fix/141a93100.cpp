// @f4 0x141a93100
namespace f4m_141a93100 {
struct hkServerDebugDisplayHandler;
struct Object2;
struct Object3;
struct Object4;
struct Object5;
struct Object6;

struct hkServerDebugDisplayHandler
{
    void* m0; // +0x0
    uint8_t pad8[0x18];
    void* m20; // +0x20
    void* FUN_141a93100(Object6* a, Object2* b, Object3* c, Object4* color, int id, int tag, int apArg8);
};

struct Object2
{
    __m128 m0; // +0x0
};

struct Object3
{
    __m128 m0; // +0x0
};

struct Object4
{
    __m128 m0; // +0x0
};

struct Object5
{
    unsigned char m0; // +0x0
};

struct Object6
{
    int m0; // +0x0
};

struct StackObj90
{
};

struct StackObj20
{
    __m128 m0; // +0x0
    __m128 m10; // +0x10
    __m128 m20; // +0x20
    __m128 m30; // +0x30
    inline StackObj20(const StackObj20& rhs_) : m0(rhs_.m0), m10(rhs_.m10), m20(rhs_.m20), m30(rhs_.m30) {  }
    StackObj20() {}
};


extern "C" __declspec(dllimport) void __stdcall EnterCriticalSection(void*);
void FUN_1417c5950(void*, unsigned char);
extern "C" void FUN_1417c59e0(void*, int);
void FUN_1417c5a10(void*, int);
void FUN_1417c5a70(void*, __int64);
Object5* FUN_1417c5ee0(void*, void*);
void FUN_141a90e50(void*, void*);
extern "C" __declspec(dllimport) void __stdcall LeaveCriticalSection(void*);

static __forceinline void Help_1(StackObj20& tmp, __m128& value2, __m128& value3)
{
    tmp.m20 = value2;
    tmp.m30 = value3;
}

void* hkServerDebugDisplayHandler::FUN_141a93100(Object6* a, Object2* b, Object3* c, Object4* color, int id, int tag, int apArg8)
{
    __declspec(align(16)) unsigned char f4frame[144];   // frames.py
    StackObj20 &tmp = *(StackObj20 *)(f4frame + 0x0);
    StackObj90 &tmp2 = *(StackObj90 *)(f4frame + 0x70);
    EnterCriticalSection(((hkServerDebugDisplayHandler*)((uint8_t*)this - 0x18))->m20);
    void* value6 = c;
    unsigned __int64 value7 = (unsigned __int64)b;
    if ((((hkServerDebugDisplayHandler*)((uint8_t*)this - 0x18))->m0) != 0)
    {
        __m128 value = c->m0;
        __m128 value2;
        value2 = color->m0;
        tmp.m0 = b->m0;
        __m128 value3 = b->m0;
        tmp.m10 = value;
        Help_1(tmp, value2, value3);
        
        void* cur2 = &tmp;
        __int64 cur = 3;
        do
        {
            FUN_1417c5a10(((hkServerDebugDisplayHandler*)((uint8_t*)this - 0x18))->m0, 0x29);
            FUN_1417c5950(((hkServerDebugDisplayHandler*)((uint8_t*)this - 0x18))->m0, 8);
            FUN_141a90e50(((hkServerDebugDisplayHandler*)((uint8_t*)this - 0x18))->m0, cur2);
            FUN_141a90e50(((hkServerDebugDisplayHandler*)((uint8_t*)this - 0x18))->m0, (uint8_t*)cur2 + 0x10);
            FUN_1417c5a10(((hkServerDebugDisplayHandler*)((uint8_t*)this - 0x18))->m0, id);
            FUN_1417c5a70(((hkServerDebugDisplayHandler*)((uint8_t*)this - 0x18))->m0, (__int64)tag);
            auto t1 = (uint8_t*)this;
            FUN_1417c59e0(((hkServerDebugDisplayHandler*)(t1 - 0x18))->m0, apArg8);
            cur = cur - 1;
            cur2 = (uint8_t*)cur2 + 0x10;
        } while ((cur) != 0);
        value6 = cur2;
        value7 = cur;
    }
    {
      unsigned char value8;
      if ((((hkServerDebugDisplayHandler*)((uint8_t*)this - 0x18))->m0) != 0 && ((FUN_1417c5ee0(((hkServerDebugDisplayHandler*)((uint8_t*)this - 0x18))->m0, &tmp2))->m0) != 0)
      {
          value8 = 1;
      }
      else
      {
          value8 = 0;
      }
      LeaveCriticalSection(((hkServerDebugDisplayHandler*)((uint8_t*)this - 0x18))->m20);
      a->m0 = (value8 == 0);
    }
    return a;
}
}   // namespace f4m_141a93100

