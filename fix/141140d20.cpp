// @f4 0x141140d20
namespace f4m_141140d20 {
struct Object2;
struct Object4;
struct Object5;

struct Object
{
    void* m0;
    Object2* m8;
};

struct Object2
{
    uint8_t pad0[0x8];
    volatile long m8;
};

struct Object3
{
    void* m0;
    void* m8;
    void* m10;
};

struct Object4
{
    virtual void vf0();
    virtual void vf1();
    volatile long m8;
};

struct Object5
{
    virtual void vf0(int);
    volatile long m8;
};

struct StackObj20
{
    Object5* m0;
    void* m8;
    Object4* m10;
    void* m18;
    void* m20;
    void* m28;
};

struct StackObj68
{
};

struct CombatFlagsT
{
    __int64 m0;
};

extern "C" void* FUN_141140570(void*, void*, void*, CombatFlagsT);

void* FUN_141140d20(void* apActor, Object* arGoalPolicy, Object3* arSearchPolicy, CombatFlagsT aParameters)
{
    __declspec(align(16)) unsigned char f4frame[104];   // frames.py
    StackObj20 &request = *(StackObj20 *)(f4frame + 0x0);
    StackObj68 &destination = *(StackObj68 *)(f4frame + 0x48);

    request.m0 = 0;
    request.m8 = arGoalPolicy->m0;

    Object4* goalPtr = (Object4 *)(arGoalPolicy->m8);
    if (goalPtr != 0)
    {
        _InterlockedIncrement(&goalPtr->m8);
    }
    request.m10 = goalPtr;

    request.m18 = arSearchPolicy->m0;
    request.m20 = arSearchPolicy->m8;
    request.m28 = arSearchPolicy->m10;

    void* result = FUN_141140570(apActor, &request, &destination, aParameters);

    if (request.m10 != 0)
    {
        if (_InterlockedDecrement(&request.m10->m8) == 0)
        {
            request.m10->vf1();
        }
    }

    if (request.m0 != 0)
    {
        if (_InterlockedDecrement(&request.m0->m8) == 0)
        {
            request.m0->vf0(1);
        }
    }

    return result;
}
}   // namespace f4m_141140d20

