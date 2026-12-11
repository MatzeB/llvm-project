#!/bin/sh
set -eu

[ "$1" = "-mcmodel=small" ]
[ "$2" = "-mrelocation-model=pic" ]
[ "$3" = "-mtls-dialect=gnu2" ]
[ "$4" = "-fno-emulated-tls" ]
shift 4
section_flags=
while true; do
  case "$1" in
    -function-sections|-data-sections|-unique-section-names=false)
      section_flags="${section_flags:+$section_flags }$1"
      shift
      ;;
    *) break ;;
  esac
done
[ "$section_flags" = "${CODEGEN_SECTION_FLAGS:-}" ]
addrsig=0
seen_list=
seen_report=
extra_flags=
while true; do
  case "$1" in
    -addrsig) addrsig=1 ;;
    -basic-block-sections=all)
      extra_flags="${extra_flags:+$extra_flags }$1"
      ;;
    -basic-block-sections=*)
      list=${1#*=}
      [ "$list" != "$CODEGEN_BB_LIST" ]
      cmp "$CODEGEN_BB_LIST" "$list"
      seen_list=$CODEGEN_BB_LIST
      ;;
    -stack-usage-file=*)
      report=${1#*=}
      [ "$report" != "$CODEGEN_STACK_USAGE" ]
      seen_report=$CODEGEN_STACK_USAGE
      printf 'f\t32\tstatic\n' > "$report"
      ;;
    -use-ctors|-nozero-initialized-in-bss|-stack-size-section|-basic-block-address-map|-unique-basic-block-section-names|-call-graph-section|-separate-named-sections|-partition-static-data-sections|-x86-asm-syntax=intel|-function-splitting=all|-align-loops=64)
      extra_flags="${extra_flags:+$extra_flags }$1"
      ;;
    *) break ;;
  esac
  shift
done
[ "$addrsig" = "${CODEGEN_EXPECT_ADDRSIG:-$addrsig}" ]
[ "$seen_list" = "${CODEGEN_BB_LIST:-}" ]
[ "$seen_report" = "${CODEGEN_STACK_USAGE:-}" ]
[ "$extra_flags" = "${CODEGEN_EXTRA_FLAGS:-}" ]
if [ "$1" = "-S" ]; then
  shift
fi
dwo_output=
if [ "$1" = "-split-dwarf-file" ]; then
  [ "$2" = "$CODEGEN_DWO_NAME" ]
  shift 2
  if [ "$1" = "-split-dwarf-output" ]; then
    [ "$2" != "$CODEGEN_DWO_NAME" ]
    dwo_output=$2
    shift 2
  fi
elif [ -n "${CODEGEN_DWO_NAME:-}" ]; then
  exit 1
fi
if [ -n "${CODEGEN_EXPECT_DWO_OUTPUT:-}" ]; then
  [ -n "$dwo_output" ]
else
  [ -z "$dwo_output" ]
fi
grep -q '@value =' "$1"
grep -q '@from_ir(' "$1"
[ "$2" = "-o" ]

echo "backend stdout"
if grep -q '@invalid_asm(' "$1"; then
  printf 'invalid_mnemonic\n' > "$3"
elif [ -n "${CODEGEN_OBJECT:-}" ]; then
  cp "$CODEGEN_OBJECT" "$3"
  if [ -n "${CODEGEN_DWO_OBJECT:-}" ]; then
    cp "$CODEGEN_DWO_OBJECT" "$dwo_output"
  fi
elif [ -n "${CODEGEN_ASSEMBLY:-}" ]; then
  cp "$CODEGEN_ASSEMBLY" "$3"
else
  printf '.text\n.globl from_executable\nfrom_executable:\n  movq foo@GOTPCREL(%%rip), %%rax\n  retq\n' > "$3"
fi
