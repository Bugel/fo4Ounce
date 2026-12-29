// @f4 0x1418d5ca0
namespace f4m_1418d5ca0 {
struct Object;
struct Object2;
struct Object3;
struct Object4;
struct Object5;
struct Object6;

struct Object
{
    uint8_t pad0[0x18];
    Object2* m18;
};

struct Object2
{
    uint8_t pad0[0x150];
    Object3* m150;
};

struct Object3
{
    uint8_t pad0[0x5e8];
    Object4* m5e8;
};

struct Object4
{
    virtual void vf0();
    virtual void vf1();
    virtual void vf2();
    virtual void vf3();
    virtual void vf4();
    virtual unsigned char vf5(int, int, void*, void*);
};

struct Object5
{
    virtual void* vf0(int);
};

struct Object6
{
    unsigned char m0;
};

struct StackObj30
{
    unsigned short m0;
    uint8_t pad2[0x2];
    int m4;
    void* m8;
    uint8_t pad10[0x20];
    void* m30;
};

struct StackObj68
{
    unsigned short m0;
    uint8_t pad2[0x2];
    int m4;
    void* m8;
    uint8_t pad10[0x20];
    void* m30;
};

extern "C" Object5* FUN_141578260(void*, float, int, int);
extern "C" void FUN_1416550c0(void*, int, int);

extern float DAT_142c48d60;
extern __m128 DAT_143828470;

void* FUN_1418d5ca0(Object* apArg1, Object6* apArg2, int apArg3, int apArg4)
{
    __declspec(align(16)) unsigned char f4frame[144];   // frames.py
    StackObj68 &tmp = *(StackObj68 *)(f4frame + 0x38);
    StackObj30 &tmp2 = *(StackObj30 *)(f4frame + 0x0);
    if (apArg1->m18 != 0 && apArg1->m18->m150->m5e8 != 0)
    {
        Object5* result = FUN_141578260(&DAT_143828470, DAT_142c48d60, apArg3, apArg4);
        tmp.m0 = 0xffff;
        tmp.m4 = 0;
        tmp.m8 = 0;
        FUN_1416550c0(&tmp, 0, 0x38);
        tmp.m30 = result;
        tmp.m4 = apArg3;
        tmp2.m0 = 0xffff;
        tmp2.m4 = 0;
        tmp2.m8 = 0;
        FUN_1416550c0(&tmp2, 0, 0x38);
        tmp2.m30 = result;
        tmp2.m4 = apArg4;
        unsigned char result4 = apArg1->m18->m150->m5e8->vf5(0, 0, &tmp, &tmp2);
        if (result != 0)
        {
            result->vf0(1);
        }
        apArg2->m0 = result4;
    }
    else
    {
        apArg2->m0 = 1;
    }
    return apArg2;
}
}   // namespace f4m_1418d5ca0

