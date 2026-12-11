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
