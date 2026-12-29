// @f4 0x141322000
namespace f4m_141322000 {
struct Object;
struct Object2;
struct Object3;
struct Object4;
struct Object5;
struct Object6;

struct Object
{
    uint8_t pad0[0x4];
    int m4;
    int m8;
    int mc;
    uint8_t pad10[0x10];
    Object2* m20;
};

struct Object2
{
    uint8_t pad0[0x18];
    Object3* m18;
};

struct Object3
{
    int m0;
    uint8_t pad4[0x4];
    void* m8;
    Object4* m10;
    Object5* m18;
    Object6* m20;
};

struct Object4
{
    int m0;
};

struct Object5
{
    int m0;
};

struct Object6
{
    int m0;
};

struct StackObj30
{
    void* m0;
    void* m8;
};

struct StackObj20
{
    int m0;
    uint8_t pad4[0x4];
    void* m8;
};

extern int DAT_1438cce00;
extern unsigned char DAT_1438cc980[];

void FUN_140cf8360(void*);
void FUN_141324da0(void*);
void FUN_141b0f2e0(void*, void*, int);
void FUN_141b0f450(void*, void*);
void FUN_1426ebfa0(void*);
void FUN_1426ed160(void*);
int FUN_1426ed210(void*);

void FUN_141322000(Object* apArg1, void* apArg2, unsigned char apArg3)
{
    __declspec(align(16)) unsigned char f4frame[64];   // frames.py
    StackObj20 &tmp = *(StackObj20 *)(f4frame + 0x0);
    StackObj30 &tmp2 = *(StackObj30 *)(f4frame + 0x10);
    Object2* table;
    int count;
    Object3* cur;
    int value;
    void* obj;
    int refs;
    void* value2;
    void* value3;
    void* value4;
    void* value5;
    void* value6;
    void* value7;
    table = apArg1->m20;
    if (table != 0)
    {
        count = apArg1->m4;
        if (count != 0)
        {
            cur = (Object3*)&table->m18;
            do
            {
                count = count - 1;
                if (((Object3*)((uint8_t*)cur - 0x10))->m20 != 0)
                {
                    tmp.m0 = ((Object3*)((uint8_t*)cur - 0x10))->m0;
                    if (tmp.m0 == 1)
                    {
                        obj = ((Object3*)((uint8_t*)cur - 0x10))->m8;
                        (&tmp.m8)[0] = obj;
                        if (obj != 0)
                        {
                            FUN_1426ed160(obj);
                        }
                        value2 = ((Object3*)((uint8_t*)cur - 0x10))->m10;
                        (&tmp2.m0)[0] = value2;
                        if (value2 != 0)
                        {
                            _InterlockedIncrement((long*)&((Object4*)value2)->m0);
                        }
                        value3 = ((Object3*)((uint8_t*)cur - 0x10))->m18;
                        (&tmp2.m8)[0] = value3;
                        if (value3 != 0)
                        {
                            _InterlockedIncrement((long*)&((Object5*)value3)->m0);
                        }
                    }
                    else
                    {
                        obj = ((Object3*)((uint8_t*)cur - 0x10))->m8;
                        (&tmp.m8)[0] = obj;
                    }
                    FUN_141324da0(&tmp);
                    if (tmp.m0 == 1)
                    {
                        FUN_140cf8360(&tmp2);
                        value4 = tmp.m8;
                        if (value4 != 0)
                        {
                            refs = FUN_1426ed210(value4);
                            if (refs == 0)
                            {
                                FUN_1426ebfa0(value4);
                                if (DAT_1438cce00 != 2)
                                {
                                    FUN_141b0f450(DAT_1438cc980, &DAT_1438cce00);
                                }
                                FUN_141b0f2e0(DAT_1438cc980, value4, 0);
                            }
                        }
                    }
                    (&((Object3*)((uint8_t*)cur - 0x10))->m20)[0] = 0;
                    if (((Object3*)((uint8_t*)cur - 0x10))->m0 == 1)
                    {
                        FUN_140cf8360(cur);
                        value5 = ((Object3*)((uint8_t*)cur - 0x10))->m8;
                        if (value5 != 0)
                        {
                            refs = FUN_1426ed210(value5);
                            if (refs == 0)
                            {
                                FUN_1426ebfa0(value5);
                                if (DAT_1438cce00 != 2)
                                {
                                    FUN_141b0f450(DAT_1438cc980, &DAT_1438cce00);
                                }
                                FUN_141b0f2e0(DAT_1438cc980, value5, 0);
                            }
                        }
                    }
                }
                cur = (Object3*)((uint8_t*)cur + 0x30);
            } while (count != 0);
        }
        if (apArg3 != 0)
        {
            value6 = apArg1->m20;
            if (DAT_1438cce00 != 2)
            {
                value7 = apArg1->m20;
                FUN_141b0f450(DAT_1438cc980, &DAT_1438cce00);
                value6 = value7;
            }
            FUN_141b0f2e0(DAT_1438cc980, value6, 0);
            (&apArg1->m4)[0] = 0;
            (&apArg1->m20)[0] = 0;
        }
    }
    else
    {
        (&apArg1->m4)[0] = 0;
    }
    value = apArg1->m4;
    (&apArg1->m8)[0] = value;
    (&apArg1->mc)[0] = value;
}
}   // namespace f4m_141322000

