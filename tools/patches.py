"""patches.py: small changes to single files, each with its reason. patch.py makes them; a text that is not there exactly once stops it. {end of the file's name: [(old, new), ...]}"""
P = {
    # xmm1 goes through untouched to SetLightShadowDepthBias (1400928f2: movaps xmm6,xmm1), f4_decomp has an empty structure there
    # CHANGES the game, for the Switch: a range costs all of its memory there from the start. Of the "Default Heap" (2 GB) 390 MB are in use outdoors and of the small blocks (1 GB) 206 MB: 896 and 448 MB are
    # enough and leave 1.1 GB more for the graphics. The game keeps the size it asks for, so its own questions "is this address mine?" stay right
    # CHANGES the game (a net, not a cure): InitForms takes a form with the flag "is a reference", AsReference gives none, and the original does not look
    'f4blk_140cd0000_c_f4.cpp': [('        if (lfb.HasFlag(4)) {\n          TESObjectREFR *ref = FUN_140d06470(&lfb);', '        if (lfb.HasFlag(4) && FUN_140d06470(&lfb)) {\n          TESObjectREFR *ref = FUN_140d06470(&lfb);')],
    'f4g_140d0c160.cpp': [('FUN_141b1a1d0(memory, 0x80000000, 0x5500000, "Default Heap", false, true)', 'FUN_141b1a1d0(memory, 0x38000000, 0x5500000, "Default Heap", false, true)')],
    'f4blk_140d00000_b_o2.cpp': [('FUN_141b0edb0(apArg1, 0x40000000, 0x400000);', 'FUN_141b0edb0(apArg1, 0x1c000000, 0x400000);')],
    # the original gives 12 (mov eax,0xc); the only one of 3,124 such functions that differs (out/tri/consts.py)
    'f4blk_1425b0000_1_o2.cpp': [('int FUN_1425b1870(void* self) { return 10; }', 'int FUN_1425b1870(void* self) { return 12; }')],
    'f4blk_140470000_e_o2.cpp': [('void FUN_1400928c0(void*);\n\nvoid FUN_14047eaa0(Owner* owner, Tag)\n{', 'void FUN_1400928c0(void*, float) __asm__("?FUN_1400928c0@f4m_14047eaa0@@YAXPEAX@Z");\n\nvoid FUN_14047eaa0(Owner* owner, float bias) __asm__("?FUN_14047eaa0@f4m_14047eaa0@@YAXPEAUOwner@1@UTag@1@@Z");\nvoid FUN_14047eaa0(Owner* owner, float bias)\n{'), ('FUN_1400928c0(owner->target);', 'FUN_1400928c0(owner->target, bias);')],
    # not a sort but hknpWorld::setBodyMass(body, float): the original's callers set xmm2 (1400c7df9), 1414b5253 stores it
    'f4blk_141d60000_d_o2.cpp': [('void FUN_1414b5250(void* a_first, void* a_last, Less_141d6d630 a_pred);\n\nvoid FUN_141d6d630(void* a_first, void* a_last, Less_141d6d630 a_pred)\n{', 'void FUN_1414b5250(void* a_first, void* a_last, float a_pred) __asm__("?FUN_1414b5250@f4m_141d6d630@@YAXPEAX0ULess_141d6d630@1@@Z");\n\nvoid FUN_141d6d630(void* a_first, void* a_last, float a_pred) __asm__("?FUN_141d6d630@f4m_141d6d630@@YAXPEAX0ULess_141d6d630@1@@Z");\nvoid FUN_141d6d630(void* a_first, void* a_last, float a_pred)\n{')],
    # the fourth is a float, handed on in xmm3 (141c805d7: movaps xmm6,xmm3)
    'f4blk_141c70000_2_o2.cpp': [('extern "C" void FUN_141c805c0(void* self, void* arg2, void* arg3, void* arg4, float value5, uint8_t flag6, float value7);\nextern "C" void FUN_141c73470(void* self, void* vector);', 'extern "C" void FUN_141c805c0(void* self, void* arg2, void* arg3, float arg4, float value5, uint8_t flag6, float value7);\nextern "C" void FUN_141c73470(void* self, void* vector);\nvoid* NiPSysGravityFieldModifier_Init(void* self, void* arg2, void* arg3, float arg4, float value5, uint8_t flag6, float value7, void* vector) __asm__("?NiPSysGravityFieldModifier_Init@f4m_141c72a10@@YAPEAXPEAX000MEM0@Z");'), ('void* NiPSysGravityFieldModifier_Init(void* self, void* arg2, void* arg3, void* arg4, float value5, uint8_t flag6,', 'void* NiPSysGravityFieldModifier_Init(void* self, void* arg2, void* arg3, float arg4, float value5, uint8_t flag6,')],
    # these three leave out the first argument, which the original has untouched in rcx (LocationRotationInterpolator, HavokTypeInfo, Scaleform's log). callkinds.py
    'f4blk_141250000_a_o2.cpp': [('extern "C" float FUN_14125a1c0();', 'extern "C" float FUN_14125a1c0(const void*);'), ('const float factor = FUN_14125a1c0();', 'const float factor = FUN_14125a1c0(this);')],
    'f4blk_1417f0000_0_o2.cpp': [('int FUN_141935b60();', 'int FUN_141935b60(const void*) __asm__("?FUN_141935b60@f4m_1417f0ce0@@YAHXZ");'), ('switch (FUN_141935b60())', 'switch (FUN_141935b60(&type))')],
    'f4blk_1421f0000_c_o2.cpp': [('StreamLog* FUN_1422fa150();', 'StreamLog* FUN_1422fa150(void*) __asm__("?FUN_1422fa150@f4m_1421fc0c0@@YAPEAVStreamLog@1@XZ");'), ('FUN_1422fa150();\n    if (logger', 'FUN_1422fa150(object);\n    if (logger')],
    # one object of the original's frame that f4_decomp has as two variables: a BGSLoadFormBuffer is 0x50 bytes, the form's data (0x28 bytes) right behind the buffer ([rsp+0x20], [rsp+0x48]).
    # LoadForm wrote and read behind `storage', the flags were whatever lay there, and scenes counted as references: crash in InitForms at the museum in Concord
    'f4blk_140cd0000_c_o2.cpp': [('    char storage[0x28];\n    FUN_140d069a0(storage);\n    char other[0x28];\n    FUN_140d06340(other);\n', '    uint64_t whole[10]; char* storage = reinterpret_cast<char*>(whole);\n    FUN_140d069a0(storage);\n    FUN_140d06340(storage + 0x28);\n')],
    'f4blk_140120000_8_o2.cpp': [('    StackObj20 tmp;\n    unsigned char tmp2[40];\n', '    struct { StackObj20 tmp; unsigned char tmp2[40]; } whole; StackObj20& tmp = whole.tmp; unsigned char* tmp2 = whole.tmp2;\n')],
    # leafLeafCollision: the original stores 8 bytes (movsd [rsp+0x40], xmm1) and keeps the upper bound of the box behind them; _mm_load_sd and a store of 16 clears it, and then no body
    # that moves ever meets one of another tree: everything without a proxy fell through the world
    'f4blk_141910000_9_o2.cpp': [('*(__m128i*)&isect = _mm_castpd_si128(_mm_load_sd((const double*)&vmax));', '_mm_storel_epi64(&isect, vmax);')],
    # hkbSymbolIdMap::getExternal(int): the source leaves out the argument that the original has in edx (a timer's event got a pointer as its number)
    'f4blk_141f70000_5_o2.cpp': [('virtual uint32_t GetId();', 'virtual uint32_t GetId(uint32_t internal);'), ('event.id = listener->GetId();', 'event.id = listener->GetId(event.id);')],
    # A film that cannot be opened is over at once: the menu waits for the event that Movie's end sends, and the game itself does not look at PlayBackground's answer (without Intro.bk2 the
    # original stays black too). As long as f4_bink.c plays nothing this is every film in this menu: the intro, S.P.E.C.I.A.L., the endings. With a player it does no harm.
    'f4blk_140ba0000_1_f4.cpp': [('        GetBinkMovieStoppedPlayingEventSource()->source.RegisterSink(this);\n        DAT_146593be8->PlayBackground(settings);\n', '        GetBinkMovieStoppedPlayingEventSource()->source.RegisterSink(this);\n        if (!DAT_146593be8->PlayBackground(settings)) { char over[8] = {0}; FUN_142484c60(&GetBinkMovieStoppedPlayingEventSource()->source, over); }\n'), ('extern BSTGlobalEvent::EventSource<BinkMovieStoppedPlayingEvent>* DAT_145a68650;', 'extern BSTGlobalEvent::EventSource<BinkMovieStoppedPlayingEvent>* DAT_145a68650;\nextern "C" void FUN_142484c60(void* source, const void* event);')],
    # one object of the original's frame that f4_decomp has as two variables ([rsp+0x20] and [rsp+0x30]): 140197520 releases the text behind the query
    'f4blk_140190000_7_o2.cpp': [('    QueryResult result;\n    QueryResult& query = result;\n', '    struct { QueryResult result; RefGuard guard; } both;\n    QueryResult& query = both.result;\n'), ('    RefGuard guard;\n    FUN_141b41ca0(&guard);\n', '    RefGuard& guard = both.guard;\n    FUN_141b41ca0(&guard);\n')],
    # a condition function (1436fa6f0's table): all are called with four whole numbers; a float as the third moves the fourth on ARM. The only one of 479
    'f4blk_1404c0000_d_o2.cpp': [('bool FUN_1404cd5e0(EquipOwner* self, TESForm* form, float unused, float* out)\n{', 'bool FUN_1404cd5e0(EquipOwner* self, TESForm* form, void* unused, float* out) __asm__("?FUN_1404cd5e0@f4m_1404cd5e0@@YA_NPEAUEquipOwner@1@PEAUTESForm@1@MPEAM@Z");\nbool FUN_1404cd5e0(EquipOwner* self, TESForm* form, void* unused, float* out)\n{')],
    # one object of the original's frame that f4_decomp has as two variables: the table stands behind the first 8 bytes ([rsp+0x30], [rsp+0x38]), and the function called counts on it
    'f4blk_141310000_d_o2.cpp': [('struct PreparedArguments\n{\n    ArgumentTable* table;\n};', 'struct PreparedArguments\n{\n    ArgumentTable* table;\n    ArgumentTable behind;\n};'), ('    ArgumentTable table;\n    FUN_141322f20(&table, FUN_1426ff890(arguments));\n    PreparedArguments prepared;\n', '    PreparedArguments prepared;\n    FUN_141322f20(&prepared.behind, FUN_1426ff890(arguments));\n'), ('    FUN_141323ac0(&table);\n}', '    FUN_141323ac0(&prepared.behind);\n}')],
    # The main menu needs the image loader that BSScaleformRenderer::Initialize makes, and that runs in the loading screen's first frame. The game's main thread asks for the main
    # menu some ms after it started this thread; when the thread is then still busy with its first messages, it makes the menu before any frame: null in 1422e5ad0. A race of the
    # game itself, lost here almost every time. So one frame first (LoadingMenu::Render only initializes then and returns), with the calls the loop makes around it.
    'f4g_140cbfe30.cpp': [('    v2 = *(int *)(self + 0x68);\n    while ', """    if (!*(uint8_t *)(*(uint8_t **)(*(uint8_t **)&DAT_1458de410 + 0x18) + 0x390)) {
        FUN_141d0b390(&DAT_1461e0900);
        ((::BSGraphics::Renderer *)((uint8_t *)&DAT_1461e0900))->Begin(0);
        ((::BSGraphics::Renderer *)((uint8_t *)&DAT_1461e0900))->SetContext((::BSGraphics::Context *)((uint8_t *)0x0));
        ::LoadingMenu::Render();
        ((::BSGraphics::Renderer *)((uint8_t *)&DAT_1461e0900))->End();
        FUN_141d0b3b0(&DAT_1461e0900);
    }
    v2 = *(int *)(self + 0x68);
    while """), ('extern uint8_t DAT_1461e0900;', 'extern uint8_t DAT_1461e0900;\nextern uint8_t * DAT_1458de410;')],
    # Visual C++ looks for a typedef of a base class that depends on the template
    'f4g_142747490.cpp': [('BSTDefaultScrapScatterTable(unsigned int auiSize) : ScatterTableType(auiSize) {}', 'BSTDefaultScrapScatterTable(unsigned int auiSize) : BSTDefaultScrapScatterTable::ScatterTableType(auiSize) {}')],
    # it knows the parameters' names of a template in a member written for one set of arguments
    'f4blk_140360000_9_o2.cpp': [('  TTree *self = this;', '  PGFSEDL<BGSCombinedCellGeometryDB::CDXInfoKey, BGSCombinedCellGeometryDB::CDXInfoKey, 4096> *self = this;')],
    'f4blk_141f40000_d_o2.cpp': [('hkArrayUtil::_reserve(DAT_14382a4d0, this, requested, (int)sizeof(T));', 'hkArrayUtil::_reserve(DAT_14382a4d0, this, requested, (int)sizeof(*m_data));')],
    'f4blk_141f90000_b_o2.cpp': [('    m_data = (T*)memory;\n    m_localMemory = (T*)memory;', '    m_data = (hknpVehicleWheelCollide::CollisionDetectionWheelOutput*)memory;\n    m_localMemory = (hknpVehicleWheelCollide::CollisionDetectionWheelOutput*)memory;'), ('int size = (capacity * (int)sizeof(T) + 0x7f) & ~0x7f;', 'int size = (capacity * (int)sizeof(*m_data) + 0x7f) & ~0x7f;')],
    # a union with a class in it: copied as bytes, as the class's own operator= does
    'f4blk_141c50000_f_f2_mnipoint3copy-nipoint3math-nipoint3ops-nipoint3.cpp': [('    FieldTransform() : scale(1.0f) {}\n', '    FieldTransform() : scale(1.0f) {}\n    FieldTransform(const FieldTransform &src) { rotation = src.rotation; _mm_store_ps(packed, src.vector()); }\n')],
    'f4blk_141eb0000_6_o2.cpp': [('    TimerEntry*& current = tls->m_current;', '    TimerEntry* __restrict& current = tls->m_current;')],
    'f4blk_141fc0000_a_o2.cpp': [('if (mod.m_resultIsDelta != nullptr) {', 'if ((bool)mod.m_resultIsDelta) {')],
    'f4blk_140d00000_e_f4.cpp': [('            if (TRefCount::Release(p)) {', '            if (TRefCount::Release((BSIntrusiveRefCounted*)p)) {')],
    # an array as T: its constructor takes a plain pointer
    'f4g_1427448a0.cpp': [('        Internal::CachedErrorMessageImpl<T> msg(aMsg);', '        Internal::CachedErrorMessageImpl<typename f4_element<T>::type> msg(aMsg);')],
    # _Reset is a member of function<>'s base class
    'f4g_1425c7470.cpp': [('    template <>\n    template <>\n    inline void function<void (BSPlatform::BNetResult, unsigned __int64, BSTArray<unsigned int, BSTArrayHeapAllocator> const&)>::_Reset<', '    typedef _Get_function_impl<void (BSPlatform::BNetResult, unsigned __int64, BSTArray<unsigned int, BSTArrayHeapAllocator> const&)>::type f4_base;\n    template <>\n    inline void f4_base::_Reset<')],
    # static templates that nothing in the file uses: clang leaves them out
    'f4g_14202b8d0.cpp': [('static void _collideAndSolveSingleCollidable(', 'void _collideAndSolveSingleCollidable(')],
    'f4blk_1414e0000_9_o2_mhkmaskalign-hkdisablemathconstructors-hkmasktocmpfdat142dbc310.cpp': [('static unsigned int hknpHeightFieldShape_calcClosestDistanceSquaredLowerEstimate(', 'unsigned int hknpHeightFieldShape_calcClosestDistanceSquaredLowerEstimate(')],
    'f4g_1414b0f30.cpp': [('template hkUFloat8 hkMath::max2<hkUFloat8, hkUFloat8>(hkUFloat8, hkUFloat8);', 'template hkUFloat8 hkMath::max2<hkUFloat8, hkUFloat8>(hkUFloat8, hkUFloat8);\nhkUFloat8 (*f4_use)(hkUFloat8, hkUFloat8) = &hkMath::max2<hkUFloat8, hkUFloat8>;')],
    'f4g_140c6f8b0.cpp': [('    const ActiveEffectArray& arArray, const ActiveEffectPtr& arValue, const decltype(CompareActiveEffects)& arFunctor);', '    const ActiveEffectArray& arArray, const ActiveEffectPtr& arValue, const decltype(CompareActiveEffects)& arFunctor);\nvoid* f4_use() { return (void*)&FindFirstGreaterEqualSorted<ActiveEffectPtr, decltype(CompareActiveEffects), BSTArrayHeapAllocator, ActiveEffectPtr>; }')],
    # ::X is the one outside, declared only; an unnamed namespace has another X
    'f4g_140d267e0.cpp': [('ProcessQueuePolicyBase< ::TempEffectQueuePolicy>', 'ProcessQueuePolicyBase<f4_outside>'), ('\nstruct TempEffectQueuePolicy;\n', '\nstruct TempEffectQueuePolicy; typedef TempEffectQueuePolicy f4_outside;\n')],
    # the smart pointer's destructor needs the class; other files have it like this
    'f4g_141fe9c60.cpp': [('\nclass hkcdPlanarEntityDebugger;\n', '\nclass hkcdPlanarEntityDebugger : public hkReferencedObject { public: };\n')],
    # Visual C++ takes &f() for f() when that is a function's address
    'f4blk_142110000_5_o2.cpp': [('= &TREE::Force::get();', '= TREE::Force::get();')],
    # a class of a class, given its body outside of the inner one but still inside of the outer one
    'f4blk_1426f0000_e_f2.cpp': [('        struct SimpleValue::StructEntry\n        {\n            uint64_t key;\n            SimpleValue value;\n        };\n    };\n', '    };\n    struct BoundScript::SimpleValue::StructEntry { uint64_t key; SimpleValue value; };\n')],
    # <new> has it
    'f4blk_141600000_9_o2.cpp': [('DAT_146a8c9c0 = saved; } }; inline void* operator new(unsigned __int64, void* p) throw() { return p; } struct Rf104Sp', 'DAT_146a8c9c0 = saved; } }; struct Rf104Sp')],
    # two templates of one name, the outer one only declared where it is used: with the body the inner one has
    'f4blk_1412c0000_b_f4.cpp': [('#include <emmintrin.h>\n\n// @f4 0x1412cb080\n', '#include <emmintrin.h>\ntemplate <class T> struct BSTSmartPointerIntrusiveRefCount { static void Acquire(T* p) { _InterlockedIncrement(reinterpret_cast<long*>(&p->uiRefCount)); } static void Release(T* p) { if (p && _InterlockedDecrement(reinterpret_cast<long*>(&p->uiRefCount)) == 0) delete p; } };\n\n// @f4 0x1412cb080\n')],
    # 141b93d00 gives back how many bytes it read (callers use it through the table); f4_decomp says void.
    'f4blk_141b90000_3_o2.cpp': [('    virtual void FUN_141b93d00(void* buffer, uint64_t size);', '    virtual uint64_t FUN_141b93d00(void* buffer, uint64_t size) __asm__("?FUN_141b93d00@BSResourceNiBinaryStream_141b93d00@f4m_141b93d00@@UEAAXPEAX_K@Z");'), ('\nvoid BSResourceNiBinaryStream_141b93d00::FUN_141b93d00(', '\nuint64_t BSResourceNiBinaryStream_141b93d00::FUN_141b93d00('), ('        status = result;\n    }\n}\n}   // namespace f4m_141b93d00', '        status = result;\n    }\n    return bytesRead;\n}\n}   // namespace f4m_141b93d00')],
    # names the other files of PCRE give an address for
    'f4c_14234b1c0.c': [('extern const uschar _pcre_OP_lengths[];', 'extern const uschar DAT_143026c60[];\n#define _pcre_OP_lengths DAT_143026c60')],
    'f4c_142346970.c': [('extern void *(*pcre_malloc)(size_t);\nextern void (*pcre_free)(void *);', 'extern void *(*DAT_1438a0480)(size_t);\n#define pcre_malloc DAT_1438a0480\nextern void (*DAT_1438a0488)(void *);\n#define pcre_free DAT_1438a0488')],
    # the setting's copy is in the game, filled by a start-up function of its own
    'f4blk_141240000_7_f5.cpp': [('static const float DAT_145adaff0 = g_fHorseMaxAngleSetting;', 'extern const float DAT_145adaff0;')],
    # 14206e100, a list whose nodes are freed: the original still has the node in rdx, the source calls Free without it
    'f4blk_142060000_e_o2.cpp': [('        *(int64_t *)(v4 + 8) = -1;\n        (*(vfunc_t *)(*(vfunc_t **)(*DAT_146577eb0 + 0x60)))(DAT_146577eb0);', '        *(int64_t *)(v4 + 8) = -1;\n        (*(vfunc_t *)(*(vfunc_t **)(*DAT_146577eb0 + 0x60)))(DAT_146577eb0, v4);')],
    # memcpy(&A[1], &A[0], 48): the original copies 8 bytes at a time from the front, so all four get the first one's value (141e16617..141e16650); clang reads all 48 bytes first
    'f4blk_141e10000_6_f5.cpp': [('    memcpy(&SupportQueryPosA_BS[1], &SupportQueryPosA_BS[0], 3 * sizeof(hkVector4));', '    for (int f4i = 1; f4i < 4; ++f4i) SupportQueryPosA_BS[f4i] = SupportQueryPosA_BS[0];')],
}
