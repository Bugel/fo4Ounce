// @f4 0x1407990d0
namespace f4m_1407990d0 {
struct Tag {};

struct Object;
struct Object2;

struct Object
{
    void* m0;
    int m8;
    uint8_t padc[0x4];
    unsigned char m10;
};

struct Object2
{
    float m0;
    float m4;
    float m8;
};

struct StackObj20
{
    float m0;
    float m4;
    float m8;
};

struct StackObj30
{
    void* m0;
    void* m8;
};

extern unsigned char DAT_142c496c8[];
extern unsigned char DAT_142c4a948[];
int FUN_141b10d80(void*, void*, int, int);
void* FUN_142488de0(void*, void*);
void* FUN_1424891c0(void*);
void* FUN_1424cace0(void*, void*, void*);

int FUN_1407990d0(Object* aP0, void* aP1, Object2* apArg1, Tag)
{
    __declspec(align(16)) unsigned char f4frame[64];   // frames.py
    StackObj30 &tmp = *(StackObj30 *)(f4frame + 0x10);
    unsigned char tmp2[48];
    StackObj20 &tmp3 = *(StackObj20 *)(f4frame + 0x0);
    int value = aP0->m8;
    tmp.m8 = aP0;
    tmp.m0 = DAT_142c4a948;
    unsigned int result = FUN_141b10d80(&aP0->m10, &tmp, value, 0x48);
    tmp.m0 = DAT_142c496c8;
    void* value8 = apArg1;
    if (result != -1)
    {
        float value3 = apArg1->m4;
        tmp3.m0 = apArg1->m0;
        float value4 = apArg1->m8;
        tmp3.m4 = value3;
        tmp3.m8 = value4;
        void* result2 = FUN_142488de0(tmp2, aP1);
        uint64_t idx = result;
        void* target = (uint8_t*)aP0->m0 + idx * 72;
        if (target != 0)
        {
            FUN_1424cace0(target, result2, &tmp3);
        }
        FUN_1424891c0(result2);
        value8 = result2;
    }
    FUN_1424891c0(aP1);
    return result;
}
}   // namespace f4m_1407990d0

