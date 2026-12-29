// @f4 0x140fb6830
namespace f4m_140fb6830 {
struct Object;
struct Object2;
struct Object3;
struct Object4;

struct Object
{
    uint8_t pad0[0x8];
    int m8; // +0x8
    int mc; // +0xc
    void* m10; // +0x10
    Object2* m18; // +0x18
};

struct Object2
{
    uint8_t pad0[0x20];
    void* m20; // +0x20
};

struct Object3
{
    uint8_t pad0[0x20];
    void* m20; // +0x20
    uint8_t pad28[0x40];
    int m68; // +0x68
};

struct Object4
{
    int m0; // +0x0
    uint8_t pad4[0x1c];
    void* m20; // +0x20
    void* m28; // +0x28
    uint8_t pad30[0x38];
    int m68; // +0x68
};

struct StackObj40
{
    int m0; // +0x0
    uint8_t pad4[0x4];
    void* m8; // +0x8
};

struct StackObj50
{
    void* m0; // +0x0
    int m8; // +0x8
};

unsigned char FUN_140fb42c0(void*, void*, void*, void*, void*, void*, void*, unsigned char);
void* FUN_141b138a0(void*, int);

int FUN_140fb6830(Object* apArg1, void* apArg2, void* apArg3)
{
    char tmp;
    __declspec(align(16)) unsigned char f4frame[60];   // frames.py
    StackObj50 &tmp2 = *(StackObj50 *)(f4frame + 0x10);
    StackObj40 &tmp3 = *(StackObj40 *)(f4frame + 0x0);
    int tmp4;
    if (apArg1->m10 == 0)
    {
        Object3* value4;
        if (apArg1->m18 != 0)
        {
            void* value = apArg1->m18;
            apArg1->m18 = (Object2*)apArg1->m18->m20;
            value4 = (Object3*)value;
        }
        else
        {
            void* result = FUN_141b138a0(apArg1, 0x80);
            apArg1->mc += 8;
            value4 = (Object3*)result;
        }
        value4->m68 = 0;
        apArg1->m10 = value4;
        value4->m20 = 0;
    }
    void* value5 = apArg1->m10;
    tmp2.m0 = &tmp;
    tmp3.m8 = 0;
    tmp4 = 0;
    tmp2.m8 = 1;
    unsigned char result2 = FUN_140fb42c0(apArg1, value5, &tmp4, &tmp3, apArg2, apArg3, &tmp2, 0);
    if (tmp4 != 0)
    {
        Object4* value9;
        if (apArg1->m18 != 0)
        {
            void* value7 = apArg1->m18;
            apArg1->m18 = (Object2*)apArg1->m18->m20;
            value9 = (Object4*)value7;
        }
        else
        {
            void* result3 = FUN_141b138a0(apArg1, 0x80);
            apArg1->mc += 8;
            value9 = (Object4*)result3;
        }
        value9->m68 = 1;
        value9->m20 = value5;
        value9->m0 = tmp3.m0;
        value9->m28 = tmp3.m8;
        apArg1->m10 = value9;
    }
    apArg1->m8 += tmp2.m8;
    return result2;
}
}   // namespace f4m_140fb6830

