// @f4 0x1424c15d0
namespace f4m_1424c15d0 {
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
    uint8_t pad0[0x18];
    void* m18;
};

struct Object3
{
    uint8_t pad0[0x18];
    void* m18;
    uint8_t pad20[0x50];
    int m70;
};

struct Object4
{
    unsigned short m0;
    uint8_t pad2[0x16];
    void* m18;
    void* m20;
    uint8_t pad28[0x48];
    int m70;
};

struct StackObj40
{
    unsigned short m0;
    uint8_t pad2[0x6];
    void* m8;
};

struct StackObj50
{
    void* m0;
    int m8;
};

void* FUN_141b138a0(void*, int);
unsigned char FUN_1424bc260(void*, void*, void*, void*, void*, void*, void*, unsigned char);

int FUN_1424c15d0(Object* apArg1, void* apArg2, void* apArg3)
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
            apArg1->m18 = (Object2*)apArg1->m18->m18;
            value4 = (Object3*)value;
        }
        else
        {
            void* result = FUN_141b138a0(apArg1, 0x80);
            apArg1->mc += 0xa;
            value4 = (Object3*)result;
        }
        value4->m70 = 0;
        apArg1->m10 = value4;
        value4->m18 = 0;
    }
    void* value5 = apArg1->m10;
    tmp2.m0 = &tmp;
    tmp3.m8 = 0;
    tmp4 = 0;
    tmp2.m8 = 1;
    unsigned char result2 = FUN_1424bc260(apArg1, value5, &tmp4, &tmp3, apArg2, apArg3, &tmp2, 0);
    if (tmp4 != 0)
    {
        Object4* value9;
        if (apArg1->m18 != 0)
        {
            void* value7 = apArg1->m18;
            apArg1->m18 = (Object2*)apArg1->m18->m18;
            value9 = (Object4*)value7;
        }
        else
        {
            void* result3 = FUN_141b138a0(apArg1, 0x80);
            apArg1->mc += 0xa;
            value9 = (Object4*)result3;
        }
        value9->m70 = 1;
        value9->m18 = value5;
        value9->m0 = tmp3.m0;
        value9->m20 = tmp3.m8;
        apArg1->m10 = value9;
    }
    apArg1->m8 += tmp2.m8;
    return result2;
}
}   // namespace f4m_1424c15d0

