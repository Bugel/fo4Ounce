// @f4 0x1401fbf00
namespace f4m_1401fbf00 {
class NiPoint3 {
public:
  float x, y, z;
  float SquaredLength() const { return x * x + y * y + z * z; }
};
class ExtraDataList {
public:
  bool GetBendableSplineInfo(float *, float *, NiPoint3 *, bool *) const;
};
class RefHandleBase {
public:
  virtual ~RefHandleBase();
  virtual void DeleteThis();
  long refCount;
  void Release() {
    long count = _InterlockedExchangeAdd(&refCount, -1) - 1;
    if (!(count & 0x3ff))
      DeleteThis();
  }
};
class TESObjectREFR {
public:
  char formData[0x20];
  RefHandleBase handle;
  char referenceState[0xd0];
  ExtraDataList *spExtraList;
  bool IsSpline() const;
};
struct ReferenceHandle;
extern bool FUN_14000ab60(ReferenceHandle &, TESObjectREFR *&);
template <class T> class NiPointer {
public:
  T *ptr;
  explicit NiPointer(T *retained) : ptr(retained) {}
  NiPointer(const NiPointer &p) : ptr(p.ptr) {
    if (ptr)
      _InterlockedIncrement(&ptr->handle.refCount);
  }
  ~NiPointer() {
    if (ptr)
      ptr->handle.Release();
  }
};
struct ReferenceHandle {
  unsigned value;
  ReferenceHandle(const ReferenceHandle &other) : value(other.value) {}
};
inline NiPointer<TESObjectREFR> Resolve(ReferenceHandle &h) {
  TESObjectREFR *result = 0;
  FUN_14000ab60(h, result);
  return NiPointer<TESObjectREFR>(result);
}
extern bool FUN_1402009a0(ReferenceHandle, ReferenceHandle, unsigned);
extern bool DAT_1458df5ea;
extern unsigned char DAT_1458df5ee;
extern unsigned DAT_1458df5fc;
extern ReferenceHandle DAT_1458df96c, DAT_1458dfdb4, DAT_1458dfdb8;
extern float DAT_1436dbd20;
extern "C" int f4_place_in_red;   // port/src/f4_place.c: fo4_options.txt place_in_red = on
namespace Workshop {
// src: PC_PDB_2019 0x1401fbf00
bool IsSplineValid(const TESObjectREFR *apRefr) {
  if (f4_place_in_red) DAT_1458df5ea = false;   // PORT: wires may go through things
  DAT_1458df5ee = DAT_1458df5ea ? 3 : 1;
  if (apRefr && apRefr->IsSpline() && !DAT_1458df5ea) {
    const NiPointer<TESObjectREFR> &spcurrentItem = Resolve(DAT_1458df96c);
    bool current = spcurrentItem.ptr && spcurrentItem.ptr == apRefr &&
                   spcurrentItem.ptr->IsSpline();
    if (current && FUN_1402009a0(DAT_1458dfdb4, DAT_1458dfdb8, DAT_1458df5fc)) {
      DAT_1458df5ee = 8;
    } else {
      NiPoint3 pthalfExtents;
      apRefr->spExtraList->GetBendableSplineInfo(0, 0, &pthalfExtents, 0);
      float squaredLength = pthalfExtents.SquaredLength();
      if (!f4_place_in_red && 4.0f * squaredLength > DAT_1436dbd20 * DAT_1436dbd20) {
        DAT_1458df5ee = 6;
      } else if (current) {
        NiPointer<TESObjectREFR> spfirstWireTarget = Resolve(DAT_1458dfdb4);
        NiPointer<TESObjectREFR> spwireTarget = Resolve(DAT_1458dfdb8);
        if (!spfirstWireTarget.ptr || spfirstWireTarget.ptr == spwireTarget.ptr)
          DAT_1458df5ee = 2;
      }
    }
  }
  return DAT_1458df5ee == 1;
}
} // namespace Workshop
}   // namespace f4m_1401fbf00
