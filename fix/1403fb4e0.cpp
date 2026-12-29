// @f4 0x1403fb4e0
namespace f4m_1403fb4e0 {
struct TESObjectREFR;
struct Object2;

struct TESObjectREFR
{
    uint8_t pad0[0xe0];
    void* me0;
    uint8_t pade8[0x10];
    Object2* pInventoryList;
};

struct Object2
{
    uint8_t pad0[0x58];
    unsigned char m58;
    uint8_t pad59[0x1f];
    unsigned char m78;
};

struct StackObj30
{
    void* m0;
    void* m8;
};

struct StackObj20
{
    void* m0;
    int m8;
    unsigned char mc;
    unsigned char md;
};

extern "C" void* FUN_140154b60(void*, int);
extern "C" void* FUN_1401a5f80();
extern "C" void* FUN_14041c980(void*, void*);
extern "C" void* FUN_14041e0f0(void*, void*);
extern "C" void* FUN_141b10930(void*);
extern "C" void* FUN_141b10bf0(void*);

int FUN_1403fb4e0(TESObjectREFR* apThis, unsigned char abPlayableCount, unsigned char abEquippedCount)
{
    __declspec(align(16)) unsigned char f4frame[64];   // frames.py
    StackObj20 &tmp = *(StackObj20 *)(f4frame + 0x0);
    StackObj30 &tmp2 = *(StackObj30 *)(f4frame + 0x10);
    if (apThis->me0 != 0)
    {
        void* result = FUN_140154b60(apThis->me0, 0x544e4343);
        if (result != 0)
        {
            tmp.md = abEquippedCount;
            Object2* value2 = apThis->pInventoryList;
            tmp.m0 = 0;
            tmp.m8 = 0;
            tmp.mc = abPlayableCount;
            if (value2 != 0)
            {
                void* lock = &value2->m78;
                FUN_141b10930(lock);
                FUN_14041c980(&value2->m58, &tmp);
                if (lock != 0)
                {
                    FUN_141b10bf0(lock);
                }
            }
            else
            {
                void* value9 = apThis;
                if (apThis->me0 != 0)
                {
                    void* result5 = FUN_140154b60(apThis->me0, 0x544e4343);
                    if (result5 != 0)
                    {
                        void* result6 = FUN_1401a5f80();
                        tmp2.m0 = result6;
                        tmp2.m8 = &tmp;
                        FUN_14041e0f0(result5, &tmp2);
                    }
                    value9 = result5;
                }
            }
            return tmp.m8;
        }
    }
    return -1;
}
}   // namespace f4m_1403fb4e0

