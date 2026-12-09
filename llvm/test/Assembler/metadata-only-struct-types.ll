; RUN: opt -S %s -o %t.ll
; RUN: FileCheck %s < %t.ll
; RUN: llvm-as %t.ll -o %t.bc
; RUN: llvm-dis %t.bc -o - | llvm-as | llvm-dis | FileCheck %s

; The compile unit has no reference back to the subprogram, so the function's
; debug attachment is the only way to reach the template argument constant.
; CHECK-DAG: %struct.Lit = type { [4 x i8] }
; CHECK-DAG: %struct.Global = type { i32 }
; CHECK-DAG: %struct.IFunc = type { i8 }
; CHECK-DAG: !DITemplateValueParameter(name: "N", type: !{{[0-9]+}}, value: %struct.Lit { [4 x i8] c"abc\00" })
; CHECK-DAG: !{%struct.Global { i32 42 }}
; CHECK-DAG: !{%struct.IFunc { i8 7 }}

%struct.Lit = type { [4 x i8] }
%struct.Global = type { i32 }
%struct.IFunc = type { i8 }

@g = global i32 0, !custom !8
@indirect = ifunc void (), ptr @resolve, !custom !10

define ptr @resolve() {
  ret ptr @f
}

define void @f() !dbg !4 {
  ret void
}

!llvm.dbg.cu = !{!0}
!llvm.module.flags = !{!9}

!0 = distinct !DICompileUnit(language: DW_LANG_C_plus_plus_20, file: !1, emissionKind: FullDebug)
!1 = !DIFile(filename: "test.cpp", directory: "/")
!2 = !DISubroutineType(types: !3)
!3 = !{null}
!4 = distinct !DISubprogram(name: "f", scope: !1, file: !1, line: 1, type: !2, spFlags: DISPFlagDefinition, unit: !0, templateParams: !5)
!5 = !{!6}
!6 = !DITemplateValueParameter(name: "N", type: !7, value: %struct.Lit { [4 x i8] c"abc\00" })
!7 = !DICompositeType(tag: DW_TAG_structure_type, name: "Lit", file: !1, size: 32)
!8 = !{%struct.Global { i32 42 }}
!9 = !{i32 2, !"Debug Info Version", i32 3}
!10 = !{%struct.IFunc { i8 7 }}
