//===-- AcslContract.cpp - Minimal ACSL contract comment support -----------===//
//
// Part of the TrustC project. See https://llvm.org/LICENSE.txt for license
// information.
//
//===----------------------------------------------------------------------===//

#include "clang/Parse/AcslContract.h"
#include "clang/Basic/DiagnosticParse.h"
#include "clang/Basic/SourceManager.h"
#include "clang/Lex/Lexer.h"
#include "llvm/ADT/StringRef.h"

using namespace clang;

namespace {

bool lookupAcslKeyword(StringRef Name, AcslClauseKind &Kind) {
  if (Name == "assert") {
    Kind = AcslClauseKind::Assert;
    return true;
  }
  if (Name == "admit") {
    Kind = AcslClauseKind::Admit;
    return true;
  }
  if (Name == "check") {
    Kind = AcslClauseKind::Check;
    return true;
  }
  if (Name == "requires") {
    Kind = AcslClauseKind::Requires;
    return true;
  }
  if (Name == "ensures") {
    Kind = AcslClauseKind::Ensures;
    return true;
  }
  return false;
}

bool isIdentifierStart(char C) {
  return (C >= 'a' && C <= 'z') || (C >= 'A' && C <= 'Z') || C == '_';
}

bool isIdentifierChar(char C) {
  return isIdentifierStart(C) || (C >= '0' && C <= '9');
}

bool isSpace(char C) { return C == ' ' || C == '\t' || C == '\n' || C == '\r'; }

/// Returns the position of the ';' terminating the clause that starts at \p P,
/// skipping string and character literals and bracketed sub-expressions.
const char *findClauseSemicolon(const char *P, const char *E) {
  int Depth = 0;
  while (P < E) {
    const char C = *P;
    if (C == '"' || C == '\'') {
      const char Quote = C;
      ++P;
      while (P < E) {
        if (*P == '\\') {
          P += 2;
          continue;
        }
        if (*P == Quote) {
          ++P;
          break;
        }
        ++P;
      }
      continue;
    }
    if (C == '(' || C == '[' || C == '{')
      ++Depth;
    else if (C == ')' || C == ']' || C == '}')
      Depth = Depth > 0 ? Depth - 1 : 0;
    else if (C == ';' && Depth == 0)
      return P;
    ++P;
  }
  return nullptr;
}

/// Returns the position of the first `\` construct that is not one of the
/// supported ACSL terms, or nullptr. String and character literals are
/// skipped; \p Name receives the offending spelling including the backslash.
const char *findUnsupportedAcslConstruct(const char *P, const char *E,
                                         StringRef &Name) {
  while (P < E) {
    const char C = *P;
    if (C == '"' || C == '\'') {
      const char Quote = C;
      ++P;
      while (P < E) {
        if (*P == '\\') {
          P += 2;
          continue;
        }
        if (*P == Quote) {
          ++P;
          break;
        }
        ++P;
      }
      continue;
    }
    if (C != '\\') {
      ++P;
      continue;
    }
    const char *Start = P++;
    if (P >= E || !isIdentifierStart(*P)) {
      Name = StringRef(Start, 1);
      return Start;
    }
    const char *NameStart = P;
    while (P < E && isIdentifierChar(*P))
      ++P;
    const StringRef Suffix(NameStart, P - NameStart);
    if (Suffix == "result" || Suffix == "old" || Suffix == "null")
      continue;
    Name = StringRef(Start, P - Start);
    return Start;
  }
  return nullptr;
}

/// Expands an object-like macro in a contract expression. Reinjected contract
/// tokens are not macro-expanded by the caching lexer, so object-like macros
/// are expanded here. Function-like macros are handled on the normal path.
bool expandObjectMacro(Preprocessor &PP, const Token &Tok,
                       SmallVectorImpl<Token> &Out, unsigned Depth = 0) {
  if (Depth > 32)
    return false;
  const IdentifierInfo *II = Tok.getIdentifierInfo();
  if (!II)
    return false;
  const MacroInfo *MI = PP.getMacroInfo(II);
  if (!MI || MI->isFunctionLike())
    return false;
  for (const Token &T : MI->tokens()) {
    Token Copy = T;
    Copy.setLocation(Tok.getLocation());
    if (Copy.is(tok::identifier) && expandObjectMacro(PP, Copy, Out, Depth + 1))
      continue;
    Out.push_back(Copy);
  }
  return true;
}

} // end anonymous namespace

