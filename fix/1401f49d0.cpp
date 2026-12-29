// @f4 0x1401f49d0
namespace f4m_1401f49d0 {
// Base form fields used here.
struct BaseForm
{
    void* vtable;
    void* sourceFiles;
    uint32_t formFlags;
    uint32_t formID;
};

struct ObjectReference
{
    void* vtable;
    void* sourceFiles;
    uint32_t formFlags;
    uint32_t formID;
    uint16_t inGameFormFlags;
    uint8_t formType;
    uint8_t reserved1b[0xc5];
    BaseForm* baseForm;
};

// One slot of the form-ID set; an unused slot has no next pointer.
struct FormIDEntry
{
    uint32_t formID;
    FormIDEntry* next;
};

extern uint32_t DAT_1436dbd84;     // capacity of the excluded form-ID set
extern FormIDEntry* DAT_1436dbd90; // end-of-chain sentinel of the set
extern FormIDEntry* DAT_1436dbda0; // slots of the set

BaseForm* FUN_14040bc80(ObjectReference* reference);
void FUN_141b107a0(uint32_t* checksum, uint32_t key, uint32_t seed);

extern "C" int f4_place_in_red;   // port/src/f4_place.c: fo4_options.txt place_in_red = on
// Returns false when the reference's base form is in the excluded form-ID set.
bool FUN_1401f49d0(ObjectReference* reference)
{
    if (f4_place_in_red) return true;   // PORT: "yellow" things (the list of those that may only be scrapped) can be moved
    ObjectReference* actor = reference->formType == 0x41 ? reference : 0;
    BaseForm* base;
    if (actor)
    {
        base = FUN_14040bc80(reference);
    }
    else
    {
        base = reference->baseForm;
    }
    uint32_t formID = base->formID;
    uint32_t hash;
    FUN_141b107a0(&hash, formID, 0);
    if (DAT_1436dbda0)
    {
        FormIDEntry* entry = &DAT_1436dbda0[hash & (DAT_1436dbd84 - 1)];
        if (entry && entry->next)
        {
            do
            {
                if (entry->formID == formID)
                {
                    return false;
                }
                entry = entry->next;
            } while (entry && entry != DAT_1436dbd90);
        }
    }
    return true;
}
}   // namespace f4m_1401f49d0

