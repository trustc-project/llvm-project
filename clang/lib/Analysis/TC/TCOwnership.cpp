//===- TCOwnership.cpp - Ownership Analysis for Source CFGs -*- TC --*------//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// This file implements TC Ownership analysis for source-level CFGs.
//
//===----------------------------------------------------------------------===//

#if ENABLE_TC

#include "clang/Analysis/Analyses/TC/TCOwnership.h"
#include "clang/AST/StmtVisitor.h"
#include "clang/Analysis/Analyses/TC/TCNullabilityCheck.h"
#include "clang/Analysis/Analyses/UninitializedValues.h"
#include "clang/Analysis/CFG.h"
#include "clang/Analysis/FlowSensitive/DataflowWorklist.h"
#include "llvm/ADT/SetVector.h"
#include "llvm/ADT/SmallPtrSet.h"

using namespace clang;
using namespace std;

namespace {
class OwnershipImpl {
public:
  AnalysisDeclContext &analysisContext;
  ASTContext &ctx;
  llvm::SmallSet<std::string, 10> RequiredFields;
  llvm::DenseMap<const CFGBlock *, Ownership::OwnershipStatus>
      blocksBeginStatus;
  llvm::DenseMap<const CFGBlock *, Ownership::OwnershipStatus> blocksEndStatus;

  Ownership::OwnershipStatus merge(Ownership::OwnershipStatus statsA,
                                   Ownership::OwnershipStatus statsB);

  Ownership::OwnershipStatus runOnBlock(const CFGBlock *block,
                                        Ownership::OwnershipStatus status,
                                        OwnershipDiagReporter &reporter,
                                        bool isDestructor);

  void MaybeSetNull(const CFGBlock *block, const CFGBlock *cur, Ownership::OwnershipStatus &status);

  OwnershipImpl(AnalysisDeclContext &ac, ASTContext &context)
      : analysisContext(ac), ctx(context), blocksBeginStatus(0), blocksEndStatus(0) {}
};

/// Helper struct to represent whether an Expr is checking null-ness
/// or non-null-ness, and stores the pointer expressions being checked.
struct NullCheckInfo {
  llvm::SmallSet<const Expr *, 2> nullCheckedExprs;
  // Only stores expressions checked by syntactic patterns that are
  // determined to be non-null, not the complement set of nullCheckedExprs.
  llvm::SmallSet<const Expr *, 2> presentCheckedExprs;

  /// Analyze the condition expression of an if/while statement, and extract the
  /// pointer expressions being checked for null-ness or non-null-ness.
  /// Callers must ensure TrimCond are called IgnoreParenImpCasts() before.
  NullCheckInfo(const Expr *TrimCond, ASTContext &ctx) {
    // if (p) { /* p is null */ }
    if (const auto *DRE = dyn_cast<DeclRefExpr>(TrimCond)) {
      const Expr *PtrExpr = DRE->IgnoreParenImpCasts();
      presentCheckedExprs.insert(PtrExpr);
      return;
    }
    if (const auto *ME = dyn_cast<MemberExpr>(TrimCond)) {
      const Expr *PtrExpr = ME->IgnoreParenImpCasts();
      presentCheckedExprs.insert(PtrExpr);
      return;
    }

    // if (!p) { ... } else { /* p is null */ }
    if (const auto *UO = dyn_cast<UnaryOperator>(TrimCond)) {
      if (UO->getOpcode() == UO_LNot) {
        const Expr *PtrExpr = UO->getSubExpr()->IgnoreParenImpCasts();
        nullCheckedExprs.insert(PtrExpr);
      }
      return;
    }

    if (const auto *BO = dyn_cast<BinaryOperator>(TrimCond)) {
      auto Opc = BO->getOpcode();
      // if (p == nullptr) { /* p is null */ }
      // if (p != nullptr) { ... } else {  /* p is null */ }
      if (Opc == BO_EQ || Opc == BO_NE) {
        bool NullLHS = BO->getLHS()->isNullExpr(ctx);
        bool NullRHS = BO->getRHS()->isNullExpr(ctx);
        if (NullLHS == NullRHS) {
          // XNOR: not a null check, or both sides are trivially semantic null
          return;
        }
        const Expr *PtrExpr = NullLHS ? BO->getRHS() : BO->getLHS();
        PtrExpr = PtrExpr->IgnoreParenImpCasts();
        if (Opc == BO_EQ) {
          nullCheckedExprs.insert(PtrExpr);
        } else {
          presentCheckedExprs.insert(PtrExpr);
        }
        return;
      }
    }
  }
};
} // namespace

//===----------------------------------------------------------------------===//
// Common static functions.
//===----------------------------------------------------------------------===//

// IsTrackedType judges if the status of a variable needs to be tracked.
// We track 3 kind of variable according to its type:
// 1. the basic owned pointer type such as `int * owned p`
// 2. the struct owned pointer type such as `struct S * owned s`
// 3. the struct type with at least one owned field
// 4. the owned struct type such as `owned struct S`
static bool IsTrackedType(QualType type) {
  // case 1 and case 2
  if (type->isPointerType() && type.isOwnedQualified())
    return true;

  // case 3
  if ((type->isRecordType() && type.getTypePtr()->isOwnedStructureType()) ||
      (type->isRecordType() && type->isMoveSemanticType()))
    return true;

  return false;
}

static llvm::SmallSet<string, 10>
findPrefixStrings(const llvm::SmallSet<string, 10> fieldSet, string prefix) {
  llvm::SmallSet<string, 10> prefixStrings = {};
  for (const auto &str : fieldSet) {
    if (str.compare(0, prefix.size(), prefix) == 0) {
      prefixStrings.insert(str);
    }
  }
  return prefixStrings;
}

static string findMovedParentField(
    string fullFieldName, const llvm::SmallSet<string, 10> &allOwnedFields,
    const llvm::SmallSet<string, 10> &ownedOwnedFields,
    const llvm::SmallSet<string, 10> &nullOwnedFields) {
  while (!fullFieldName.empty() &&
         (fullFieldName.back() == '*' || fullFieldName.back() == '.')) {
    fullFieldName.pop_back();
  }

  while (!fullFieldName.empty()) {
    size_t pos = fullFieldName.find_last_of('.');
    if (pos == string::npos) {
      break;
    }
    fullFieldName = fullFieldName.substr(0, pos);
    if (allOwnedFields.count(fullFieldName) &&
        !ownedOwnedFields.count(fullFieldName) &&
        !nullOwnedFields.count(fullFieldName)) {
      return fullFieldName;
    }
  }

  return "";
}

// A field owns both its pointed-to value (p*) and its nested fields (p.f).
// Keep that relationship in one place for null refinement and initialization.
static bool isOwnedSubpath(llvm::StringRef Path, llvm::StringRef Parent) {
  return Path.startswith(Parent) && Path.size() > Parent.size() &&
         (Path[Parent.size()] == '.' || Path[Parent.size()] == '*');
}

static llvm::SmallSet<string, 10>
findOwnedSubpaths(const llvm::SmallSet<string, 10> &Fields,
                  llvm::StringRef Parent) {
  llvm::SmallSet<string, 10> Result;
  for (const auto &Field : Fields)
    if (isOwnedSubpath(Field, Parent))
      Result.insert(Field);
  return Result;
}

static void eraseOwnedSubtree(llvm::SmallSet<string, 10> &Fields,
                              llvm::StringRef Parent) {
  auto Children = findOwnedSubpaths(Fields, Parent);
  Fields.erase(Parent.str());
  for (const auto &Child : Children)
    Fields.erase(Child);
}

static unsigned getIndex(Ownership::Status S) {
  int value = static_cast<int>(S);
  unsigned bitIndex = 0;
  while ((value & 1) == 0) {
    value = value >> 1;
    bitIndex++;
  }
  return bitIndex;
}

/// A source-level place. Keep field selections and dereferences distinct while
/// reading the AST, including equivalent p->f and (*p).f spellings. The legacy
/// field-set representation is produced only at the transfer-function boundary.
struct OwnedAccessPath {
  struct Projection {
    const FieldDecl *Field = nullptr; // nullptr denotes a dereference.
  };
  const DeclRefExpr *Base = nullptr;
  llvm::SmallVector<Projection, 8> Projections;

  static OwnedAccessPath get(const Expr *Expression) {
    OwnedAccessPath Result;
    while (Expression) {
      Expression = Expression->IgnoreParenImpCasts();
      if (const auto *Reference = dyn_cast<DeclRefExpr>(Expression)) {
        if (isa<VarDecl>(Reference->getDecl()))
          Result.Base = Reference;
        break;
      }
      if (const auto *Member = dyn_cast<MemberExpr>(Expression)) {
        const auto *Field = dyn_cast<FieldDecl>(Member->getMemberDecl());
        if (!Field)
          break;
        Result.Projections.push_back({Field});
        if (Member->isArrow())
          Result.Projections.push_back({});
        Expression = Member->getBase();
        continue;
      }
      const auto *Unary = dyn_cast<UnaryOperator>(Expression);
      if (!Unary || Unary->getOpcode() != UO_Deref)
        break;
      Result.Projections.push_back({});
      Expression = Unary->getSubExpr();
    }
    std::reverse(Result.Projections.begin(), Result.Projections.end());
    return Result;
  }

  string fieldName() const {
    string Result;
    for (unsigned I = 0; I < Projections.size(); ++I) {
      if (const FieldDecl *Field = Projections[I].Field) {
        if (!Result.empty())
          Result += ".";
        Result += Field->getNameAsString();
      } else if (I + 1 == Projections.size() || !Projections[I + 1].Field) {
        Result += "*";
      }
    }
    return Result;
  }
};

static pair<const Expr *, string> getMemberFullField(const MemberExpr *ME) {
  OwnedAccessPath Path = OwnedAccessPath::get(ME);
  return {Path.Base ? static_cast<const Expr *>(Path.Base) : ME->getBase(),
          Path.fieldName()};
}

static string moveAsterisksToFront(string str) {
  size_t asterisk_pos = str.find_last_not_of('*');
  if (asterisk_pos != string::npos) {
    string asterisks = str.substr(asterisk_pos + 1);
    str.erase(asterisk_pos + 1);
    str.insert(0, asterisks);
  }
  return str;
}

static string concatFields(const VarDecl *VD,
                           const llvm::SmallSet<string, 10> &fields) {
  string contactedFields = "";
  size_t count = 0;
  for (const string &element : fields) {
    if (count++ != 0) {
      contactedFields += ", ";
    }
    if (VD->getType()->isPointerType() &&
        !VD->getType()->getPointeeType().getCanonicalType()->isRecordType()) {
      contactedFields = contactedFields + element + VD->getNameAsString();
    } else {
      contactedFields =
          contactedFields +
          moveAsterisksToFront(VD->getNameAsString() + "." + element);
    }
    if (count > 8) {
      break;
    }
  }
  if (count == 0) {
    contactedFields += "*" + VD->getNameAsString();
  }
  if (count < fields.size()) {
    contactedFields += "...";
  }
  if (count > 1) {
    contactedFields += " are";
  } else {
    contactedFields += " is";
  }
  return contactedFields;
}

static string concatUnmovedFields(const VarDecl *VD,
                                  const llvm::SmallSet<string, 10> &ownedFields,
                                  const llvm::SmallSet<string, 10> &allFields) {
  llvm::SmallSet<string, 10> unmovedFields;
  for (const auto &field : allFields) {
    if (!ownedFields.count(field)) {
      unmovedFields.insert(field);
    }
  }
  return concatFields(VD, unmovedFields);
}

//===----------------------------------------------------------------------===//
// Operations and queries on OwnershipStatus.
//===----------------------------------------------------------------------===//

bool Ownership::OwnershipStatus::empty() const {
  return OPSStatus.empty() && OPSAllOwnedFields.empty() &&
         OPSOwnedOwnedFields.empty() && SStatus.empty() &&
         SAllOwnedFields.empty() && SOwnedOwnedFields.empty() &&
         NullOwnedFields.empty() && BOPStatus.empty() &&
         BOPAllOwnedFields.empty() && BOPOwnedOwnedFields.empty();
}

Ownership::OwnershipStatus OwnershipImpl::merge(Ownership::OwnershipStatus A,
                                                Ownership::OwnershipStatus B) {
  if (A.empty())
    return B;
  if (B.empty())
    return A;

  auto MergeStatus = [](auto &Destination, const auto &Source) {
    for (const auto &Entry : Source) {
      auto It = Destination.find(Entry.first);
      if (It == Destination.end())
        Destination.insert(Entry);
      else
        It->second |= Entry.second;
    }
  };
  auto MergeFields = [](auto &Destination, const auto &Source) {
    for (const auto &Entry : Source) {
      auto &Fields = Destination[Entry.first];
      for (const auto &Field : Entry.second)
        Fields.insert(Field);
    }
  };

  // A resource may remain live if it is live on either incoming edge.
  // Known-null facts, unlike live obligations, must hold on both edges.
  auto MergeNull = [&](const auto &StatusA, const auto &StatusB) {
    for (const auto &Entry : StatusB) {
      const VarDecl *VD = Entry.first;
      if (!StatusA.count(VD)) {
        A.NullOwnedFields[VD] = B.NullOwnedFields[VD];
        continue;
      }
      auto &Null = A.NullOwnedFields[VD];
      llvm::SmallVector<string, 8> Remove;
      for (const auto &Field : Null)
        if (!B.NullOwnedFields[VD].count(Field))
          Remove.push_back(Field);
      for (const auto &Field : Remove)
        Null.erase(Field);
    }
  };
  MergeNull(A.OPSStatus, B.OPSStatus);
  MergeNull(A.SStatus, B.SStatus);
  MergeNull(A.BOPStatus, B.BOPStatus);
  MergeStatus(A.OPSStatus, B.OPSStatus);
  MergeStatus(A.SStatus, B.SStatus);
  MergeStatus(A.BOPStatus, B.BOPStatus);
  MergeFields(A.OPSAllOwnedFields, B.OPSAllOwnedFields);
  MergeFields(A.SAllOwnedFields, B.SAllOwnedFields);
  MergeFields(A.BOPAllOwnedFields, B.BOPAllOwnedFields);
  MergeFields(A.OPSOwnedOwnedFields, B.OPSOwnedOwnedFields);
  MergeFields(A.SOwnedOwnedFields, B.SOwnedOwnedFields);
  MergeFields(A.BOPOwnedOwnedFields, B.BOPOwnedOwnedFields);
  return A;
}

