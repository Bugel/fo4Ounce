// @f4 0x14169e5f0
namespace f4m_14169e5f0 {
struct StackObj30
{
    void* m0;
    int m8;
    int mc;
};

struct StackObj20
{
    void* m0;
    int m8;
    unsigned int mc;
};

struct Object;
struct Object2;

struct Object
{
    uint8_t pad0[0x18];
    int m18;
    uint8_t pad1c[0xc];
    int m28;
};

struct Object2
{
    virtual void vf0();
    virtual void vf1();
    virtual void vf2();
    virtual void vf3();
    virtual void vf4(void*, int);
};

extern unsigned char DAT_14382a4d0[];
void FUN_14169e4a0(void*, void*);
void FUN_1418922a0(void*, void*, void*);

void FUN_14169e5f0(void* apArg1, Object* apArg2)
{
    __int64 tmp;
    __declspec(align(16)) unsigned char f4frame[64];   // frames.py
    StackObj20 &verts = *(StackObj20 *)(f4frame + 0x0);
    StackObj30 &stridedVertices = *(StackObj30 *)(f4frame + 0x10);
    verts.mc = 0x80000000;
    verts.m0 = 0;
    verts.m8 = 0;
    FUN_1418922a0(&tmp, apArg1, &verts);
    int count = verts.m8;
    if (count > 0)
    {
        stridedVertices.m0 = verts.m0;
        stridedVertices.m8 = count;
        stridedVertices.mc = 0x10;
        FUN_14169e4a0(&stridedVertices, apArg2);
    }
    else
    {
        apArg2->m28 = 0;
        apArg2->m18 = 0;
    }
    unsigned int capacity = verts.mc;
    verts.m8 = 0;
    if ((int)capacity >= 0)
    {
        ((Object2*)DAT_14382a4d0)->vf4(verts.m0, (capacity & 0x3fffffff) * 0x10);
    }
}
}   // namespace f4m_14169e5f0

