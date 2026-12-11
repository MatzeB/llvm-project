//===-- ExternalCodeGen.cpp - Run an external code generator -------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "llvm/CodeGen/ExternalCodeGen.h"
#include "CodeGenOptions.h"
#include "llvm/ADT/ScopeExit.h"
#include "llvm/ADT/SmallString.h"
#include "llvm/ADT/Twine.h"
#include "llvm/BinaryFormat/Dwarf.h"
#include "llvm/IR/Module.h"
#include "llvm/MC/MCAsmBackend.h"
#include "llvm/MC/MCAsmInfo.h"
#include "llvm/MC/MCCodeEmitter.h"
#include "llvm/MC/MCContext.h"
#include "llvm/MC/MCObjectFileInfo.h"
#include "llvm/MC/MCObjectWriter.h"
#include "llvm/MC/MCParser/MCAsmParser.h"
#include "llvm/MC/MCParser/MCTargetAsmParser.h"
#include "llvm/MC/MCStreamer.h"
#include "llvm/MC/MCTargetOptions.h"
#include "llvm/MC/TargetRegistry.h"
#include "llvm/Object/ObjectFile.h"
#include "llvm/Support/Error.h"
#include "llvm/Support/FileSystem.h"
#include "llvm/Support/MemoryBuffer.h"
#include "llvm/Support/Path.h"
#include "llvm/Support/Program.h"
#include "llvm/Support/SourceMgr.h"
#include "llvm/Support/ToolOutputFile.h"
#include "llvm/Support/raw_ostream.h"
#include "llvm/Target/TargetMachine.h"

using namespace llvm;

static Error backendError(const Twine &Message) {
  return createStringError(inconvertibleErrorCode(),
                           Twine("external code generator: ") + Message);
}

static Error writeExternalFile(StringRef Path, StringRef Contents) {
  std::error_code EC;
  ToolOutputFile File(Path, EC, sys::fs::OF_None);
  if (EC)
    return backendError(Twine("could not open ") + Path + ": " + EC.message());
  File.os() << Contents;
  if (Path == "-")
    File.os().flush();
  else
    File.os().close();
  if (File.os().has_error()) {
    EC = File.os().error();
    File.os().clear_error();
    return backendError(Twine("could not write ") + Path + ": " + EC.message());
  }
  File.keep();
  return Error::success();
}

StringRef llvm::getRelocationModelName(Reloc::Model Model) {
  switch (Model) {
  case Reloc::Static:
    return "static";
  case Reloc::PIC_:
    return "pic";
  case Reloc::DynamicNoPIC:
    return "dynamic-no-pic";
  case Reloc::ROPI:
    return "ropi";
  case Reloc::RWPI:
    return "rwpi";
  case Reloc::ROPI_RWPI:
    return "ropi-rwpi";
  }
  llvm_unreachable("unknown relocation model");
}

StringRef llvm::getCodeModelName(CodeModel::Model Model) {
  switch (Model) {
  case CodeModel::Tiny:
    return "tiny";
  case CodeModel::Small:
    return "small";
  case CodeModel::Kernel:
    return "kernel";
  case CodeModel::Medium:
    return "medium";
  case CodeModel::Large:
    return "large";
  }
  llvm_unreachable("unknown code model");
}

static Error assemble(std::unique_ptr<MemoryBuffer> Assembly, const Module &M,
                      const TargetMachine &TM, raw_pwrite_stream &OS,
                      raw_pwrite_stream *DwoOS) {
  const Target &T = TM.getTarget();
  const Triple &TT = TM.getTargetTriple();
  const auto &MRI = TM.getMCRegisterInfo();
  const auto &STI = TM.getMCSubtargetInfo();
  const auto *MCII = TM.getMCInstrInfo();
  if (!MCII)
    return backendError("target has no MC instruction info");

  // MCContext reads its target options through MCAsmInfo. Use the same options
  // for MCAsmInfo and the assembler backend, as the standalone assembler does.
  const MCTargetOptions MCOpts = TM.Options.MCOptions;
  std::unique_ptr<MCAsmInfo> MAI(T.createMCAsmInfo(MRI, TT, MCOpts));
  if (!MAI)
    return backendError("target has no MC assembly info");

  SourceMgr SrcMgr;
  SrcMgr.AddNewSourceBuffer(std::move(Assembly), SMLoc());
  MCContext Ctx(TT, *MAI, MRI, STI, &SrcMgr);
  std::unique_ptr<MCObjectFileInfo> MOFI(T.createMCObjectFileInfo(
      Ctx, TM.isPositionIndependent(), TM.getCodeModel() == CodeModel::Large));
  Ctx.setObjectFileInfo(MOFI.get());
  Ctx.setDwarfFormat((M.isDwarf64() || MCOpts.Dwarf64) ? dwarf::DWARF64
                                                       : dwarf::DWARF32);
  if (unsigned Version = M.getDwarfVersion())
    Ctx.setDwarfVersion(Version);

  std::unique_ptr<MCAsmBackend> Backend(T.createMCAsmBackend(STI, MRI, MCOpts));
  std::unique_ptr<MCCodeEmitter> Emitter(T.createMCCodeEmitter(*MCII, Ctx));
  if (!Backend || !Emitter)
    return backendError("target cannot assemble to an object file");

  auto Writer = DwoOS ? Backend->createDwoObjectWriter(OS, *DwoOS)
                      : Backend->createObjectWriter(OS);
  std::unique_ptr<MCStreamer> Streamer(T.createMCObjectStreamer(
      TT, Ctx, std::move(Backend), std::move(Writer), std::move(Emitter), STI));
  std::unique_ptr<MCAsmParser> Parser(
      createMCAsmParser(SrcMgr, Ctx, *Streamer, *MAI));
  std::unique_ptr<MCTargetAsmParser> TargetParser(
      T.createMCAsmParser(STI, *Parser, *MCII));
  if (!TargetParser)
    return backendError("target has no integrated assembly parser");
  Parser->setTargetParser(*TargetParser);
  if (Parser->Run(/*NoInitialTextSection=*/false))
    return backendError("could not assemble executable output");
  return Error::success();
}