bool Ownership::OwnershipStatus::equals(const OwnershipStatus &V) const {
  return OPSStatus == V.OPSStatus && OPSAllOwnedFields == V.OPSAllOwnedFields &&
         OPSOwnedOwnedFields == V.OPSOwnedOwnedFields && SStatus == V.SStatus &&
         SAllOwnedFields == V.SAllOwnedFields &&
         SOwnedOwnedFields == V.SOwnedOwnedFields &&
         NullOwnedFields == V.NullOwnedFields && BOPStatus == V.BOPStatus &&
         BOPAllOwnedFields == V.BOPAllOwnedFields &&
         BOPOwnedOwnedFields == V.BOPOwnedOwnedFields;
}

bool Ownership::OwnershipStatus::is(const VarDecl *VD, Status S) const {
  if (OPSStatus.count(VD)) {
    auto it = OPSStatus.find(VD);
    llvm::BitVector status = it->second;
    unsigned bitIndex = getIndex(S);
    if (status.test(bitIndex)) {
      status.reset(bitIndex);
      return !status.any();
    }
    return false;
  }

  if (SStatus.count(VD)) {
    auto it = SStatus.find(VD);
    llvm::BitVector status = it->second;
    unsigned bitIndex = getIndex(S);
    if (status.test(bitIndex)) {
      status.reset(bitIndex);
      return !status.any();
    }
    return false;
  }

  if (BOPStatus.count(VD)) {
    auto it = BOPStatus.find(VD);
    llvm::BitVector status = it->second;
    unsigned bitIndex = getIndex(S);
    if (status.test(bitIndex)) {
      status.reset(bitIndex);
      return !status.any();
    }
    return false;
  }

  return false;
}

bool Ownership::OwnershipStatus::has(const VarDecl *VD, Status S) const {
  if (OPSStatus.count(VD)) {
    auto it = OPSStatus.find(VD);
    llvm::BitVector status = it->second;
    unsigned bitIndex = getIndex(S);
    if (status.test(bitIndex)) {
      status.reset(bitIndex);
      return status.any();
    }
    return false;
  }

  if (SStatus.count(VD)) {
    auto it = SStatus.find(VD);
    llvm::BitVector status = it->second;
    unsigned bitIndex = getIndex(S);
    if (status.test(bitIndex)) {
      status.reset(bitIndex);
      return status.any();
    }
    return false;
  }

  if (BOPStatus.count(VD)) {
    auto it = BOPStatus.find(VD);
    llvm::BitVector status = it->second;
    unsigned bitIndex = getIndex(S);
    if (status.test(bitIndex)) {
      status.reset(bitIndex);
      return status.any();
    }
    return false;
  }

  return false;
}

bool Ownership::OwnershipStatus::canAssign(const VarDecl *VD) const {
  unsigned uninitIndex = getIndex(Uninitialized);
  unsigned movedIndex = getIndex(Moved);
  unsigned nullIndex = getIndex(Null);
  if (OPSStatus.count(VD)) {
    auto it = OPSStatus.find(VD);
    llvm::BitVector status = it->second;

    if (status.test(uninitIndex)) {
      status.reset(uninitIndex);
    }
    if (status.test(movedIndex)) {
      status.reset(movedIndex);
    }
    if (status.test(nullIndex)) {
      status.reset(nullIndex);
    }
    return !status.any();
  }

  if (BOPStatus.count(VD)) {
    auto it = BOPStatus.find(VD);
    llvm::BitVector status = it->second;

    if (status.test(uninitIndex)) {
      status.reset(uninitIndex);
    }
    if (status.test(movedIndex)) {
      status.reset(movedIndex);
    }
    if (status.test(nullIndex)) {
      status.reset(nullIndex);
    }
    return !status.any();
  }

  return false;
}

namespace {
/// Collect finite ownership obligations. An owning edge at a recursive boundary
/// represents its entire untouched subtree. Expand that edge only when a source
/// expression projects into it; keep at least the immediate obligations of
/// every explicitly accessed object so casts cannot discard an unseen child.
class OwnedFieldCollector {
  const llvm::SmallSet<string, 10> &RequiredFields;
  llvm::SmallPtrSet<const TagDecl *, 16> ActiveRecords;
  llvm::SmallSet<string, 10> Fields;

  bool needsExpansion(llvm::StringRef Path) const {
    for (const auto &Required : RequiredFields)
      if (Required == Path || isOwnedSubpath(Required, Path))
        return true;
    return false;
  }

  void collectPointer(QualType Type, const string &Path) {
    QualType Pointee = Type->getPointeeType().getCanonicalType();
    if (const auto *Record = Pointee->getAs<RecordType>()) {
      if (Pointee->isOwnedStructureType())
        Fields.insert(Path + "*");
      collectRecord(Record, Path);
    } else if (Pointee->isPointerType() && Pointee.isOwnedQualified()) {
      Fields.insert(Path + "*");
      collectPointer(Pointee, Path + "*");
    }
  }

  void collectRecord(const RecordType *Record, const string &Path) {
    const RecordDecl *Definition = Record->getDecl()->getDefinition();
    if (!Definition)
      return;
    const TagDecl *Key = Definition->getCanonicalDecl();
    bool FirstVisit = ActiveRecords.insert(Key).second;
    if (!FirstVisit && !needsExpansion(Path))
      return;

    for (const FieldDecl *Field : Definition->fields()) {
      QualType Type = Field->getType().getCanonicalType();
      if (!IsTrackedType(Type))
        continue;
      string FieldPath = Path.empty() ? Field->getNameAsString()
                                      : Path + "." + Field->getNameAsString();
      if (!Type->isRecordType() || Type->isOwnedStructureType())
        Fields.insert(FieldPath);
      if (Type->isPointerType() && Type.isOwnedQualified())
        collectPointer(Type, FieldPath);
      else if (const auto *Nested = Type->getAs<RecordType>())
        collectRecord(Nested, FieldPath);
    }
    if (FirstVisit)
      ActiveRecords.erase(Key);
  }

public:
  explicit OwnedFieldCollector(const llvm::SmallSet<string, 10> &Required)
      : RequiredFields(Required) {}

  llvm::SmallSet<string, 10> collect(QualType Type) {
    Type = Type.getCanonicalType();
    if (Type->isPointerType()) {
      QualType Pointee = Type->getPointeeType().getCanonicalType();
      if (const auto *Record = Pointee->getAs<RecordType>())
        collectRecord(Record, "");
      else
        collectPointer(Type, "");
    } else if (const auto *Record = Type->getAs<RecordType>()) {
      collectRecord(Record, "");
    }
    return std::move(Fields);
  }
};
} // namespace

void Ownership::OwnershipStatus::init(
    const VarDecl *VD, const llvm::SmallSet<string, 10> &RequiredFields) {
  if (OPSStatus.count(VD) || SStatus.count(VD) || BOPStatus.count(VD))
    return;

  QualType Type = VD->getType().getCanonicalType();
  auto Fields = OwnedFieldCollector(RequiredFields).collect(Type);
  if (!Type->isPointerType()) {
    SAllOwnedFields[VD] = std::move(Fields);
    SStatus[VD] = llvm::BitVector(7, 0);
  } else if (Type->getPointeeType()->isRecordType()) {
    OPSAllOwnedFields[VD] = std::move(Fields);
    OPSStatus[VD] = llvm::BitVector(7, 0);
  } else {
    BOPAllOwnedFields[VD] = std::move(Fields);
    BOPStatus[VD] = llvm::BitVector(7, 0);
  }
  set(VD, Uninitialized);
}

void Ownership::OwnershipStatus::set(const VarDecl *VD, Status S) {
  if (OPSStatus.count(VD)) {
    llvm::BitVector &status = OPSStatus[VD];
    unsigned bitIndex = getIndex(S);
    status.set(bitIndex);
  }

  if (SStatus.count(VD)) {
    llvm::BitVector &status = SStatus[VD];
    unsigned bitIndex = getIndex(S);
    status.set(bitIndex);
  }

  if (BOPStatus.count(VD)) {
    llvm::BitVector &status = BOPStatus[VD];
    unsigned bitIndex = getIndex(S);
    status.set(bitIndex);
  }
}

void Ownership::OwnershipStatus::reset(const VarDecl *VD, Status S) {
  if (OPSStatus.count(VD)) {
    llvm::BitVector &status = OPSStatus[VD];
    unsigned bitIndex = getIndex(S);
    status.reset(bitIndex);
  }

  if (SStatus.count(VD)) {
    llvm::BitVector &status = SStatus[VD];
    unsigned bitIndex = getIndex(S);
    status.reset(bitIndex);
  }

  if (BOPStatus.count(VD)) {
    llvm::BitVector &status = BOPStatus[VD];
    unsigned bitIndex = getIndex(S);
    status.reset(bitIndex);
  }
}

void Ownership::OwnershipStatus::resetAll(const VarDecl *VD) {
  if (OPSStatus.count(VD)) {
    llvm::BitVector &status = OPSStatus[VD];
    for (unsigned index = 0; index < 7; index++)
      status.reset(index);
  }

  if (SStatus.count(VD)) {
    llvm::BitVector &status = SStatus[VD];
    for (unsigned index = 0; index < 7; index++)
      status.reset(index);
  }

  if (BOPStatus.count(VD)) {
    llvm::BitVector &status = BOPStatus[VD];
    for (unsigned index = 0; index < 7; index++)
      status.reset(index);
  }
}

void Ownership::OwnershipStatus::setToOwned(const VarDecl *VD) {
  NullOwnedFields[VD].clear();
  if (OPSStatus.count(VD)) {
    resetAll(VD);
    set(VD, Ownership::Status::Owned);
    OPSOwnedOwnedFields[VD] = OPSAllOwnedFields[VD];
  }

  if (SStatus.count(VD)) {
    resetAll(VD);
    set(VD, Ownership::Status::Owned);
    SOwnedOwnedFields[VD] = SAllOwnedFields[VD];
  }

  if (BOPStatus.count(VD)) {
    resetAll(VD);
    set(VD, Ownership::Status::Owned);
    BOPOwnedOwnedFields[VD] = BOPAllOwnedFields[VD];
  }
}

void Ownership::OwnershipStatus::setToNull(const VarDecl *VD) {
  if (OPSStatus.count(VD)) {
    OPSOwnedOwnedFields[VD].clear();
    resetAll(VD);
    set(VD, Ownership::Status::Null);
  }
  if (BOPStatus.count(VD)) {
    BOPOwnedOwnedFields[VD].clear();
    resetAll(VD);
    set(VD, Ownership::Status::Null);
  }
}

void Ownership::OwnershipStatus::setToNull(const Expr *E) {
  E = E->IgnoreParenImpCasts();
  if (const DeclRefExpr *DRE = dyn_cast<DeclRefExpr>(E)) {
    const VarDecl *VD = dyn_cast<VarDecl>(DRE->getDecl());
    setToNull(VD);
    return;
  }
  if (const MemberExpr *ME = dyn_cast<MemberExpr>(E)) {
    pair<const Expr *, string> memberField = getMemberFullField(ME);
    if (const DeclRefExpr *DRE = dyn_cast<DeclRefExpr>(memberField.first)) {
      const VarDecl *VD = dyn_cast<VarDecl>(DRE->getDecl());
      if (OPSStatus.count(VD)) {
        if (OPSAllOwnedFields[VD].count(memberField.second)) {
          OPSOwnedOwnedFields[VD].erase(memberField.second);
          NullOwnedFields[VD].insert(memberField.second);
          auto allPrefixStrs =
              findOwnedSubpaths(OPSAllOwnedFields[VD], memberField.second);
          for (const string &str : allPrefixStrs) {
            OPSOwnedOwnedFields[VD].erase(str);
            NullOwnedFields[VD].insert(str);
          }
        }
      }
      if (SStatus.count(VD)) {
        if (SAllOwnedFields[VD].count(memberField.second)) {
          SOwnedOwnedFields[VD].erase(memberField.second);
          NullOwnedFields[VD].insert(memberField.second);
          auto allPrefixStrs =
              findOwnedSubpaths(SAllOwnedFields[VD], memberField.second);
          for (const string &str : allPrefixStrs) {
            SOwnedOwnedFields[VD].erase(str);
            NullOwnedFields[VD].insert(str);
          }
        }
      }
    }
  }
  if (const UnaryOperator *UO = dyn_cast<UnaryOperator>(E)) {
    string suffix;
    const Expr *e = UO;
    while (UO->getOpcode() == UO_Deref) {
      if (const ImplicitCastExpr *ICE = dyn_cast<ImplicitCastExpr>(e)) {
        e = ICE->getSubExpr();
      } else if (const UnaryOperator *uo = dyn_cast<UnaryOperator>(e)) {
        UO = uo;
        suffix += "*";
        e = UO->getSubExpr();
      } else {
        break;
      }
    }
    if (const DeclRefExpr *DRE = dyn_cast<DeclRefExpr>(e)) {
      const VarDecl *VD = dyn_cast<VarDecl>(DRE->getDecl());
      if (BOPStatus.count(VD)) {
        if (BOPAllOwnedFields[VD].count(suffix)) {
          BOPOwnedOwnedFields[VD].erase(suffix);
          auto allPrefixStrs =
              findPrefixStrings(BOPAllOwnedFields[VD], suffix + "*");
          for (const string &str : allPrefixStrs) {
            BOPOwnedOwnedFields[VD].erase(str);
          }
          if (BOPAllOwnedFields[VD].size() != BOPOwnedOwnedFields[VD].size()) {
            if (!is(VD, Moved)) {
              resetAll(VD);
              set(VD, PartialMoved);
            }
          }
          if (BOPOwnedOwnedFields[VD].empty()) {
            if (!is(VD, Moved)) {
              resetAll(VD);
              set(VD, AllMoved);
            }
          }
        }
      }
    }
  }
}

