// f4: a destructor sets the object's function table first, also when its body is empty, as Visual C++ does it. clang leaves that out (CanSkipVTablePointerInitialization), since by the
// rules nobody looks at the object afterwards. f4_decomp's source does: `p->X::~X();' is its way to write X's table into an object (141cd8710, 11,000 places).
#include "clang/AST/DeclCXX.h"
using namespace clang;
#define TB(x) x##_ZNK5clang12FunctionDecl14hasTrivialBodyEv
extern "C" bool TB(__real_)(const FunctionDecl *);
extern "C" bool TB(__wrap_)(const FunctionDecl *F) { if (isa<CXXDestructorDecl>(F) && cast<CXXDestructorDecl>(F)->getParent()->isDynamicClass()) return false; return TB(__real_)(F); }

// f4: `operator new(size_t, void*)' of the file's own, with a body that does something else than `return p;', is called like any other function. clang takes the signature for the
// standard's and builds the object at p itself: `new ((void*)&pool) T' in 14014e590 is a request to the game's memory manager, and p is the manager.
#include "clang/AST/Expr.h"
#include "clang/AST/Stmt.h"
#define PL(x) x##_ZNK5clang12FunctionDecl33isReservedGlobalPlacementOperatorEv
extern "C" bool PL(__real_)(const FunctionDecl *);
extern "C" bool PL(__wrap_)(const FunctionDecl *F) {
  if (!PL(__real_)(F)) return false;
  const Stmt *B = F->getBody(); auto *C = B ? dyn_cast<CompoundStmt>(B) : nullptr; if (!C) return true;
  for (const Stmt *S : C->body()) {
    if (isa<NullStmt>(S)) continue;
    auto *R = dyn_cast<ReturnStmt>(S); if (!R) return false; if (!R->getRetValue()) return true;
    auto *D = dyn_cast<DeclRefExpr>(R->getRetValue()->IgnoreParenCasts()); return D && isa<ParmVarDecl>(D->getDecl());
  }
  return true;
}

// f4: `data[f()]': the rules leave open what comes first (until C++17). clang reads data before the call, Visual C++ after it, and f4_decomp's `data[AddUninitialized(...)] = x' counts on
// that, for the call moves the array (142811e30). With a call in the index and none in the base the two are given the other way round, as f()[data], which is the same place.
#include "clang/AST/RecursiveASTVisitor.h"
#include "clang/Basic/SourceManager.h"
#include "clang/Sema/Sema.h"
#include <cstdlib>
namespace { struct Calls : RecursiveASTVisitor<Calls> { bool Any = false; bool VisitCallExpr(CallExpr *C) { if (!C->getBuiltinCallee()) Any = true; return !Any; } bool VisitCXXConstructExpr(CXXConstructExpr *) { return true; } }; }
static bool calls(Expr *E) { if (!E) return false; Calls C; C.TraverseStmt(E); return C.Any; }
#define SUB(x) x##_ZN5clang4Sema23ActOnArraySubscriptExprEPNS_5ScopeEPNS_4ExprENS_14SourceLocationEN4llvm15MutableArrayRefIS4_EES5_
extern "C" ExprResult SUB(__real_)(Sema *, Scope *, Expr *, SourceLocation, MultiExprArg, SourceLocation);
extern "C" ExprResult SUB(__wrap_)(Sema *S, Scope *C, Expr *B, SourceLocation L, MultiExprArg A, SourceLocation R) {
  Expr *I = A.size() == 1 ? A[0] : nullptr;
  if (B && I && !B->getType().isNull() && !I->getType().isNull() && !B->isTypeDependent() && !I->isTypeDependent() && !B->hasPlaceholderType() && !I->hasPlaceholderType() && B->getType()->isPointerType() && I->getType()->isIntegralOrEnumerationType() && !getenv("F4_BASEFIRST") && calls(I) && !calls(B)) {
    if (getenv("F4_SUBSCRIPTS")) llvm::errs() << "F4 subscript " << S->getSourceManager().getPresumedLoc(L).getLine() << "\n";
    Expr *X[1] = {B}; return SUB(__real_)(S, C, I, L, MultiExprArg(X, 1), R);
  }
  return SUB(__real_)(S, C, B, L, A, R);
}
