// NVIDIA's extras: Flex (flying debris), GodraysLib (volumetric light), the HBAO+ ambient occlusion, and marks for its profiler. They need an NVIDIA
// driver for Windows, so they refuse to start and the game goes on without:
//   flexInit fails: NVFlex::Initialize (0x140267d70) sets its "not available" flag 0x1458e11dd, and nothing of Flex is called again.
//   GFSDK_SSAO_CreateContext_D3D11 fails: the game switches its setting off itself (0x141d17460) and uses its own ambient occlusion.
//   GFSDK_GodraysLib_OpenDX fails: the game (0x142878490) does not look at the answer, so its setting bNVGodraysEnable (0x1438c9ef0) is cleared here.
// STUB, all of them: lost are the debris of bullet hits (off by default), the light beams and HBAO+. The graphics side may do the last two itself.
#include "f4_dev.h"
#include <stdlib.h>
#include <string.h>
API int w_flexInit(int version, void *report, int device) { f4_log("Flex: not here, debris is off\n"); return 1; }
API void w_flexShutdown(void) {}
API void *w_flexCreateSolver(int n, int d, uint8_t k) { return NULL; }
API void w_flexDestroySolver(void *s) {}
API void w_flexUpdateSolver(void *s, float dt, int sub, void *timers) {}
API void w_flexSetParams(void *s, const void *p) {}
API void w_flexSetActive(void *s, const int *i, int n, int m) {}
API int w_flexGetActiveCount(void *s) { return 0; }
API void w_flexSetParticles(void *s, const float *p, int n, int m) {}
API void w_flexGetParticles(void *s, float *p, int n, int m) { if (p && n > 0) memset(p, 0, 16 * (size_t)n); }
API void w_flexSetVelocities(void *s, const float *v, int n, int m) {}
API void w_flexGetVelocities(void *s, float *v, int n, int m) { if (v && n > 0) memset(v, 0, 12 * (size_t)n); }
API void w_flexSetPhases(void *s, const int *p, int n, int m) {}
API void w_flexSetRigids(void *s, const int *o, const int *i, const float *r, const float *no, const float *st, const float *ro, const float *tr, int n, int m) {}
API void w_flexGetRigidTransforms(void *s, float *r, float *t, int m) {}
API void w_flexSetShapes(void *s) {}
API void w_flexGetBounds(void *s, float *lo, float *hi, int m) { if (lo) memset(lo, 0, 12); if (hi) memset(hi, 0, 12); }
API void *w_flexCreateTriangleMesh(void) { return NULL; }
API void w_flexDestroyTriangleMesh(void *m) {}
API void w_flexUpdateTriangleMesh(void *m, const float *v, const int *i, int nv, int nt, const float *lo, const float *hi, int k) {}
API void *w_flexAlloc(int n) { return aligned_alloc(16, n > 0 ? ((size_t)n + 15) & ~(size_t)15 : 16); }
API void w_flexFree(void *p) { free(p); }
API void w_flexSetFence(void) {}
API void w_flexWaitFence(void) {}
API void w_flexAcquireContext(void) {}
API void w_flexSnapshot(void *s, const char *f) {}
API void w_flexStartRecord(void *s, const char *f) {}
API void w_flexStopRecord(void *s) {}
API void *w_flexExtCreateContainer(void *s, int n) { return NULL; }
API void w_flexExtDestroyContainer(void *c) {}
API void w_flexExtSetForceFields(void *c, const void *f, int n, int m) {}
API void w_flexExtGetParticleData(void *c, void **p, void **v, void **ph, void **n, void **a) { if (p) *p = NULL; if (v) *v = NULL; if (ph) *ph = NULL; if (n) *n = NULL; if (a) *a = NULL; }
API void *w_flexExtCreateRigidFromMesh(void) { return NULL; }
API void w_flexExtDestroyAsset(void *a) {}

#define GODRAYS_ON (*(uint8_t *)(f4_image + 0x38c9ef0))
API int w_GFSDK_GodraysLib_OpenDX(uint32_t version, void **ctx, void *device, uint32_t flags, void *heap) { if (ctx) *ctx = NULL; GODRAYS_ON = 0; f4_log("GodraysLib: not here, NVIDIA's light beams are off\n"); return 1; }
API int w_GFSDK_GodraysLib_Close(void *c) { return 0; }
API int w_GFSDK_GodraysLib_SetDebugMode(void *c, uint32_t m) { return 1; }
API int w_GFSDK_GodraysLib_GetInternalDepth(void *c, void **v) { if (v) *v = NULL; return 1; }
API int w_GFSDK_GodraysLib_BeginAccumulation(void *c) { return 1; }
API int w_GFSDK_GodraysLib_RenderVolume(void *c) { return 1; }
API int w_GFSDK_GodraysLib_EndAccumulation(void *c) { return 1; }
API int w_GFSDK_GodraysLib_ApplyLighting(void *c) { return 1; }
API int w_GFSDK_SSAO_CreateContext_D3D11(void *device, void **ctx, const void *heap) { if (ctx) *ctx = NULL; return 1; }
API int w_nvtxRangePushA(const char *n) { return 0; }
API int w_nvtxRangePop(void) { return 0; }