string Ownership::OwnershipStatus::collectMovedFields(const VarDecl *VD) {
  llvm::SmallSet<string, 10> allFields, ownedFields;
  if (OPSStatus.count(VD)) {
    allFields = OPSAllOwnedFields[VD];
    ownedFields = OPSOwnedOwnedFields[VD];
  } else if (SStatus.count(VD)) {
    allFields = SAllOwnedFields[VD];
    ownedFields = SOwnedOwnedFields[VD];
  } else if (BOPStatus.count(VD)) {
    allFields = BOPAllOwnedFields[VD];
    ownedFields = BOPOwnedOwnedFields[VD];
  }
  string movedFields = "";
  int count = 0;
  for (const auto &element : allFields) {
    if (ownedFields.count(element) == 0) {
      if (count++ != 0) {
        movedFields += ", ";
      }
      if (VD->getType()->isPointerType() &&
          !VD->getType()->getPointeeType().getCanonicalType()->isRecordType()) {
        movedFields = movedFields + element + VD->getNameAsString();
      } else {
        movedFields = movedFields + moveAsterisksToFront(VD->getNameAsString() +
                                                         "." + element);
      }
    }
  }
  if (count > 1) {
    movedFields += " are";
  } else {
    movedFields += " is";
  }
  return movedFields;
}

SmallVector<OwnershipDiagInfo> Ownership::OwnershipStatus::checkOPSUse(
    const VarDecl *VD, const SourceLocation &Loc, bool isGetAddr, bool isStar, bool isAddrMut) {
  SmallVector<OwnershipDiagInfo> diags;

  // when use ops, we must ensure the variable is owned

  // check the status of the variable
  if (!is(VD, Ownership::Status::Owned)) {
    if (has(VD, Ownership::Status::Moved) || is(VD, Ownership::Status::Moved)) {
      diags.push_back(OwnershipDiagInfo(
          Loc, OwnershipDiagKind::InvalidUseOfMoved, VD->getNameAsString()));
    } else if (is(VD, Ownership::Status::Uninitialized)) {
      diags.push_back(OwnershipDiagInfo(
          Loc, OwnershipDiagKind::InvalidUseOfUninit, VD->getNameAsString()));
    } else if (has(VD, Ownership::Status::Uninitialized)) {
      diags.push_back(
          OwnershipDiagInfo(Loc, OwnershipDiagKind::InvalidUseOfPossiblyUninit,
                            VD->getNameAsString()));
    } else if (is(VD, Ownership::Status::PartialMoved)) {
      diags.push_back(
          OwnershipDiagInfo(Loc, OwnershipDiagKind::InvalidUseOfPartiallyMoved,
                            VD->getNameAsString(), collectMovedFields(VD)));
    } else if (is(VD, Ownership::Status::AllMoved)) {
      diags.push_back(
          OwnershipDiagInfo(Loc, OwnershipDiagKind::InvalidUseOfAllMoved,
                            VD->getNameAsString(), collectMovedFields(VD)));
    }
  }
  if (isAddrMut) {
    if (is(VD, Ownership::Status::Null))
      setToOwned(VD);
  }
  if (!isGetAddr) {
    // change the status to moved
    OPSOwnedOwnedFields[VD].clear();
    resetAll(VD);
    if (!isStar) {
      set(VD, Ownership::Status::Moved);
    } else {
      set(VD, AllMoved);
    }
  }
  if (!isGetAddr)
    NullOwnedFields[VD].clear();
  return diags;
}

SmallVector<OwnershipDiagInfo> Ownership::OwnershipStatus::checkOPSFieldUse(
    const VarDecl *VD, const SourceLocation &Loc, string fullFieldName,
    bool isGetAddr) {
  SmallVector<OwnershipDiagInfo> diags;

  // when assign a field, we check three conditions:
  // 1. the field's parent must be owned
  // 2. the status of VD must not be moved or uninit
  // 3. the field and the field's subfields must be all moved

  // check condition 1
  int index = fullFieldName.length() - 2;
  string current = fullFieldName;
  while (index > 0) {
    if (current[index] == '*') {
      current = current.substr(0, index + 1);
      index--;
    } else {
      size_t pos = current.find_last_of('.');
      if (pos != string::npos) {
        current = current.substr(0, pos);
        index = pos;
      } else {
        break;
      }
    }
    if (OPSAllOwnedFields[VD].count(current) &&
        !OPSOwnedOwnedFields[VD].count(current)) {
      OwnershipDiagKind Kind = is(VD, Uninitialized) || has(VD, Uninitialized)
                                   ? OwnershipDiagKind::InvalidUseOfUninit
                                   : OwnershipDiagKind::InvalidUseOfMoved;
      diags.push_back(OwnershipDiagInfo(
          Loc, Kind,
          moveAsterisksToFront(VD->getNameAsString() + "." + current)));
      break;
    }
  }

  // check condition 2
  if ((is(VD, Moved) || has(VD, Moved)) && diags.empty()) {
    diags.push_back(
        OwnershipDiagInfo(Loc, OwnershipDiagKind::InvalidUseOfMoved,
                          VD->getNameAsString() + "." + fullFieldName));
  }
  if ((is(VD, Uninitialized) || has(VD, Uninitialized)) && diags.empty()) {
    diags.push_back(
        OwnershipDiagInfo(Loc, OwnershipDiagKind::InvalidUseOfUninit,
                          VD->getNameAsString() + "." + fullFieldName));
  }

  // check condition 3
  // if fullFieldName has been moved, report error
  if (OPSAllOwnedFields[VD].count(fullFieldName) &&
      !(OPSOwnedOwnedFields[VD].count(fullFieldName) ||
        NullOwnedFields[VD].count(fullFieldName)) &&
      diags.empty()) {
    diags.push_back(
        OwnershipDiagInfo(Loc, OwnershipDiagKind::InvalidUseOfMoved,
                          VD->getNameAsString() + "." + fullFieldName));
  }
  // calculate the fields with fullFieldName prefix
  llvm::SmallSet<string, 10> allPrefixStrs;
  if (fullFieldName[fullFieldName.size() - 1] == '.') {
     allPrefixStrs = findPrefixStrings(OPSAllOwnedFields[VD], fullFieldName);
  } else {
    allPrefixStrs = findPrefixStrings(OPSAllOwnedFields[VD], fullFieldName + ".");
  }
  auto allPrefixStrsStar =
      findPrefixStrings(OPSAllOwnedFields[VD], fullFieldName + "*");
  for (const auto &elem : allPrefixStrsStar) {
    allPrefixStrs.insert(elem);
  }
  llvm::SmallSet<string, 10> ownedPrefixStrs;
  if (fullFieldName[fullFieldName.size() - 1] == '.') {
    ownedPrefixStrs = findPrefixStrings(OPSOwnedOwnedFields[VD], fullFieldName);
  } else {
    ownedPrefixStrs = findPrefixStrings(OPSOwnedOwnedFields[VD], fullFieldName + ".");
  }
  auto ownedPrefixStrsStar =
      findPrefixStrings(OPSOwnedOwnedFields[VD], fullFieldName + "*");
  for (const auto& elem : ownedPrefixStrsStar) {
    ownedPrefixStrs.insert(elem);
  }
  bool HasMovedSubpath = llvm::any_of(allPrefixStrs, [&](const string &Field) {
    return !ownedPrefixStrs.count(Field) && !NullOwnedFields[VD].count(Field);
  });
  if (HasMovedSubpath && diags.empty()) {
    diags.push_back(
        OwnershipDiagInfo(Loc, OwnershipDiagKind::InvalidUseOfPartiallyMoved,
                          VD->getNameAsString(), collectMovedFields(VD)));
  }
  if (!isGetAddr) {
    // change the status of the fields
    OPSOwnedOwnedFields[VD].erase(fullFieldName);
    // remove ownedPrefixStrs from OPSOwnedOwnedFields
    for (const auto &str : ownedPrefixStrs) {
      OPSOwnedOwnedFields[VD].erase(str);
    }
    if (OPSAllOwnedFields[VD].size() != OPSOwnedOwnedFields[VD].size()) {
      if (!is(VD, Ownership::Status::Moved)) {
        resetAll(VD);
        set(VD, Ownership::Status::PartialMoved);
      }
    }
    if (!OPSAllOwnedFields[VD].empty() && OPSOwnedOwnedFields[VD].empty() &&
        !VD->getType()->getPointeeType()->isOwnedStructureType()) {
      if (!is(VD, Ownership::Status::Moved)) {
        resetAll(VD);
        set(VD, Ownership::Status::AllMoved);
      }
    }
  }

  if (!isGetAddr)
    eraseOwnedSubtree(NullOwnedFields[VD], fullFieldName);
  return diags;
}

SmallVector<OwnershipDiagInfo>
Ownership::OwnershipStatus::checkOPSAssign(const VarDecl *VD,
                                           const SourceLocation &Loc) {
  SmallVector<OwnershipDiagInfo> diags;

  // when assign ops, we must ensure the variable is uninit or moved

  // check the status of the variable
  if (!canAssign(VD)) {
    if (has(VD, Ownership::Status::Owned) || is(VD, Ownership::Status::Owned)) {
      diags.push_back(OwnershipDiagInfo(
          Loc, OwnershipDiagKind::InvalidAssignOfOwned, VD->getNameAsString()));
    } else if (is(VD, Ownership::Status::PartialMoved)) {
      diags.push_back(OwnershipDiagInfo(
          Loc, OwnershipDiagKind::InvalidAssignOfPartiallyMoved,
          VD->getNameAsString(), collectMovedFields(VD)));
    } else if (has(VD, Ownership::Status::PartialMoved)) {
      diags.push_back(OwnershipDiagInfo(
          Loc, OwnershipDiagKind::InvalidAssignOfPossiblyPartiallyMoved,
          VD->getNameAsString(), collectMovedFields(VD)));
    } else if (is(VD, AllMoved)) {
      diags.push_back(
          OwnershipDiagInfo(Loc, OwnershipDiagKind::InvalidAssignOfAllMoved,
                            VD->getNameAsString()));
    }
  }
  // change the status to owned
  OPSOwnedOwnedFields[VD] = OPSAllOwnedFields[VD];
  resetAll(VD);
  set(VD, Ownership::Status::Owned);

  return diags;
}

SmallVector<OwnershipDiagInfo>
Ownership::OwnershipStatus::checkOPSAssignStar(const VarDecl *VD,
                                               const SourceLocation &Loc) {
  SmallVector<OwnershipDiagInfo> diags;

  if (!is(VD, AllMoved)) {
    if (has(VD, Ownership::Status::Owned) || is(VD, Ownership::Status::Owned)) {
      diags.push_back(OwnershipDiagInfo(
          Loc, OwnershipDiagKind::InvalidAssignOfOwned, VD->getNameAsString()));
    } else if (is(VD, Ownership::Status::PartialMoved)) {
      diags.push_back(OwnershipDiagInfo(
          Loc, OwnershipDiagKind::InvalidAssignOfPartiallyMoved,
          VD->getNameAsString(), collectMovedFields(VD)));
    } else if (has(VD, Ownership::Status::PartialMoved)) {
      diags.push_back(OwnershipDiagInfo(
          Loc, OwnershipDiagKind::InvalidAssignOfPossiblyPartiallyMoved,
          VD->getNameAsString(), collectMovedFields(VD)));
    }
  }

  if (diags.empty()) {
    OPSOwnedOwnedFields[VD] = OPSAllOwnedFields[VD];
    resetAll(VD);
    set(VD, Owned);
  }
  return diags;
}

SmallVector<OwnershipDiagInfo>
Ownership::OwnershipStatus::checkOPSFieldAssign(const VarDecl *VD,
                                                const SourceLocation &Loc,
                                                string fullFieldName) {
  SmallVector<OwnershipDiagInfo> diags;

  // when assign a field, we check three conditions:
  // 1. the field's parent must be owned
  // 2. the status of VD must not be moved or uninit
  // 3. the field and the field's subfields must be all moved

  // check condition 1
  int index = fullFieldName.length() - 2;
  string current = fullFieldName;
  while (index > 0) {
    if (current[index] == '*') {
      current = current.substr(0, index + 1);
      index--;
    } else {
      size_t pos = current.find_last_of('.');
      if (pos != string::npos) {
        current = current.substr(0, pos);
        index = pos;
      } else {
        break;
      }
    }
    if (OPSAllOwnedFields[VD].count(current) &&
        !OPSOwnedOwnedFields[VD].count(current)) {
      diags.push_back(OwnershipDiagInfo(
          Loc, OwnershipDiagKind::InvalidAssignFieldOfMoved,
          moveAsterisksToFront(VD->getNameAsString() + "." + current)));
      return diags;
    }
  }

  // check condition 2
  if ((is(VD, Moved) || has(VD, Moved)) && diags.empty()) {
    diags.push_back(
        OwnershipDiagInfo(Loc, OwnershipDiagKind::InvalidAssignFieldOfMoved,
                          VD->getNameAsString()));
  }
  if ((is(VD, Uninitialized) || has(VD, Uninitialized)) && diags.empty()) {
    diags.push_back(
        OwnershipDiagInfo(Loc, OwnershipDiagKind::InvalidAssignFieldOfUninit,
                          VD->getNameAsString()));
  }

  // check condition 3
  if (OPSAllOwnedFields[VD].count(fullFieldName) && OPSOwnedOwnedFields[VD].count(fullFieldName) && diags.empty()) {
    diags.push_back(
        OwnershipDiagInfo(Loc, OwnershipDiagKind::InvalidAssignFieldOfOwned,
                          VD->getNameAsString() + "." + fullFieldName));
  }
  // calculate the fields with fullFieldName prefix
  llvm::SmallSet<string, 10> allPrefixStrs;
  if (fullFieldName[fullFieldName.size() - 1] == '.') {
     allPrefixStrs = findPrefixStrings(OPSAllOwnedFields[VD], fullFieldName);
  } else {
    allPrefixStrs = findPrefixStrings(OPSAllOwnedFields[VD], fullFieldName + ".");
  }
  auto allPrefixStrsStar =
      findPrefixStrings(OPSAllOwnedFields[VD], fullFieldName + "*");
  for (const auto &elem : allPrefixStrsStar) {
    allPrefixStrs.insert(elem);
  }
  llvm::SmallSet<string, 10> ownedPrefixStrs;
  if (fullFieldName[fullFieldName.size() - 1] == '.') {
    ownedPrefixStrs = findPrefixStrings(OPSOwnedOwnedFields[VD], fullFieldName);
  } else {
    ownedPrefixStrs = findPrefixStrings(OPSOwnedOwnedFields[VD], fullFieldName + ".");
  }
  auto ownedPrefixStrsStar =
      findPrefixStrings(OPSOwnedOwnedFields[VD], fullFieldName + "*");
  for (const auto &elem : ownedPrefixStrsStar) {
    ownedPrefixStrs.insert(elem);
  }
  if (!ownedPrefixStrs.empty() && diags.empty()) {
    diags.push_back(OwnershipDiagInfo(
        Loc, OwnershipDiagKind::InvalidAssignSubFieldOwned,
        VD->getNameAsString(), concatFields(VD, ownedPrefixStrs)));
  }
  if (!is(VD, Ownership::Status::Moved)) {
    if (OPSAllOwnedFields[VD].count(fullFieldName)) {
      OPSOwnedOwnedFields[VD].insert(fullFieldName);
    }
    // add allPrefixStrs to OPSOwnedOwnedFields
    for (const auto &str : allPrefixStrs) {
      OPSOwnedOwnedFields[VD].insert(str);
    }
  }
  if (OPSAllOwnedFields[VD].size() == OPSOwnedOwnedFields[VD].size()) {
    if (!is(VD, Ownership::Status::Owned) &&
        !is(VD, Ownership::Status::Moved)) {
      resetAll(VD);
      set(VD, Ownership::Status::Owned);
    }
  }
  if (OPSAllOwnedFields[VD].size() != OPSOwnedOwnedFields[VD].size()) {
    if (!is(VD, Ownership::Status::Owned) &&
        !is(VD, Ownership::Status::Moved)) {
      // When OPSOwnedOwnedFields is empty, all owned fields have been moved.
      // This can happen when assigning to a non-owned field (e.g. an int field)
      // after moving out owned fields. Set AllMoved, not PartialMoved.
      if (!OPSAllOwnedFields[VD].empty() && OPSOwnedOwnedFields[VD].empty() &&
          !VD->getType()->getPointeeType()->isOwnedStructureType()) {
        resetAll(VD);
        set(VD, Ownership::Status::AllMoved);
      } else {
        resetAll(VD);
        set(VD, Ownership::Status::PartialMoved);
      }
    }
  }

  return diags;
}

