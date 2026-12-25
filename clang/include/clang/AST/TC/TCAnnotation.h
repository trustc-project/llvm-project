//===- TCAnnotation.h - TC tc annotation source helpers -----*- C++ -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_CLANG_AST_TC_TCANNOTATION_H
#define LLVM_CLANG_AST_TC_TCANNOTATION_H

#if ENABLE_TC

#include "clang/Basic/LLVM.h"
#include "clang/Basic/SourceLocation.h"
#include "llvm/ADT/Optional.h"
#include "llvm/ADT/SmallVector.h"
#include "llvm/ADT/StringRef.h"
#include <string>

namespace clang {

class LangOptions;
class SourceManager;

namespace tc {

struct TCAnnotationText {
  SourceLocation Begin;
  SourceLocation End;
  std::string Text;
};

bool isTCAttributeSpecifier(StringRef Text);

void collectTCAttributesInRange(SourceLocation Begin, SourceLocation End,
                                const SourceManager &SM,
                                const LangOptions &LangOpts,
                                SmallVectorImpl<TCAnnotationText> &Out);

/// Collect the TC attribute specifiers that trail a bodyless declarator:
/// starting one character past \p RParenLoc (the declarator's ')'), consume
/// whitespace, comments, and [[...]] attribute specifiers; the first other
/// character (typically the terminating ';') ends the region. Only
/// [[tc::...]] specifiers inside the region are appended to \p Out.
void collectTrailingTCAttributes(SourceLocation RParenLoc,
                                 const SourceManager &SM,
                                 const LangOptions &LangOpts,
                                 SmallVectorImpl<TCAnnotationText> &Out);

/// Collect the contiguous run of TC attribute specifiers that immediately
/// precede \p StmtBegin, separated from it and from each other only by
/// whitespace and comments, in source order.
void collectLeadingTCAttributes(SourceLocation StmtBegin,
                                const SourceManager &SM,
                                const LangOptions &LangOpts,
                                SmallVectorImpl<TCAnnotationText> &Out);

llvm::Optional<TCAnnotationText>
getTCAttributeStatementEndingAt(SourceLocation SemiLoc, const SourceManager &SM,
                                const LangOptions &LangOpts);

} // namespace tc
} // namespace clang

#endif // ENABLE_TC

#endif // LLVM_CLANG_AST_TC_TCANNOTATION_H
