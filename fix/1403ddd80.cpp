// @f4 0x1403ddd80
namespace f4m_1403ddd80 {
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
    uint8_t pad0[0xa0];
    void* ma0;
};

struct Object3
{
    uint8_t pad0[0xa0];
    void* ma0;
    uint8_t pada8[0x50];
    int mf8;
};

struct Object4
{
    int m0;
    uint8_t pad4[0x4];
    void* m8;
    uint8_t pad10[0x90];
    void* ma0;
    void* ma8;
    uint8_t padb0[0x48];
    int mf8;
};

struct StackObj50
{
    int m0;
    uint8_t pad4[0x4];
    void* m8;
    void* m10;
};

struct StackObj40
{
    void* m0;
    int m8;
};

unsigned char FUN_1403d0890(void*, void*, void*, void*, void*, void*, void*, unsigned char);
void* FUN_141b138a0(void*, int);

int FUN_1403ddd80(Object* arKey, void* arValue, void* apArg1)
{
    int tmp4;
    __declspec(align(16)) unsigned char f4frame[72];   // frames.py
    StackObj40 &tmp2 = *(StackObj40 *)(f4frame + 0x0);
    StackObj50 &tmp3 = *(StackObj50 *)(f4frame + 0x10);
    char tmp;
    if (arKey->m10 == 0)
    {
        Object3* value4;
        if (arKey->m18 != 0)
        {
            void* value = arKey->m18;
            arKey->m18 = (Object2*)arKey->m18->ma0;
            value4 = (Object3*)value;
        }
        else
        {
            void* result = FUN_141b138a0(arKey, 0x100);
            arKey->mc += 0xa;
            value4 = (Object3*)result;
        }
        value4->mf8 = 0;
        arKey->m10 = value4;
        value4->ma0 = 0;
    }
    void* value5 = arKey->m10;
    tmp2.m0 = &tmp;
    tmp3.m0 = 0;
    tmp3.m8 = 0;
    tmp3.m10 = 0;
    tmp4 = 0;
    tmp2.m8 = 1;
    unsigned char result2 = FUN_1403d0890(arKey, value5, &tmp4, &tmp3, arValue, apArg1, &tmp2, 0);
    if (tmp4 != 0)
    {
        Object4* value9;
        if (arKey->m18 != 0)
        {
            void* value7 = arKey->m18;
            arKey->m18 = (Object2*)arKey->m18->ma0;
            value9 = (Object4*)value7;
        }
        else
        {
            void* result3 = FUN_141b138a0(arKey, 0x100);
            arKey->mc += 0xa;
            value9 = (Object4*)result3;
        }
        value9->mf8 = 1;
        value9->ma0 = value5;
        value9->m0 = tmp3.m0;
        value9->m8 = tmp3.m8;
        value9->ma8 = tmp3.m10;
        arKey->m10 = value9;
    }
    arKey->m8 += tmp2.m8;
    return result2;
}
}   // namespace f4m_1403ddd80

