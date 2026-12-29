// f4: template<> class X<...> { } inside a namespace, of a template from outside every namespace (lenient.inc): names in it are looked for where it stands,
// as Visual C++ does. By clang's book such a class belongs to the outside, and names there would hide those of the namespace.
#include "clang/AST/DeclTemplate.h"
using namespace clang;
extern "C" DeclContext *__real__ZN5clang11DeclContext15getLookupParentEv(DeclContext *);
extern "C" DeclContext *__wrap__ZN5clang11DeclContext15getLookupParentEv(DeclContext *C) {
  if (auto *S = dyn_cast<ClassTemplateSpecializationDecl>(C))
    if (S->isExplicitSpecialization() || isa<ClassTemplatePartialSpecializationDecl>(S))
      if (S->getDeclContext()->getRedeclContext()->isTranslationUnit() && S->getLexicalDeclContext()->isNamespace())
        return S->getLexicalDeclContext();
  return __real__ZN5clang11DeclContext15getLookupParentEv(C);
}
