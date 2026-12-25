//===-- AcslContract.h - Minimal ACSL contract comment support --*- C++ -*-===//
//
// Part of the TrustC project. See https://llvm.org/LICENSE.txt for license
// information.
//
//===----------------------------------------------------------------------===//
//
// This file declares the collector for the supported ACSL annotations found in
// `//@` and `/*@ ... */` comments. The parser lowers the collected clauses to
// verification builtins. The collector is only installed when
// LangOptions::VerifyACSL is set.
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_CLANG_PARSE_ACSLCONTRACT_H
#define LLVM_CLANG_PARSE_ACSLCONTRACT_H

#include "clang/Basic/AcslContractKind.h"
#include "clang/Basic/SourceLocation.h"
#include "clang/Lex/Preprocessor.h"
#include "clang/Lex/Token.h"
#include "llvm/ADT/SmallVector.h"
#include "llvm/ADT/StringRef.h"

namespace clang {

/// The ACSL annotations supported by the minimal contract front-end.
enum class AcslClauseKind { Assert, Admit, Check, Requires, Ensures };

/// One annotation found in an ACSL comment. The expression text is not copied:
/// its location range points into the original source buffer, so the tokens
/// built from it keep the original file locations.
struct AcslClause {
  AcslClauseKind Kind;
  /// Location of the clause keyword; used as the report location of the
  /// generated verification check.
  SourceLocation KeywordLoc;
  /// First character of the clause expression.
  SourceLocation ExprBegin;
  /// One past the last character of the clause expression (the position of the
  /// terminating ';' when present).
  SourceLocation ExprEnd;

  /// The exact source spelling of the clause expression. Kept for the report:
  /// the lowered expression range cannot spell a trailing `\result` or `\null`.
  StringRef Predicate;

  bool isStatement() const {
    return Kind == AcslClauseKind::Assert || Kind == AcslClauseKind::Admit ||
           Kind == AcslClauseKind::Check;
  }
};

class AcslCommentCollector : public CommentHandler {
public:
  bool HandleComment(Preprocessor &PP, SourceRange Comment) override;

  /// Moves every collected clause that starts before \p Loc to \p Out, keeping
  /// source order.
  void takeBefore(SourceLocation Loc, SmallVectorImpl<AcslClause> &Out);

  bool empty() const { return Clauses.empty(); }

  /// Appends the tokens of \p Clause's expression to \p Out, translating the
  /// ACSL-only constructs `\result` and `\old`. Returns false after diagnosing
  /// an unsupported construct.
  static bool buildExprTokens(Preprocessor &PP, const AcslClause &Clause,
                              SmallVectorImpl<Token> &Out);

  /// Appends a synthetic identifier token that carries \p Name but is located
  /// at \p Loc.
  static void appendIdentifierToken(Preprocessor &PP, SmallVectorImpl<Token> &Out,
                                    SourceLocation Loc, StringRef Name);

  /// Appends a synthetic punctuation token located at \p Loc.
  static void appendToken(SmallVectorImpl<Token> &Out, tok::TokenKind Kind,
                          SourceLocation Loc);

  /// Appends the integer literal `0`, the null pointer constant that ACSL
  /// `\null` denotes.
  static void appendNullToken(SmallVectorImpl<Token> &Out, SourceLocation Loc);

private:
  void scanComment(Preprocessor &PP, SourceRange Comment);

  SmallVector<AcslClause, 4> Clauses;
};

} // namespace clang

#endif // LLVM_CLANG_PARSE_ACSLCONTRACT_H
