//===-- ExternalCodeGen.h - LLVM code generation executable runner
//------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_CODEGEN_EXTERNALCODEGEN_H
#define LLVM_CODEGEN_EXTERNALCODEGEN_H

#include "llvm/ADT/StringRef.h"
#include "llvm/Support/CodeGen.h"
#include "llvm/Support/Compiler.h"

namespace llvm {
class Error;
class Module;
class TargetMachine;
class raw_pwrite_stream;

LLVM_ABI StringRef getCodeModelName(CodeModel::Model Model);
LLVM_ABI StringRef getRelocationModelName(Reloc::Model Model);

LLVM_ABI Error runExternalCodeGen(StringRef Path, const Module &M,
                                  const TargetMachine &TM,
                                  CodeGenFileType FileType,
                                  raw_pwrite_stream &OS,
                                  raw_pwrite_stream *DwoOS);
} // namespace llvm

#endif
