#!/bin/sh
# clang/build.sh: out/clang/clang-f4x, clang 19 with Visual C++ 2012's class layout (RecordLayoutBuilder.cpp), its virtual calls and name lookup (devirt.cpp, lookup.cpp), the errors it leaves out (cc1_main.cpp, lenient.inc) and
# x64's calling rules (abi.S, dtor.cpp). Linked with the static libraries of libclang-19-dev and with LLVM 19's shared one.
set -e; cd "$(dirname "$0")/.."; L=${LLVM:-/usr/lib/llvm-19}; O=out/clang; mkdir -p $O
F="-std=c++17 -O2 -fno-rtti -fno-exceptions -D_GNU_SOURCE -D__STDC_CONSTANT_MACROS -D__STDC_FORMAT_MACROS -D__STDC_LIMIT_MACROS -DNDEBUG -I$L/include -w"
clang-19 -c clang/abi.S -o $O/abi.o
for f in main driver cc1_main cc1as_main cc1gen_reproducer_main RecordLayoutBuilder devirt lookup dtor; do g++ $F -c clang/$f.cpp -o $O/$f.o & done; wait
for f in main driver cc1_main cc1as_main cc1gen_reproducer_main RecordLayoutBuilder devirt lookup dtor; do [ -s $O/$f.o ] || { echo "clang/$f.cpp did not compile (are clang-19, libclang-19-dev and llvm-19-dev installed?)"; exit 1; }; done
clang++-19 -fuse-ld=lld-19 -Wl,-z,muldefs -Wl,--wrap=_ZN5clang11DeclContext15getLookupParentEv -Wl,--wrap=_ZN5clang13CXXMethodDecl22getDevirtualizedMethodEPKNS_4ExprEb -Wl,--wrap=_ZN5clang4Sema23ActOnArraySubscriptExprEPNS_5ScopeEPNS_4ExprENS_14SourceLocationEN4llvm15MutableArrayRefIS4_EES5_ -Wl,--wrap=_ZN5clang7CodeGen15CodeGenFunction12GenerateCodeENS_10GlobalDeclEPN4llvm8FunctionERKNS0_14CGFunctionInfoE -Wl,--wrap=_ZN5clang7CodeGen37createWindowsAArch64TargetCodeGenInfoERNS0_13CodeGenModuleENS0_14AArch64ABIKindE -Wl,--wrap=_ZNK5clang12FunctionDecl14hasTrivialBodyEv -Wl,--wrap=_ZNK5clang12FunctionDecl33isReservedGlobalPlacementOperatorEv -o $O/clang-f4x $O/abi.o $O/main.o $O/driver.o $O/cc1_main.o $O/cc1as_main.o $O/cc1gen_reproducer_main.o \
  $O/RecordLayoutBuilder.o $O/devirt.o $O/lookup.o $O/dtor.o -Wl,--start-group $L/lib/libclang[A-Z]*.a -Wl,--end-group -L$L/lib -lLLVM-19 -lz -lzstd
