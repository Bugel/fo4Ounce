// @f4 0x14138ad50
namespace f4m_14138ad50 {
struct Object;
struct Object2;
struct Object3;

struct Object
{
    virtual void vf0();
    virtual void vf1();
    virtual void vf2();
    virtual void vf3();
    virtual void vf4();
    virtual void vf5();
    virtual void vf6();
    virtual void vf7();
    virtual void vf8();
    virtual void vf9();
    virtual void vf10();
    virtual void vf11();
    virtual void vf12();
    virtual void* vf13(unsigned int);
    uint8_t pad8[0xf8];
    void* m100;
    uint8_t pad108[0x1f8];
    void* m300;
};

struct Object2
{
    uint8_t pad0[0xd0];
    unsigned char md0;
};

struct Object3
{
    virtual void vf0();
    virtual void vf1();
    virtual void vf2();
    virtual void vf3();
    virtual void vf4();
    virtual void vf5();
    virtual void vf6();
    virtual void vf7();
    virtual void vf8();
    virtual void vf9();
    virtual void vf10();
    virtual void vf11();
    virtual void vf12();
    virtual void vf13();
    virtual void vf14();
    virtual void vf15();
    virtual void vf16();
    virtual void vf17();
    virtual void vf18();
    virtual void vf19();
    virtual void vf20();
    virtual void vf21();
    virtual void vf22();
    virtual void vf23();
    virtual void vf24();
    virtual void vf25();
    virtual void vf26();
    virtual void vf27();
    virtual void vf28();
    virtual void vf29();
    virtual void vf30();
    virtual void vf31();
    virtual void vf32();
    virtual void vf33();
    virtual void vf34();
    virtual void vf35();
    virtual void vf36();
    virtual void vf37();
    virtual void vf38();
    virtual void vf39();
    virtual void vf40();
    virtual void vf41();
    virtual void vf42();
    virtual void vf43();
    virtual void vf44();
    virtual void vf45();
    virtual void vf46();
    virtual void vf47();
    virtual void vf48();
    virtual void vf49();
    virtual void vf50();
    virtual void vf51();
    virtual void vf52();
    virtual void vf53();
    virtual void vf54();
    virtual void vf55();
    virtual void vf56();
    virtual void vf57();
    virtual void vf58();
    virtual void vf59();
    virtual void* vf60(void*, int, int);
};

struct StackObj30
{
    void* m0;
    const char* m8;
};

struct StackObj78
{
};

extern float DAT_142c48d60;
extern float DAT_142c9bdc0;
extern unsigned char DAT_142d8dce0[];
extern unsigned char DAT_142d948d0[];
extern unsigned char DAT_142d94910[];
void FUN_14008a960(void*, void*);
void FUN_1403f4c10(void*, unsigned char);
void* FUN_140411410(void*, void*);
void FUN_140dafad0(Object*, void*, float, float, float);
void FUN_140e452b0(void*, void*, Object2*, Object2*);
void FUN_140e46320(void*, void*);
void FUN_141359110(void*, const char*, void*, int, int);
void FUN_141b41ca0(void*);
void FUN_141b41e60(void*);
void FUN_14270a120(void*);
void FUN_14270a140(void*);

void FUN_14138ad50(Object3* apArg1, int apArg2, Object* apArg3, Object2* apArg4, unsigned char apArg5)
{
    __declspec(align(16)) unsigned char f4frame[104];   // frames.py
    StackObj78 &tmp = *(StackObj78 *)(f4frame + 0x48);
    StackObj30 &tmp2 = *(StackObj30 *)(f4frame + 0x0);
    unsigned char tmp3[16];
    if (apArg4 != 0)
    {
        if (apArg3->m300 != 0)
        {
            if (apArg5 != 0)
            {
                FUN_140dafad0(apArg3, &apArg4->md0, DAT_142c9bdc0, DAT_142c48d60, DAT_142c48d60);
                void* value2 = apArg3->m300;
                void* result2 = FUN_140411410(apArg4, &tmp);
                FUN_140e46320(value2, result2);
                FUN_1403f4c10(apArg4, 1);
                apArg3->vf13(0x80000000);
                return;
            }
            FUN_140e452b0(apArg3->m300, apArg3, apArg4, apArg4);
            void* value8 = apArg3->m100;
            void* result7 = FUN_140411410(apArg4, &tmp);
            FUN_14008a960(value8, result7);
            apArg3->vf13(0x80000000);
            return;
        }
        FUN_141359110(apArg3, (const char*)DAT_142d948d0, apArg1, apArg2, 2);
        return;
    }
    FUN_14270a120(&tmp2);
    tmp2.m0 = DAT_142d8dce0;
    tmp2.m8 = (const char*)DAT_142d94910;
    FUN_141b41ca0(tmp3);
    apArg1->vf60(&tmp2, apArg2, 2);
    FUN_141b41e60(tmp3);
    FUN_14270a140(&tmp2);
}
}   // namespace f4m_14138ad50

