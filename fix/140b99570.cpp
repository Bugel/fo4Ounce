// @f4 0x140b99570
namespace f4m_140b99570 {
struct PipboyQuestMenu;
struct Object2;
struct Object3;
struct Object4;
struct Object5;

struct PipboyQuestMenu
{
    uint8_t pad0[0x8];
    Object2* m8;
};

struct Object2
{
    void* m0;
    volatile uint32_t m8;
    int8_t padc[0x4];
    void* m10;
};

struct Object3
{
    uint8_t pad0[0x8];
    void* m8;
};

struct Object4
{
    char pad0[0x5a0];
    Object5* m5a0;
};

struct Object5
{
    uint8_t pad0[0x18];
    void* m18;
};

struct StackObj30
{
    void* m0;
    void* m8;
};

struct StackObj40
{
    Object3* m0;
    volatile uint32_t m8;
    uint8_t padc[0x4];
    void* m10;
};

extern char DAT_142d234c0;
extern void* DAT_1458d0af0;
void* FUN_140b99a10(void*, void*);
unsigned int FUN_140c04260(void*);
void* FUN_1420a8060(void*, void*, const char*, void*, unsigned char);
void* FUN_1420b9c80(void*, void*, void*) throw();
void* FUN_1420c74f0(void*, void*, int, int);

void FUN_140b99570(PipboyQuestMenu* apThis)
{
    __declspec(align(16)) unsigned char f4frame[72];   // frames.py
    StackObj40 &tmp = *(StackObj40 *)(f4frame + 0x10);
    void* tmp2;
    StackObj30 &tmp3 = *(StackObj30 *)(f4frame + 0x0);
    Object2* value = apThis->m8;
    tmp.m0 = 0;
    tmp.m8 = 0;
    FUN_1420a8060(value->m0, value->m10, &DAT_142d234c0, &tmp, (unsigned char)((value->m8 & 0x8f) == 0xau));
    uint32_t value11 = 0;
    if ((0x8f & tmp.m8) == 9)
    {
        tmp2 = tmp.m0->m8;
        FUN_1420c74f0(tmp.m0, tmp.m10, 0, -1);
        Object4* value5 = (Object4*)DAT_1458d0af0;
        Object5* obj = value5->m5a0;
        tmp3.m0 = &tmp2;
        tmp3.m8 = &tmp;
        uint32_t value10 = 0;
        if ((FUN_140c04260(obj)) != 0)
        {
            int cur = 0;
            int result5;
            do
            {
                auto t1 = (void**)value5->m5a0->m18;
                FUN_140b99a10(&tmp3, (t1)[(unsigned int)cur]);
                result5 = FUN_140c04260(value5->m5a0);
                cur = 1 + cur;
            } while (((unsigned int)(cur)) < (unsigned int)result5);
            value10 = (uint32_t)cur;
            value11 = value10;
        }
    }
    uint32_t flags = tmp.m8;
    if (0 != (((uint8_t)(flags >> 6) & 1)))
    {
        FUN_1420b9c80(tmp.m0, &tmp, tmp.m10);
    }
}
}   // namespace f4m_140b99570

