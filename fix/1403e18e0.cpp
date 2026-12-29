// @f4 0x1403e18e0
namespace f4m_1403e18e0 {
struct Object;
struct Object2;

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
    virtual void vf60();
    virtual void vf61();
    virtual void vf62();
    virtual void vf63();
    virtual void vf64();
    virtual void vf65();
    virtual void vf66();
    virtual void vf67();
    virtual void vf68();
    virtual void vf69();
    virtual void vf70();
    virtual void vf71();
    virtual void vf72();
    virtual void vf73();
    virtual void vf74();
    virtual void vf75();
    virtual void vf76();
    virtual void vf77();
    virtual void vf78();
    virtual void vf79();
    virtual void vf80();
    virtual void vf81();
    virtual void vf82();
    virtual void vf83();
    virtual void vf84();
    virtual void vf85();
    virtual void vf86();
    virtual void vf87();
    virtual void vf88();
    virtual void vf89();
    virtual void vf90();
    virtual void vf91();
    virtual void vf92();
    virtual void vf93();
    virtual void vf94();
    virtual void vf95();
    virtual void vf96();
    virtual void vf97();
    virtual void vf98();
    virtual void vf99();
    virtual void vf100();
    virtual void vf101();
    virtual void vf102();
    virtual void vf103();
    virtual void vf104();
    virtual void vf105();
    virtual void vf106();
    virtual void vf107();
    virtual void vf108();
    virtual void vf109();
    virtual void vf110();
    virtual void vf111();
    virtual void vf112();
    virtual void vf113();
    virtual void vf114();
    virtual void vf115();
    virtual void vf116();
    virtual void vf117();
    virtual void vf118();
    virtual void vf119();
    virtual void vf120();
    virtual void vf121();
    virtual void vf122();
    virtual void vf123();
    virtual void vf124();
    virtual void vf125();
    virtual void vf126();
    virtual void vf127();
    virtual void vf128();
    virtual void vf129();
    virtual void vf130();
    virtual void vf131();
    virtual void vf132();
    virtual void vf133();
    virtual void vf134();
    virtual void vf135();
    virtual void vf136();
    virtual void vf137();
    virtual void vf138();
    virtual void vf139();
    virtual void* vf140();
    uint8_t pad8[0xe8];
    void* mf0; // +0xf0
};

struct Object2
{
    uint8_t pad0[0x60];
    void* m60; // +0x60
};

struct StackObj30
{
    void* m0; // +0x0
    void* m8; // +0x8
};

struct StackObj20
{
    void* m0; // +0x0
    int m8; // +0x8
};

extern __declspec(thread) unsigned char DAT_146a8d539;
Object2* FUN_1403b49a0(void*);
void* FUN_1403e6cf0(void*, void*);
void* FUN_141d6d890(void*);
void* FUN_141d6d8b0(void*);
void* FUN_141d6d8f0(void*);

void FUN_1403e18e0(void* apThis, Object* arRef)
{
    __declspec(align(16)) unsigned char f4frame[64];   // frames.py
    StackObj20 &tmp = *(StackObj20 *)(f4frame + 0x0);
    StackObj30 &tmp2 = *(StackObj30 *)(f4frame + 0x10);
    void* value10;
    Object2* result;
    Object2* result2;
    void* result3;
    void* result4;
    void* result5;
    void* result6;
    void* result7;
    value10 = apThis;
    if (arRef->mf0 != 0)
    {
        result = (Object2*)FUN_1403b49a0(apThis);
        void* value4;
        if (result != 0)
        {
            result2 = (Object2*)FUN_1403b49a0(apThis);
            value4 = result2->m60;
        }
        else
        {
            value4 = 0;
        }
        tmp.m0 = value4;
        tmp.m8 = 1;
        if (DAT_146a8d539 == 0)
        {
            if (value4 == 0)
            {
                goto L_83;
            }
            result3 = FUN_141d6d890(value4);
        }
        else
        {
            tmp.m0 = 0;
            tmp.m8 = 2;
        }
        L_83: ;
        tmp2.m8 = value4;
        tmp2.m0 = &tmp;
        result4 = arRef->vf140();
        result5 = FUN_1403e6cf0(result4, &tmp2);
        if (tmp.m0 != 0)
        {
            if (tmp.m8 == 0)
            {
                result6 = FUN_141d6d8f0(tmp.m0);
                return;
            }
            result7 = FUN_141d6d8b0(tmp.m0);
        }
        value10 = value4;
    }
}
}   // namespace f4m_1403e18e0