SmallVector<OwnershipDiagInfo> Ownership::OwnershipStatus::checkSUse(
    const VarDecl *VD, const SourceLocation &Loc, bool isGetAddr, bool isAddrMut) {
  SmallVector<OwnershipDiagInfo> diags;

  // owned struct special manipulation
  if (VD->getType().getTypePtr()->isOwnedStructureType()) {
    if (!is(VD, Owned)) {
      if (is(VD, Uninitialized) || has(VD, Uninitialized)) {
        diags.push_back(OwnershipDiagInfo(
            Loc, OwnershipDiagKind::InvalidUseOfUninit, VD->getNameAsString()));
      } else if (is(VD, Moved) || has(VD, Moved)) {
        diags.push_back(OwnershipDiagInfo(
            Loc, OwnershipDiagKind::InvalidUseOfMoved, VD->getNameAsString()));
      }
    }
    if (!isGetAddr) {
      resetAll(VD);
      set(VD, Moved);
    }
  }

  if (llvm::any_of(SAllOwnedFields[VD],
                   [&](const string &Field) {
                     return !SOwnedOwnedFields[VD].count(Field) &&
                            !NullOwnedFields[VD].count(Field);
                   }) &&
      diags.empty()) {
    diags.push_back(OwnershipDiagInfo(Loc, InvalidUseOfPartiallyMoved,
                                      VD->getNameAsString(),
                                      collectMovedFields(VD)));
  }
  if (isAddrMut) {
    if (SAllOwnedFields[VD].size() ==
        SOwnedOwnedFields[VD].size() + NullOwnedFields[VD].size()) {
      for (const auto &s : NullOwnedFields[VD])
        SOwnedOwnedFields[VD].insert(s);
      NullOwnedFields[VD].clear();
    }
  }
  if (!isGetAddr)
    SOwnedOwnedFields[VD].clear();
  if (!isGetAddr)
    NullOwnedFields[VD].clear();
  return diags;
}

SmallVector<OwnershipDiagInfo> Ownership::OwnershipStatus::checkSFieldUse(
    const VarDecl *VD, const SourceLocation &Loc, string fullFieldName,
    bool isGetAddr) {
  SmallVector<OwnershipDiagInfo> diags;

  // owned struct special manipulation
  if (VD->getType().getTypePtr()->isOwnedStructureType()) {
    if (is(VD, Uninitialized)) {
      diags.push_back(OwnershipDiagInfo(
          Loc, OwnershipDiagKind::InvalidUseOfUninit, VD->getNameAsString()));
    } else if (is(VD, Moved)) {
      diags.push_back(OwnershipDiagInfo(
          Loc, OwnershipDiagKind::InvalidUseOfMoved, VD->getNameAsString()));
    }
  }

  if ((is(VD, Moved) || has(VD, Moved)) && diags.empty()) {
    diags.push_back(
        OwnershipDiagInfo(Loc, OwnershipDiagKind::InvalidUseOfMoved,
                          VD->getNameAsString() + "." + fullFieldName));
  }
  if ((is(VD, Uninitialized) || has(VD, Uninitialized)) && diags.empty()) {
    diags.push_back(
        OwnershipDiagInfo(Loc, OwnershipDiagKind::InvalidUseOfUninit,
                          VD->getNameAsString() + "." + fullFieldName));
  }

  string movedParentField =
      findMovedParentField(fullFieldName, SAllOwnedFields[VD],
                           SOwnedOwnedFields[VD], NullOwnedFields[VD]);
  if (!movedParentField.empty() && diags.empty()) {
    diags.push_back(OwnershipDiagInfo(
        Loc, OwnershipDiagKind::InvalidUseOfMoved,
        moveAsterisksToFront(VD->getNameAsString() + "." + movedParentField)));
  }

  if (SAllOwnedFields[VD].count(fullFieldName) &&
      !(SOwnedOwnedFields[VD].count(fullFieldName) ||
        NullOwnedFields[VD].count(fullFieldName)) &&
      diags.empty()) {
    diags.push_back(
        OwnershipDiagInfo(Loc, OwnershipDiagKind::InvalidUseOfMoved,
                          VD->getNameAsString() + "." + fullFieldName));
  }
  // calculate the fields with fullFieldName prefix
  llvm::SmallSet<string, 10> allPrefixStrs;
  if (fullFieldName[fullFieldName.size() - 1] == '.') {
     allPrefixStrs = findPrefixStrings(SAllOwnedFields[VD], fullFieldName);
  } else {
    allPrefixStrs = findPrefixStrings(SAllOwnedFields[VD], fullFieldName + ".");
  }
  auto allPrefixStrsStar =
      findPrefixStrings(SAllOwnedFields[VD], fullFieldName + "*");
  for (const auto &elem : allPrefixStrsStar) {
    allPrefixStrs.insert(elem);
  }
  llvm::SmallSet<string, 10> ownedPrefixStrs;
  if (fullFieldName[fullFieldName.size() - 1] == '.') {
    ownedPrefixStrs = findPrefixStrings(SOwnedOwnedFields[VD], fullFieldName);
  } else {
    ownedPrefixStrs = findPrefixStrings(SOwnedOwnedFields[VD], fullFieldName + ".");
  }
  auto ownedPrefixStrsStar =
      findPrefixStrings(SOwnedOwnedFields[VD], fullFieldName + "*");
  for (const auto &elem : ownedPrefixStrsStar) {
    ownedPrefixStrs.insert(elem);
  }
  bool HasMovedSubpath = llvm::any_of(allPrefixStrs, [&](const string &Field) {
    return !ownedPrefixStrs.count(Field) && !NullOwnedFields[VD].count(Field);
  });
  if (HasMovedSubpath && diags.empty()) {
    diags.push_back(OwnershipDiagInfo(
        Loc, OwnershipDiagKind::InvalidUseOfPartiallyMoved,
        VD->getNameAsString() + "." + fullFieldName, collectMovedFields(VD)));
  }
  if (!isGetAddr) {
    SOwnedOwnedFields[VD].erase(fullFieldName);
    for (const auto &str : ownedPrefixStrs) {
      SOwnedOwnedFields[VD].erase(str);
    }
  }

  if (!isGetAddr)
    eraseOwnedSubtree(NullOwnedFields[VD], fullFieldName);
  return diags;
}

SmallVector<OwnershipDiagInfo>
Ownership::OwnershipStatus::checkSAssign(const VarDecl *VD,
                                         const SourceLocation &Loc) {
  SmallVector<OwnershipDiagInfo> diags;

  // special handling is required for owned struct: do not check ownership when reassign, for example:
  // @code
  // owned struct S s1 = init();
  // owned struct S s2 = init();
  // s2 = s1; // Ok
  // @endcode
  if (VD->getType().getTypePtr()->isOwnedStructureType()) {
    resetAll(VD);
    set(VD, Owned);
  }
  // when assign a struct, all of its owned fields must be MOVED
  // owned struct does not abide with this rule.
  if (!VD->getType().getTypePtr()->isOwnedStructureType()) {
    if (!SOwnedOwnedFields[VD].empty() && diags.empty()) {
      if (SAllOwnedFields[VD].size() == SOwnedOwnedFields[VD].size()) {
        diags.push_back(
            OwnershipDiagInfo(Loc, OwnershipDiagKind::InvalidAssignOfOwned,
                              VD->getNameAsString()));
      }
    }
  }
  if (!SOwnedOwnedFields[VD].empty() && diags.empty()) {
    if (SAllOwnedFields[VD].size() != SOwnedOwnedFields[VD].size()) {
      diags.push_back(OwnershipDiagInfo(
          Loc, OwnershipDiagKind::InvalidAssignOfPartiallyMoved,
          VD->getNameAsString(), collectMovedFields(VD)));
    }
  }
  SOwnedOwnedFields[VD] = SAllOwnedFields[VD];

  return diags;
}

SmallVector<OwnershipDiagInfo> Ownership::OwnershipStatus::checkSFieldAssign(
    const VarDecl *VD, const SourceLocation &Loc, string fullFieldName) {
  SmallVector<OwnershipDiagInfo> diags;

  // owned struct special manipulation
  if (VD->getType().getTypePtr()->isOwnedStructureType()) {
    if (!is(VD, Owned)) {
      if (is(VD, Uninitialized) || has(VD, Uninitialized)) {
        diags.push_back(OwnershipDiagInfo(
            Loc, OwnershipDiagKind::InvalidAssignFieldOfUninit,
            VD->getNameAsString()));
      } else if (is(VD, Moved) || has(VD, Moved)) {
        diags.push_back(
            OwnershipDiagInfo(Loc, OwnershipDiagKind::InvalidAssignFieldOfMoved,
                              VD->getNameAsString()));
      }
    }
  }

  // when assign a field, we check two conditions:
  // 1. the field's parent must be owned
  // 2. the field and the field's subfields must be all moved

  // check condition 1
  int index = fullFieldName.length() - 2;
  string current = fullFieldName;
  while (index > 0) {
    if (current[index] == '*') {
      current = current.substr(0, index + 1);
      index--;
    } else {
      size_t pos = current.find_last_of('.');
      if (pos != string::npos) {
        current = current.substr(0, pos);
        index = pos;
      } else {
        break;
      }
    }
    if (SAllOwnedFields[VD].count(current) &&
        !SOwnedOwnedFields[VD].count(current) && diags.empty()) {
      diags.push_back(OwnershipDiagInfo(
          Loc, OwnershipDiagKind::InvalidAssignFieldOfMoved,
          moveAsterisksToFront(VD->getNameAsString() + "." + current)));
      return diags;
    }
  }

  // check condition 2
  if (SAllOwnedFields[VD].count(fullFieldName) && SOwnedOwnedFields[VD].count(fullFieldName) && diags.empty()) {
    diags.push_back(OwnershipDiagInfo(
        Loc, OwnershipDiagKind::InvalidAssignFieldOfOwned,
        moveAsterisksToFront(VD->getNameAsString() + "." + fullFieldName)));
  }
  // calculate the fields with fullFieldName prefix
  llvm::SmallSet<string, 10> allPrefixStrs;
  if (fullFieldName[fullFieldName.size() - 1] == '.') {
     allPrefixStrs = findPrefixStrings(SAllOwnedFields[VD], fullFieldName);
  } else {
    allPrefixStrs = findPrefixStrings(SAllOwnedFields[VD], fullFieldName + ".");
  }
  auto allPrefixStrsStar =
      findPrefixStrings(SAllOwnedFields[VD], fullFieldName + "*");
  for (const auto &elem : allPrefixStrsStar) {
    allPrefixStrs.insert(elem);
  }
  llvm::SmallSet<string, 10> ownedPrefixStrs;
  if (fullFieldName[fullFieldName.size() - 1] == '.') {
    ownedPrefixStrs = findPrefixStrings(SOwnedOwnedFields[VD], fullFieldName);
  } else {
    ownedPrefixStrs = findPrefixStrings(SOwnedOwnedFields[VD], fullFieldName + ".");
  }
  auto ownedPrefixStrsStar =
      findPrefixStrings(SOwnedOwnedFields[VD], fullFieldName + "*");
  for (const auto &elem : ownedPrefixStrsStar) {
    ownedPrefixStrs.insert(elem);
  }
  if (!ownedPrefixStrs.empty() && diags.empty()) {
    diags.push_back(OwnershipDiagInfo(
        Loc, OwnershipDiagKind::InvalidAssignSubFieldOwned,
        VD->getNameAsString(), concatFields(VD, ownedPrefixStrs)));
  }
  // change the status of the fields
  if (SAllOwnedFields[VD].count(fullFieldName))
    SOwnedOwnedFields[VD].insert(fullFieldName);
  // add allPrefixStrs to SOwnedOwnedFields
  for (const auto &str : allPrefixStrs) {
    SOwnedOwnedFields[VD].insert(str);
  }

  return diags;
}

