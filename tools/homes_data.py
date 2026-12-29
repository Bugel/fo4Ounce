"""homes_data.py: bodies and small changes for functions that f4_decomp only declares because Visual C++ had put them in place or left them out, and that clang
calls (tools/homes.py lists them). patch.py calls add(). {end of the file's name: {address of the "// @f4" part, or 0 for the whole file: [(old, new), ...]}};
each old text must be there exactly once in its part, or n times with (old, new, n). tools/homes_check.py proves that the file still gives the game's bytes."""
import re
VDEL = """        {
            // Visual C++ asks the first element's `vector deleting destructor' (flag 3: all of them, and the memory); clang would take the elements to be as big
            // as this file says and call a destructor by name. No elements: only the memory.
#ifdef __clang__
            char* f4_p = (char*)%s;
            if (f4_p && *(int*)(f4_p - 8) == 0) FUN_140021bd0(f4_p - 8);
            else if (f4_p) (*(void* (***)(void*, unsigned int))f4_p)[0](f4_p, 3);
#else
            delete[] %s;
#endif
        }
"""
H = {
    'f4blk_141c10000_b_o2.cpp': {0x141c1b170: [('// src: PC_PDB_2019 (BSBlendTreadTransfInterpolator)\n', 'void FUN_140021bd0(void* apMemory);\n// src: PC_PDB_2019 (BSBlendTreadTransfInterpolator)\n'), ('        delete[] BlendInterpsA;\n', VDEL.replace('%s', 'BlendInterpsA'))]},
    'f4g_141c1ca00.cpp': {0: [('class NiBlendTransformInterpolator {\n', 'void FUN_140021bd0(void* apMemory);\nclass NiBlendTransformInterpolator {\n'), ('    delete[] m_pkBlendInterps;\n', VDEL.replace('%s', 'm_pkBlendInterps'))]},
    # expat: the original calls these two where they are; the file has copies that need more functions
    'f4c_142358840.c': {0: [('XML_Bool\nstoreRawNames(XML_Parser parser)\n;\n', 'XML_Bool\nstoreRawNames(XML_Parser parser)\n;\n#ifdef __clang__\n#define contentProcessor FUN_14235c0c0\n#define externalEntityContentProcessor FUN_1423562b0\n#endif\n')]},
}
# What a name stands for that only clang calls (names.py takes these). Most are virtual functions of an object whose class the compiler knows: Visual C++ calls through
# the game's table in place (call [address]), clang by name, and the address is what the player's exe has in that table. The others were found by reading both codes.
NAMES = {
    '?DoWrite@BSPathingStreamSimpleBufferWrite@f4m_140f31840@@UEAA_NI@Z': 0x1424f97f0,   # the table of BSPathingStreamSimpleBufferWrite, 142d47a68
    '?DoWrite@BSPathingStreamSimpleBufferWrite@f4m_140f32aa0@@UEAA_NI@Z': 0x1424f97f0,
    '?DoWrite@BSPathingStreamSimpleBufferWrite@f4m_140f33090@@UEAA_NI@Z': 0x1424f97f0,
    '?DoWrite@BSPathingStreamSimpleBufferWrite@f4m_140f33750@@UEAA_NI@Z': 0x1424f97f0,
    '?DoWrite@BSPathingStreamSimpleBufferWrite@f4m_140f33a60@@UEAA_NI@Z': 0x1424f97f0,
    '?DoWrite@BSPathingStreamSimpleBufferWrite@f4m_140f349f0@@UEAA_NI@Z': 0x1424f97f0,
    '?DoWrite@BSPathingStreamSimpleBufferWrite@f4m_140f34da0@@UEAA_NI@Z': 0x1424f97f0,
    '?DoWrite@BSPathingStreamSimpleBufferWrite@f4m_140f35150@@UEAA_NI@Z': 0x1424f97f0,
    '?DoWrite@BSPathingStreamSimpleBufferWrite@f4m_140f35460@@UEAA_NI@Z': 0x1424f97f0,
    '?DoWrite@BSPathingStreamSimpleBufferWrite@f4m_140f358f0@@UEAA_NI@Z': 0x1424f97f0,
    '?WriteUInt32@BSPathingStreamSimpleBufferWrite@f4m_140f32e70@@UEAA_NI@Z': 0x1424f97f0,
    '?DoWrite@BSPathingStreamSimpleBufferWrite@f4m_140f358f0@@UEAA_N_N@Z': 0x1424f96d0,   # 142d47a98
    '?WriteUInt@AnimationStreamSaveGame@f4m_140f8e370@@UEAA_NAEBI@Z': 0x140f8fd30,   # 142c898e8
    '?ReadImpl@AnimationStreamLoadGame@f4m_140f8e510@@UEAA_NAEAI@Z': 0x140f8f9a0,   # 142c89860
    '?DoRead@CompressedArchiveFile@f4m_141b5f200@@EEAA_KPEAX_K@Z': 0x141b5f600,   # 142e103e0
    '?DoGetInfo@LocationTree@?A0x@BSResource@f4m_141b7d520@@UEAA?AW4ErrorCode@34@PEBDAEAUInfo@34@PEAVLocationTraverser@34@@Z': 0x141b81cf0,   # 142e13900
    '?DoUnmount@Location@BSResource@f4m_141b7d520@@UEAAXXZ': 0x140196e30,   # 142c5bb78
    '?DoUnmount@Location@BSResource@f4m_141b7d750@@UEAAXXZ': 0x140196e30,
    '?DoUnmount@Location@BSResource@f4m_141b7ddd0@@UEAAXXZ': 0x140196e30,
    '?DoUnmount@Location@BSResource@f4m_141b7fb70@@UEAAXXZ': 0x140196e30,
    '?DoUnmount@Location@BSResource@f4m_141b7fcc0@@UEAAXXZ': 0x140196e30,
    '?DoUnmount@Location@BSResource@f4m_141b80980@@UEAAXXZ': 0x140196e30,
    '?DoUnmount@Location@BSResource@f4m_141b80c00@@UEAAXXZ': 0x140196e30,
    '?DoUnmount@Location@BSResource@f4m_142bfdf30@@UEAAXXZ': 0x140196e30,
    '?save@hkBinaryTagfileWriter@@UEAA?AUhkResult@@AEBVhkDataObject@@PEAVhkStreamWriter@@PEAVAddDataObjectListener@hkTagfileWriter@@AEBUOptions@6@@Z': 0x1417e81b0,   # 142dbcae8
    '?save@hkBinaryTagfileWriter@f4m_141a9c0a0@@UEAA?AUhkResult@@AEBVhkDataObject@2@PEAVhkStreamWriter@@PEAVAddDataObjectListener@hkTagfileWriter@2@AEBUOptions@72@@Z': 0x1417e81b0,
    '?save@hkBinaryTagfileWriter@f4m_141aaad10@@UEAA?AUhkResult@2@AEBVhkDataObject@2@PEAVhkStreamWriter@2@PEAVAddDataObjectListener@hkTagfileWriter@2@AEBUOptions@72@@Z': 0x1417e81b0,
    '?Parse@ResourceFormatter@Scaleform@f4m_1421b6a50@@UEAAXAEBUStringDataPtr@23@@Z': 0x1421b9890,   # 142ec4240
    '?write@FastWriter@Json@@UEAA?AV?$basic_string@DU?$char_traits@D@std@@V?$allocator@D@2@@std@@AEBVValue@2@@Z': 0x1414a2870,   # 142d12f78
    '?DestructItems@?$BSTArray@VBSActorPathingMessage@@V?$BSTSmallArrayHeapAllocator@$0BI@@Private@@@Private@@QEAAXII@Z': 0x14000df10,   # as in 14000da30, the queue's destructor
    '?DestructItems@BSActorPathingMessageArray@@QEAAXII@Z': 0x14000df10,
    '?DestructItems@BSActorPathingMessageArray@f4m_1406f46d0@@QEAAXII@Z': 0x14000df10,
    '?Deallocate@?$BSTSmallArrayHeapAllocator@$0BI@@Private@@QEAAXXZ': 0x141b11be0,   # the same
    '??1BSPathManager@@QEAA@XZ': 0x1424a4850,   # at the end of the program, as 142b51850 does
    '??1BSPathManager@f4m_1411e6c20@@QEAA@XZ': 0x1424a4850,
    '??1BGSLocalizedString@@QEAA@XZ': 0x141b427e0,   # as 142b543e0 does
    '??1JobThread@BSJobs@f4m_142aee240@@UEAA@XZ': 0x141b159c0,   # as 142bfde30 does
    '?duplicateStringValue@Json@f4m_14148b470@@YAPEADPEBD_K@Z': 0x141494c60,   # other files give this body
    '??0IDTag@NiControllerSequence@@QEAA@AEBVBSFixedString@@0000@Z': 0x141c19900,   # puts the default texts in by itself; the three places use only those
    '??0IDTag@NiControllerSequence@f4m_141c121f0@@QEAA@AEBVBSFixedString@2@0000@Z': 0x141c19900,
    '?SetSize@?$BSTArray@UNodeLocationData@?1??ApplyMeanderSettings@BSPathBuilder@f4m_142520ee0@@QEAAXXZ@VBSScrapArrayAllocator@@@f4m_142520ee0@@QEAA_NI@Z': 0x142529fe0,   # the only call left over on both sides
    '??$PostErrorToLogger@$$BY0DA@D@IVirtualMachine@BSScript@f4m_1413d8d50@@QEBAXAEAY0DA@$$CBDIW4Severity@ErrorLogger@12@@Z': 0x141394b00,   # the same
    '??$PostError@$$BY0DG@D@ErrorLogger@BSScript@@QEAAXAEAY0DG@$$CBDW4Severity@01@@Z': 0x14137b5b0,   # the same, in the order of the texts
    '??$PostError@$$BY0DE@D@ErrorLogger@BSScript@@QEAAXAEAY0DE@$$CBDW4Severity@01@@Z': 0x142753dc0,   # the same
    '??4StringLH@Scaleform@f4m_142293d60@@QEAAXPEBD@Z': 0x142123970,   # String::operator=; the original has this branch away: the name is always 0 there
    '?BaseHttpRequestDestructor@f4m_142655e30@@YAXPEAX@Z': 0x14260bd40,   # only while an exception passes, as the cleanup code 1429919dc
    '?FUN_cleanup_base@f4m_142645de0@@YAXPEAX@Z': 0x1425f24f0,   # the same, 14298fd4c
    '?FUN_cleanup_base@f4m_142645f50@@YAXPEAX@Z': 0x1425f24f0,   # the same, 14298fdac
    '?_Tidy@FuncClass@@QEAAXXZ': 0x142579320,   # the same, 142984b08
    '??3PlacementAllocator@FUN_14148a9c0@f4m_14261dfa0@@SAXPEAX0@Z': 0x14148a9c0,   # placement delete: nothing
}
REBUILD = [   # functions that come out right with the tools as they are now (pieces.py: others, deleting, cookies; vtables.py: amp); homes_build.py all
    0x140015830, 0x140018020, 0x14015ba50, 0x14015c690, 0x1404e7620, 0x1405fb0b0, 0x1406ab2e0, 0x1406b1ce0, 0x1406dbfd0, 0x1406e8a40, 0x1406f0750, 0x1406f41e0,
    0x1406f46d0, 0x140c81cf0, 0x140e58840, 0x140e605f0, 0x140f3dd00, 0x1410052a0, 0x141095750, 0x1411ded10, 0x1412cab20, 0x1412f5f50, 0x1412f8680, 0x1412f8790,
    0x1412fc050, 0x1412fc200, 0x14146db90, 0x14146dfc0, 0x14147a800, 0x14147b260, 0x14153f0d0, 0x1415753c0, 0x14158ebd0, 0x14160eef0, 0x14160f060, 0x1416945d0,
    0x1416e8920, 0x141951840, 0x14198e890, 0x141ac9120, 0x141c1b170, 0x141c1ca00, 0x141dbb070, 0x142093ff0, 0x1422ffd90, 0x142302410, 0x14230a4f0, 0x142358840,
    0x14235b510, 0x1423f0e00, 0x1426e2200, 0x1426e23b0, 0x1426e4f60, 0x142735d50, 0x142740fe0, 0x142743340, 0x1427448a0, 0x14275cef0]
MARK = re.compile(r'^// @f4 (0x[0-9a-f]+)', re.M)
def add(t, name):
    d = H.get(name.replace('\\', '/').split('/')[-1])
    for a, ed in (d or {}).items():
        ms = [(m.start(), int(m[1], 16)) for m in MARK.finditer(t)]; b, e = 0, len(t)
        if a: i = [x for _, x in ms].index(a); b = ms[i][0]; e = ms[i + 1][0] if i + 1 < len(ms) else len(t)
        s = t[b:e]
        for old, new, *n in ed:
            if s.count(old) != (n or [1])[0]: raise SystemExit('homes_data.py: %d times in %s %x: %s' % (s.count(old), name, a, old))
            s = s.replace(old, new)
        t = t[:b] + s + t[e:]
    return t
