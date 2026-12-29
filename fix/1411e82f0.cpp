// @f4 0x1411e82f0
namespace f4m_1411e82f0 {
struct Object;
struct Object2;
struct Object3;
struct Object4;

struct Object
{
    int m0;
    uint8_t pad4[0x74];
    unsigned char m78;
};

struct Object2
{
    Object3* m0;
};

struct Object3
{
    virtual void* vf0(int);
    int m8;
};

struct Object4
{
    float m0;
    float m4;
    float m8;
};

struct StackObj30
{
    float m0;
    float m4;
    float m8;
};

struct StackObj40
{
    void* m0;
    void* m8;
};

extern unsigned char DAT_142c543e0[];
void FUN_1411e8f00(Object*, int, int, void*, void*, void*);
int FUN_141b10d80(void*, void*, int, int);

int FUN_1411e82f0(Object* apArg1, void* apArg2, Object4* apArg3, Object2* apArg4)
{
    __declspec(align(16)) unsigned char f4frame[64];   // frames.py
    StackObj40 &tmp = *(StackObj40 *)(f4frame + 0x10);
    void* tmp2;
    StackObj30 &tmp3 = *(StackObj30 *)(f4frame + 0x0);
    int value = apArg1->m0;
    tmp.m8 = apArg1;
    tmp.m0 = DAT_142c543e0;
    int result = FUN_141b10d80(&apArg1->m78, &tmp, value & 0x7fffffff, 0x38);
    if (result != -1)
    {
        tmp2 = apArg4->m0;
        if (tmp2 != 0)
        {
            _InterlockedIncrement((long*)&apArg4->m0->m8);
        }
        float value4 = apArg3->m4;
        tmp3.m0 = apArg3->m0;
        float value5 = apArg3->m8;
        tmp3.m4 = value4;
        tmp3.m8 = value5;
        FUN_1411e8f00(apArg1, result, 1, apArg2, &tmp3, &tmp2);
    }
    Object3* value7 = apArg4->m0;
    if (value7 != 0)
    {
        if (_InterlockedDecrement((long*)&value7->m8) == 0)
        {
            value7->vf0(1);
        }
    }
    return result;
}
}   // namespace f4m_1411e82f0

