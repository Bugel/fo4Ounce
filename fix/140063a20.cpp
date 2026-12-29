// @f4 0x140063a20
namespace f4m_140063a20 {
struct Object;
struct Object2;
struct Object3;
struct Object4;

struct Object
{
    void* m0; // +0x0
};

struct Object2
{
    uint8_t pad0[0x8];
    int m8; // +0x8
    int mc; // +0xc
    uint8_t pad10[0x8];
    Object3* m18; // +0x18
};

struct Object3
{
    uint8_t pad0[0x30];
    void* m30; // +0x30
};

struct Object4
{
    void* m0; // +0x0
    uint8_t pad8[0x28];
    void* m30; // +0x30
    void* m38; // +0x38
    uint8_t pad40[0x28];
    int m68; // +0x68
};

struct StackObj50
{
    void* m0; // +0x0
    int m8; // +0x8
};

struct StackObj70
{
    int m0; // +0x0
};

struct StackObj40
{
    void* m0; // +0x0
    void* m8; // +0x8
};

unsigned char FUN_140063740(void*, void*, void*, void*, void*, void*, void*, unsigned char);
void* FUN_141b138a0(void*, int);

int FUN_140063a20(Object2* arpNode, Object* arKey, void* arValue, void* arPreviousValue, void* abRequireUnique, unsigned char apArg6)
{
    __declspec(align(16)) unsigned char f4frame[84];   // frames.py
    StackObj40 &tmp = *(StackObj40 *)(f4frame + 0x0);
    StackObj70 &tmp2 = *(StackObj70 *)(f4frame + 0x30);
    StackObj50 &tmp3 = *(StackObj50 *)(f4frame + 0x10);
    void* value = arKey->m0;
    tmp.m8 = 0;
    tmp2.m0 = 0;
    tmp3.m0 = abRequireUnique;
    tmp3.m8 = 1;
    unsigned char result = FUN_140063740(arpNode, value, &tmp2, &tmp, arValue, arPreviousValue, &tmp3, apArg6);
    if (tmp2.m0 != 0)
    {
        Object4* value5;
        if (arpNode->m18 != 0)
        {
            void* value3 = arpNode->m18;
            arpNode->m18 = (Object3*)arpNode->m18->m30;
            value5 = (Object4*)value3;
        }
        else
        {
            void* result2 = FUN_141b138a0(arpNode, 0x80);
            arpNode->mc += 6;
            value5 = (Object4*)result2;
        }
        value5->m68 = 1;
        value5->m30 = value;
        value5->m0 = tmp.m0;
        value5->m38 = tmp.m8;
        arKey->m0 = value5;
    }
    arpNode->m8 += tmp3.m8;
    return result;
}
}   // namespace f4m_140063a20

