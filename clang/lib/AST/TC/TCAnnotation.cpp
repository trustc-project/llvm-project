//===- TCAnnotation.cpp - TC tc annotation source helpers -------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#if ENABLE_TC

#include "clang/AST/TC/TCAnnotation.h"
#include "clang/Basic/SourceManager.h"
#include "llvm/ADT/STLExtras.h"
#include "llvm/ADT/SmallVector.h"
#include <algorithm>
#include <cassert>
#include <utility>

using namespace clang;

namespace {

bool getSpellingFileOffset(SourceLocation Loc, const SourceManager &SM,
                           FileID &FID, unsigned &Offset) {
  if (Loc.isInvalid())
    return false;

  SourceLocation SpellingLoc = SM.getSpellingLoc(Loc);
  if (SpellingLoc.isInvalid())
    return false;

  FID = SM.getFileID(SpellingLoc);
  if (FID.isInvalid())
    return false;

  Offset = SM.getFileOffset(SpellingLoc);
  return true;
}

bool skipQuoted(StringRef Buffer, size_t &I, char Quote) {
  assert((Quote == '"' || Quote == '\'' || Quote == '`') &&
         "Unexpected quote kind");

  ++I;
  while (I < Buffer.size()) {
    if (Quote != '`' && Buffer[I] == '\\') {
      I += (I + 1 < Buffer.size()) ? 2 : 1;
      continue;
    }
    if (Buffer[I] == Quote) {
      ++I;
      return true;
    }
    ++I;
  }
  return false;
}

void skipLineComment(StringRef Buffer, size_t &I) {
  I += 2;
  while (I < Buffer.size() && Buffer[I] != '\n' && Buffer[I] != '\r')
    ++I;
}

bool skipBlockComment(StringRef Buffer, size_t &I) {
  I += 2;
  while (I + 1 < Buffer.size()) {
    if (Buffer[I] == '*' && Buffer[I + 1] == '/') {
      I += 2;
      return true;
    }
    ++I;
  }
  I = Buffer.size();
  return false;
}

/// True iff Buffer[From, To) contains only whitespace and complete
/// //- or /*...*/ comments.
bool isWhitespaceOrComments(StringRef Buffer, size_t From, size_t To) {
  size_t I = From;
  while (I < To) {
    char C = Buffer[I];
    if (C == ' ' || C == '\t' || C == '\n' || C == '\r' || C == '\f' ||
        C == '\v') {
      ++I;
      continue;
    }
    if (C == '/' && I + 1 < Buffer.size() && Buffer[I + 1] == '/') {
      skipLineComment(Buffer, I);
    } else if (C == '/' && I + 1 < Buffer.size() && Buffer[I + 1] == '*') {
      if (!skipBlockComment(Buffer, I))
        return false;
    } else {
      return false;
    }
    if (I > To)
      return false;
  }
  return I == To;
}

llvm::Optional<size_t> findAttributeSpecifierEnd(StringRef Buffer,
                                                 size_t Begin) {
  if (Begin + 1 >= Buffer.size() || Buffer[Begin] != '[' ||
      Buffer[Begin + 1] != '[')
    return llvm::None;

  size_t I = Begin + 2;
  while (I + 1 < Buffer.size()) {
    if (Buffer[I] == '"' || Buffer[I] == '\'' || Buffer[I] == '`') {
      if (!skipQuoted(Buffer, I, Buffer[I]))
        return llvm::None;
      continue;
    }
    if (Buffer[I] == '/' && Buffer[I + 1] == '/') {
      skipLineComment(Buffer, I);
      continue;
    }
    if (Buffer[I] == '/' && Buffer[I + 1] == '*') {
      if (!skipBlockComment(Buffer, I))
        return llvm::None;
      continue;
    }
    if (Buffer[I] == ']' && Buffer[I + 1] == ']')
      return I + 2;
    ++I;
  }

  return llvm::None;
}

void scanTCAttributes(StringRef Buffer, size_t SearchBegin, size_t SearchEnd,
                      FileID FID, const SourceManager &SM,
                      SmallVectorImpl<tc::TCAnnotationText> &Out) {
  SearchBegin = std::min(SearchBegin, Buffer.size());
  SearchEnd = std::min(SearchEnd, Buffer.size());
  if (SearchBegin >= SearchEnd)
    return;

  SourceLocation FileStart = SM.getLocForStartOfFile(FID);

  size_t I = SearchBegin;
  while (I + 1 < SearchEnd) {
    if (Buffer[I] == '"' || Buffer[I] == '\'' || Buffer[I] == '`') {
      skipQuoted(Buffer, I, Buffer[I]);
      continue;
    }
    if (Buffer[I] == '/' && Buffer[I + 1] == '/') {
      skipLineComment(Buffer, I);
      continue;
    }
    if (Buffer[I] == '/' && Buffer[I + 1] == '*') {
      skipBlockComment(Buffer, I);
      continue;
    }
    if (Buffer[I] == '[' && Buffer[I + 1] == '[') {
      llvm::Optional<size_t> AttrEnd = findAttributeSpecifierEnd(Buffer, I);
      if (!AttrEnd) {
        ++I;
        continue;
      }
      if (*AttrEnd <= SearchEnd) {
        size_t TextBegin = I;
        while (TextBegin > 0 &&
               (Buffer[TextBegin - 1] == ' ' ||
                Buffer[TextBegin - 1] == '\t'))
          --TextBegin;

        StringRef Text = Buffer.slice(TextBegin, *AttrEnd);
        if (tc::isTCAttributeSpecifier(Text)) {
          tc::TCAnnotationText Annotation;
          Annotation.Begin = FileStart.getLocWithOffset(TextBegin);
          Annotation.End = FileStart.getLocWithOffset(*AttrEnd);
          Annotation.Text = Text.str();
          Out.push_back(std::move(Annotation));
        }
      }
      I = *AttrEnd;
      continue;
    }
    ++I;
  }
}

} // namespace

