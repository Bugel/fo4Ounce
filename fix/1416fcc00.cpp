// @f4 0x1416fcc00
namespace f4m_1416fcc00 {
struct Object;

struct Object
{
    uint8_t pad0[0x8];
    unsigned char m8; // +0x8
};

struct StackObj20
{
    float m0; // +0x0
    int m4; // +0x4
    uint8_t m8;
    uint8_t m8_hi; // +0x8
    unsigned char ma; // +0xa
    uint8_t mb;
    uint8_t mb_hi; // +0xb
};

struct StackObj30
{
    void* m0; // +0x0
    void* m8; // +0x8
    unsigned char m10; // +0x10
};

extern Object* DAT_145b04548;
extern unsigned char DAT_142dc19a8[];
void FUN_14172aff0(void*, void*, void*);

void FUN_1416fcc00(void* apArg1)
{
    __declspec(align(16)) unsigned char f4frame[65];   // frames.py
    StackObj30 &tmp = *(StackObj30 *)(f4frame + 0x10);
    StackObj20 &tmp2 = *(StackObj20 *)(f4frame + 0x0);
    tmp.m0 = DAT_142dc19a8;
    tmp2.m0 = 0.0f;
    tmp2.m4 = 0x1010100;
    tmp2.m8 = 0x0; tmp2.m8_hi = 0x1;
    tmp2.mb = 0x0; tmp2.mb_hi = 0x0;
    tmp2.ma = 1;
    tmp.m8 = &DAT_145b04548->m8;
    tmp.m10 = 0;
    FUN_14172aff0(&tmp2, apArg1, &tmp);
}
}   // namespace f4m_1416fcc00

