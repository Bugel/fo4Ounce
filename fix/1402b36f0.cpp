// @f4 0x1402b36f0
namespace f4m_1402b36f0 {
struct Object;
struct Object2;
struct Object3;
struct Object4;
struct Object5;
struct Object6;
struct Object7;

struct Object
{
    Object3* m0;
};

struct Object2
{
    Object4* m0;
    int FUN_1402b36f0(Object* apArg2);
};

struct Object3
{
    uint8_t pad0[0x10];
    unsigned char m10;
};

struct Object4
{
    uint8_t pad0[0x8];
    int32_t m8;
    int mc;
    void* m10;
    Object5* m18;
};

struct Object5
{
    uint8_t pad0[0x30];
    void* __restrict m30;
};

struct Object6
{
    uint8_t pad0[0x30];
    void* m30;
    uint8_t pad38[0x30];
    int m68;
};

struct Object7
{
    uint8_t pad0[0x30];
    void* m30;
    void* m38;
    uint8_t pad40[0x28];
    int m68;
};

struct StackObj90
{
    int m0;
};

struct StackObj50
{
    void* m0;
    int m8;
};

struct StackObj40
{
    uint8_t pad0[0x8];
    void* m8;
};

void FUN_1402b9c50(void*, void*, void*, void*, void*, void*, void*, unsigned char);
void* FUN_141b138a0(void*, int);
void FUN_141b41d40(void*, void*);
void FUN_141b41d70(void*, void*);
void FUN_141b41e60(void*);

int Object2::FUN_1402b36f0(Object* apArg2)
{
    Object3* value = apArg2->m0;
    if (0 != value)
    {
        int tmp = 0;
        char tmp3;
        __declspec(align(16)) unsigned char f4frame[116];   // frames.py
        StackObj40 &tmp2 = *(StackObj40 *)(f4frame + 0x0);
        StackObj90 &tmp4 = *(StackObj90 *)(f4frame + 0x50);
        StackObj50 &tmp5 = *(StackObj50 *)(f4frame + 0x10);
        Object4* value2 = this->m0;
        unsigned char* value3 = 0x10 + (unsigned char*)value;
        if (value2->m10 == 0)
        {
            Object6* value6;
            if (value2->m18 != nullptr)
            {
                void* value4;
                value4 = value2->m18;
                (&value2->m18)[0] = (Object5*)value2->m18->m30;
                value6 = (Object6*)value4;
            }
            else
            {
                void* __restrict result = FUN_141b138a0(value2, 0x80);
                (&value2->mc)[0] += 6;
                value6 = (Object6*)result;
            }
            (&value6->m68)[0] = 0;
            (&value2->m10)[0] = value6;
            (&value6->m30)[0] = 0;
        }
        FUN_141b41d40(&tmp2, 0);
        void* value8;
        value8 = value2->m10;
        tmp5.m0 = &tmp3;
        (&tmp2.m8)[0] = 0;
        tmp4.m0 = 0;
        tmp5.m8 = 1;
        FUN_1402b9c50(value2, value8, &tmp4, &tmp2, value3, &tmp, &tmp5, 0x1);
        if (0 != (&tmp4.m0)[0])
        {
            Object7* value14;
            if (value2->m18 != 0)
            {
                void* value10 = value2->m18;
                (&value2->m18)[0] = (Object5*)value2->m18->m30;
                value14 = (Object7*)value10;
            }
            else
            {
                void* result4 = FUN_141b138a0(value2, 0x80);
                (&value2->mc)[0] += 6;
                value14 = (Object7*)result4;
            }
            (&value14->m68)[0] = 1;
            (&value14->m30)[0] = value8;
            FUN_141b41d70(value14, &tmp2);
            (&value14->m38)[0] = tmp2.m8;
            (&value2->m10)[0] = value14;
        }
        auto t1 = tmp5.m8;
        (&value2->m8)[0] += ((t1));
        FUN_141b41e60(&tmp2);
    }
    return 1u;
}
}   // namespace f4m_1402b36f0

