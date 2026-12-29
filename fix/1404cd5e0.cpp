// @f4 0x1404cd5e0
namespace f4m_1404cd5e0 {
// TESForm: only the fields this function reads are modelled.  src: reasoned name (TESForm is the engine's base form
// class; the byte at 0x1a is the form-type id the code tests).
struct TESForm {
    void* vtbl;             // 0x000
    uint64_t unk08;
    uint64_t unk10;
    uint16_t unk18;
    uint8_t formType;       // 0x01a, form-type id
};

// The vtable slots the function dispatches through.  The byte at 0x170 is the virtual predicate consulted before
// the weight lookup.
struct TESFormVtable {
    uint64_t unk000; uint64_t unk008; uint64_t unk010; uint64_t unk018;
    uint64_t unk020; uint64_t unk028; uint64_t unk030; uint64_t unk038;
    uint64_t unk040; uint64_t unk048; uint64_t unk050; uint64_t unk058;
    uint64_t unk060; uint64_t unk068; uint64_t unk070; uint64_t unk078;
    uint64_t unk080; uint64_t unk088; uint64_t unk090; uint64_t unk098;
    uint64_t unk0a0; uint64_t unk0a8; uint64_t unk0b0; uint64_t unk0b8;
    uint64_t unk0c0; uint64_t unk0c8; uint64_t unk0d0; uint64_t unk0d8;
    uint64_t unk0e0; uint64_t unk0e8; uint64_t unk0f0; uint64_t unk0f8;
    uint64_t unk100; uint64_t unk108; uint64_t unk110; uint64_t unk118;
    uint64_t unk120; uint64_t unk128; uint64_t unk130; uint64_t unk138;
    uint64_t unk140; uint64_t unk148; uint64_t unk150; uint64_t unk158;
    uint64_t unk160; uint64_t unk168;
    bool (*isEquipped)(TESForm* form); // 0x170
};

// The object that owns the inventory the form is looked up in.
struct EquipOwner {
    void* inventory;        // 0x000
};

// The thread-local debug flag that gates the log message.
extern __declspec(thread) uint8_t DAT_146a8c830;
extern void* DAT_1458e0ae0;
extern void FUN_141262e90(void* log, const char* format, ...);
extern void FUN_1404dc970(TESForm* form, float* out);
extern bool FUN_1403fb100(void* inventory, TESForm* form, int flags);

struct Scratch {
    float value;
    void* holder;
};

bool FUN_1404cd5e0(EquipOwner* self, TESForm* form, void* unused, float* out)
{
    *out = 0.0f;
    if (self->inventory && form)
    {
        if (form->formType == 0x5e)
        {
            Scratch scratch;
            scratch.holder = self->inventory;
            scratch.value = 0.0f;
            FUN_1404dc970(form, &scratch.value);
            *out = scratch.value;
        }
        else
        {
            TESFormVtable* vtbl = (TESFormVtable*)form->vtbl;
            if (vtbl->isEquipped(form))
            {
                if (FUN_1403fb100(self->inventory, form, 0))
                    *out = 1.0f;
            }
        }
    }
    if (DAT_146a8c830)
        FUN_141262e90(DAT_1458e0ae0, "GetEquipped >> %0.2f", (double)*out);
    return true;
}
}   // namespace f4m_1404cd5e0

