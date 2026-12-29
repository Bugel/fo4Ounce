// @f4 0x1401a3c90
namespace f4m_1401a3c90 {
struct StackObj40
{
    void* m0; // +0x0
    uint8_t m8;
    uint8_t m8_hi; // +0x8
    uint8_t pada[0x6];
    int m10; // +0x10
};

struct StackObj30
{
    void* m0; // +0x0
    void* m8; // +0x8
};

extern int DAT_1438cce04;
extern unsigned char DAT_142c5c940[];
extern unsigned char DAT_142c5c988[];
void* FUN_1401a3650(void*, void*, int, void*);
void FUN_1401a84b0(void*, void*, void*, int, void*);

void FUN_1401a3c90(void* apThis, void* arHandleID, int aeExtraType, void* apExtra)
{
    __declspec(align(16)) unsigned char f4frame[68];   // frames.py
    StackObj30 &tmp = *(StackObj30 *)(f4frame + 0x0);
    StackObj40 &tmp2 = *(StackObj40 *)(f4frame + 0x10);
    int tmp3;
    tmp.m8 = apExtra;
    tmp2.m8 = 0x1; tmp2.m8_hi = 0x0;
    tmp.m0 = DAT_142c5c940;
    tmp2.m10 = aeExtraType;
    tmp2.m0 = DAT_142c5c988;
    void* result = FUN_1401a3650(apThis, arHandleID, aeExtraType, apExtra);
    if (result != 0)
    {
        tmp3 = DAT_1438cce04;
        FUN_1401a84b0(result, &tmp, &tmp2, 0, &tmp3);
    }
}
}   // namespace f4m_1401a3c90