SmallVector<OwnershipDiagInfo> Ownership::OwnershipStatus::checkBOPUse(
    const VarDecl *VD, const SourceLocation &Loc, bool isGetAddr, bool isAddrMut) {
  SmallVector<OwnershipDiagInfo> diags;

  // check the status of the variable
  if (!is(VD, Ownership::Status::Owned)) {
    if (has(VD, Ownership::Status::Moved) || is(VD, Ownership::Status::Moved)) {
      diags.push_back(OwnershipDiagInfo(
          Loc, OwnershipDiagKind::InvalidUseOfMoved, VD->getNameAsString()));
    } else if (is(VD, Ownership::Status::Uninitialized)) {
      diags.push_back(OwnershipDiagInfo(
          Loc, OwnershipDiagKind::InvalidUseOfUninit, VD->getNameAsString()));
    } else if (has(VD, Ownership::Status::Uninitialized)) {
      diags.push_back(
          OwnershipDiagInfo(Loc, OwnershipDiagKind::InvalidUseOfPossiblyUninit,
                            VD->getNameAsString()));
    } else if (is(VD, Ownership::Status::PartialMoved)) {
      diags.push_back(
          OwnershipDiagInfo(Loc, OwnershipDiagKind::InvalidUseOfPartiallyMoved,
                            VD->getNameAsString(), collectMovedFields(VD)));
    } else if (is(VD, AllMoved)) {
      diags.push_back(OwnershipDiagInfo(
          Loc, OwnershipDiagKind::InvalidUseOfAllMoved, VD->getNameAsString()));
    }
  }
  if (isAddrMut) {
    if (is(VD, Ownership::Status::Null)) {
      set(VD, Ownership::Status::Owned);
    }
  }
  if (!isGetAddr) {
    // change the status to moved
    if (!is(VD, Uninitialized)) {
      BOPOwnedOwnedFields[VD].clear();
      resetAll(VD);
      set(VD, Ownership::Status::Moved);
    }
  }

  if (!isGetAddr)
    NullOwnedFields[VD].clear();
  return diags;
}

SmallVector<OwnershipDiagInfo> Ownership::OwnershipStatus::checkBOPFieldUse(
    const VarDecl *VD, const SourceLocation &Loc, string fullFieldName,
    bool isGetAddr) {
  SmallVector<OwnershipDiagInfo> diags;

  // check field's parent
  for (int i = fullFieldName.length() - 2; i > 0; i--) {
    string current = fullFieldName.substr(0, i + 1);
    if (BOPAllOwnedFields[VD].count(current) &&
        !BOPOwnedOwnedFields[VD].count(current)) {
      diags.push_back(OwnershipDiagInfo(Loc,
                                        OwnershipDiagKind::InvalidUseOfMoved,
                                        fullFieldName + VD->getNameAsString()));
      break;
    }
  }
  if ((is(VD, Ownership::Status::Moved) || has(VD, Ownership::Status::Moved)) &&
      diags.empty()) {
    diags.push_back(OwnershipDiagInfo(Loc, OwnershipDiagKind::InvalidUseOfMoved,
                                      VD->getNameAsString()));
  }

  // if the field is owned qualified, check the field and its child
  if (BOPAllOwnedFields[VD].count(fullFieldName)) {
    // if fullFieldName has been moved, report error
    if (!BOPOwnedOwnedFields[VD].count(fullFieldName) && diags.empty()) {
      diags.push_back(OwnershipDiagInfo(Loc,
                                        OwnershipDiagKind::InvalidUseOfMoved,
                                        fullFieldName + VD->getNameAsString()));
    }
    // calculate the fields with fullFieldName prefix
    auto allPrefixStrs =
        findPrefixStrings(BOPAllOwnedFields[VD], fullFieldName);
    auto ownedPrefixStrs =
        findPrefixStrings(BOPOwnedOwnedFields[VD], fullFieldName);
    bool HasMovedSubpath =
        llvm::any_of(allPrefixStrs, [&](const string &Field) {
          return !ownedPrefixStrs.count(Field) &&
                 !NullOwnedFields[VD].count(Field);
        });
    if (HasMovedSubpath && diags.empty()) {
      diags.push_back(OwnershipDiagInfo(
          Loc, OwnershipDiagKind::InvalidUseOfPartiallyMoved,
          fullFieldName + VD->getNameAsString(), collectMovedFields(VD)));
    }
    if (!isGetAddr) {
      // change the status of the fields
      BOPOwnedOwnedFields[VD].erase(fullFieldName);
      // remove ownedPrefixStrs from BOPOwnedOwnedFields
      for (const auto &str : ownedPrefixStrs) {
        BOPOwnedOwnedFields[VD].erase(str);
      }
      if (BOPAllOwnedFields[VD].size() != BOPOwnedOwnedFields[VD].size()) {
        if (!is(VD, Ownership::Status::Moved)) {
          resetAll(VD);
          set(VD, Ownership::Status::PartialMoved);
        }
      }
      if (BOPOwnedOwnedFields[VD].empty()) {
        if (!is(VD, Ownership::Status::Moved)) {
          resetAll(VD);
          set(VD, Ownership::Status::AllMoved);
        }
      }
    }
  }

  if (!isGetAddr)
    eraseOwnedSubtree(NullOwnedFields[VD], fullFieldName);
  return diags;
}

SmallVector<OwnershipDiagInfo>
Ownership::OwnershipStatus::checkBOPAssign(const VarDecl *VD,
                                           const SourceLocation &Loc) {
  SmallVector<OwnershipDiagInfo> diags;

  // check the status of the variable
  if (!canAssign(VD)) {
    if (has(VD, Ownership::Status::Owned) || is(VD, Ownership::Status::Owned)) {
      diags.push_back(OwnershipDiagInfo(
          Loc, OwnershipDiagKind::InvalidAssignOfOwned, VD->getNameAsString()));
    } else if (is(VD, Ownership::Status::PartialMoved)) {
      diags.push_back(OwnershipDiagInfo(
          Loc, OwnershipDiagKind::InvalidAssignOfPartiallyMoved,
          VD->getNameAsString(), collectMovedFields(VD)));
    } else if (has(VD, Ownership::Status::PartialMoved)) {
      diags.push_back(OwnershipDiagInfo(
          Loc, OwnershipDiagKind::InvalidAssignOfPossiblyPartiallyMoved,
          VD->getNameAsString(), collectMovedFields(VD)));
    } else if (is(VD, AllMoved)) {
      diags.push_back(
          OwnershipDiagInfo(Loc, OwnershipDiagKind::InvalidAssignOfAllMoved,
                            VD->getNameAsString()));
    }
  }
  // change the status to owned
  BOPOwnedOwnedFields[VD] = BOPAllOwnedFields[VD];
  resetAll(VD);
  set(VD, Ownership::Status::Owned);

  return diags;
}

SmallVector<OwnershipDiagInfo>
Ownership::OwnershipStatus::checkBOPFieldAssign(const VarDecl *VD,
                                                const SourceLocation &Loc,
                                                string fullFieldName) {
  SmallVector<OwnershipDiagInfo> diags;

  // for a non owned qualified field, just check its parent
  // for a owned qualified field, we check three conditions:
  // // 1. the status of VD must be PartiallyMoved or AllMoved
  // // 2. the field's parents must be not moved
  // // 3. the field and the field's subfields must be all moved

  // the parent field must be owned
  for (int i = fullFieldName.length() - 2; i > 0; i--) {
    string current = fullFieldName.substr(0, i + 1);
    if (BOPAllOwnedFields[VD].count(current) &&
        !BOPOwnedOwnedFields[VD].count(current)) {
      diags.push_back(
          OwnershipDiagInfo(Loc, OwnershipDiagKind::InvalidAssignFieldOfMoved,
                            fullFieldName + VD->getNameAsString()));
      break;
    }
  }
  if ((is(VD, Moved) || has(VD, Moved) || is(VD, Uninitialized) ||
       has(VD, Uninitialized)) &&
      diags.empty()) {
    diags.push_back(OwnershipDiagInfo(Loc, OwnershipDiagKind::InvalidUseOfMoved,
                                      VD->getNameAsString()));
  }

  if (BOPAllOwnedFields[VD].count(fullFieldName)) {
    // check condition 3
    if (BOPOwnedOwnedFields[VD].count(fullFieldName) && diags.empty()) {
      diags.push_back(
          OwnershipDiagInfo(Loc, OwnershipDiagKind::InvalidAssignFieldOfOwned,
                            VD->getNameAsString() + fullFieldName));
    }
    // calculate the fields with fullFieldName prefix
    auto allPrefixStrs =
        findPrefixStrings(BOPAllOwnedFields[VD], fullFieldName);
    auto ownedPrefixStrs =
        findPrefixStrings(BOPOwnedOwnedFields[VD], fullFieldName);
    if (!ownedPrefixStrs.empty() && diags.empty()) {
      diags.push_back(OwnershipDiagInfo(
          Loc, OwnershipDiagKind::InvalidAssignSubFieldOwned,
          VD->getNameAsString(), concatFields(VD, ownedPrefixStrs)));
    }
    if (!is(VD, Ownership::Status::Moved)) {
      if (BOPAllOwnedFields[VD].count(fullFieldName)) {
        BOPOwnedOwnedFields[VD].insert(fullFieldName);
      }
      // add allPrefixStrs to BOPOwnedOwnedFields
      for (const auto &str : allPrefixStrs) {
        BOPOwnedOwnedFields[VD].insert(str);
      }
    }
    if (BOPAllOwnedFields[VD].size() == BOPOwnedOwnedFields[VD].size()) {
      if (!is(VD, Ownership::Status::Owned) &&
          !is(VD, Ownership::Status::Moved)) {
        resetAll(VD);
        set(VD, Ownership::Status::Owned);
      }
    }
    if (BOPAllOwnedFields[VD].size() != BOPOwnedOwnedFields[VD].size()) {
      if (!is(VD, Ownership::Status::Owned) &&
          !is(VD, Ownership::Status::Moved)) {
        resetAll(VD);
        set(VD, Ownership::Status::PartialMoved);
      }
    }
  }

  return diags;
}

// if cast a `struct S * owned` variable to `void * owned`, we must ensure:
// 1. it is not moved or uninit
// 2. its owned fields are all moved
SmallVector<OwnershipDiagInfo>
Ownership::OwnershipStatus::checkCastOPS(const VarDecl *VD,
                                         const SourceLocation &Loc) {
  SmallVector<OwnershipDiagInfo> diags;

  if (has(VD, Ownership::Status::Moved) || is(VD, Ownership::Status::Moved)) {
    diags.push_back(OwnershipDiagInfo(Loc, OwnershipDiagKind::InvalidCastMoved,
                                      VD->getNameAsString()));
  }
  if (has(VD, Uninitialized) || is(VD, Uninitialized)) {
    diags.push_back(OwnershipDiagInfo(Loc, OwnershipDiagKind::InvalidCastUninit,
                                      VD->getNameAsString()));
  }
  if (is(VD, PartialMoved)) {
    diags.push_back(OwnershipDiagInfo(
        Loc, OwnershipDiagKind::InvalidCastFieldOwned, VD->getNameAsString(),
        concatFields(VD, OPSOwnedOwnedFields[VD])));
  }
  if (!OPSOwnedOwnedFields[VD].empty() && diags.empty()) {
    diags.push_back(OwnershipDiagInfo(
        Loc, OwnershipDiagKind::InvalidCastFieldOwned, VD->getNameAsString(),
        concatFields(VD, OPSOwnedOwnedFields[VD])));
  }
  OPSOwnedOwnedFields[VD].clear();
  resetAll(VD);
  set(VD, Ownership::Status::Moved);

  return diags;
}

// if cast a `int * owned` variable to `void * owned`, we must ensure:
// 1. it is not moved or uninit
// 2. its owned fields are all moved
SmallVector<OwnershipDiagInfo>
Ownership::OwnershipStatus::checkCastBOP(const VarDecl *VD,
                                         const SourceLocation &Loc) {
  SmallVector<OwnershipDiagInfo> diags;

  // AllMoved is OK - it means all sub-fields are freed, so we can free the variable itself
  if ((has(VD, Ownership::Status::Moved) || is(VD, Ownership::Status::Moved)) &&
      !is(VD, Ownership::Status::AllMoved)) {
    diags.push_back(OwnershipDiagInfo(Loc, OwnershipDiagKind::InvalidCastMoved,
                                      VD->getNameAsString()));
  }
  if (has(VD, Uninitialized) || is(VD, Uninitialized)) {
    diags.push_back(OwnershipDiagInfo(Loc, OwnershipDiagKind::InvalidCastUninit,
                                      VD->getNameAsString()));
  }
  if (!BOPOwnedOwnedFields[VD].empty() && diags.empty()) {
    diags.push_back(OwnershipDiagInfo(
        Loc, OwnershipDiagKind::InvalidCastFieldOwned, VD->getNameAsString(),
        concatFields(VD, BOPOwnedOwnedFields[VD])));
  }
  BOPOwnedOwnedFields[VD].clear();
  resetAll(VD);
  set(VD, Ownership::Status::Moved);

  return diags;
}