bool AcslCommentCollector::HandleComment(Preprocessor &PP,
                                         SourceRange Comment) {
  scanComment(PP, Comment);
  return false;
}

void AcslCommentCollector::scanComment(Preprocessor &PP, SourceRange Comment) {
  SourceManager &SM = PP.getSourceManager();
  const SourceLocation BeginLoc = Comment.getBegin();
  const SourceLocation EndLoc = Comment.getEnd();
  if (BeginLoc.isMacroID() || EndLoc.isMacroID())
    return; // Annotations produced by macro expansion are not supported.

  bool Invalid = false;
  const char *BufStart = SM.getCharacterData(BeginLoc, &Invalid);
  const char *BufEnd = SM.getCharacterData(EndLoc, &Invalid);
  if (!BufStart || !BufEnd || BufEnd <= BufStart)
    return;

  const char *P = BufStart;
  const char *E = BufEnd;
  if (E - P < 3 || P[0] != '/' || P[2] != '@')
    return; // Not an ACSL comment.
  if (P[1] != '/' && P[1] != '*')
    return;
  const bool IsBlockComment = P[1] == '*';
  P += 3;
  if (IsBlockComment && E - P >= 2 && E[-2] == '*' && E[-1] == '/')
    E -= 2;

  auto loc = [&](const char *Ptr) {
    return BeginLoc.getLocWithOffset(Ptr - BufStart);
  };

  SmallVector<AcslClause, 4> Pending;
  while (P < E) {
    // Skip white space and the '*' that prefixes continuation lines of a
    // block comment.
    while (P < E && (isSpace(*P) || *P == '*'))
      ++P;
    if (P >= E)
      break;

    if (!isIdentifierStart(*P)) {
      PP.Diag(loc(P), diag::err_acsl_expected_keyword);
      return;
    }

    const char *KeywordStart = P;
    while (P < E && isIdentifierChar(*P))
      ++P;
    const StringRef Keyword(KeywordStart, P - KeywordStart);

    AcslClauseKind Kind;
    if (!lookupAcslKeyword(Keyword, Kind)) {
      PP.Diag(loc(KeywordStart), diag::err_acsl_unsupported_clause) << Keyword;
      return;
    }

    const SourceLocation KeywordLoc = loc(KeywordStart);
    while (P < E && isSpace(*P))
      ++P;

    const char *ExprStart = P;
    const char *Semi = findClauseSemicolon(P, E);
    // Scan only this clause.
    const char *Limit = Semi ? Semi : E;
    StringRef BadName;
    if (const char *Bad = findUnsupportedAcslConstruct(P, Limit, BadName)) {
      PP.Diag(loc(Bad), diag::err_acsl_unsupported_construct) << BadName;
      return;
    }
    if (!Semi) {
      PP.Diag(KeywordLoc, diag::err_acsl_expected_semicolon);
      return;
    }

    const char *ExprEnd = Semi;
    while (ExprEnd > ExprStart && isSpace(ExprEnd[-1]))
      --ExprEnd;

    if (ExprEnd <= ExprStart) {
      PP.Diag(KeywordLoc, diag::err_acsl_empty_clause);
      return;
    }

    Pending.push_back({Kind, KeywordLoc, loc(ExprStart), loc(ExprEnd),
                       StringRef(ExprStart, ExprEnd - ExprStart)});
    P = Semi + 1;
  }

  // Commit only after the whole comment scans cleanly; on the first error the
  // whole comment is abandoned.
  Clauses.append(Pending.begin(), Pending.end());
}

void AcslCommentCollector::takeBefore(SourceLocation Loc,
                                      SmallVectorImpl<AcslClause> &Out) {
  if (Clauses.empty())
    return;
  auto It = Clauses.begin();
  while (It != Clauses.end() && It->KeywordLoc < Loc)
    ++It;
  Out.append(Clauses.begin(), It);
  Clauses.erase(Clauses.begin(), It);
}