namespace clang {
namespace tc {

bool isTCAttributeSpecifier(StringRef Text) {
  Text = Text.trim();
  if (!Text.startswith("[[") || !Text.endswith("]]"))
    return false;

  Text = Text.drop_front(2).drop_back(2).ltrim();
  if (!Text.consume_front("tc"))
    return false;

  Text = Text.ltrim();
  return Text.startswith("::");
}

void collectTCAttributesInRange(SourceLocation Begin, SourceLocation End,
                                const SourceManager &SM,
                                const LangOptions &LangOpts,
                                SmallVectorImpl<TCAnnotationText> &Out) {
  (void)LangOpts;
  FileID BeginFID, EndFID;
  unsigned BeginOffset, EndOffset;
  if (!getSpellingFileOffset(Begin, SM, BeginFID, BeginOffset) ||
      !getSpellingFileOffset(End, SM, EndFID, EndOffset) ||
      BeginFID != EndFID || BeginOffset >= EndOffset)
    return;

  bool Invalid = false;
  StringRef Buffer = SM.getBufferData(BeginFID, &Invalid);
  if (Invalid)
    return;

  scanTCAttributes(Buffer, BeginOffset, EndOffset, BeginFID, SM, Out);
}

void collectTrailingTCAttributes(SourceLocation RParenLoc,
                                 const SourceManager &SM,
                                 const LangOptions &LangOpts,
                                 SmallVectorImpl<TCAnnotationText> &Out) {
  (void)LangOpts;
  FileID FID;
  unsigned RParenOffset;
  if (!getSpellingFileOffset(RParenLoc, SM, FID, RParenOffset))
    return;

  bool Invalid = false;
  StringRef Buffer = SM.getBufferData(FID, &Invalid);
  if (Invalid || RParenOffset >= Buffer.size())
    return;

  // Find the end of the trailing-attribute region: everything after the ')'
  // that is whitespace, a comment, or a [[...]] attribute specifier. The
  // first other character (typically the terminating ';') stops the scan.
  size_t Begin = RParenOffset + 1;
  size_t I = Begin;
  size_t End = Begin;
  while (I < Buffer.size()) {
    char C = Buffer[I];
    if (C == ' ' || C == '\t' || C == '\n' || C == '\r' || C == '\f' ||
        C == '\v') {
      ++I;
      continue;
    }
    if (C == '/' && I + 1 < Buffer.size() && Buffer[I + 1] == '/') {
      skipLineComment(Buffer, I);
      continue;
    }
    if (C == '/' && I + 1 < Buffer.size() && Buffer[I + 1] == '*') {
      if (!skipBlockComment(Buffer, I))
        break;
      continue;
    }
    if (C == '[' && I + 1 < Buffer.size() && Buffer[I + 1] == '[') {
      llvm::Optional<size_t> AttrEnd = findAttributeSpecifierEnd(Buffer, I);
      if (!AttrEnd)
        break;
      I = *AttrEnd;
      End = I;
      continue;
    }
    break;
  }

  scanTCAttributes(Buffer, Begin, End, FID, SM, Out);
}

void collectLeadingTCAttributes(SourceLocation StmtBegin,
                                const SourceManager &SM,
                                const LangOptions &LangOpts,
                                SmallVectorImpl<TCAnnotationText> &Out) {
  (void)LangOpts;
  FileID FID;
  unsigned BeginOffset;
  if (!getSpellingFileOffset(StmtBegin, SM, FID, BeginOffset))
    return;

  bool Invalid = false;
  StringRef Buffer = SM.getBufferData(FID, &Invalid);
  if (Invalid || BeginOffset > Buffer.size())
    return;

  SmallVector<TCAnnotationText, 4> Attrs;
  scanTCAttributes(Buffer, 0, BeginOffset, FID, SM, Attrs);
  if (Attrs.empty())
    return;

  size_t Boundary = BeginOffset;
  size_t First = Attrs.size();
  for (size_t I = Attrs.size(); I > 0; --I) {
    const TCAnnotationText &Attr = Attrs[I - 1];
    if (!isWhitespaceOrComments(Buffer, SM.getFileOffset(Attr.End), Boundary))
      break;
    Boundary = SM.getFileOffset(Attr.Begin);
    First = I - 1;
  }

  for (size_t I = First; I < Attrs.size(); ++I)
    Out.push_back(Attrs[I]);
}

llvm::Optional<TCAnnotationText>
getTCAttributeStatementEndingAt(SourceLocation SemiLoc, const SourceManager &SM,
                                const LangOptions &LangOpts) {
  (void)LangOpts;
  FileID FID;
  unsigned SemiOffset;
  if (!getSpellingFileOffset(SemiLoc, SM, FID, SemiOffset))
    return llvm::None;

  bool Invalid = false;
  StringRef Buffer = SM.getBufferData(FID, &Invalid);
  if (Invalid || SemiOffset >= Buffer.size() || Buffer[SemiOffset] != ';')
    return llvm::None;

  SmallVector<TCAnnotationText, 4> Attrs;
  scanTCAttributes(Buffer, 0, SemiOffset + 1, FID, SM, Attrs);
  for (size_t K = Attrs.size(); K > 0; --K) {
    const TCAnnotationText &Attr = Attrs[K - 1];
    unsigned AttrEnd = SM.getFileOffset(Attr.End);
    if (!isWhitespaceOrComments(Buffer, AttrEnd, SemiOffset))
      continue;

    // Extend backward over the contiguous run of TC attributes that
    // immediately precede this one, separated only by whitespace/comments.
    size_t First = K - 1;
    while (First > 0 &&
           isWhitespaceOrComments(Buffer, SM.getFileOffset(Attrs[First - 1].End),
                                  SM.getFileOffset(Attrs[First].Begin)))
      --First;

    TCAnnotationText Result;
    Result.Begin = Attrs[First].Begin;
    Result.End =
        SM.getLocForStartOfFile(FID).getLocWithOffset(SemiOffset + 1);
    Result.Text =
        Buffer.slice(SM.getFileOffset(Attrs[First].Begin), SemiOffset + 1)
            .str();
    return Result;
  }

  return llvm::None;
}

} // namespace tc
} // namespace clang

#endif // ENABLE_TC
