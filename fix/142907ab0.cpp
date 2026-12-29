// @f4 0x142907ab0
namespace f4m_142907ab0 {
struct Object;

struct Object
{
    float m0;
    float m4;
    float m8;
    float m10;
    float mc;
    float m14;
    uint8_t pad18[0x20];
    int m38;
};

struct StackObj50
{
    int m0;
    int m4;
    int m8;
};

struct StackObj20
{
    float m0;
    float m4;
    float m8;
    float m10;
    float mc;
    float m14;
    int m18;
    int m1c;
    int m20;
    int m24;
    int m28;
    int m2c;
};

void FUN_1428a55a0(void*, void*, void*, void*);

struct StackPair1_142907ab0
{
    __declspec(align(16)) unsigned char f4frame[92];   // frames.py
    StackObj20 &tmp = *(StackObj20 *)(f4frame + 0x0);
    StackObj50 &tmp2 = *(StackObj50 *)(f4frame + 0x30);
};

void FUN_142907ab0(Object* __restrict apArg1, void* apArg2, void* apArg3, int apArg4)
{
    StackPair1_142907ab0 pair1;
    void* __restrict value = (uint8_t*)apArg1 + ((unsigned __int64)(unsigned int)apArg1->m38);
    float value2 = apArg1->m4;
    pair1.tmp.m0 = apArg1->m0;
    float value3 = apArg1->m8;
    pair1.tmp.m4 = value2;
    float value4 = apArg1->m10;
    int value5 = ((int*)value)[(__int64)apArg4 * 9];
    pair1.tmp.m18 = value5;
    pair1.tmp.m8 = value3;
    pair1.tmp.m1c = ((int*)value)[(__int64)apArg4 * 9 + 1];
    int value7 = ((unsigned int*)value)[(__int64)apArg4 * 9 + 2];
    float value6 = apArg1->mc;
    pair1.tmp.m10 = value4;
    pair1.tmp.m20 = value7;
    pair1.tmp.m14 = apArg1->m14;
    pair1.tmp.mc = value6;
    pair1.tmp.m24 = (((int*)value)[(__int64)apArg4 * 9 + 3]);
    pair1.tmp.m28 = ((int*)value)[(__int64)apArg4 * 9 + 4];
    pair1.tmp.m2c = ((int*)value)[(__int64)apArg4 * 9 + 5];
    pair1.tmp2.m0 = ((int*)value)[(__int64)apArg4 * 9 + 6];
    pair1.tmp2.m4 = ((int*)value)[(__int64)apArg4 * 9 + 7];
    pair1.tmp2.m8 = ((int*)value)[(__int64)apArg4 * 9 + 8];
    FUN_1428a55a0(&pair1.tmp2, &pair1.tmp, apArg2, apArg3);
}
}   // namespace f4m_142907ab0

