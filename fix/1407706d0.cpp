// @f4 0x1407706d0
namespace f4m_1407706d0 {
struct Object;

struct Object
{
    float m0; // +0x0
    float m4; // +0x4
    uint8_t pad8[0x8];
    void* m10; // +0x10
};

struct StackObj20
{
    float m0; // +0x0
    float m4; // +0x4
    float m8; // +0x8
};

struct StackObj30
{
    float m0; // +0x0
    float m4; // +0x4
    float m8; // +0x8
};

extern float DAT_142c48d68;
extern float DAT_142c4b1f4;
unsigned char FUN_140770e60(void*, void*, void*, void*);
unsigned char FUN_142489a90(float, float, float, float);

bool FUN_1407706d0(Object* apArg1, float apArg2, void* apArg3)
{
    __declspec(align(16)) unsigned char f4frame[60];   // frames.py
    StackObj30 &tmp = *(StackObj30 *)(f4frame + 0x10);
    StackObj20 &tmp2 = *(StackObj20 *)(f4frame + 0x0);
    float value = apArg1->m0;
    float value2 = apArg1->m4;
    tmp.m0 = apArg1->m0 - apArg2;
    tmp.m8 = DAT_142c4b1f4;
    tmp2.m8 = DAT_142c48d68;
    tmp.m4 = value2 - apArg2;
    tmp2.m0 = value + apArg2;
    tmp2.m4 = value2 + apArg2;
    if ((FUN_142489a90(DAT_142c48d68, apArg2, value2 - apArg2, value2 + apArg2)) != 0 && (FUN_140770e60(apArg1->m10, &tmp, &tmp2, apArg3)) != 0)
    {
        return true;
    }
    return false;
}
}   // namespace f4m_1407706d0
