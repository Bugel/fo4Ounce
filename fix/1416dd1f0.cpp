// @f4 0x1416dd1f0
namespace f4m_1416dd1f0 {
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
    virtual void vf4(void*, int);
};

extern unsigned char DAT_14382a4c8[];
extern "C" __declspec(dllimport) int __stdcall CreateDirectoryW(void*, int);
void FUN_1416dd5d0(void*);
void FUN_14175b850(void*);
Object* FUN_141896670(void*, void*);

int FUN_1416dd1f0()
{
    __declspec(align(16)) unsigned char f4frame[192];   // frames.py
    StackObj30 &tmp = *(StackObj30 *)(f4frame + 0x10);
    StackObj20 &tmp2 = *(StackObj20 *)(f4frame + 0x0);
    FUN_14175b850(&tmp);
    FUN_1416dd5d0(&tmp);
    Object* result3 = FUN_141896670(&tmp2, tmp.m0);
    int result4 = CreateDirectoryW(result3->m0, 0) == 0;
    tmp2.m8 = 0;
    if (tmp2.mc >= 0)
    {
        ((Object2*)DAT_14382a4c8)->vf4(tmp2.m0, (tmp2.mc & 0x3fffffff) + (tmp2.mc & 0x3fffffff));
    }
    tmp2.m0 = 0;
    tmp2.mc = 0x80000000;
    tmp.m8 = 0;
    if (tmp.mc >= 0)
    {
        ((Object2*)DAT_14382a4c8)->vf4(tmp.m0, tmp.mc & 0x3fffffff);
    }
    return result4;
}
}   // namespace f4m_1416dd1f0

