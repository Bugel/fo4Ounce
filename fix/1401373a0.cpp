// @f4 0x1401373a0
namespace f4m_1401373a0 {
struct TESModel;
struct Object2;
struct Object3;
struct Object4;
struct Object5;
struct Object6;
struct Object7;

struct TESModel
{
    uint8_t pad0[0xf];
    unsigned char mf;
};

struct Object2
{
    Object3* m0;
};

struct Object3
{
    uint8_t pad0[0x80];
    unsigned char m80;
};

struct Object4
{
    Object5* m0;
};

struct Object5
{
    uint8_t pad0[0x80];
    unsigned char m80;
};

struct Object6
{
    virtual void* vf0(int);
    uint8_t pad8[0x28];
    int m30;
};

struct Object7
{
    virtual void* vf0(int);
    uint8_t pad8[0x28];
    int m30;
};

struct StackObj20
{
    void* m0;
    Object6* m8;
    void* m10;
    int m18;
};

struct StackObj40
{
    void* m0;
    Object7* m8;
    void* m10;
    int m18;
};

extern unsigned char DAT_142c54e70[];
extern unsigned char DAT_142c57c00[];
Object2* FUN_1400eb450(void*, TESModel*, int);
Object4* FUN_140137c20(void*);
void FUN_140160b60(void*, void*);
void FUN_140160c40(void*, void*, int);
void FUN_141ca7d50(void*);

void FUN_1401373a0(void* apThis, TESModel* apTESModel, unsigned int aTextureLoadLevel)
{
    __declspec(align(16)) unsigned char f4frame[92];   // frames.py
    StackObj40 &queuedtex = *(StackObj40 *)(f4frame + 0x20);
    StackObj20 &queuedmat = *(StackObj20 *)(f4frame + 0x0);
    if (apThis == 0)
        return;
    if (apTESModel == 0)
        goto L_115;
    unsigned int level = aTextureLoadLevel;
    TESModel* model = apTESModel;
    void* db = apThis;
    unsigned char flags = apTESModel->mf;
    (&queuedtex.m8)[0] = 0;
    (&queuedtex.m10)[0] = model;
    (&queuedtex.m0)[0] = DAT_142c54e70;
    (&queuedtex.m18)[0] = flags;
    Object2* result = FUN_1400eb450(&queuedtex, model, level);
    (&result->m0->m80)[0] = 0;
    FUN_140160c40(db, &queuedtex, level);
    unsigned char flags2 = model->mf;
    (&queuedmat.m0)[0] = DAT_142c57c00;
    (&queuedmat.m18)[0] = flags2;
    (&queuedmat.m8)[0] = 0;
    (&queuedmat.m10)[0] = model;
    Object4* result3 = FUN_140137c20(&queuedmat);
    (&result3->m0->m80)[0] = 0;
    FUN_140160b60(db, &queuedmat);
    Object6* ptr = queuedmat.m8;
    (&queuedmat.m0)[0] = DAT_142c57c00;
    if (ptr != 0)
    {
        FUN_141ca7d50(ptr);
        ptr = queuedmat.m8;
        if (ptr != 0)
        {
            long count0 = _InterlockedDecrement((long*)&ptr->m30);
            if (count0 == 0)
            {
                Object6* obj = ptr;
                obj->vf0(1);
            }
        }
    }
    Object7* ptr2 = queuedtex.m8;
    (&queuedtex.m0)[0] = DAT_142c54e70;
    if (ptr2 != 0)
    {
        FUN_141ca7d50(ptr2);
        ptr2 = queuedtex.m8;
        if (ptr2 != 0)
        {
            if (_InterlockedDecrement((long*)&ptr2->m30) == 0)
            {
                Object7* obj2 = ptr2;
                obj2->vf0(1);
            }
        }
    }
L_115: ;
}
}   // namespace f4m_1401373a0

