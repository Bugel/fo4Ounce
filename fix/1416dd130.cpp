// @f4 0x1416dd130
namespace f4m_1416dd130 {
struct Object;
struct Object2;

struct Object
{
    void* m0;
};

struct Object2
{
    virtual void vf0();
    virtual void vf1();
    virtual void vf2();
    virtual void vf3();
    virtual void* vf4(void*, int);
};

struct StackObj20
{
    void* m0;
    int m8;
    int mc;
};

struct StackObj30
{
    void* m0;
    int m8;
    int mc;
    char m10[0x80];
};

extern "C" unsigned char DAT_14382a4c8[];
extern "C" void FUN_14175b850(void*);
extern "C" void FUN_1416dd5d0(void*);
extern "C" Object* FUN_141896670(void*, void*);
extern "C" __declspec(dllimport) int __stdcall DeleteFileW(void*);

int FUN_1416dd130()
{
    __declspec(align(16)) unsigned char f4frame[192];   // frames.py
    StackObj30 &sb = *(StackObj30 *)(f4frame + 0x10);
    StackObj20 &wide = *(StackObj20 *)(f4frame + 0x0);
    FUN_14175b850(&sb);
    FUN_1416dd5d0(&sb);
    Object* result3 = FUN_141896670(&wide, sb.m0);
    int result4 = DeleteFileW(result3->m0);
    wide.m8 = 0;
    int result5 = result4 == 0;
    if (wide.mc >= 0)
    {
        ((Object2*)DAT_14382a4c8)->vf4(wide.m0, (wide.mc & 0x3fffffff) + (wide.mc & 0x3fffffff));
    }
    wide.m0 = 0;
    wide.mc = (int32_t)0x80000000;
    sb.m8 = 0;
    if (sb.mc >= 0)
    {
        ((Object2*)DAT_14382a4c8)->vf4(sb.m0, sb.mc & 0x3fffffff);
    }
    return result5;
}
}   // namespace f4m_1416dd130

