// f4: which calls of a virtual function go through the table: as Visual C++ 2012 decides it, not as clang does.
//   p->member.f()   a member object: through the table. clang calls f of the member's declared class, because by the C++ rules nothing else can be there; the
//                   game's source here has stand-ins for classes, so that what is there can be another one.
//   x.f()           a variable: direct, in both. (Through the table with F4_NODEVIRT: arm.py's second try, when nobody has f.)
//   f()             on the object itself in its own constructor or destructor: direct (clang takes the table; f4_decomp's classes often leave out some of the
//                   virtual functions, and then its place in the table is wrong: SetShadowMapCount in 1428ca1b0).
// F4_DEVIRT and F4_NOTHIS in the environment switch the first and the last of these off, for comparisons.
#include "clang/AST/DeclCXX.h"
#include "clang/AST/Expr.h"
#include "clang/AST/ExprCXX.h"
#include "clang/AST/GlobalDecl.h"
using namespace clang;
namespace llvm { class Function; } namespace clang { namespace CodeGen { class CGFunctionInfo; } }
static const Decl *Now;   // the function that is being compiled
#define GEN(x) x##_ZN5clang7CodeGen15CodeGenFunction12GenerateCodeENS_10GlobalDeclEPN4llvm8FunctionERKNS0_14CGFunctionInfoE
#define DEV(x) x##_ZN5clang13CXXMethodDecl22getDevirtualizedMethodEPKNS_4ExprEb
extern "C" void GEN(__real_)(void *, GlobalDecl, llvm::Function *, const CodeGen::CGFunctionInfo &);
extern "C" void GEN(__wrap_)(void *C, GlobalDecl D, llvm::Function *F, const CodeGen::CGFunctionInfo &I) { const Decl *Was = Now; Now = D.getDecl(); GEN(__real_)(C, D, F, I); Now = Was; }
extern "C" CXXMethodDecl *DEV(__real_)(CXXMethodDecl *, const Expr *, bool);
extern "C" CXXMethodDecl *DEV(__wrap_)(CXXMethodDecl *M, const Expr *Base, bool Kext) {
  if (!Base) return DEV(__real_)(M, Base, Kext);
  const Expr *I = Base->IgnoreParenImpCasts();
  if (isa<CXXThisExpr>(I) && Now && (isa<CXXConstructorDecl>(Now) || isa<CXXDestructorDecl>(Now)) && !getenv("F4_NOTHIS"))
    if (const CXXRecordDecl *C = I->getType()->getPointeeCXXRecordDecl())
      if (CXXMethodDecl *R = M->getCorrespondingMethodInClass(C)) if (!R->isPureVirtual()) return R;
  if (!getenv("F4_DEVIRT")) {
    const Expr *B = Base->getBestDynamicClassTypeExpr();
    if (getenv("F4_NODEVIRT") && !B->isPRValue()) return nullptr;
    if (isa<MemberExpr>(B) || isa<MemberExpr>(I) && !I->getType()->isPointerType()) return nullptr;
    if (auto *BO = dyn_cast<BinaryOperator>(B)) if (BO->isPtrMemOp()) return nullptr;
  }
  return DEV(__real_)(M, Base, Kext);
}
