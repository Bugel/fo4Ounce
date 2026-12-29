// @f4 0x141338750
namespace f4m_141338750 {
struct Object;
struct Object2;

struct Object
{
    void* m0;
};

struct Object2
{
    void* m0;
    void* m8;
    void* m10;
    void* m18;
    void* m20;
    void* m28;
    int FUN_141338750(Object* apArg2);
};

struct StackObj30
{
    void* m0;
    void* m8;
    void* m10;
    void* m18;
    void* m20;
};

struct StackObj20
{
    void* m0;
    void* m8;
};

extern unsigned char DAT_142d90b58[];
void FUN_141b41ca0(void*);
void FUN_141b41e60(void*);
int FUN_141b42170(void*);
void* FUN_1426ec110(void*);
void FUN_14270a120(void*);
void FUN_14270a140(void*);
void FUN_14270a8f0(void*, void*, unsigned int);
bool FUN_142710cc0(void*, void*);

int Object2::FUN_141338750(Object* apArg2)
{
    __declspec(align(16)) unsigned char f4frame[88];   // frames.py
    StackObj20 &tmp = *(StackObj20 *)(f4frame + 0x0);
    StackObj30 &tmp2 = *(StackObj30 *)(f4frame + 0x10);
    if (apArg2->m0 != 0 && FUN_1426ec110(apArg2->m0) == this->m18)
    {
        if (FUN_141b42170(this->m20) == 0 || FUN_142710cc0(this->m20, apArg2->m0) != 0)
        {
            (&tmp2.m20)[0] = apArg2;
            (&tmp2.m8)[0] = this->m0;
            (&tmp2.m10)[0] = this->m8;
            (&tmp2.m18)[0] = this->m10;
            void* value2 = this->m28;
            FUN_14270a120(&tmp);
            tmp.m0 = DAT_142d90b58;
            tmp.m8 = &tmp2.m8;
            FUN_141b41ca0(&tmp2.m0);
            FUN_14270a8f0(value2, &tmp, 0);
            FUN_141b41e60(&tmp2.m0);
            FUN_14270a140(&tmp);
        }
    }
    return 1;
}
}   // namespace f4m_141338750

