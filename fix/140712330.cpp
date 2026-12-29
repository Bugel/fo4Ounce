// @f4 0x140712330
namespace f4m_140712330 {
struct Object;
struct Object2;
struct Object3;
struct Object4;
struct Object5;
struct Object6;
struct Object7;
struct Object8;
struct Object9;
struct Object10;
struct Object11;
struct Object12;
struct Object13;

struct Object
{
    Object3* m0;
    Object5* m8;
    void* m10;
    Object11* m18;
    Object8* m20;
    Object9* m28;
    Object10* m30;
    Object13* m38;
};

struct Object2
{
    uint8_t pad0[0x18];
    int m18;
};

struct Object3
{
    int m0;
};

struct Object4
{
    void* m0;
};

struct Object5
{
    void* m0;
};

struct Object6
{
    virtual void* vf0(int);
    int m8;
};

struct Object7
{
    virtual void* vf0(int);
    int m8;
};

struct Object8
{
    uint8_t pad0[0x28];
    void* m28;
};

struct Object9
{
    unsigned char m0;
};

struct Object10
{
    int m0;
};

struct Object11
{
    Object12* m0;
};

struct Object12
{
    uint8_t pad0[0x2cf];
    unsigned char m2cf;
};

struct Object13
{
    unsigned char m0;
};

struct StackObj30
{
    uint8_t pad0[0x8];
    Object7* m8;
};

struct StackObj20
{
    uint8_t pad0[0x8];
    Object6* m8;
};

void FUN_1402f7c20(void*, void*);
unsigned char FUN_14071e0c0(void*, int);
void* FUN_140db4ea0(void*, int);
void* FUN_140dfdf90(void*, int);
Object4* FUN_140dff9a0(void*, void*, int);
void* FUN_140dffd00(void*, void*, int);

bool FUN_140712330(Object* apArg1, Object2* apArg2)
{
    __declspec(align(16)) unsigned char f4frame[64];   // frames.py
    StackObj20 &tmp = *(StackObj20 *)(f4frame + 0x0);
    StackObj30 &tmp2 = *(StackObj30 *)(f4frame + 0x10);
    apArg1->m0->m0 = apArg2->m18;
    Object4* result = (Object4*)(FUN_140dff9a0(apArg1->m10, &tmp, apArg1->m0->m0));
    apArg1->m8->m0 = result->m0;
    Object6* value = tmp.m8;
    if (value != 0)
    {
        if (_InterlockedDecrement((long*)&value->m8) == 0)
        {
            value->vf0(1);
        }
    }
    void* result3 = FUN_140dffd00(apArg1->m10, &tmp2, apArg1->m0->m0);
    FUN_1402f7c20((&apArg1->m18)[0], result3);
    Object6* value4 = (Object6 *)(tmp2.m8);
    if (0 != value4)
    {
        if (_InterlockedDecrement((long*)&value4->m8) == 0)
        {
            value4->vf0(1);
        }
    }
    if (apArg1->m20->m28 != 0)
    {
        apArg1->m28->m0 = ((void*)apArg1->m8->m0 == (void*)apArg1->m20->m28);
    }
    else
    {
        unsigned char result6 = FUN_14071e0c0(apArg1->m8->m0, apArg1->m30->m0);
        apArg1->m28->m0 = result6;
    }
    unsigned char flags = apArg1->m18->m0->m2cf;
    if (!((unsigned char)(flags - 7) & 0xFD))
    {
        void* result7 = FUN_140db4ea0(apArg1->m10, apArg1->m0->m0);
        if (result7 == 0)
        {
            FUN_140dfdf90(apArg1->m10, apArg1->m0->m0);
            void* result9 = FUN_140db4ea0(apArg1->m10, apArg1->m0->m0);
            if (result9 == 0)
            {
                apArg1->m28->m0 = 0;
                apArg1->m38->m0 = 1;
            }
        }
    }
    return apArg1->m28->m0 == 0;
}
}   // namespace f4m_140712330

