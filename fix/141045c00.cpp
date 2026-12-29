// @f4 0x141045c00
namespace f4m_141045c00 {
struct Object;
struct Object2;
struct Object3;
struct Object4;
struct Object5;

struct Object
{
    Object2* m0;
    void* m8;
};

struct Object5
{
    uint8_t pad0[0x20];
    void* m20;
};

struct Object2
{
    uint8_t pad0[0x8];
    Object5 m8;
};

struct Object3
{
    virtual void* vf0(int);
};

struct Object4
{
    virtual void* vf0(int);
    int m8;
};

struct StackObj40
{
    uint8_t pad0[0x8];
    Object4* m8;
};

struct StackObj30
{
    uint8_t pad0[0x8];
    Object3* m8;
};

void* FUN_1402f7b50(void*, void*, int);
void* FUN_141041760(void*, void*);
unsigned char FUN_141047090(void*, void*, int, void*, void*);
void* FUN_141b10740(void*, void*, int, int);

int FUN_141045c00(Object* apArg1, void* apArg2)
{
    __declspec(align(16)) unsigned char f4frame[64];   // frames.py
    StackObj30 &tmp = *(StackObj30 *)(f4frame + 0x0);
    int tmp2;
    char tmp3;
    StackObj40 &tmp4 = *(StackObj40 *)(f4frame + 0x10);
    FUN_1402f7b50(&tmp, apArg2, 0);
    Object2* value2 = apArg1->m0;
    Object5* sub = &value2->m8;
    FUN_141b10740(&tmp2, &tmp, 0 + 0x10, 0);
    unsigned char result3 = FUN_141047090(sub, (&sub->m20)[0], tmp2, &tmp, &tmp3);
    Object4* value4 = (Object4*)(tmp.m8);
    bool removed = (result3 == 0);
    if (value4 != 0)
    {
        if (_InterlockedDecrement((long*)&value4->m8) == 0)
        {
            value4->vf0(1);
        }
    }
    if (removed)
    {
        FUN_1402f7b50(&tmp4, apArg2, 0);
        FUN_141041760(apArg1->m8, &tmp4);
        Object4* value5 = tmp4.m8;
        if (value5 != 0)
        {
            if (_InterlockedDecrement((long*)&value5->m8) == 0)
            {
                value5->vf0(1);
            }
        }
    }
    return 1;
}
}   // namespace f4m_141045c00
