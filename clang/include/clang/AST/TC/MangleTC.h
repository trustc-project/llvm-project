//===--- MangleTC.cpp - Mangle TC Names --------------------------*- tc -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// Defines generic name mangling support for TC.
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_CLANG_AST_MANGLETC_H
#define LLVM_CLANG_AST_MANGLETC_H

#if ENABLE_TC

#include "clang/AST/ASTContext.h"
#include "clang/AST/Decl.h"
#include "clang/AST/Type.h"
#include "llvm/Support/raw_ostream.h"
#include "clang/AST/TC/DeclTC.h"
#include "clang/AST/DeclTemplate.h"

namespace clang {

class MangleTCContext {
public:
  const ASTContext &Context;
  PrintingPolicy ManglePolicy;

  explicit MangleTCContext(const ASTContext &Context, PrintingPolicy Policy)
      : Context(Context), ManglePolicy(Policy){};

  bool mangleTCName(const NamedDecl *ND, raw_ostream &Out);

  static std::string getTCTypeName(QualType QT, PrintingPolicy &Policy);
  static std::string getTCTemplateArgsName(ArrayRef<TemplateArgument> Args,
                                            PrintingPolicy &Policy);
  static std::string getTCFunctionMangleName(const FunctionDecl *BFD,
                                              PrintingPolicy &Policy);

private:
  std::string getTCMethodMangleName(const TCMethodDecl *BMD);
  std::string getTCDesturctorMangleName(const TCMethodDecl *BMD);

  static std::string getTCArgName(const TemplateArgument &TemplateArg,
                            PrintingPolicy &Policy);
};
} // namespace clang
#endif
#endif