bool AcslCommentCollector::buildExprTokens(Preprocessor &PP,
                                           const AcslClause &Clause,
                                           SmallVectorImpl<Token> &Out) {
  SourceManager &SM = PP.getSourceManager();
  const FileID FID = SM.getFileID(Clause.ExprBegin);
  const llvm::Optional<llvm::MemoryBufferRef> Buf =
      SM.getBufferOrNone(FID, Clause.ExprBegin);
  if (!Buf || Buf->getBufferSize() == 0) {
    PP.Diag(Clause.KeywordLoc, diag::warn_acsl_ignored)
        << "cannot read the source buffer";
    return false;
  }

  const char *BufStart = Buf->getBufferStart();
  const char *Cur = BufStart + SM.getFileOffset(Clause.ExprBegin);
  const unsigned ExprEndOffset = SM.getFileOffset(Clause.ExprEnd);
  if (ExprEndOffset <= SM.getFileOffset(Clause.ExprBegin))
    return false;

  auto spellingOf = [&](const Token &Tok) {
    return StringRef(BufStart + SM.getFileOffset(Tok.getLocation()),
                     Tok.getLength());
  };

  // Lex in place so the tokens keep their source locations. The end of the
  // expression is enforced on the token offsets because the raw lexer needs
  // the whole buffer.
  Lexer L(SM.getLocForStartOfFile(FID), PP.getLangOpts(), BufStart, Cur,
          Buf->getBufferEnd());
  SmallVector<Token, 16> Raw;
  for (Token Tok;;) {
    L.LexFromRawLexer(Tok);
    if (Tok.is(tok::eof) ||
        SM.getFileOffset(Tok.getLocation()) >= ExprEndOffset)
      break;
    Raw.push_back(Tok);
  }

  // Reinjected tokens are not macro-expanded by the caching lexer.
  const bool ExpandMacros = PP.hasUnreadCachedTokens();

  for (unsigned I = 0; I < Raw.size(); ++I) {
    Token Tok = Raw[I];
    if (Tok.is(tok::raw_identifier))
      PP.LookUpIdentifierInfo(Tok);
    if (!Tok.is(tok::unknown)) {
      if (ExpandMacros && Tok.is(tok::identifier) &&
          expandObjectMacro(PP, Tok, Out))
        continue;
      Out.push_back(Tok);
      continue;
    }

    // A lone backslash introduces an ACSL-only construct: `\result` or
    // `\old(expr)`.
    if (spellingOf(Tok) != "\\" || I + 1 >= Raw.size()) {
      PP.Diag(Clause.KeywordLoc, diag::err_acsl_unsupported_construct)
          << spellingOf(Tok);
      return false;
    }

    const StringRef Name = spellingOf(Raw[I + 1]);
    if (Name == "result") {
      appendIdentifierToken(PP, Out, Tok.getLocation(),
                            "__builtin_acsl_result");
      appendToken(Out, tok::l_paren, Tok.getLocation());
      appendToken(Out, tok::r_paren, Tok.getLocation());
      ++I;
      continue;
    }
    if (Name == "old") {
      appendIdentifierToken(PP, Out, Tok.getLocation(), "__builtin_acsl_old");
      ++I;
      if (I + 1 >= Raw.size() || !Raw[I + 1].is(tok::l_paren)) {
        PP.Diag(Clause.KeywordLoc, diag::err_acsl_old_requires_paren);
        return false;
      }
      continue;
    }
    if (Name == "null") {
      appendNullToken(Out, Tok.getLocation());
      ++I;
      continue;
    }
    PP.Diag(Clause.KeywordLoc, diag::err_acsl_unsupported_construct)
        << ("\\" + Name).str();
    return false;
  }

  return !Out.empty();
}

void AcslCommentCollector::appendIdentifierToken(
    Preprocessor &PP, SmallVectorImpl<Token> &Out, SourceLocation Loc,
    StringRef Name) {
  Token Tok;
  Tok.startToken();
  Tok.setKind(tok::identifier);
  Tok.setIdentifierInfo(PP.getIdentifierInfo(Name));
  Tok.setLocation(Loc);
  Out.push_back(Tok);
}

void AcslCommentCollector::appendToken(SmallVectorImpl<Token> &Out,
                                       tok::TokenKind Kind,
                                       SourceLocation Loc) {
  Token Tok;
  Tok.startToken();
  Tok.setKind(Kind);
  Tok.setLocation(Loc);
  Out.push_back(Tok);
}

void AcslCommentCollector::appendNullToken(SmallVectorImpl<Token> &Out,
                                           SourceLocation Loc) {
  // `\null` is a null pointer constant, which `0` denotes in C.
  static const char Zero[] = "0";
  Token Tok;
  Tok.startToken();
  Tok.setKind(tok::numeric_constant);
  Tok.setLocation(Loc);
  Tok.setLength(1);
  Tok.setLiteralData(Zero);
  Out.push_back(Tok);
}
