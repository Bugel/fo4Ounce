# The game's functions are declared in f4_decomp in ways that are the same thing on x64 only: a result of 16 bytes, for example, is there a pointer in the first
# argument, and some units write it as that pointer, others as a struct. clang's ARM rules treat the two differently (x0 and x1, or x8). So for the target
# aarch64-pc-windows-msvc this clang sorts arguments and results by the rules of 64-bit Windows on x86: a struct of 1, 2, 4 or 8 bytes is a number, any other a
# pointer to a copy; a result of any other size goes to where the first argument points (the second, when there is a "this").
# createWindowsAArch64TargetCodeGenInfo(CodeGenModule&, AArch64ABIKind) -> createWinX86_64TargetCodeGenInfo(CodeGenModule&, X86AVXABILevel::None)
.text
.globl __wrap__ZN5clang7CodeGen37createWindowsAArch64TargetCodeGenInfoERNS0_13CodeGenModuleENS0_14AArch64ABIKindE
__wrap__ZN5clang7CodeGen37createWindowsAArch64TargetCodeGenInfoERNS0_13CodeGenModuleENS0_14AArch64ABIKindE:
    xorl %edx, %edx
    jmp _ZN5clang7CodeGen32createWinX86_64TargetCodeGenInfoERNS0_13CodeGenModuleENS0_14X86AVXABILevelE
.section .note.GNU-stack,"",@progbits
