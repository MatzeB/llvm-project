#!/bin/sh
set -eu

[ "$1" = "-mcmodel=small" ]
[ "$2" = "-mrelocation-model=pic" ]
[ "$3" = "-mtls-dialect=gnu2" ]
[ "$4" = "-fno-emulated-tls" ]
shift 4
if [ "$1" = "-S" ]; then
  shift
fi
grep -q '@value =' "$1"
grep -q '@from_ir(' "$1"
[ "$2" = "-o" ]

echo "backend stdout"
if grep -q '@invalid_asm(' "$1"; then
  printf 'invalid_mnemonic\n' > "$3"
elif [ -n "${CODEGEN_OBJECT:-}" ]; then
  cp "$CODEGEN_OBJECT" "$3"
else
  printf '.text\n.globl from_executable\nfrom_executable:\n  movq foo@GOTPCREL(%%rip), %%rax\n  retq\n' > "$3"
fi
