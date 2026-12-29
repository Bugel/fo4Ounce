// @f4 0x1405eaaa0
namespace f4m_1405eaaa0 {
struct Object;
struct Object2;
struct Object3;

struct Object
{
    uint8_t pad0[0x80];
    void* m80; // +0x80
    uint8_t pad88[0x8];
    int32_t m90; // +0x90
    uint8_t pad94[0x3c];
    unsigned char md0; // +0xd0
};

struct Object2
{
    void* m0; // +0x0
    void* m8; // +0x8
    uint8_t pad10[0x8];
    unsigned char m18; // +0x18
    unsigned char m19; // +0x19
    unsigned char m1a; // +0x1a
    unsigned char m1b; // +0x1b
};

struct Object3
{
    void* __restrict m0; // +0x0
};

struct StackObj48
{
    void* m0; // +0x0
    void* m8; // +0x8
    void* m10; // +0x10
};

struct StackObj30
{
    void* m0; // +0x0
    void* m8; // +0x8
    int m10; // +0x10
};

void FUN_140389230(void*, Object3*);
unsigned char FUN_1405dbcf0(Object3*, int, int, int32_t, unsigned char);
void FUN_1405e7fa0(void*, void*);

int FUN_1405eaaa0(Object* aVisitor, Object2* apArg1)
{
    int tmp;
    __declspec(align(16)) unsigned char f4frame[80];   // frames.py
    StackObj30 &tmp2 = *(StackObj30 *)(f4frame + 0x0);
    StackObj48 &tmp3 = *(StackObj48 *)(f4frame + 0x18);
    tmp = 1;
    int value;
    value = aVisitor->m90;
    if (value != 0)
    {
        unsigned __int64 cur = (unsigned int)value;
        __int64 cur2 = 0;
        Object3* sub;
        do
        {
            auto t2 = (uint8_t*)aVisitor->m80;
            sub = (Object3*)(t2 + cur2);
            if ((void*)sub->m0 == (void*)apArg1->m8)
            {
                if ((FUN_1405dbcf0(sub, apArg1->m18, apArg1->m19, apArg1->m1a, apArg1->m1b)) != 0)
                {
                    auto t1 = apArg1->m0;
                    FUN_140389230(t1, sub);
                }
            }
            tmp = 1;
            cur2 = 0x18 + cur2;
            cur = cur - 1;
        } while ((cur) != 0);
    }
    tmp2.m0 = 0;
    tmp3.m0 = &tmp2;
    tmp2.m8 = 0;
    tmp2.m10 = 0x7fff7fff;
    tmp3.m10 = apArg1;
    tmp3.m8 = &tmp;
    FUN_1405e7fa0(&aVisitor->md0, &tmp3);
    return tmp;
}
}   // namespace f4m_1405eaaa0