SmallVector<OwnershipDiagInfo> Ownership::OwnershipStatus::checkCastField(
    const VarDecl *VD, const SourceLocation &Loc, string fullFieldName) {
  SmallVector<OwnershipDiagInfo> diags;

  if (OPSStatus.count(VD)) {
    if (!(OPSOwnedOwnedFields[VD].count(fullFieldName) ||
          NullOwnedFields[VD].count(fullFieldName)) &&
        diags.empty()) {
      OwnershipDiagKind Kind = is(VD, Uninitialized) || has(VD, Uninitialized)
                                   ? InvalidCastUninit
                                   : InvalidCastMoved;
      diags.push_back(OwnershipDiagInfo(
          Loc, Kind,
          moveAsterisksToFront(VD->getNameAsString() + "." + fullFieldName)));
    }
    // calculate the fields with fullFieldName prefix
    auto allPrefixStrs =
        findOwnedSubpaths(OPSAllOwnedFields[VD], fullFieldName);
    auto ownedPrefixStrs =
        findOwnedSubpaths(OPSOwnedOwnedFields[VD], fullFieldName);
    if (!ownedPrefixStrs.empty() && diags.empty()) {
      diags.push_back(OwnershipDiagInfo(
          Loc, OwnershipDiagKind::InvalidCastFieldOwned,
          moveAsterisksToFront(VD->getNameAsString() + "." + fullFieldName),
          concatFields(VD, ownedPrefixStrs)));
    }
    if (OPSAllOwnedFields[VD].count(fullFieldName)) {
      OPSOwnedOwnedFields[VD].erase(fullFieldName);
    }
    // remove allPrefixStrs from OPSOwnedOwnedFields
    for (const auto &str : ownedPrefixStrs) {
      OPSOwnedOwnedFields[VD].erase(str);
    }
    if (OPSAllOwnedFields[VD].size() != OPSOwnedOwnedFields[VD].size()) {
      if (!is(VD, Ownership::Status::Moved)) {
        resetAll(VD);
        set(VD, Ownership::Status::PartialMoved);
      }
    }
    if (OPSOwnedOwnedFields[VD].empty() && !VD->getType()->getPointeeType()->isOwnedStructureType()) {
      if (!is(VD, Ownership::Status::Moved)) {
        resetAll(VD);
        set(VD, Ownership::Status::AllMoved);
      }
    }
  }

  if (SStatus.count(VD)) {
    if (!SOwnedOwnedFields[VD].count(fullFieldName) &&
        !NullOwnedFields[VD].count(fullFieldName)) {
      OwnershipDiagKind Kind = is(VD, Uninitialized) || has(VD, Uninitialized)
                                   ? InvalidCastUninit
                                   : InvalidCastMoved;
      diags.push_back(OwnershipDiagInfo(
          Loc, Kind,
          moveAsterisksToFront(VD->getNameAsString() + "." + fullFieldName)));
    }
    // calculate the fields with fullFieldName prefix
    auto allPrefixStrs = findOwnedSubpaths(SAllOwnedFields[VD], fullFieldName);
    auto ownedPrefixStrs =
        findOwnedSubpaths(SOwnedOwnedFields[VD], fullFieldName);
    if (ownedPrefixStrs.size() != 0 && diags.empty()) {
      diags.push_back(OwnershipDiagInfo(
          Loc, OwnershipDiagKind::InvalidCastFieldOwned,
          moveAsterisksToFront(VD->getNameAsString() + "." + fullFieldName),
          concatFields(VD, ownedPrefixStrs)));
    }
    SOwnedOwnedFields[VD].erase(fullFieldName);
    for (const auto &str : ownedPrefixStrs) {
      SOwnedOwnedFields[VD].erase(str);
    }
  }

  if (BOPStatus.count(VD)) {
    if (!BOPOwnedOwnedFields[VD].count(fullFieldName) && diags.empty()) {
      OwnershipDiagKind Kind = is(VD, Uninitialized) || has(VD, Uninitialized)
                                   ? InvalidCastUninit
                                   : InvalidCastMoved;
      diags.push_back(OwnershipDiagInfo(
          Loc, Kind,
          moveAsterisksToFront(VD->getNameAsString() + "." + fullFieldName)));
    }
    // Check for deeper-level owned fields (e.g., when freeing **, check if *** exists)
    auto ownedPrefixStrs = findPrefixStrings(BOPOwnedOwnedFields[VD], fullFieldName + "*");
    if (!ownedPrefixStrs.empty() && diags.empty()) {
      diags.push_back(OwnershipDiagInfo(
          Loc, OwnershipDiagKind::InvalidCastFieldOwned,
          moveAsterisksToFront(VD->getNameAsString() + "." + fullFieldName),
          concatFields(VD, ownedPrefixStrs)));
    }
    BOPOwnedOwnedFields[VD].erase(fullFieldName);
    // Remove deeper-level fields
    for (const auto &str : ownedPrefixStrs) {
      BOPOwnedOwnedFields[VD].erase(str);
    }
    if (BOPOwnedOwnedFields[VD].empty()) {
      resetAll(VD);
      set(VD, Ownership::Status::AllMoved);
    }
  }

  eraseOwnedSubtree(NullOwnedFields[VD], fullFieldName);
  return diags;
}

SmallVector<OwnershipDiagInfo> Ownership::OwnershipStatus::checkMemoryLeak(
    const VarDecl *VD, const SourceLocation &Loc, bool isDestructor) {
  SmallVector<OwnershipDiagInfo> diags;
  // for a struct pointer owned variable,
  // the following two situations indicates that a memory leak has occurred:
  // 1. if OPSStatus[VD] is not MOVED or UNINITIALIZED, VD memory leak
  // 2. if OPSOwnedOwnedFields[VD] is not empty, VD's owned fields memory leak
  if (OPSStatus.count(VD)) {
    // situation 1
    if (!canAssign(VD)) {
      diags.push_back(OwnershipDiagInfo(Loc, OwnershipDiagKind::MemoryLeak,
                                        VD->getNameAsString()));
      // reset the state of VD, it's important in for/while
      resetAll(VD);
      set(VD, Ownership::Status::Moved);
    }
    // situation 2
    if (!OPSOwnedOwnedFields[VD].empty()) {
      diags.push_back(OwnershipDiagInfo(
          Loc, OwnershipDiagKind::FieldMemoryLeak, VD->getNameAsString(),
          concatFields(VD, OPSOwnedOwnedFields[VD])));
      OPSOwnedOwnedFields[VD].clear();
    }
  }

  // for a struct with owned fields,
  // the following situation indicates that a memory leak has occurred:
  // 1. if SOwnedOwnedFields[VD] is not empty, VD's owned fields memory leak
  if (SStatus.count(VD)) {
    if (!VD->getType().getCanonicalType()->isOwnedStructureType()) {
      if (!SOwnedOwnedFields[VD].empty()) {
        diags.push_back(OwnershipDiagInfo(
            Loc, OwnershipDiagKind::FieldMemoryLeak, VD->getNameAsString(),
            concatFields(VD, SOwnedOwnedFields[VD])));
        SOwnedOwnedFields[VD].clear();
      }
    } else {
      if (isDestructor) {
        if (isa<ParmVarDecl>(VD)) {
          if (!SOwnedOwnedFields[VD].empty()) {
            diags.push_back(OwnershipDiagInfo(
                Loc, OwnershipDiagKind::OwnedStructNotProperlyFreed,
                VD->getType().getAsString(),
                concatFields(VD, SOwnedOwnedFields[VD])));
            SOwnedOwnedFields[VD].clear();
          }
        }
      } else {
        if ((SOwnedOwnedFields[VD].size() + NullOwnedFields[VD].size() <
             SAllOwnedFields[VD].size()) &&
            !is(VD, Moved)) {
          diags.push_back(OwnershipDiagInfo(
              Loc, OwnershipDiagKind::OwnedStructPartiallyMoved,
              VD->getNameAsString(),
              concatUnmovedFields(VD, SOwnedOwnedFields[VD],
                                  SAllOwnedFields[VD])));
          SOwnedOwnedFields[VD].clear();
        }
      }
    }
  }

  // for a basic owned pointer,
  // the following situation indicates that a memory leak has occurred:
  // 1. if BOPStatus[VD] is not MOVED, VD's memory leak
  // 2. if BOPOwnedOwnedFields[VD] is not empty, VD's owned fields memory leak
  if (BOPStatus.count(VD)) {
    // situation 1
    if (!canAssign(VD)) {
      diags.push_back(OwnershipDiagInfo(Loc, OwnershipDiagKind::MemoryLeak,
                                        VD->getNameAsString()));
      resetAll(VD);
      set(VD, Ownership::Status::Moved);
    }
    // situation 2
    if (!BOPOwnedOwnedFields[VD].empty()) {
      diags.push_back(OwnershipDiagInfo(
          Loc, OwnershipDiagKind::FieldMemoryLeak, VD->getNameAsString(),
          concatFields(VD, BOPOwnedOwnedFields[VD])));
      BOPOwnedOwnedFields[VD].clear();
    }
  }

  return diags;
}

//===----------------------------------------------------------------------===//
// Dataflow computation.
//===----------------------------------------------------------------------===//

namespace {
class TransferFunctions : public StmtVisitor<TransferFunctions> {
  OwnershipImpl &OS;
  Ownership::OwnershipStatus &stat;
  OwnershipDiagReporter &reporter;
  bool isHandlingCallExpr = false;
  bool AssignmentFailed = false;
  bool isAddrMut = false;

  enum Operation { None, Assign, Move, GetAddr };
  Operation op = Operation::None;

public:
  TransferFunctions(OwnershipImpl &os, Ownership::OwnershipStatus &Stat,
                    OwnershipDiagReporter &reporter)
      : OS(os), stat(Stat), reporter(reporter) {}

  void VisitBinaryOperator(BinaryOperator *BO);
  void VisitUnaryExprOrTypeTraitExpr(UnaryExprOrTypeTraitExpr *UE);
  void VisitCallExpr(CallExpr *CE);
  void VisitCStyleCastExpr(CStyleCastExpr *CSCE);
  void VisitDeclRefExpr(DeclRefExpr *DRE);
  void VisitDeclRefExpr(const DeclRefExpr *DRE, std::string fieldName);
  void VisitDeclStmt(DeclStmt *DS);
  void VisitInitListExpr(InitListExpr *ILE);
  void VisitMemberExpr(MemberExpr *ME);
  void VisitReturnStmt(ReturnStmt *RS);
  void VisitLifetimeEnds(VarDecl *VD, SourceLocation SL, bool isDestructor);
  void VisitStmt(Stmt *S);
  void VisitUnaryOperator(UnaryOperator *UO);
  void VisitAbstractConditionalOperator(AbstractConditionalOperator *ACO);

  void HandleNullInitListExpr(VarDecl *VD, RecordDecl *RD, InitListExpr *ILE, std::string fullFieldName = "");
  void HandleDREAssign(const DeclRefExpr *DRE, std::string fullFieldName = "");
  void HandleDREUse(const DeclRefExpr *DRE, std::string fullFieldName = "");

  void SetHandlingCallExpr() {
    isHandlingCallExpr = true;
  }
};
} // namespace

void TransferFunctions::VisitStmt(Stmt *S) {
  for (auto *C : S->children()) {
    if (C) {
      Visit(C);
    }
  }
}

void TransferFunctions::VisitMemberExpr(MemberExpr *ME) {
  auto memberField = getMemberFullField(ME);

  // manipulate struct member expr assign
  if (op == Assign) {
    if (const DeclRefExpr *DRE = dyn_cast<DeclRefExpr>(memberField.first)) {
      HandleDREAssign(DRE, memberField.second);
    }
  }

  // manipulate struct member expr use
  if (op == Move || op == GetAddr) {
    if (const DeclRefExpr *DRE = dyn_cast<DeclRefExpr>(memberField.first))
      HandleDREUse(DRE, memberField.second);
  }
}

void TransferFunctions::VisitDeclRefExpr(DeclRefExpr *DRE) {
  if (op == Assign) {
    HandleDREAssign(DRE, "");
  }

  if (op == Move || op == GetAddr) {
    HandleDREUse(DRE, "");
  }
}

void TransferFunctions::VisitDeclRefExpr(const DeclRefExpr *DRE,
                                         string fieldName) {
  if (op == Assign) {
    HandleDREAssign(DRE, fieldName);
  }

  if (op == Move || op == GetAddr) {
    HandleDREUse(DRE, fieldName);
  }
}

void TransferFunctions::VisitUnaryOperator(UnaryOperator *UO) {
  string suffix;
  Expr *E = UO;
  while (UO->getOpcode() == UO_Deref) {
    if (ImplicitCastExpr *ICE = dyn_cast<ImplicitCastExpr>(E)) {
      E = ICE->getSubExpr();
    } else if (UnaryOperator *uo = dyn_cast<UnaryOperator>(E)) {
      UO = uo;
      suffix += "*";
      E = UO->getSubExpr();
    } else {
      break;
    }
    E = E->IgnoreParens();
  }

  if (MemberExpr *ME = dyn_cast<MemberExpr>(E)) {
    auto memberField = getMemberFullField(ME);
    if (const DeclRefExpr *DRE = dyn_cast<DeclRefExpr>(memberField.first)) {
      VisitDeclRefExpr(DRE, memberField.second + suffix);
      return;
    }
  }
  if (DeclRefExpr *DRE = dyn_cast<DeclRefExpr>(E)) {
    VisitDeclRefExpr(DRE, suffix);
    return;
  }
  if (UO->getOpcode() == UO_AddrConstDeref ||
      UO->getOpcode() == UO_AddrMutDeref ||
      UO->getOpcode() == UO_AddrConst ||
      UO->getOpcode() == UO_AddrMut ||
      UO->getOpcode() == UO_AddrOf) {
    if (UO->getOpcode() == UO_AddrMut) {
      isAddrMut = true;
    }
    op = GetAddr;
  } else if (UO->isIncrementDecrementOp()) {
    op = Assign;
  }
  Visit(UO->getSubExpr());
  op = None;
}

namespace {
using OwnedFieldSet = llvm::SmallSet<string, 10>;
using OwnershipState = Ownership::OwnershipStatus;

static const OwnedFieldSet &getAllFields(const OwnershipState &State,
                                         const VarDecl *Variable) {
  if (State.OPSStatus.count(Variable))
    return State.OPSAllOwnedFields.find(Variable)->second;
  if (State.SStatus.count(Variable))
    return State.SAllOwnedFields.find(Variable)->second;
  return State.BOPAllOwnedFields.find(Variable)->second;
}

static OwnedFieldSet &getLiveFields(OwnershipState &State,
                                    const VarDecl *Variable) {
  if (State.OPSStatus.count(Variable))
    return State.OPSOwnedOwnedFields[Variable];
  if (State.SStatus.count(Variable))
    return State.SOwnedOwnedFields[Variable];
  return State.BOPOwnedOwnedFields[Variable];
}

/// Snapshot before the source is consumed. The destination may use a different
/// unfolding of a recursive type; an untouched boundary owns its whole subtree.
class MovedValueState {
  OwnedFieldSet All, Live, Null;
  string SourcePath;
  bool Tracked = false;
  bool IsNull = false;

  static string childPath(llvm::StringRef Parent, llvm::StringRef Child) {
    if (Parent.empty())
      return Child.str();
    return (Parent + (Child.startswith("*") ? "" : ".") + Child).str();
  }

