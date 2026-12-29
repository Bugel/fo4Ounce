// @f4 0x1411e6950
namespace f4m_1411e6950 {
struct CombatNavmeshSearch;
struct Object2;
struct Object3;
struct Object4;
struct Object5;

struct CombatNavmeshSearch
{
    void* m0; // +0x0
    uint8_t pad8[0x160];
    void* pBuilder; // +0x168
    void* m170; // +0x170
    unsigned char m178; // +0x178
    uint8_t pad179[0x17];
    unsigned char m190; // +0x190
    uint8_t pad191[0x17];
    unsigned char m1a8; // +0x1a8
    uint8_t pad1a9[0xf];
    unsigned char m1b8; // +0x1b8
    uint8_t pad1b9[0x7];
    void* pAlternateGoalNode; // +0x1c0
    int m1c8; // +0x1c8
};

struct Object2
{
    Object3* m0; // +0x0
};

struct Object3
{
    uint8_t pad0[0x8];
    int m8; // +0x8
};

struct Object4
{
    uint8_t pad0[0x10];
    unsigned char m10; // +0x10
};

struct Object5
{
    uint8_t pad0[0x10];
    unsigned char m10; // +0x10
};

struct StackObj30
{
    void* m0; // +0x0
    void* m8; // +0x8
};

struct StackObj20
{
    void* m0; // +0x0
    void* m8; // +0x8
};


extern unsigned char DAT_142c4a948[];
extern unsigned char DAT_142d79ea8[];
void FUN_1411ea2b0(void*, void*, void*);
void FUN_141b10d00(void*);
void FUN_141b10d50(void*, void*, int, int);
void FUN_141b10fd0(void*);

void* FUN_1411e6950(CombatNavmeshSearch* apThis, void* apBuilder, Object2* arspRequest)
{
    __declspec(align(16)) unsigned char f4frame[64];   // frames.py
    StackObj20 &tmp = *(StackObj20 *)(f4frame + 0x0);
    StackObj30 &tmp2 = *(StackObj30 *)(f4frame + 0x10);
    FUN_1411ea2b0(apThis, apBuilder, arspRequest);
    apThis->pBuilder = apBuilder;
    (&apThis->m0)[0] = DAT_142d79ea8;
    apThis->m170 = arspRequest->m0;
    if (arspRequest->m0 != 0)
    {
        _InterlockedIncrement((long*)&arspRequest->m0->m8);
    }
    FUN_141b10fd0(&apThis->m178);
    Object4* sub = (Object4*)&apThis->m178;
    FUN_141b10d00(&sub->m10);
    tmp.m0 = DAT_142c4a948;
    tmp.m8 = sub;
    FUN_141b10d50(&sub->m10, &tmp, 0x28 - 8, 0x28);
    FUN_141b10fd0(&apThis->m190);
    Object5* sub2 = (Object5*)&apThis->m190;
    FUN_141b10d00(&sub2->m10);
    tmp2.m0 = DAT_142c4a948;
    tmp2.m8 = sub2;
    FUN_141b10d50(&sub2->m10, &tmp2, 0x18 + 8, 0x18);
    FUN_141b10fd0(&apThis->m1a8);
    FUN_141b10d00(&apThis->m1b8);
    apThis->pAlternateGoalNode = 0;
    apThis->m1c8 = 0;
    return apThis;
}
}   // namespace f4m_1411e6950

