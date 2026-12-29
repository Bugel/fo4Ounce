// @f4 0x1411e9c10
namespace f4m_1411e9c10 {
struct Object;
struct Object2;
struct Object3;

struct Object
{
    void* m0;
    unsigned short m8;
    uint8_t pada[0x6];
    float m10;
    float m14;
    float m18;
};

struct Object2
{
    void* m0;
    unsigned short m8;
    uint8_t pada[0x6];
    unsigned char m10;
};

struct Object3
{
    int m0;
};

struct StackObj20
{
    void* m0;
    void* m8;
};

struct StackObj30
{
    void* m0;
    unsigned short m8;
    uint8_t pada[0x6];
    int m10;
    uint8_t pad14[0x4];
    float m18;
    float m1c;
    float m20;
};

struct StackObj58
{
    void* m0;
    void* m8;
    void* m10;
    void* m18;
    void* m20;
};

extern "C" void FUN_1411e85b0(void*, void*, void*, void*);

unsigned char FUN_1411e9c10(Object* apArg1, Object2* apArg2, Object3* apArg3, void* apArg4)
{
    unsigned char tmp;
    __declspec(align(16)) unsigned char f4frame[128];   // frames.py
    StackObj58 &tmp2 = *(StackObj58 *)(f4frame + 0x38);
    StackObj30 &tmp3 = *(StackObj30 *)(f4frame + 0x10);
    StackObj20 &tmp4 = *(StackObj20 *)(f4frame + 0x0);
    int tmp5;
    unsigned short value = apArg1->m8;
    tmp = 0;
    if (value != apArg2->m8)
    {
        goto rest;
    }
    if ((void*)apArg1->m0 != (void*)apArg2->m0)
    {
        goto rest;
    }
    return true;
rest:
    float value2 = apArg1->m10;
    float value3 = apArg1->m14;
    tmp2.m8 = &tmp;
    void* value4 = apArg1->m0;
    tmp2.m0 = apArg2;
    tmp3.m18 = value2;
    float value5 = apArg1->m18;
    tmp3.m1c = value3;
    tmp3.m0 = value4;
    int value6 = apArg3->m0;
    tmp2.m10 = apArg1;
    tmp3.m20 = value5;
    tmp3.m10 = value6;
    tmp2.m18 = apArg4;
    tmp4.m0 = &tmp3;
    tmp2.m20 = apArg3;
    tmp4.m8 = &apArg2->m10;
    tmp3.m8 = value;
    FUN_1411e85b0(&tmp4, &tmp5, &tmp2, &tmp3);
    return tmp;
}
}   // namespace f4m_1411e9c10
