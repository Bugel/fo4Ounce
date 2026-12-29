// @f4 0x142558de0
namespace f4m_142558de0 {
struct Tag {};

struct Object;
struct Object2;

struct Object
{
    uint8_t pad0[0x8];
    void* m8;
    int m10;
    uint8_t pad14[0x4];
    unsigned char m18;
};

struct Object2
{
    float m0;
    float m4;
    float m8;
};

struct StackObj20
{
    float m0;
    float m4;
    float m8;
};

struct StackObj30
{
    void* m0;
    void* m8;
};

extern unsigned char DAT_142c496c8[];
extern unsigned char DAT_142c49db8[];
extern "C" int FUN_141b10d80(void*, void*, int, int);
extern "C" void* FUN_142488de0(void*, void*);
extern "C" void* FUN_1424891c0(void*);
extern "C" void* FUN_1424cace0(void*, void*, void*);

int FUN_142558de0(Object* apArg1, void* apArg2, Object2* apArg3, Tag)
{
    __declspec(align(16)) unsigned char f4frame[64];   // frames.py
    StackObj30 &tmp = *(StackObj30 *)(f4frame + 0x10);
    unsigned char tmp2[48];
    StackObj20 &tmp3 = *(StackObj20 *)(f4frame + 0x0);
    int value = apArg1->m10;
    tmp.m8 = apArg1;
    tmp.m0 = DAT_142c49db8;
    unsigned int result = FUN_141b10d80(&apArg1->m18, &tmp, value, 0x48);
    tmp.m0 = DAT_142c496c8;
    void* value8 = apArg3;
    if (result != -1)
    {
        float value3 = apArg3->m4;
        tmp3.m0 = apArg3->m0;
        float value4 = apArg3->m8;
        tmp3.m4 = value3;
        tmp3.m8 = value4;
        void* result2 = FUN_142488de0(tmp2, apArg2);
        void* entry = (uint8_t*)apArg1->m8 + (uint64_t)result * 72;
        if (entry != 0)
        {
            FUN_1424cace0(entry, result2, &tmp3);
        }
        FUN_1424891c0(result2);
        value8 = result2;
    }
    FUN_1424891c0(apArg2);
    return result;
}
}   // namespace f4m_142558de0
