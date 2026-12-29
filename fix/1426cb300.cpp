// @f4 0x1426cb300
namespace f4m_1426cb300 {
struct Object;
struct Object2;

struct Object
{
    uint8_t pad0[0x728];
    unsigned char m728;
    uint8_t pad729[0x7];
    unsigned char m730;
    uint8_t pad731[0x47];
    unsigned char m778;
};

struct Object2
{
    void* m0;
};

struct StackObj20
{
    void* m0;
    void* m8;
};

struct StackObj30
{
    const char* m0;
    void* m8;
    void* m10;
    void* m18;
};

void FUN_1426629d0(void*, void*);
void FUN_142694bc0(void*, const char*, const char*, const char*);
int FUN_1426a0030(void*, const char*, void*);
void FUN_1426a1070(void*, void*);
unsigned char FUN_1426cb070(void*, void*, void*, void*);
unsigned char FUN_1426de750(void*, const char*, void*, int);

void FUN_1426cb300(void* apArg1, Object* apArg2, Object2* apArg3, void* apArg4, unsigned char apArg5)
{
    __declspec(align(16)) unsigned char f4frame[80];   // frames.py
    StackObj30 &tmp = *(StackObj30 *)(f4frame + 0x10);
    StackObj20 &tmp2 = *(StackObj20 *)(f4frame + 0x0);
    tmp.m8 = apArg1;
    tmp.m0 = "ConvertConsumeResponse";
    tmp.m10 = apArg3;
    tmp.m18 = apArg4;
    if ((FUN_1426cb070(apArg1, apArg2, apArg3, apArg4)) != 0)
    {
        if (apArg5 == 0)
        {
            tmp2.m0 = 0;
            tmp2.m8 = 0;
            if ((FUN_1426a0030(apArg1, "consumptionDate", &tmp2)) == 0)
            {
                FUN_1426a1070(&tmp2, &apArg2->m730);
            }
            else
            {
                FUN_142694bc0(apArg4, "%s: \"%s\" not found in JSON", "ConvertConsumeResponse", "consumptionDate");
                apArg3->m0 = (void*)0x2000000000005;
                return;
            }
        }
        if ((FUN_1426de750(&tmp, "consumed", &apArg2->m728, 0)) != 0)
        {
            tmp2.m0 = 0;
            tmp2.m8 = 0;
            if ((FUN_1426a0030(apArg1, "consumptionSource", &tmp2)) == 0)
            {
                FUN_1426629d0(&tmp2, &apArg2->m778);
                apArg3->m0 = 0;
            }
            else
            {
                FUN_142694bc0(apArg4, "%s: \"%s\" not found in JSON", "ConvertConsumeResponse", "consumptionSource");
                apArg3->m0 = (void*)0x2000000000005;
            }
        }
    }
}
}   // namespace f4m_1426cb300

