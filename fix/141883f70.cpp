// @f4 0x141883f70
namespace f4m_141883f70 {
struct StackObj30
{
    void* m0; // +0x0
    void* m8; // +0x8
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

extern unsigned char DAT_142dcc998[];
void FUN_141720530(void*, void*, int, int);
void FUN_1417205b0(void*);
void FUN_14172b070(void*, void*, void*, void*);
void FUN_14187dae0(void*, void*);
void FUN_14187dd20(void*);
void FUN_14187e500(void*, void*);

void FUN_141883f70(void* apArg1, void* apArg2)
{
    unsigned char tmp[224];
    __declspec(align(16)) unsigned char f4frame[64];   // frames.py
    StackObj20 &tmp2 = *(StackObj20 *)(f4frame + 0x0);
    StackObj30 &tmp3 = *(StackObj30 *)(f4frame + 0x10);
    unsigned char tmp4[96];
    tmp2.m4 = 0x1010100;
    tmp2.m8 = 0x0; tmp2.m8_hi = 0x1;
    tmp2.m0 = 0.0f;
    tmp3.m0 = DAT_142dcc998;
    tmp2.mb = 0x0; tmp2.mb_hi = 0x0;
    tmp2.ma = 1;
    tmp3.m8 = apArg2;
    FUN_14187dae0(tmp, apArg2);
    FUN_14187e500(tmp, apArg1);
    FUN_141720530(tmp4, tmp, 0, 0);
    FUN_14172b070(&tmp2, &tmp3, tmp4, apArg1);
    FUN_1417205b0(tmp4);
    FUN_14187dd20(tmp);
}
}   // namespace f4m_141883f70
