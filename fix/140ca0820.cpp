// @f4 0x140ca0820
namespace f4m_140ca0820 {
struct DialogueItem;
struct Object3;

struct DialogueItem
{
    void* data;
    uint32_t capacity;
    uint8_t padc[0x4];
    uint32_t size;
    uint8_t pad14[0x4];
    void* pInfo;
    void* pTopic;
    void* pQuest;
    void* pSpeaker;
    unsigned int CurrentResponse;
    unsigned char bEndResponse;
    unsigned char bCanSkip;
    unsigned char bSubtitle;
};

struct Object3
{
    uint8_t pad0[0x8];
    void* m8;
};

struct StackObj30
{
    void* m0;
    void* m8;
};

struct StackObj70
{
    void* m0;
};

extern "C" int DAT_1438cce00;
extern "C" unsigned char DAT_1438cc980[];
extern "C" unsigned char DAT_142c4a948[];
extern "C" uint8_t DAT_142c496c8;
void FUN_141b0f450(void*, void*);
void FUN_141b10d00(void*);
void FUN_141b10fd0(void*);
void* FUN_141b0efd0(void*, int, int, int);
int FUN_141b10d80(void*, void*, int, int);
void* FUN_14061f100(void*);
void* FUN_140623100(void*, void*);
void* FUN_140ca1bf0(void*, void*, void*, void*, void*, void*);

void* FUN_140ca0820(DialogueItem* apThis, void* apQuest, void* apTopic, void* apInfo, void* apSpeaker)
{
    __declspec(align(16)) unsigned char f4frame[104];   // frames.py
    StackObj70 &lResponseList = *(StackObj70 *)(f4frame + 0x40);
    StackObj30 &functor = *(StackObj30 *)(f4frame + 0x0);
    FUN_141b10fd0(apThis);
    FUN_141b10d00(&apThis->size);
    apThis->CurrentResponse = 0xffffffff;
    apThis->pInfo = 0;
    apThis->pTopic = 0;
    apThis->pQuest = 0;
    apThis->pSpeaker = 0;
    apThis->bEndResponse = 0;
    apThis->bCanSkip = 0;
    apThis->bSubtitle = 0;
    if (apTopic != 0 && apInfo != 0 && apQuest != 0)
    {
        apThis->pInfo = apInfo;
        apThis->pTopic = apTopic;
        apThis->pSpeaker = apSpeaker;
        apThis->pQuest = apQuest;
        lResponseList.m0 = 0;
        FUN_140623100(apInfo, &lResponseList);
        Object3* cur = (Object3*)lResponseList.m0;
        if (lResponseList.m0 != 0)
        {
            do
            {
                if (DAT_1438cce00 != 2)
                {
                    FUN_141b0f450(DAT_1438cc980, &DAT_1438cce00);
                }
                void* result5 = FUN_141b0efd0(DAT_1438cc980, 0 + 0x40, 0, 0);
                void* value10;
                if (result5 != 0)
                {
                    value10 = FUN_140ca1bf0(result5, apThis->pTopic, apInfo, apSpeaker, cur, apQuest);
                }
                else
                {
                    value10 = 0;
                }
                functor.m0 = DAT_142c4a948;
                functor.m8 = apThis;
                auto t1 = apThis->capacity;
                int idx = FUN_141b10d80(&apThis->size, &functor, t1, 8);
                functor.m0 = &DAT_142c496c8;
                if (idx != -1)
                {
                    unsigned int pos = (unsigned int)idx;
                    void** slot = &((void**)apThis->data)[pos];
                    if (slot != 0)
                    {
                        *slot = value10;
                    }
                }
                cur = (Object3*)cur->m8;
            } while (cur != 0);
        }
        if (apThis->size != 0)
        {
            apThis->CurrentResponse = 0;
        }
        FUN_14061f100(&lResponseList);
    }
    return apThis;
}
}   // namespace f4m_140ca0820

