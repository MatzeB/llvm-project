//===-- CodeGenExecutable.h - Resolve external codegen paths -*- C++ -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_CLANG_BASIC_CODEGENEXECUTABLE_H
#define LLVM_CLANG_BASIC_CODEGENEXECUTABLE_H

#include "llvm/ADT/SmallString.h"
#include "llvm/ADT/StringRef.h"
#include "llvm/Support/FileSystem.h"
#include "llvm/Support/Path.h"
#include <string>

namespace clang {

/// Prefer an executable shipped in the resource directory. Otherwise the runner
/// uses the original path or searches PATH for a bare executable name.
inline std::string resolveCodeGenExecutablePath(llvm::StringRef Path,
                                                llvm::StringRef ResourceDir) {
  if (Path.empty() || ResourceDir.empty() || llvm::sys::path::is_absolute(Path))
    return Path.str();

  llvm::SmallString<128> Candidate(ResourceDir);
  llvm::sys::path::append(Candidate, Path);
  if (llvm::sys::fs::is_regular_file(Candidate) &&
      llvm::sys::fs::can_execute(Candidate) &&
      !llvm::sys::fs::make_absolute(Candidate))
    return std::string(Candidate);
  return Path.str();
}

} // namespace clang

#endif