static Error checkELFObject(MemoryBufferRef Buffer, const Triple &TT) {
  auto Object = object::ObjectFile::createObjectFile(Buffer);
  if (!Object)
    return backendError(Twine("invalid object: ") +
                        toString(Object.takeError()));
  if (!(*Object)->isELF() || !(*Object)->isRelocatableObject() ||
      (*Object)->getArch() != TT.getArch() ||
      (*Object)->isLittleEndian() != TT.isLittleEndian())
    return backendError(
        "output is not a relocatable ELF object for the target");
  return Error::success();
}

Error llvm::runExternalCodeGen(StringRef Path, const Module &M,
                               const TargetMachine &TM,
                               CodeGenFileType FileType, raw_pwrite_stream &OS,
                               raw_pwrite_stream *DwoOS) {
  const Triple &TT = TM.getTargetTriple();
  if (!TT.isOSBinFormatELF())
    return backendError("only ELF targets are supported");

  auto Executable = sys::findProgramByName(Path);
  if (!Executable)
    return backendError(Twine(Path) + ": " + Executable.getError().message());

  SmallString<128> Directory;
  if (auto EC = sys::fs::createUniqueDirectory("clang-codegen", Directory))
    return backendError(Twine("could not create temporary directory: ") +
                        EC.message());
  auto RemoveDirectory =
      scope_exit([&] { sys::fs::remove_directories(Directory); });
  SmallString<128> IRPath(Directory), OutputPath(Directory);
  sys::path::append(IRPath, "module.ll");
  sys::path::append(OutputPath, "output");
  {
    std::error_code EC;
    raw_fd_ostream IR(IRPath, EC);
    if (EC)
      return backendError(Twine("could not open temporary IR file: ") +
                          EC.message());
    M.print(IR, nullptr);
    IR.close();
    if (IR.has_error()) {
      EC = IR.error();
      IR.clear_error();
      return backendError(Twine("could not write temporary IR file: ") +
                          EC.message());
    }
  }

  const std::string CodeModelArg =
      Twine("-mcmodel=").concat(getCodeModelName(TM.getCodeModel())).str();
  const std::string RelocationArg =
      Twine("-mrelocation-model=")
          .concat(getRelocationModelName(TM.getRelocationModel()))
          .str();
  SmallVector<StringRef, 32> Args = {
      *Executable,
      CodeModelArg,
      RelocationArg,
      TM.useTLSDESC() ? "-mtls-dialect=gnu2" : "-mtls-dialect=gnu",
      TM.useEmulatedTLS() ? "-femulated-tls" : "-fno-emulated-tls",
  };
  if (TM.Options.FunctionSections)
    Args.push_back("-function-sections");
  if (TM.Options.DataSections)
    Args.push_back("-data-sections");
  if (!TM.Options.UniqueSectionNames)
    Args.push_back("-unique-section-names=false");

  const TargetOptions &Options = TM.Options;
  if (Options.EmitAddrsig)
    Args.push_back("-addrsig");
  if (!Options.UseInitArray)
    Args.push_back("-use-ctors");
  if (Options.NoZerosInBSS)
    Args.push_back("-nozero-initialized-in-bss");
  if (Options.EmitStackSizeSection)
    Args.push_back("-stack-size-section");
  if (Options.BBAddrMap)
    Args.push_back("-basic-block-address-map");
  if (Options.UniqueBasicBlockSectionNames)
    Args.push_back("-unique-basic-block-section-names");
  if (Options.EmitCallGraphSection)
    Args.push_back("-call-graph-section");
  if (Options.SeparateNamedSections)
    Args.push_back("-separate-named-sections");
  if (Options.EnableStaticDataPartitioning)
    Args.push_back("-partition-static-data-sections");
  if (TT.isX86() && TM.getMCAsmInfo().getOutputAssemblerDialect() == 1)
    Args.push_back("-x86-asm-syntax=intel");

  const auto &CGOpts = cl::LibraryOptionsContext::get<CodeGenOptions>(
      Options.MCOptions.LibraryOptions);
  switch (CGOpts.function_splitting.value_or(Options.FunctionSplitting)) {
  case FunctionSplittingMode::None:
    Args.push_back("-function-splitting=none");
    break;
  case FunctionSplittingMode::All:
    Args.push_back("-function-splitting=all");
    break;
  case FunctionSplittingMode::BBSectionsOnly:
    break;
  }

  std::string LoopAlignmentArg;
  if (Options.LoopAlignment) {
    LoopAlignmentArg =
        (Twine("-align-loops=") + Twine(Options.LoopAlignment)).str();
    Args.push_back(LoopAlignmentArg);
  }
  std::string BBSectionsArg;
  switch (Options.BBSections) {
  case BasicBlockSection::None:
    break;
  case BasicBlockSection::All:
    Args.push_back("-basic-block-sections=all");
    break;
  case BasicBlockSection::List: {
    if (!Options.BBSectionsFuncListBuf)
      return backendError("missing basic block sections list");
    SmallString<128> ListPath(Directory);
    sys::path::append(ListPath, "bb-sections.txt");
    if (Error E = writeExternalFile(ListPath,
                                    Options.BBSectionsFuncListBuf->getBuffer()))
      return E;
    BBSectionsArg = (Twine("-basic-block-sections=") + ListPath).str();
    Args.push_back(BBSectionsArg);
    break;
  }
  case BasicBlockSection::Preset:
    return backendError("preset basic block sections are unsupported");
  }

  SmallString<128> StackUsagePath(Directory);
  std::string StackUsageArg;
  if (!Options.StackUsageFile.empty()) {
    sys::path::append(StackUsagePath, "output.su");
    StackUsageArg = (Twine("-stack-usage-file=") + StackUsagePath).str();
    Args.push_back(StackUsageArg);
  }

  const bool RequireAssembly = FileType == CodeGenFileType::AssemblyFile;
  if (RequireAssembly)
    Args.push_back("-S");
  const auto &DwoName = TM.Options.MCOptions.SplitDwarfFile;
  if (!DwoName.empty())
    Args.append({"-split-dwarf-file", DwoName});
  SmallString<128> DwoPath(Directory);
  if (DwoOS) {
    sys::path::append(DwoPath, "output.dwo");
    Args.append({"-split-dwarf-output", DwoPath});
  }
  Args.append({IRPath, "-o", OutputPath});

  std::string Message;
  // Keep the compiler's stdout available for its own output.
  const std::optional<StringRef> Redirects[] = {StringRef(), StringRef(),
                                                std::nullopt};
  int Status =
      sys::ExecuteAndWait(*Executable, Args, std::nullopt, Redirects,
                          /*SecondsToWait=*/0, /*MemoryLimit=*/0, &Message);
  if (Status != 0)
    return backendError(Twine(Path) + " failed (status " + Twine(Status) + ")" +
                        (Message.empty() ? "" : ": ") + Message);

  auto Output = MemoryBuffer::getFile(OutputPath);
  if (!Output)
    return backendError(Twine("could not read executable output: ") +
                        Output.getError().message());

  std::unique_ptr<MemoryBuffer> StackUsage;
  if (!Options.StackUsageFile.empty()) {
    auto Buffer = MemoryBuffer::getFile(StackUsagePath);
    if (!Buffer)
      return backendError(
          Twine("could not read executable stack usage output: ") +
          Buffer.getError().message());
    StackUsage = std::move(*Buffer);
  }

  bool IsELF = (*Output)->getBuffer().starts_with("\177ELF");
  if (IsELF) {
    if (RequireAssembly)
      return backendError(
          "executable returned an ELF object for assembly output");
    if (Error E = checkELFObject((*Output)->getMemBufferRef(), TT))
      return E;
    if (DwoOS) {
      auto Dwo = MemoryBuffer::getFile(DwoPath);
      if (!Dwo)
        return backendError(Twine("could not read executable DWO output: ") +
                            Dwo.getError().message());
      if (Error E = checkELFObject((*Dwo)->getMemBufferRef(), TT))
        return createFileError("executable DWO output", std::move(E));
      *DwoOS << (*Dwo)->getBuffer();
    }
  }

  if (!IsELF && FileType == CodeGenFileType::ObjectFile) {
    if (Error E = assemble(std::move(*Output), M, TM, OS, DwoOS))
      return E;
  } else if (FileType != CodeGenFileType::Null)
    OS << (*Output)->getBuffer();

  if (StackUsage)
    return writeExternalFile(Options.StackUsageFile, StackUsage->getBuffer());
  return Error::success();
}
