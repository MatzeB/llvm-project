// REQUIRES: x86-registered-target
// UNSUPPORTED: system-windows
// RUN: %clang --target=x86_64-unknown-linux-gnu -fPIC -mtls-dialect=gnu2 -fcodegen-executable=%S/Inputs/external-codegen.sh -S %s -o - | FileCheck %s --check-prefix=ASM
// RUN: %clang --target=x86_64-unknown-linux-gnu -fPIC -mtls-dialect=gnu2 -fcodegen-executable=%S/Inputs/external-codegen.sh -c %s -o %t.o
// RUN: llvm-readobj --relocations --symbols %t.o | FileCheck %s --check-prefix=OBJ
// RUN: %clang --target=x86_64-unknown-linux-gnu -fPIC -mtls-dialect=gnu2 -Wa,-mrelax-relocations=no -fcodegen-executable=%S/Inputs/external-codegen.sh -c %s -o %t.no-relax.o
// RUN: llvm-readobj --relocations %t.no-relax.o | FileCheck %s --check-prefix=NO-RELAX
// RUN: env CODEGEN_OBJECT=%t.o %clang --target=x86_64-unknown-linux-gnu -fPIC -mtls-dialect=gnu2 -fcodegen-executable=%S/Inputs/external-codegen.sh -c %s -o %t.copy.o
// RUN: cmp %t.o %t.copy.o
// RUN: not %clang --target=x86_64-unknown-linux-gnu -fPIC -mtls-dialect=gnu2 -fcodegen-executable=%S/Inputs/external-codegen.sh -DBAD_ASM -c %s -o %t.bad.o 2>&1 | FileCheck %s --check-prefix=BAD
// RUN: not %clang --target=x86_64-unknown-linux-gnu -fcodegen-executable=%t.missing -c %s -o %t.bad.o 2>&1 | FileCheck %s --check-prefix=FAIL
// RUN: %clang --target=x86_64-unknown-linux-gnu -fcodegen-executable=%t.missing -emit-llvm -S %s -o - | FileCheck %s --check-prefix=IR
// RUN: env CODEGEN_SECTION_FLAGS="-function-sections" %clang --target=x86_64-unknown-linux-gnu -fPIC -mtls-dialect=gnu2 -ffunction-sections -fcodegen-executable=%S/Inputs/external-codegen.sh -c %s -o %t.function-sections.o
// RUN: env CODEGEN_SECTION_FLAGS="-data-sections -unique-section-names=false" %clang --target=x86_64-unknown-linux-gnu -fPIC -mtls-dialect=gnu2 -ffunction-sections -fno-function-sections -fdata-sections -fno-unique-section-names -fcodegen-executable=%S/Inputs/external-codegen.sh -c %s -o %t.data-sections.o
// RUN: mkdir -p %t.bin
// RUN: cp -p %S/Inputs/external-codegen.sh %t.bin/external-codegen
// RUN: %clang --target=x86_64-unknown-linux-gnu -B %t.bin -fPIC -mtls-dialect=gnu2 -fcodegen-executable=external-codegen -S %s -o - | FileCheck %s --check-prefix=ASM
// RUN: %clang --target=x86_64-unknown-linux-gnu -B %t.bin -flto=thin -fuse-ld=lld --ld-path=%clang -fno-unique-section-names -nostdlib -fcodegen-executable=external-codegen -### %s 2>&1 | FileCheck %s --check-prefix=LTO

// ASM-NOT: backend stdout
// ASM: .globl from_executable
// ASM-NEXT: from_executable:
// ASM-NEXT: movq foo@GOTPCREL(%rip), %rax
// ASM-NEXT: retq
// OBJ: R_X86_64_REX_GOTPCRELX foo
// OBJ: Name: from_executable
// NO-RELAX: R_X86_64_GOTPCREL foo
// BAD: error: external code generator: could not assemble executable output
// FAIL: error: external code generator: {{.*}}.missing
// IR: define {{.*}} @from_ir(
// LTO: "--lto-codegen-executable={{[^"]*}}.bin/external-codegen"
// LTO-SAME: "-plugin-opt=-unique-section-names=false"

int value = 42;
int from_ir(void) { return value; }
#ifdef BAD_ASM
void invalid_asm(void) {}
#endif
