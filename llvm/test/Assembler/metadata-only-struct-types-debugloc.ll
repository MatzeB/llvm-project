; RUN: llvm-as < %s | llvm-dis -o %t.ll
; RUN: FileCheck %s < %t.ll
; RUN: llvm-as %t.ll -disable-output

; Each struct is reachable through a different debug metadata root.
; CHECK-DAG: %Inst = type { i8 }
; CHECK-DAG: %Variable = type { i8 }
; CHECK-DAG: %ValueLoc = type { i8 }
; CHECK-DAG: %LabelLoc = type { i8 }
; CHECK-DAG: !DITemplateValueParameter({{.*}}value: %Inst { i8 1 })
; CHECK-DAG: !DITemplateValueParameter({{.*}}value: %Variable { i8 2 })
; CHECK-DAG: !DITemplateValueParameter({{.*}}value: %ValueLoc { i8 3 })
; CHECK-DAG: !DITemplateValueParameter({{.*}}value: %LabelLoc { i8 4 })

%Inst = type { i8 }
%Variable = type { i8 }
%ValueLoc = type { i8 }
%LabelLoc = type { i8 }

define void @f() !dbg !5 {
    #dbg_value(i32 0, !11, !DIExpression(), !6)
    #dbg_value(i32 0, !16, !DIExpression(), !17)
    #dbg_label(!23, !24)
  ret void, !dbg !7
}

!llvm.dbg.cu = !{!0}
!llvm.module.flags = !{!2}

!0 = distinct !DICompileUnit(language: DW_LANG_C_plus_plus_20, file: !1, emissionKind: FullDebug)
!1 = !DIFile(filename: "debugloc.cpp", directory: "/")
!2 = !{i32 2, !"Debug Info Version", i32 3}
!3 = !DISubroutineType(types: !4)
!4 = !{null}
!5 = distinct !DISubprogram(name: "f", scope: !1, file: !1, line: 1, type: !3, spFlags: DISPFlagDefinition, unit: !0)
!6 = !DILocation(line: 2, scope: !5)

; The instruction's location is scoped to an inlined template.
!7 = !DILocation(line: 3, scope: !8, inlinedAt: !6)
!8 = distinct !DISubprogram(name: "inst", scope: !1, file: !1, line: 3, type: !3, spFlags: DISPFlagDefinition, unit: !0, templateParams: !9)
!9 = !{!10}
!10 = !DITemplateValueParameter(name: "N", type: !15, value: %Inst { i8 1 })

; The variable's type is reachable only through its debug record.
!11 = !DILocalVariable(name: "variable", scope: !5, file: !1, line: 2, type: !12)
!12 = distinct !DICompositeType(tag: DW_TAG_structure_type, name: "Variable", file: !1, size: 8, templateParams: !13)
!13 = !{!14}
!14 = !DITemplateValueParameter(name: "N", type: !15, value: %Variable { i8 2 })
!15 = !DIBasicType(name: "char", size: 8, encoding: DW_ATE_signed_char)

; Only the record's location names the intermediate inlined template.
!16 = !DILocalVariable(name: "value", scope: !19, file: !1, line: 4, type: !15)
!17 = !DILocation(line: 4, scope: !19, inlinedAt: !18)
!18 = !DILocation(line: 5, scope: !20, inlinedAt: !6)
!19 = distinct !DISubprogram(name: "inner", scope: !1, file: !1, line: 4, type: !3, spFlags: DISPFlagDefinition, unit: !0)
!20 = distinct !DISubprogram(name: "value_loc", scope: !1, file: !1, line: 5, type: !3, spFlags: DISPFlagDefinition, unit: !0, templateParams: !21)
!21 = !{!22}
!22 = !DITemplateValueParameter(name: "N", type: !15, value: %ValueLoc { i8 3 })

; A label record has a separate inlined-at chain.
!23 = !DILabel(scope: !19, name: "label", file: !1, line: 6)
!24 = !DILocation(line: 6, scope: !19, inlinedAt: !25)
!25 = !DILocation(line: 7, scope: !26, inlinedAt: !6)
!26 = distinct !DISubprogram(name: "label_loc", scope: !1, file: !1, line: 7, type: !3, spFlags: DISPFlagDefinition, unit: !0, templateParams: !27)
!27 = !{!28}
!28 = !DITemplateValueParameter(name: "N", type: !15, value: %LabelLoc { i8 4 })
