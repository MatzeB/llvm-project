// REQUIRES: lld, x86-registered-target
// UNSUPPORTED: system-windows

// DEFINE: %{backend} = env CG_CLANG=%clang %clang --target=x86_64-linux-gnu -O2 -fPIC -x ir a.o -fthinlto-index=a.o.thinlto.bc -fcodegen-executable=./codegen.sh

// RUN: rm -rf %t && split-file %s %t
// RUN: cd %t
// RUN: chmod +x codegen.sh
// RUN: %clang --target=x86_64-linux-gnu -O2 -g -gdwarf-5 -flto=thin -fPIC -c a.c -o a.o
// RUN: %clang --target=x86_64-linux-gnu -O2 -g -gdwarf-5 -flto=thin -fPIC -c b.c -o b.o
// RUN: ld.lld -pie -e main --thinlto-index-only a.o b.o -o unused

// RUN: %{backend} -c -o standalone.o -gsplit-dwarf -mtls-dialect=gnu2 -mcmodel=medium \
// RUN:   -ffunction-sections -fdata-sections -fno-unique-section-names \
// RUN:   -fno-addrsig -fno-zero-initialized-in-bss -falign-loops=16 \
// RUN:   -fbasic-block-sections=list=sections.txt -masm=intel -mllvm -function-splitting=none
// RUN: FileCheck %s --check-prefixes=IR,IMPORT < main.ll
// RUN: FileCheck %s --check-prefixes=ARGS,STANDALONE --implicit-check-not=-addrsig < main.args
// RUN: llvm-dwarfdump --debug-info standalone.o standalone.dwo | FileCheck %s --check-prefix=SPLIT -DDWO=standalone.dwo

// RUN: %{backend} -S -o standalone.s -gsplit-dwarf
// RUN: FileCheck %s --check-prefix=ASM < main.args
// RUN: %clang --target=x86_64-linux-gnu -O2 -x ir a.o -fthinlto-index=a.o.thinlto.bc \
// RUN:   -c -emit-llvm -fcodegen-executable=./missing -o standalone.bc
// RUN: llvm-dis standalone.bc -o - | FileCheck %s --check-prefixes=IR,IMPORT
// RUN: not %clang --target=x86_64-linux-gnu -O2 -x ir a.o -fthinlto-index=a.o.thinlto.bc \
// RUN:   -c -fcodegen-executable=./missing -o failed.o 2>&1 | FileCheck %s --check-prefix=FAIL
// RUN: not ls failed.o

// RUN: rm main.ll main.args
// RUN: ld.lld -pie -e main --thinlto-distributor=%python --thinlto-distributor-arg=distribute.py \
// RUN:   --thinlto-remote-compiler=%clang --lto-codegen-executable=./codegen.sh \
// RUN:   --mllvm=-addrsig=false --mllvm=-enable-tlsdesc --mllvm=-unique-section-names=false \
// RUN:   --mllvm=-nozero-initialized-in-bss --mllvm=-align-loops=16 \
// RUN:   --lto-basic-block-sections=sections.txt --mllvm=-code-model=medium \
// RUN:   --plugin-opt=-x86-asm-syntax=intel --mllvm=-function-splitting=none \
// RUN:   --plugin-opt=dwo_dir=dwo a.o b.o -o distributed
// RUN: FileCheck %s --check-prefixes=IR,IMPORT < main.ll
// RUN: FileCheck %s --check-prefixes=ARGS,DISTRIBUTED --implicit-check-not=-addrsig < main.args
// RUN: llvm-dwarfdump --debug-info distributed dwo/1.dwo | FileCheck %s --check-prefix=SPLIT -DDWO=dwo/1.dwo
// RUN: llvm-readobj --file-headers dwo/2.dwo | FileCheck %s --check-prefix=ELF

// IR-LABEL: define {{.*}} @main(
// IMPORT-NOT: call {{.*}}@bar
// IMPORT: mul {{.*}}, 3
// IMPORT-NOT: call {{.*}}@bar
// IMPORT: ret i32

// ARGS-DAG: -mcmodel=medium
// ARGS-DAG: -mrelocation-model=pic
// ARGS-DAG: -mtls-dialect=gnu2
// ARGS-DAG: -function-sections
// ARGS-DAG: -data-sections
// ARGS-DAG: -unique-section-names=false
// ARGS-DAG: -nozero-initialized-in-bss
// ARGS-DAG: -align-loops=16
// ARGS-DAG: -basic-block-sections={{.*}}/bb-sections.txt
// ARGS-DAG: -x86-asm-syntax=intel
// ARGS-DAG: -function-splitting=none
// STANDALONE: -split-dwarf-file
// STANDALONE-NEXT: standalone.dwo
// STANDALONE-NEXT: -split-dwarf-output
// STANDALONE-NEXT: {{.*}}/output.dwo
// DISTRIBUTED: -split-dwarf-file
// DISTRIBUTED-NEXT: dwo/1.dwo
// DISTRIBUTED-NEXT: -split-dwarf-output
// DISTRIBUTED-NEXT: {{.*}}/output.dwo

// ASM: -S
// ASM: -split-dwarf-file
// ASM-NOT: -split-dwarf-output
// FAIL: error: external code generator: {{.*}}missing
// SPLIT: unit_type = DW_UT_skeleton
// SPLIT-SAME: DWO_id = [[ID:0x[0-9a-f]+]]
// SPLIT: DW_AT_dwo_name ("[[DWO]]")
// SPLIT: unit_type = DW_UT_split_compile
// SPLIT-SAME: DWO_id = [[ID]]
// ELF: Format: elf64-x86-64

//--- a.c
int bar(int);
int foo(int x) { return bar(x) * 3; }
int main(int argc, char **argv) { return foo(argc); }

//--- b.c
int bar(int x) { return x + 1; }

//--- sections.txt
!main

//--- codegen.sh
#!/bin/sh
set -eu
ir=
out=
dwo=
for arg do
  case "$arg" in
    *.ll) ir=$arg ;;
  esac
done
if grep -q '^define .*@main(' "$ir"; then
  cp "$ir" main.ll
  printf '%s\n' "$@" > main.args
fi
while [ "$#" -gt 0 ]; do
  case "$1" in
    -o) out=$2; shift ;;
    -split-dwarf-file) dwo=$2; shift ;;
  esac
  shift
done
if [ -n "$dwo" ]; then
  set -- -Xclang -split-dwarf-file -Xclang "$dwo"
fi
"$CG_CLANG" --target=x86_64-linux-gnu -S -O2 -Xclang -disable-llvm-optzns \
  -fPIC -x ir "$ir" -o "$out" "$@"

//--- distribute.py
import json
import os
import subprocess
import sys

with open(sys.argv[1], encoding="utf-8") as f:
    manifest = json.load(f)
common = manifest["common"]["args"]
assert "sections.txt" in manifest["common"]["inputs"]
os.environ["CG_CLANG"] = common[0]
for job in manifest["jobs"]:
    assert len(job["outputs"]) == 2
    assert job["outputs"][1].endswith(".dwo")
    subprocess.run(common + job["args"], check=True)
    assert all(os.path.isfile(output) for output in job["outputs"])
