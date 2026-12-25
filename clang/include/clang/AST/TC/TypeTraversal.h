//===- TypeTraversal.h - TC type graph queries ------------------*- C++ -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_CLANG_AST_TC_TYPETRAVERSAL_H
#define LLVM_CLANG_AST_TC_TYPETRAVERSAL_H

namespace clang {
class QualType;

/// Whether a value contains a borrow, directly or through aggregate fields and
/// owning pointers. Raw pointers are not owning edges. Recursive records are
/// visited once per query; no result is cached on an incomplete declaration.
bool hasBorrowedSubobject(QualType Type);
} // namespace clang

#endif
