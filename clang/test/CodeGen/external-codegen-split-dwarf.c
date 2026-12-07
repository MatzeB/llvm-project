// REQUIRES: x86-registered-target
// UNSUPPORTED: system-windows

// Use LLVM-generated split DWARF assembly to test the external output protocol.
// RUN: %clang --target=x86_64-unknown-linux-gnu -fPIC -g -gdwarf-5 -S -Xclang -split-dwarf-file -Xclang %t.split.dwo %s -o %t.input.s
// RUN: env CODEGEN_ASSEMBLY=%t.input.s CODEGEN_DWO_NAME=%t.split.dwo CODEGEN_EXPECT_DWO_OUTPUT=1 %clang --target=x86_64-unknown-linux-gnu -fPIC -mtls-dialect=gnu2 -g -gdwarf-5 -gsplit-dwarf -fcodegen-executable=%S/Inputs/external-codegen.sh -c %s -o %t.split.o
// RUN: llvm-dwarfdump --debug-info %t.split.o %t.split.dwo | FileCheck %s --check-prefix=SPLIT
// RUN: llvm-readobj --sections %t.split.o | FileCheck %s --check-prefix=MAIN-SECTIONS
// RUN: llvm-readobj --sections %t.split.dwo | FileCheck %s --check-prefix=DWO-SECTIONS

// With single mode the integrated assembler keeps the DWO sections in the object.
// RUN: env CODEGEN_ASSEMBLY=%t.input.s CODEGEN_DWO_NAME=%t.single.o %clang --target=x86_64-unknown-linux-gnu -fPIC -mtls-dialect=gnu2 -g -gdwarf-5 -gsplit-dwarf=single -fcodegen-executable=%S/Inputs/external-codegen.sh -c %s -o %t.single.o
// RUN: llvm-readobj --sections %t.single.o | FileCheck %s --check-prefix=SINGLE-SECTIONS

// -S returns combined assembly and does not request a sidecar from the executable.
// RUN: env CODEGEN_ASSEMBLY=%t.input.s CODEGEN_DWO_NAME=external-codegen-split-dwarf.dwo %clang --target=x86_64-unknown-linux-gnu -fPIC -mtls-dialect=gnu2 -g -gdwarf-5 -gsplit-dwarf -fcodegen-executable=%S/Inputs/external-codegen.sh -S %s -o %t.output.s
// RUN: cmp %t.input.s %t.output.s

// An executable returning ELF must supply both outputs when requested.
// RUN: env CODEGEN_OBJECT=%t.split.o CODEGEN_DWO_OBJECT=%t.split.dwo CODEGEN_DWO_NAME=%t.copy.dwo CODEGEN_EXPECT_DWO_OUTPUT=1 %clang --target=x86_64-unknown-linux-gnu -fPIC -mtls-dialect=gnu2 -g -gdwarf-5 -gsplit-dwarf -fcodegen-executable=%S/Inputs/external-codegen.sh -c %s -o %t.copy.o
// RUN: cmp %t.split.o %t.copy.o
// RUN: cmp %t.split.dwo %t.copy.dwo
// RUN: not env CODEGEN_OBJECT=%t.split.o CODEGEN_DWO_NAME=%t.missing.dwo CODEGEN_EXPECT_DWO_OUTPUT=1 %clang --target=x86_64-unknown-linux-gnu -fPIC -mtls-dialect=gnu2 -g -gdwarf-5 -gsplit-dwarf -fcodegen-executable=%S/Inputs/external-codegen.sh -c %s -o %t.missing.o 2>&1 | FileCheck %s --check-prefix=MISSING
// RUN: not ls %t.missing.dwo

// SPLIT: unit_type = DW_UT_skeleton
// SPLIT-SAME: DWO_id = [[ID:0x[0-9a-f]+]]
// SPLIT: DW_AT_dwo_name {{.*}}.split.dwo
// SPLIT: unit_type = DW_UT_split_compile
// SPLIT-SAME: DWO_id = [[ID]]
// SPLIT: DW_TAG_variable
// SPLIT: DW_AT_name ("value")
// MAIN-SECTIONS: Name: .debug_info (
// MAIN-SECTIONS-NOT: Name: .debug_info.dwo
// DWO-SECTIONS: Name: .debug_info.dwo (
// SINGLE-SECTIONS: Name: .debug_info (
// SINGLE-SECTIONS: Name: .debug_info.dwo (
// MISSING: error: external code generator: could not read executable DWO output

int value = 42;
int from_ir(void) { return value; }