  enum FieldState { Moved, Owned, NullValue };
  FieldState stateOf(llvm::StringRef Path) const {
    if (IsNull)
      return NullValue;
    string Closest;
    bool Found = false;
    for (const auto &Field : All)
      if ((Field == Path || isOwnedSubpath(Path, Field)) &&
          (!Found || Field.size() > Closest.size())) {
        Closest = Field;
        Found = true;
      }
    if (!Found)
      return Owned;
    if (Live.count(Closest))
      return Owned;
    return Null.count(Closest) ? NullValue : Moved;
  }

public:
  MovedValueState(OwnershipState &State, const Expr *Source) {
    if (!IsTrackedType(Source->getType()))
      return;
    OwnedAccessPath Access = OwnedAccessPath::get(Source);
    if (!Access.Base)
      return;
    const auto *Variable = cast<VarDecl>(Access.Base->getDecl());
    if (!State.OPSStatus.count(Variable) && !State.SStatus.count(Variable) &&
        !State.BOPStatus.count(Variable))
      return;
    // Keep the existing diagnostic recovery for an invalid move. Propagating
    // an already-consumed value would create unrelated errors at the target.
    if (State.is(Variable, Ownership::Moved) ||
        State.has(Variable, Ownership::Moved) ||
        State.is(Variable, Ownership::Uninitialized) ||
        State.has(Variable, Ownership::Uninitialized))
      return;
    Tracked = true;
    SourcePath = Access.fieldName();
    All = getAllFields(State, Variable);
    Live = getLiveFields(State, Variable);
    Null = State.NullOwnedFields.lookup(Variable);
    IsNull = SourcePath.empty() ? State.is(Variable, Ownership::Null)
                                : Null.count(SourcePath);
    if (Source->getType()->isRecordType() && !SourcePath.empty() &&
        SourcePath.back() == '*')
      SourcePath.pop_back();
    if (!IsNull)
      for (const auto &Field : All)
        if ((SourcePath.empty() || Field == SourcePath ||
             isOwnedSubpath(Field, SourcePath)) &&
            !Live.count(Field) && !Null.count(Field)) {
          Tracked = false;
          break;
        }
  }

  void applyAt(OwnershipState &State, const VarDecl *Destination,
               string DestinationPath, QualType Type) const {
    if (!Tracked || (!State.OPSStatus.count(Destination) &&
                     !State.SStatus.count(Destination) &&
                     !State.BOPStatus.count(Destination)))
      return;
    if (IsNull && DestinationPath.empty() && Type->isPointerType()) {
      State.setToNull(Destination);
      return;
    }
    const string ValuePath = DestinationPath;
    if (Type->isRecordType() && !DestinationPath.empty() &&
        DestinationPath.back() == '*')
      DestinationPath.pop_back();
    auto &DestinationLive = getLiveFields(State, Destination);
    auto &DestinationNull = State.NullOwnedFields[Destination];
    for (const auto &Field : getAllFields(State, Destination)) {
      if (!DestinationPath.empty() && Field != ValuePath &&
          !isOwnedSubpath(Field, DestinationPath))
        continue;
      llvm::StringRef Relative = Field;
      if (!DestinationPath.empty()) {
        Relative = Relative.drop_front(DestinationPath.size());
        Relative.consume_front(".");
      }
      FieldState Value = Relative.empty()
                             ? (IsNull ? NullValue : Owned)
                             : stateOf(childPath(SourcePath, Relative));
      if (Value == Owned)
        DestinationLive.insert(Field);
      else
        DestinationLive.erase(Field);
      if (Value == NullValue)
        DestinationNull.insert(Field);
      else
        DestinationNull.erase(Field);
    }
    // Replacing a moved child with a valid (possibly null) value can restore
    // the aggregate. Null children do not carry release obligations.
    if (State.OPSStatus.count(Destination) &&
        !State.is(Destination, Ownership::Moved) &&
        llvm::all_of(getAllFields(State, Destination),
                     [&](const string &Field) {
                       return DestinationLive.count(Field) ||
                              DestinationNull.count(Field);
                     })) {
      State.resetAll(Destination);
      State.set(Destination, Ownership::Owned);
    }
  }

  void apply(OwnershipState &State, const VarDecl *Destination) const {
    applyAt(State, Destination, "", Destination->getType());
  }

  void apply(OwnershipState &State, const Expr *Destination) const {
    OwnedAccessPath Access = OwnedAccessPath::get(Destination);
    if (Access.Base)
      applyAt(State, cast<VarDecl>(Access.Base->getDecl()), Access.fieldName(),
              Destination->getType());
  }
};
} // namespace

void TransferFunctions::VisitBinaryOperator(BinaryOperator *BO) {
  if (BO->isAssignmentOp()) {
    Expr *LHS = BO->getLHS();
    Expr *RHS = BO->getRHS();
    MovedValueState Value(stat, RHS);

    // _Bool assignment observes null-ness without ownership exhaustion
    op =
        LHS->IgnoreParenImpCasts()->getType()->isBooleanType() ? GetAddr : Move;
    Visit(RHS);
    op = None;

    AssignmentFailed = false;
    op = Assign;
    Visit(LHS);
    op = None;

    if (!AssignmentFailed)
      Value.apply(stat, LHS);
    if (RHS->isNullExpr(OS.ctx)) {
      stat.setToNull(LHS);
    }
  } else {
    Visit(BO->getLHS());
    Visit(BO->getRHS());
  }
}

void TransferFunctions::VisitAbstractConditionalOperator(AbstractConditionalOperator* ACO) {
  Operation Inherited = op;

  op = None;
  Visit(ACO->getCond());
  Ownership::OwnershipStatus StatAfterCond = stat;

  op = Inherited;
  Visit(ACO->getTrueExpr());
  Ownership::OwnershipStatus StatAfterTrue = stat;

  stat = StatAfterCond;
  op = Inherited;
  Visit(ACO->getFalseExpr());

  stat = OS.merge(StatAfterTrue, stat);
  op = None;
}

void TransferFunctions::VisitCallExpr(CallExpr *CE) {
  if (!isHandlingCallExpr)
    return;

  isHandlingCallExpr = false;

  for (auto it = CE->arg_begin(), ei = CE->arg_end(); it != ei; ++it) {
    Expr *Arg = *it;
    // Passing to _Bool parameter should not consume ownership
    op = Arg->getType()->isBooleanType() ? GetAddr : Move;
    Visit(Arg);
    op = None;
  }
}

/// UnaryExprOrTypeTraitExpr - expression with either a type or (unevaluated) expression operand.
/// Used for sizeof/alignof (C99 6.5.3.4) and vec_step (OpenCL 1.1 6.11.12).
/// 'alignof/_Alignof' applied to an expression is a GNU extension.
void TransferFunctions::VisitUnaryExprOrTypeTraitExpr(UnaryExprOrTypeTraitExpr* UE) {
  return;
}

void TransferFunctions::VisitCStyleCastExpr(CStyleCastExpr *CSCE) {
  if (CSCE->getType()->isVoidPointerType() &&
      CSCE->getType().isOwnedQualified()) {

    // ignore explicit/implicit casts, get canonicial expr
    const Expr *InnerE = CSCE->getSubExpr()->IgnoreParenCasts();

    // @code
    // (void * owned)s
    // @endcode
    if (const DeclRefExpr *DRE = dyn_cast<DeclRefExpr>(InnerE)) {
      const VarDecl *VD = dyn_cast<VarDecl>(DRE->getDecl());
      if (stat.OPSStatus.count(VD)) {
        SmallVector<OwnershipDiagInfo> diags =
            stat.checkCastOPS(VD, DRE->getLocation());
        reporter.addDiags(diags);
      }
      if (stat.BOPStatus.count(VD)) {
        SmallVector<OwnershipDiagInfo> diags =
            stat.checkCastBOP(VD, DRE->getLocation());
        reporter.addDiags(diags);
      }
    }
    // @code
    // (void * owned)s->p
    // (void * owned)s.p
    // @endcode
    else if (const MemberExpr *ME = dyn_cast<MemberExpr>(InnerE)) {
      auto memberField = getMemberFullField(ME);
      if (const DeclRefExpr *DRE = dyn_cast<DeclRefExpr>(memberField.first)) {
        SmallVector<OwnershipDiagInfo> diags =
            stat.checkCastField(dyn_cast<VarDecl>(DRE->getDecl()),
                                DRE->getLocation(), memberField.second);
        reporter.addDiags(diags);
      }
    }
    // @code
    // (void * owned)*outer
    // (void * owned)**ultraout
    // @endcode
    else if (const UnaryOperator *UO = dyn_cast<UnaryOperator>(InnerE)) {
      // Count dereferences and find the base DeclRefExpr
      string fieldName;
      const Expr *E = UO;
      while (const UnaryOperator *U = dyn_cast<UnaryOperator>(E)) {
        if (U->getOpcode() == UO_Deref) {
          fieldName += "*";
          E = U->getSubExpr()->IgnoreParenImpCasts();
        } else {
          break;
        }
      }
      if (const DeclRefExpr *DRE =
              dyn_cast<DeclRefExpr>(E->IgnoreParenImpCasts())) {
        const VarDecl *VD = dyn_cast<VarDecl>(DRE->getDecl());
        SmallVector<OwnershipDiagInfo> diags =
            stat.checkCastField(VD, DRE->getLocation(), fieldName);
        reporter.addDiags(diags);
      }
    }
    // if the canonical node is not handled, continue traverse to avoid breaking visit
    else {
      Visit(CSCE->getSubExpr());
    }
    return;
  }
  Operation SavedOp = op;
  // Casting to an integer type doesn't consume ownership
  if (CSCE->getType()->isIntegerType()) {
    op = GetAddr;
  }
  Visit(CSCE->getSubExpr());
  op = SavedOp;
}

void TransferFunctions::VisitDeclStmt(DeclStmt *DS) {
  for (Decl *D : DS->decls()) {
    if (VarDecl *VD = dyn_cast<VarDecl>(D)) {
      QualType VQT = VD->getType().getCanonicalType();
      if (IsTrackedType(VQT)) {
        stat.init(VD, OS.RequiredFields);
      }
      if (Expr *Init = VD->getInit()) {
        MovedValueState Value(stat, Init);
        // if has init expr, change the status of VD from UNINIT to OWNED or NULL
        if (VQT->isPointerType() && VQT.isOwnedQualified()) {
          if (Init->isNullExpr(OS.ctx)) {
            stat.setToNull(VD);
          } else {
            stat.setToOwned(VD);
          }
        } else if (VQT->isRecordType() && VQT->hasOwnedFields() &&
                   isa<InitListExpr>(Init)) {
          stat.setToOwned(VD);
          if (stat.SStatus.count(VD)) {
            // If we init owned fields of a struct var with nullptr,
            // for example `struct S s = { .p = nullptr };`, here
            // we reset the status of s.p.
            RecordDecl *RD = dyn_cast<RecordType>(VQT)->getDecl();
            InitListExpr *ILE = dyn_cast<InitListExpr>(Init);
            HandleNullInitListExpr(VD, RD, ILE);
            if (stat.SOwnedOwnedFields[VD].size() == 0) {
              stat.set(VD, Ownership::Status::AllMoved);
            } else if (stat.SAllOwnedFields[VD].size() != stat.SOwnedOwnedFields[VD].size()) {
              stat.set(VD, Ownership::Status::PartialMoved);
            }
          }
        } else {
          stat.setToOwned(VD);
        }
        // handle the init expr if it is not CallExpr
        // _Bool initialization observes null-ness without ownership exhaustion
        op = VQT->isBooleanType() ? GetAddr : Move;
        Visit(Init);
        op = None;
        Value.apply(stat, VD);
      }
    }
  }
}

void TransferFunctions::HandleNullInitListExpr(VarDecl *VD, RecordDecl *RD, InitListExpr *ILE, std::string fullFieldName) {
  // unexplicitly initialized fields are implicitly initialized automatically
  Expr **Inits = ILE->getInits();
  for (const auto &FD : RD->fields()) {
    Expr *FieldInit = Inits[FD->getFieldIndex()];
    std::string memberField = FD->getNameAsString();
    std::string newFullFieldName = fullFieldName.empty() ? memberField : fullFieldName + "." + memberField;
    // allow ImplicitValueInit, e.g. struct S s = {0}
    if (FieldInit->isNullExpr(OS.ctx) || isa<ImplicitValueInitExpr>(FieldInit)) {
      if (stat.SAllOwnedFields[VD].count(newFullFieldName)) {
        stat.SOwnedOwnedFields[VD].erase(newFullFieldName);
        stat.NullOwnedFields[VD].insert(newFullFieldName);
        auto allPrefixStrs =
            findOwnedSubpaths(stat.SAllOwnedFields[VD], newFullFieldName);
        for (const string &str : allPrefixStrs) {
          stat.SOwnedOwnedFields[VD].erase(str);
          stat.NullOwnedFields[VD].insert(str);
        }
      }
    } else if (InitListExpr *FieldILE = dyn_cast<InitListExpr>(FieldInit)) {
      QualType QT = FieldInit->getType().getCanonicalType();
      if (QT->isRecordType() && QT->hasOwnedFields()) {
        RecordDecl *FieldRD = dyn_cast<RecordType>(QT)->getDecl();
        HandleNullInitListExpr(VD, FieldRD, FieldILE, newFullFieldName);
      }
    }
  }
}

void TransferFunctions::VisitInitListExpr(InitListExpr *ILE) {
  for (unsigned int i = 0, e = ILE->getNumInits(); i != e; ++i) {
    if (Expr *Init = ILE->getInit(i)) {
      op = Move;
      Visit(Init);
      op = None;
    }
  }
}

void TransferFunctions::VisitReturnStmt(ReturnStmt *RS) {
  if (Expr *RV = RS->getRetValue()) {
    const FunctionDecl *FD =
        dyn_cast<FunctionDecl>(OS.analysisContext.getDecl());
    // Functions returning integers(including _Bool) cannot consume ownership
    bool ReturningInteger =
        FD != nullptr && FD->getReturnType()->isIntegerType();
    op = ReturningInteger ? GetAddr : Move;
    Visit(RV);
    op = None;
  }
}

void TransferFunctions::VisitLifetimeEnds(VarDecl *VD, SourceLocation SL,
                                          bool isDestructor) {
  SmallVector<OwnershipDiagInfo> diags =
      stat.checkMemoryLeak(VD, SL, isDestructor);
  reporter.addDiags(diags);
}

