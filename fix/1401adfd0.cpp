// @f4 0x1401adfd0
namespace f4m_1401adfd0 {
struct Object;
struct Object2;
struct Object3;
struct Object4;

struct Object
{
    Object2* m0; // +0x0
};

struct Object2
{
    uint8_t pad0[0x1a];
    unsigned char m1a; // +0x1a
};

struct Object3
{
    Object4* m0; // +0x0
};

struct Object4
{
    float m0; // +0x0
};

struct StackObj40
{
    void* m0; // +0x0
    uint8_t m8;
    uint8_t m8_hi; // +0x8
    uint8_t pada[0x6];
    float m10; // +0x10
};

struct StackObj30
{
    void* m0; // +0x0
    unsigned int m8; // +0x8
    ~StackObj30() throw() {}
};

extern volatile int DAT_1438cce04;
extern unsigned char DAT_142c5c928[];
extern unsigned char DAT_142c5cd18[];
unsigned char FUN_1401a6c20(Object*, int);
void FUN_1401a84b0(Object*, void*, void*, int, void*);

int FUN_1401adfd0(Object3* apArg1, Object* apArg2)
{
    __declspec(align(16)) unsigned char f4frame[68];   // frames.py
    StackObj30 &tmp = *(StackObj30 *)(f4frame + 0x0);
    StackObj40 &tmp2 = *(StackObj40 *)(f4frame + 0x10);
    
    if (apArg2->m0 && apArg2->m0->m1a == 0x22)
    {
        int tmp3;
        if ((FUN_1401a6c20(apArg2, 0)) != 0)
        {
            (&tmp.m8)[0] = 0;
            tmp.m0 = DAT_142c5c928;
            tmp2.m10 = apArg1->m0->m0;
            tmp2.m0 = DAT_142c5cd18;
            tmp2.m8 = 0x1; tmp2.m8_hi = 0x0;
            tmp3 = DAT_1438cce04;
            FUN_1401a84b0(apArg2, &tmp, &tmp2, 0, &tmp3);
            return 0;
        }
    }
    return 1u;
}
}   // namespace f4m_1401adfd0
