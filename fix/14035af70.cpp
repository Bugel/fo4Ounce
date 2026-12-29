// @f4 0x14035af70
namespace f4m_14035af70 {
struct Object;
struct Object2;
struct Object3;
struct Object4;

struct Object
{
    uint8_t pad0[0x8];
    int m8;
    int mc;
    void* m10;
    Object2* m18;
};

struct Object2
{
    uint8_t pad0[0x30];
    void* m30;
};

struct Object3
{
    uint8_t pad0[0x30];
    void* m30;
    uint8_t pad38[0x30];
    int m68;
};

struct Object4
{
    void* m0;
    uint8_t pad8[0x28];
    void* m30;
    void* m38;
    uint8_t pad40[0x28];
    int m68;
};

struct StackObj50
{
    void* m0;
    int m8;
};

struct StackObj40
{
    void* m0;
    uintptr_t m8;
};

extern "C" bool FUN_140356900(void*, void*, uint32_t*, void*, void*, void*, void*, unsigned char);
extern "C" void* FUN_1414a5bd0(void*);
extern "C" void* FUN_141b138a0(void*, unsigned int);

bool FUN_14035af70(Object* apArg1, void* apArg2, void* apArg3)
{
    __declspec(align(16)) unsigned char f4frame[60];   // frames.py
    StackObj40 &tmp = *(StackObj40 *)(f4frame + 0x0);
    uint32_t tmp3;
    uint8_t tmp2;
    StackObj50 &tmp4 = *(StackObj50 *)(f4frame + 0x10);

    if (apArg1->m10 == 0)
    {
        Object3* value4;
        if (apArg1->m18 != 0)
        {
            void* value = apArg1->m18;
            apArg1->m18 = (Object2*)apArg1->m18->m30;
            value4 = (Object3*)value;
        }
        else
        {
            void* result = FUN_141b138a0(apArg1, 0x80);
            apArg1->mc += 6;
            value4 = (Object3*)result;
        }
        value4->m68 = 0;
        apArg1->m10 = value4;
        value4->m30 = 0;
    }

    FUN_1414a5bd0(&tmp);
    void* value6 = apArg1->m10;
    tmp4.m0 = &tmp2;
    tmp.m8 = 0;
    tmp3 = 0;
    tmp4.m8 = 1;

    bool result3 = FUN_140356900(apArg1, value6, &tmp3, &tmp, apArg2, apArg3, &tmp4, 1);

    if (tmp3 != 0)
    {
        Object4* value10;
        if (apArg1->m18 != 0)
        {
            void* value8 = apArg1->m18;
            apArg1->m18 = (Object2*)apArg1->m18->m30;
            value10 = (Object4*)value8;
        }
        else
        {
            void* result4 = FUN_141b138a0(apArg1, 0x80);
            apArg1->mc += 6;
            value10 = (Object4*)result4;
        }
        value10->m68 = 1;
        value10->m30 = value6;
        value10->m0 = tmp.m0;
        value10->m38 = (void*)tmp.m8;
        apArg1->m10 = value10;
    }

    apArg1->m8 += tmp4.m8;
    return result3;
}
}   // namespace f4m_14035af70
