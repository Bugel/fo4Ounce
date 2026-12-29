// @f4 0x1410af210
namespace f4m_1410af210 {
struct Object;
struct TESObjectREFR;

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
    virtual void vf140();
    virtual void vf141();
    virtual void vf142();
    virtual void vf143();
    virtual void vf144();
    virtual void vf145();
    virtual void vf146();
    virtual void vf147();
    virtual void vf148();
    virtual void vf149();
    virtual void vf150();
    virtual void vf151();
    virtual void vf152();
    virtual void vf153();
    virtual void vf154();
    virtual void vf155();
    virtual void vf156();
    virtual void vf157();
    virtual void vf158();
    virtual void vf159();
    virtual void vf160();
    virtual void vf161();
    virtual void vf162();
    virtual void vf163();
    virtual void vf164();
    virtual void vf165();
    virtual void vf166();
    virtual void vf167();
    virtual void vf168();
    virtual void vf169();
    virtual void vf170();
    virtual void vf171();
    virtual void vf172(void*);
};

struct TESObjectREFR
{
    float m0;
    float m4;
    float m8;
};

struct StackObj60
{
    float m0;
    float m4;
    float m8;
};

struct StackObj40
{
    float m0;
    float m4;
    float m8;
};

struct StackObj50
{
    float m0;
    float m4;
    float m8;
};

extern "C" void FUN_1410aed90(void*, void*, int, float);
extern "C" void FUN_1410af320(void*, void*, void*, void*, float, float, unsigned char);

void* FUN_1410af210(void* aStartLocation, TESObjectREFR* apTarget, Object* afProjectileSpeed, float afProjectileGravity, float aeLOSLocation, int abHighArc, unsigned char apArg7)
{
    __declspec(align(16)) unsigned char f4frame[76];   // frames.py
    StackObj50 &targetLoc = *(StackObj50 *)(f4frame + 0x10);
    StackObj40 &targetVelocity = *(StackObj40 *)(f4frame + 0x0);
    StackObj60 &tmp3 = *(StackObj60 *)(f4frame + 0x20);
    FUN_1410aed90(&targetLoc, afProjectileSpeed, abHighArc, afProjectileGravity);
    afProjectileSpeed->vf172(&targetVelocity);
    (&tmp3.m0)[0] = targetVelocity.m0;
    (&tmp3.m4)[0] = targetVelocity.m4;
    (&tmp3.m8)[0] = targetVelocity.m8;
    (&targetVelocity.m0)[0] = targetLoc.m0;
    (&targetVelocity.m4)[0] = targetLoc.m4;
    (&targetVelocity.m8)[0] = targetLoc.m8;
    (&targetLoc.m0)[0] = apTarget->m0;
    (&targetLoc.m4)[0] = apTarget->m4;
    (&targetLoc.m8)[0] = apTarget->m8;
    FUN_1410af320(aStartLocation, &targetLoc, &targetVelocity, &tmp3, afProjectileGravity, aeLOSLocation, apArg7);
    return aStartLocation;
}
}   // namespace f4m_1410af210

