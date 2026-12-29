// @f4 0x1404287b0
namespace f4m_1404287b0 {
struct Object;
struct InitWornFunctor;
struct Object3;
struct Object4;
struct Object5;
struct Object6;
struct Object7;

struct Object
{
    uint8_t pad0[0x18];
    void* m18;
    uint8_t pad20[0x4];
    unsigned short m24;
};

struct InitWornFunctor
{
    Object3* m0;
    void* m8;
    uint8_t pad10[0x4];
    int m14;
    void* pCurrentObj;
    uint8_t pad20[0x1];
    unsigned char m21;
};

struct Object3
{
    uint8_t pad0[0xe0];
    Object6* me0;
};

struct Object4
{
    virtual void* vf0(int);
    int m8;
    uint8_t padc[0x4a];
    unsigned short m56;
};

struct Object5
{
    uint8_t pad0[0x2a6];
    unsigned short m2a6;
};

struct Object6
{
    uint8_t pad0[0x70];
    int m70;
    uint8_t pad74[0x144];
    void* m1b8;
};

struct Object7
{
    virtual void* vf0(int);
    int m8;
};

struct StackObj30
{
    Object5* m0;
    Object4* m8;
};

struct StackObj60
{
    void* m0;
    void* m8;
};

struct StackObj50
{
    void* m0;
    void* m8;
};

struct StackObj40
{
    uint8_t pad0[0x8];
    Object7* m8;
};

void* FUN_14008a430(void*);
void* FUN_1402f7b50(void*, void*, void*);
void* FUN_140332ac0(void*, void*, void*, int, unsigned short);
void* FUN_14041f340(void*, void*);
void* FUN_14041f5b0(void*, void*);

int FUN_1404287b0(InitWornFunctor* apThis, Object* arStack)
{
    __declspec(align(16)) unsigned char f4frame[96];   // frames.py
    StackObj40 &tmp = *(StackObj40 *)(f4frame + 0x10);
    StackObj50 &tmp2 = *(StackObj50 *)(f4frame + 0x20);
    int tmp3;
    StackObj60 &tmp4 = *(StackObj60 *)(f4frame + 0x30);
    int tmp5;
    StackObj30 &tmp6 = *(StackObj30 *)(f4frame + 0x0);
    void* result;
    void* result2;
    int value3;
    void* result3;
    int value5;
    void* result4;
    Object6* value7;
    void* result5;
    void* result6;
    void* result7;
    void* result8;
    void* result9;
    Object7* value11;
    Object7* value12;
    result = FUN_14008a430(arStack->m18);
    result2 = FUN_1402f7b50(&tmp, apThis->pCurrentObj, result);
    if (apThis->m14 != 0x1d)
    {
        if (apThis->m14 != 0x22)
        {
            if (apThis->m14 != 0x2b)
            {
                goto L_14b;
            }
            tmp2.m0 = &tmp;
            value3 = arStack->m24;
            tmp2.m8 = apThis;
            tmp3 = value3 & 7;
            result3 = FUN_14041f340(&tmp3, &tmp2);
            goto L_14b;
        }
        tmp4.m0 = &tmp;
        value5 = arStack->m24;
        tmp4.m8 = apThis;
        tmp5 = value5 & 7;
        result4 = FUN_14041f5b0(&tmp5, &tmp4);
    }
    else
    {
        if (((*(unsigned char*)&arStack->m24) & 7) != 0)
        {
            value7 = apThis->m0->me0;
            result5 = FUN_14008a430(arStack->m18);
            result6 = FUN_1402f7b50(&tmp6, apThis->pCurrentObj, result5);
            int value10;
            if (tmp6.m8 != 0)
            {
                value10 = tmp6.m8->m56;
            }
            else
            {
                value10 = tmp6.m0->m2a6;
            }
            result7 = FUN_140332ac0(&tmp6, value7->m1b8, apThis->m8, value7->m70 & 1, value10);
            apThis->m21 = 1;
            value11 = (Object7 *)(tmp6.m8);
            if (value11 != 0)
            {
                if (_InterlockedDecrement((long*)&value11->m8) == 0)
                {
                    result8 = value11->vf0(1);
                }
            }
        }
    }
    L_14b: ;
    value12 = tmp.m8;
    if (value12 != 0)
    {
        if (_InterlockedDecrement((long*)&value12->m8) == 0)
        {
            result9 = value12->vf0(1);
        }
    }
    return 1;
}
}   // namespace f4m_1404287b0

