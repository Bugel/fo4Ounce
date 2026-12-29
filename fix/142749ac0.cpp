// @f4 0x142749ac0
namespace f4m_142749ac0 {
struct StreamBuf
{
    uint8_t pad0[0x10];
    int* cur; // +0x10
};

struct Entry
{
    void* obj; // +0x0
    uint32_t value; // +0x8
};

struct Storage
{
    virtual void s0();
    virtual void s1();
    virtual void s2();
    virtual void s3();
    virtual void s4();
    virtual int s5(int size, void* dst);
    uint8_t pad8[0x8];
    StreamBuf* m10; // +0x10
    unsigned char m18; // +0x18
};

struct SaveLoad
{
    virtual void l0();
    virtual void l1();
    virtual void l2();
    virtual void l3();
    virtual void l4();
    virtual void l5();
    virtual void l6();
    virtual void l7();
    virtual void* l8(void* entry);
};

struct VMBase
{
    virtual void v0();
    virtual void v1();
    virtual void v2();
    virtual void v3();
    virtual void v4();
    virtual void v5();
    virtual void v6();
    virtual void v7();
    virtual void v8();
    virtual void v9();
    virtual void v10();
    virtual void v11();
    virtual void v12();
    virtual void v13();
    virtual void v14();
    virtual void v15();
    virtual void v16();
    virtual void v17();
    virtual void v18();
    virtual void v19();
    virtual void v20();
    virtual void v21();
    virtual void v22();
    virtual void v23();
    virtual void v24();
    virtual void v25();
    virtual void v26();
    virtual void v27();
    virtual void v28();
    virtual void v29();
    virtual void v30();
    virtual void v31();
    virtual void v32();
    virtual void v33();
    virtual void v34();
    virtual void v35();
    virtual void v36();
    virtual void v37();
    virtual void v38();
    virtual void v39();
    virtual void v40();
    virtual void v41();
    virtual void v42();
    virtual void v43();
    virtual void v45();
    virtual void v44();
    
    virtual void v46();
    virtual void v47();
    virtual void v48();
    virtual void v49();
    virtual void v50();
    virtual void v51();
    virtual void v52();
    virtual void v53();
    virtual void v54();
    virtual void v55();
    virtual void v56();
    virtual void v57();
    virtual void v58();
    virtual void v59();
    virtual void v60();
    virtual void v61(void* message, int severity);
    uint8_t pad18[0x10];
};

struct VM : VMBase, SaveLoad
{
    uint8_t pad20[0xbf78];
    Entry* entries; // +0xbf98
    uint8_t padbfa0[0x8];
    uint32_t count; // +0xbfa8
};

struct StackObj20
{
    void* vptr; // +0x0
    const char* text; // +0x8
};

struct StackObj30
{
    void* data[2];
};

extern unsigned char DAT_142d8dce0[];
extern "C" int FUN_140466520(void*, unsigned __int64);
void FUN_14270a120(void*) throw();
void FUN_141b41ca0(void*);
void FUN_141b41e60(void*);
void FUN_14270a140(void*);

static inline bool WriteInt(Storage* storage, int& value)
{
    int err;
    if (storage->m18 == 0 || storage->m10 == 0)
    {
        err = storage->s5(4, &value);
    }
    else
    {
        err = FUN_140466520(storage, 4);
        if (err == 0)
        {
            StreamBuf* buf = storage->m10;
            buf->cur[0] = value;
            (&buf->cur)[0] = (int*)((uint8_t*)buf->cur + 4);
        }
    }
    return err == 0;
}

static inline bool WritePtr(Storage* storage, void*& p)
{
    int err;
    if (storage->m18 == 0 || storage->m10 == 0)
    {
        err = storage->s5(8, &p);
    }
    else
    {
        err = FUN_140466520(storage, 8);
        if (err == 0)
        {
            StreamBuf* buf = storage->m10;
            *(void**)buf->cur = p;
            buf->cur = (int*)((uint8_t*)buf->cur + 8);
        }
    }
    return err == 0;
}

static inline bool WriteField(VM* vm, Storage* storage, unsigned int i, int& value)
{
    value = *(int*)((uint8_t*)vm->entries + (((unsigned __int64)i) << 4) + 8);
    return WriteInt(storage, value);
}

static __forceinline bool DoSave(VM* vm, Storage* storage)
{
    int value = (int)vm->count;
    bool ok = WriteInt(storage, value);
    for (unsigned int i = 0; i < vm->count; i++)
    {
        if (!ok)
            break;
        void* entryObj = *(void**)((uint8_t*)vm->entries + (((unsigned __int64)i) << 4));
        void* p = vm->l8(entryObj);
        ok = WritePtr(storage, p) && WriteField(vm, storage, i, value);
    }
    if (!ok)
    {
        __declspec(align(16)) unsigned char f4frame[48];   // frames.py
        StackObj20 &message = *(StackObj20 *)(f4frame + 0x0);
        StackObj30 &fixedString = *(StackObj30 *)(f4frame + 0x10);
        FUN_14270a120(&message);
        message.vptr = DAT_142d8dce0;
        message.text = "Failed to write queued unbind array to save game";
        FUN_141b41ca0(&fixedString);
        vm->v61(&message, 2);
        FUN_141b41e60(&fixedString);
        FUN_14270a140(&message);
    }
    return ok;
}

bool FUN_142749ac0(VM* vm, Storage* storage)
{
    return DoSave(vm, storage);
}
}   // namespace f4m_142749ac0

