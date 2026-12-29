// @f4 0x14250aeb0
namespace f4m_14250aeb0 {
struct Object;
struct Object2;

struct Object
{
    uint8_t pad0[0x10];
    Object2* m10; // +0x10
    uint8_t pad18[0x160];
    float m178; // +0x178
};

struct Object2
{
    virtual void vf0();
    virtual void vf1();
    virtual void vf2();
    virtual void vf3();
    virtual void* vf4(void*);
    virtual void vf5();
    virtual void vf6();
    virtual void vf7();
    virtual void vf8();
    virtual void* vf9(void*, float);
};

struct StackObj30
{
    float m0; // +0x0
    float m4; // +0x4
    float m8; // +0x8
};

struct StackObj20
{
    float m0; // +0x0
    float m4; // +0x4
    float m8; // +0x8
};

extern float DAT_145c08da0;
extern float DAT_145c08da4;
extern float DAT_145c08da8;
unsigned char FUN_1424cbac0(void*);
float FUN_142936d50(float, float);

void FUN_14250aeb0(Object* apArg1)
{
    __declspec(align(16)) unsigned char f4frame[60];   // frames.py
    StackObj20 &tmp = *(StackObj20 *)(f4frame + 0x0);
    StackObj30 &tmp2 = *(StackObj30 *)(f4frame + 0x10);
    Object2* value = apArg1->m10;
    tmp.m0 = DAT_145c08da0;
    tmp.m4 = DAT_145c08da4;
    tmp.m8 = DAT_145c08da8;
    tmp2.m0 = DAT_145c08da0;
    tmp2.m4 = DAT_145c08da4;
    tmp2.m8 = DAT_145c08da8;
    value->vf9(&tmp, DAT_145c08da0);
    apArg1->m10->vf4(&tmp2);
    unsigned char result3 = FUN_1424cbac0(apArg1->m10);
    float value5;
    if (result3 != 0)
    {
        value5 = tmp.m8;
    }
    else
    {
        value5 = 0.0f;
    }
    apArg1->m178 = value5 + tmp2.m8;
    if ((value5 + tmp2.m8) > 3.1415927f)
    {
        float result4 = FUN_142936d50((value5 + tmp2.m8) - -3.1415927f, 6.2831855f);
        apArg1->m178 = result4 - 3.1415927f;
        return;
    }
    if ((value5 + tmp2.m8) < -3.1415927f)
    {
        float result5 = FUN_142936d50((value5 + tmp2.m8) - -3.1415927f, 6.2831855f);
        apArg1->m178 = result5 + 3.1415927f;
    }
}
}   // namespace f4m_14250aeb0
