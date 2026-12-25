//===-- AcslContractKind.h - Kinds of ACSL contract clauses -----*- C++ -*-===//
//
// Part of the TrustC project. See https://llvm.org/LICENSE.txt for license
// information.
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_CLANG_BASIC_ACSLCONTRACTKIND_H
#define LLVM_CLANG_BASIC_ACSLCONTRACTKIND_H

namespace clang {

/// Kinds of ACSL function contract clauses, as stored in the Kind argument of
/// AcslContractAttr.
enum class AcslContractKind : unsigned { Requires = 0, Ensures = 1 };

} // namespace clang

#endif // LLVM_CLANG_BASIC_ACSLCONTRACTKIND_H
