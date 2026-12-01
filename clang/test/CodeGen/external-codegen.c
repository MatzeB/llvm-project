// REQUIRES: x86-registered-target
// UNSUPPORTED: system-windows
// RUN: %clang --target=x86_64-unknown-linux-gnu -fPIC -mtls-dialect=gnu2 -fcodegen-executable=%S/Inputs/external-codegen.sh -S %s -o - | FileCheck %s --check-prefix=ASM
// RUN: %clang --target=x86_64-unknown-linux-gnu -fPIC -mtls-dialect=gnu2 -fcodegen-executable=%S/Inputs/external-codegen.sh -c %s -o %t.o
// RUN: llvm-readobj --symbols %t.o | FileCheck %s --check-prefix=OBJ
// RUN: env CODEGEN_OBJECT=%t.o %clang --target=x86_64-unknown-linux-gnu -fPIC -mtls-dialect=gnu2 -fcodegen-executable=%S/Inputs/external-codegen.sh -c %s -o %t.copy.o
// RUN: cmp %t.o %t.copy.o
// RUN: not %clang --target=x86_64-unknown-linux-gnu -fPIC -mtls-dialect=gnu2 -fcodegen-executable=%S/Inputs/external-codegen.sh -DBAD_ASM -c %s -o %t.bad.o 2>&1 | FileCheck %s --check-prefix=BAD
// RUN: not %clang --target=x86_64-unknown-linux-gnu -fcodegen-executable=%t.missing -c %s -o %t.bad.o 2>&1 | FileCheck %s --check-prefix=FAIL
// RUN: %clang --target=x86_64-unknown-linux-gnu -fcodegen-executable=%t.missing -emit-llvm -S %s -o - | FileCheck %s --check-prefix=IR
// RUN: mkdir -p %t.resource/bin
// RUN: cp -p %S/Inputs/external-codegen.sh %t.resource/bin/external-codegen
// RUN: %clang --target=x86_64-unknown-linux-gnu -resource-dir %t.resource -fPIC -mtls-dialect=gnu2 -fcodegen-executable=bin/external-codegen -S %s -o - | FileCheck %s --check-prefix=ASM
// RUN: %clang --target=x86_64-unknown-linux-gnu -resource-dir %t.resource -flto=thin -fuse-ld=lld --ld-path=%clang -nostdlib -fcodegen-executable=bin/external-codegen -### %s 2>&1 | FileCheck %s --check-prefix=LTO

// ASM-NOT: backend stdout
// ASM: .globl from_executable
// ASM-NEXT: from_executable:
// ASM-NEXT: retq
// OBJ: Name: from_executable
// BAD: error: external code generator: could not assemble executable output
// FAIL: error: external code generator: {{.*}}.missing
// IR: define {{.*}} @from_ir(
// LTO: "--lto-codegen-executable={{[^"]*}}.resource/bin/external-codegen"

int value = 42;
int from_ir(void) { return value; }
#ifdef BAD_ASM
void invalid_asm(void) {}
#endif
