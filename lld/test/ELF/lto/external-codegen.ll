; REQUIRES: x86
; RUN: rm -rf %t.cache
; RUN: opt -module-summary -module-hash %s -o %t.thin.bc
; RUN: ld.lld -shared --thinlto-cache-dir=%t.cache %t.thin.bc -o %t.so
; RUN: not ld.lld -shared --thinlto-cache-dir=%t.cache --lto-codegen-executable=%t.missing %t.thin.bc -o %t.so 2>&1 | FileCheck %s
; RUN: opt %s -o %t.full.bc
; RUN: not ld.lld -shared --lto-codegen-executable=%t.missing %t.full.bc -o %t.so 2>&1 | FileCheck %s
; RUN: not ld.lld -shared --lto-partitions=2 --lto-codegen-executable=%t.missing %t.full.bc -o %t.so 2>&1 | FileCheck %s
; CHECK: error: external code generator: {{.*}}.missing

target triple = "x86_64-unknown-linux-gnu"

define i32 @f() {
  ret i32 42
}