void TransferFunctions::HandleDREAssign(const DeclRefExpr *DRE,
                                        string fullFieldName) {
  // for a DeclRefExpr assign, there is 6 situations:
  // 1. assign a struct owned pointer as a whole, i.e. fullFieldName = ""
  // 2. assign a struct owned pointer's field, i.e. fullFieldName != ""
  // 3. assign a struct as a whole
  // 4. assign a struct's owned field
  // 5. assign a basic owned pointer as a whole
  // 6. assign a basic owned pointer's owned field
  if (const VarDecl *VD = dyn_cast<VarDecl>(DRE->getDecl())) {
    // situation 1 and 2
    if (stat.OPSStatus.count(VD)) {
      if (fullFieldName == "") {
        SmallVector<OwnershipDiagInfo> diags =
            stat.checkOPSAssign(VD, DRE->getLocation());
        AssignmentFailed |= !diags.empty();
        reporter.addDiags(diags);
      } else if (fullFieldName == "*") {
        SmallVector<OwnershipDiagInfo> diags =
            stat.checkOPSAssignStar(VD, DRE->getLocation());
        AssignmentFailed |= !diags.empty();
        reporter.addDiags(diags);
      } else {
        if (fullFieldName[fullFieldName.size() - 1] == '*') {
          fullFieldName[fullFieldName.size() - 1] = '.';
          if (stat.OPSAllOwnedFields[VD].count(fullFieldName.substr(0, fullFieldName.size() - 1))) {
            SmallVector<OwnershipDiagInfo> diags =
                stat.checkOPSFieldAssign(VD, DRE->getLocation(), fullFieldName);
            AssignmentFailed |= !diags.empty();
            reporter.addDiags(diags);
          }
          fullFieldName[fullFieldName.size() - 1] = '*';
        }
        SmallVector<OwnershipDiagInfo> diags =
            stat.checkOPSFieldAssign(VD, DRE->getLocation(), fullFieldName);
        AssignmentFailed |= !diags.empty();
        reporter.addDiags(diags);
      }
    }

    // situation 3 and 4
    if (stat.SStatus.count(VD)) {
      if (fullFieldName == "") {
        SmallVector<OwnershipDiagInfo> diags =
            stat.checkSAssign(VD, DRE->getLocation());
        AssignmentFailed |= !diags.empty();
        reporter.addDiags(diags);
      } else {
        if (fullFieldName[fullFieldName.size() - 1] == '*') {
          fullFieldName[fullFieldName.size() - 1] = '.';
          if (stat.SAllOwnedFields[VD].count(fullFieldName.substr(0, fullFieldName.size() - 1))) {
            SmallVector<OwnershipDiagInfo> diags =
                stat.checkSFieldAssign(VD, DRE->getLocation(), fullFieldName);
            AssignmentFailed |= !diags.empty();
            reporter.addDiags(diags);
          }
          fullFieldName[fullFieldName.size() - 1] = '*';
        }
        SmallVector<OwnershipDiagInfo> diags =
            stat.checkSFieldAssign(VD, DRE->getLocation(), fullFieldName);
        AssignmentFailed |= !diags.empty();
        reporter.addDiags(diags);
      }
    }

    // situation 5 and 6
    if (stat.BOPStatus.count(VD)) {
      if (fullFieldName == "") {
        SmallVector<OwnershipDiagInfo> diags =
            stat.checkBOPAssign(VD, DRE->getLocation());
        AssignmentFailed |= !diags.empty();
        reporter.addDiags(diags);
      } else {
        SmallVector<OwnershipDiagInfo> diags =
            stat.checkBOPFieldAssign(VD, DRE->getLocation(), fullFieldName);
        AssignmentFailed |= !diags.empty();
        reporter.addDiags(diags);
      }
    }
    if (fullFieldName.empty())
      stat.NullOwnedFields[VD].clear();
    else
      eraseOwnedSubtree(stat.NullOwnedFields[VD], fullFieldName);
  }
}

void TransferFunctions::HandleDREUse(const DeclRefExpr *DRE,
                                     string fullFieldName) {
  // for a DeclRefExpr use, there is 4 situations:
  // 1. use a struct owned pointer as a whole, i.e. fullFieldName = ""
  // 2. use a struct owned pointer's field, i.e. fullFieldName != ""
  // 3. use a struct as a whole
  // 4. use a struct's owned field
  // 5. use a basic owned pointer as a whole
  // 6. use a basic owned pointer's owned field
  if (const VarDecl *VD = dyn_cast<VarDecl>(DRE->getDecl())) {
    // situation 1 and 2
    if (stat.OPSStatus.count(VD)) {
      if (fullFieldName == "") {
        SmallVector<OwnershipDiagInfo> diags =
            stat.checkOPSUse(VD, DRE->getLocation(), op == GetAddr, false, isAddrMut);
        isAddrMut = false;
        reporter.addDiags(diags);
      } else if (fullFieldName == "*") {
        SmallVector<OwnershipDiagInfo> diags =
            stat.checkOPSUse(VD, DRE->getLocation(), op == GetAddr, true, false);
        reporter.addDiags(diags);
      } else {
        if (fullFieldName[fullFieldName.size() - 1] == '*') {
          fullFieldName[fullFieldName.size() - 1] = '.';
          if (stat.OPSAllOwnedFields[VD].count(fullFieldName.substr(0, fullFieldName.size() - 1))) {
            SmallVector<OwnershipDiagInfo> diags = stat.checkOPSFieldUse(
                VD, DRE->getLocation(), fullFieldName, op == GetAddr);
            reporter.addDiags(diags);
          }
          fullFieldName[fullFieldName.size() - 1] = '*';
        }
        SmallVector<OwnershipDiagInfo> diags = stat.checkOPSFieldUse(
            VD, DRE->getLocation(), fullFieldName, op == GetAddr);
        reporter.addDiags(diags);
      }
    }

    // situation 3 and 4
    if (stat.SStatus.count(VD)) {
      if (fullFieldName == "") {
        SmallVector<OwnershipDiagInfo> diags =
            stat.checkSUse(VD, DRE->getLocation(), op == GetAddr, isAddrMut);
        isAddrMut = false;
        reporter.addDiags(diags);
      } else {
        if (fullFieldName[fullFieldName.size() - 1] == '*') {
          fullFieldName[fullFieldName.size() - 1] = '.';
          if (stat.SAllOwnedFields[VD].count(fullFieldName.substr(0, fullFieldName.size() - 1))) {
            SmallVector<OwnershipDiagInfo> diags = stat.checkSFieldUse(
                VD, DRE->getLocation(), fullFieldName, op == GetAddr);
            reporter.addDiags(diags);
          }
          fullFieldName[fullFieldName.size() - 1] = '*';
        }
        SmallVector<OwnershipDiagInfo> diags = stat.checkSFieldUse(
            VD, DRE->getLocation(), fullFieldName, op == GetAddr);
        reporter.addDiags(diags);
      }
    }

    // situation 5 and 6
    if (stat.BOPStatus.count(VD)) {
      if (fullFieldName == "") {
        SmallVector<OwnershipDiagInfo> diags =
            stat.checkBOPUse(VD, DRE->getLocation(), op == GetAddr, isAddrMut);
        isAddrMut = false;
        reporter.addDiags(diags);
      } else {
        SmallVector<OwnershipDiagInfo> diags = stat.checkBOPFieldUse(
            VD, DRE->getLocation(), fullFieldName, op == GetAddr);
        reporter.addDiags(diags);
      }
    }
  }
}

void OwnershipImpl::MaybeSetNull(const CFGBlock *block, const CFGBlock *cur,
                                 Ownership::OwnershipStatus &status) {
  if (!block || !cur)
    return;
  const Expr *Cond =
      dyn_cast_or_null<Expr>(cur->getLastCondition());
  if (!Cond) {
    return;
  }
  NullCheckInfo Info = NullCheckInfo(Cond->IgnoreParenImpCasts(), ctx);
  if (cur->succ_begin()[0] == block) {
    // block is True branch
    for (const Expr *E : Info.nullCheckedExprs) {
      status.setToNull(E);
    }
  } else if (cur->succ_begin()[1] == block) {
    // block is False branch, inversely set present checked exprs to null
    for (const Expr *E : Info.presentCheckedExprs) {
      status.setToNull(E);
    }
  }
}

Ownership::OwnershipStatus
OwnershipImpl::runOnBlock(const CFGBlock *block,
                          Ownership::OwnershipStatus status,
                          OwnershipDiagReporter &reporter, bool isDestructor) {
  TransferFunctions TF(*this, status, reporter);

  for (CFGBlock::const_iterator it = block->begin(), ei = block->end();
       it != ei; ++it) {
    const CFGElement &elem = *it;

    if (elem.getAs<CFGStmt>()) {
      const Stmt *S = elem.castAs<CFGStmt>().getStmt();
      if (isa<DeclStmt>(S) || isa<CallExpr>(S) ||
          (isa<BinaryOperator>(S) &&
           dyn_cast<BinaryOperator>(S)->isAssignmentOp()) ||
          (isa<UnaryOperator>(S) &&
           dyn_cast<UnaryOperator>(S)->isIncrementDecrementOp()) ||
          isa<ReturnStmt>(S)) {
        // Handling CallExpr iff it is a CFG stmt.
        if (isa<CallExpr>(S)) {
          TF.SetHandlingCallExpr();
        }
        TF.Visit(const_cast<Stmt *>(S));
      }
    }

    if (elem.getAs<CFGLifetimeEnds>()) {
      const Stmt *S = elem.castAs<CFGLifetimeEnds>().getTriggerStmt();
      const VarDecl *VD = elem.castAs<CFGLifetimeEnds>().getVarDecl();
      TF.VisitLifetimeEnds(const_cast<VarDecl *>(VD), S->getEndLoc(),
                           isDestructor);
    }
  }

  return status;
}

namespace {
// A shared borrow exposes the value to readers. Unlike a raw address escape,
// it cannot initialize the variable. Only report these reads here; ordinary
// value uses still belong to Clang's uninitialized-variable warnings.
class ConstBorrowInitChecker final : public UninitVariablesHandler {
  OwnershipDiagReporter &Reporter;
  llvm::SmallSetVector<const Expr *, 4> Reads;

public:
  explicit ConstBorrowInitChecker(OwnershipDiagReporter &Reporter)
      : Reporter(Reporter) {}

  void collect(const UnaryOperator *Op, const FunctionDecl &FD,
               AnalysisDeclContext &AC) {
    if (Op->getOpcode() != UO_AddrConst)
      return;
    const auto *Ref = dyn_cast<DeclRefExpr>(Op->getSubExpr()->IgnoreParens());
    if (Ref && Ref->getType()->isArithmeticType() &&
        isInTCSafeZone(Op, FD, AC.getParentMap()))
      Reads.insert(Ref);
  }

  void check(const FunctionDecl &FD, const CFG &Cfg, AnalysisDeclContext &AC) {
    if (Reads.empty())
      return;
    UninitVariablesAnalysisStats Stats{};
    runUninitializedVariablesAnalysis(FD, Cfg, AC, *this, Stats,
                                      Reads.getArrayRef());
  }

  void handleUseOfUninitVariable(const VarDecl *VD,
                                 const UninitUse &Use) override {
    if (!Reads.contains(Use.getUser()))
      return;
    OwnershipDiagInfo DI(Use.getUser()->getExprLoc(),
                         Use.getKind() == UninitUse::Always
                             ? InvalidUseOfUninit
                             : InvalidUseOfPossiblyUninit,
                         VD->getNameAsString());
    Reporter.addDiagInfo(DI);
  }
};
} // namespace

void clang::runOwnershipAnalysis(const FunctionDecl &fd, const CFG &cfg,
                                 AnalysisDeclContext &ac,
                                 OwnershipDiagReporter &reporter,
                                 ASTContext &ctx) {
  // The analysis currently has scalability issues for very large CFGs.
  // Bail out if it looks too large.
  if (cfg.getNumBlockIDs() > 300000)
    return;

  ConstBorrowInitChecker BorrowInit(reporter);
  OwnershipImpl *OS = new OwnershipImpl(ac, ctx);
  llvm::SmallVector<const Stmt *, 32> Pending{fd.getBody()};
  while (!Pending.empty()) {
    const Stmt *Statement = Pending.pop_back_val();
    if (!Statement)
      continue;
    if (const auto *Op = dyn_cast<UnaryOperator>(Statement))
      BorrowInit.collect(Op, fd, ac);
    if (const auto *Expression = dyn_cast<Expr>(Statement)) {
      OwnedAccessPath Access = OwnedAccessPath::get(Expression);
      string Path = Access.Base ? Access.fieldName() : "";
      while (!Path.empty()) {
        OS->RequiredFields.insert(Path);
        size_t Separator = Path.find('.');
        if (Separator == string::npos)
          break;
        Path.erase(0, Separator + 1);
      }
    }
    for (const Stmt *Child : Statement->children())
      Pending.push_back(Child);
  }

  BorrowInit.check(fd, cfg, ac);

  // Proceed with the worklist.
  ForwardDataflowWorklist worklist(cfg, ac);

  const CFGBlock *entry = &cfg.getEntry();
  const CFGBlock *exit = &cfg.getExit();

  bool isDestructor = false;

  // Mark all owned parameter Owned at the entry
  for (ParmVarDecl *PVD : fd.parameters()) {
    if (IsTrackedType(PVD->getType())) {
      if (const VarDecl *VD = dyn_cast<VarDecl>(PVD)) {
        OS->blocksEndStatus[entry].init(VD, OS->RequiredFields);
        OS->blocksEndStatus[entry].setToOwned(VD);
      }
    }
  }

  for (const CFGBlock *B : cfg.const_reverse_nodes()) {
    if (B != entry && !B->pred_empty()) {
      worklist.enqueueBlock(B);
    }
  }

  if (const TCMethodDecl *md = dyn_cast<TCMethodDecl>(&fd)) {
    isDestructor = md->isDestructor();
  }

  while (const CFGBlock *block = worklist.dequeue()) {
    Ownership::OwnershipStatus &preVal = OS->blocksBeginStatus[block];

    // meet operator
    Ownership::OwnershipStatus val;
    for (CFGBlock::const_pred_iterator it = block->pred_begin(),
                                       ei = block->pred_end();
         it != ei; ++it) {
      Ownership::OwnershipStatus Status = OS->blocksEndStatus[*it];
      OS->MaybeSetNull(block, *it, Status);
      val = OS->merge(val, Status);
    }

    OS->blocksEndStatus[block] =
        OS->runOnBlock(block, val, reporter, isDestructor);

    if (preVal.equals(val))
      continue;

    preVal = val;

    // Enqueue the value to the successors.
    worklist.enqueueSuccessors(block);
  }

  // check ownership rules of function parameters
  for (ParmVarDecl *PVD : fd.parameters()) {
    if (const VarDecl *VD = dyn_cast<VarDecl>(PVD)) {
      SmallVector<OwnershipDiagInfo> diags =
          OS->blocksEndStatus[exit].checkMemoryLeak(
              VD, fd.getSourceRange().getEnd(), isDestructor);
      reporter.addDiags(diags);
    }
  }

  delete OS;
}

#endif // ENABLE_TC
