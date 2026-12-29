// @f4 0x1416ae4a0
namespace f4m_1416ae4a0 {
struct Object2;
struct StackObj40;
struct StackObj30;

class BSTPointerArray : public BSTArrayHeapAllocator, public BSTArrayBase {
public:
    int32_t GetItemIndex(void* const& item, uint32_t startIndex) const;
};

struct Object2
{
    float m0;
    float m4;
    float m8;
    unsigned char mc;
    unsigned char md;
    uint8_t pade[0x2];
    float m10;
    float m14;
    float m18;
    float m1c;
    void* m20;
};

struct StackObj40
{
    float m0;
    float m4;
    float m8;
    unsigned char mc;
    unsigned char md;
    uint8_t pade[0x2];
    float m10;
    float m14;
    float m18;
    float m1c;
    void* m20;
};

struct StackObj30
{
    void* m0;
    void* m8;
};

extern unsigned char DAT_142c4a948[];
extern int DAT_1438cce00;
extern unsigned char DAT_1438cc980[];
void FUN_1416aeae0(void*, int, int, int, void*);
void FUN_141b0f2e0(void*, void*, int);
void FUN_141b0f450(void*, void*);

uint32_t FUN_1416ae4a0(BSTPointerArray* apArg1, uint32_t apArg2, Object2* apArg3)
{
    __declspec(align(16)) unsigned char f4frame[88];   // frames.py
    StackObj30 &tmp = *(StackObj30 *)(f4frame + 0x0);
    StackObj40 &tmp2 = *(StackObj40 *)(f4frame + 0x10);
    BSTArrayAllocatorFunctor<BSTArrayHeapAllocator> allocator(apArg1);
    tmp.m0 = DAT_142c4a948;
    tmp.m8 = apArg1;
    uint32_t result = apArg1->AddUninitialized(allocator, apArg1->capacity, 0x30);
    if (result != -1)
    {
        unsigned char c = apArg3->mc;
        float v0 = apArg3->m0;
        float v4 = apArg3->m4;
        unsigned char d = apArg3->md;
        (&tmp2.m0)[0] = v0;
        float v8 = apArg3->m8;
        (&tmp2.m4)[0] = v4;
        tmp2.mc = c;
        tmp2.md = d;
        (&tmp2.m8)[0] = v8;
        float v14 = apArg3->m14;
        (&tmp2.m14)[0] = v14;
        float v10 = apArg3->m10;
        (&tmp2.m10)[0] = v10;
        void* p20 = apArg3->m20;
        tmp2.m20 = p20;
        float v18 = apArg3->m18;
        float v1c = apArg3->m1c;
        void* arg = &tmp2;
        (&tmp2.m18)[0] = v18;
        (&tmp2.m1c)[0] = v1c;
        FUN_1416aeae0(apArg1, result, 1, apArg2, arg);
    }
    void* value = apArg3->m20;
    if (DAT_1438cce00 != 2)
    {
        FUN_141b0f450(DAT_1438cc980, &DAT_1438cce00);
    }
    FUN_141b0f2e0(DAT_1438cc980, value, 0);
    return result;
}
}   // namespace f4m_1416ae4a0

