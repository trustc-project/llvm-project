//===--- GenericunusedparamCheck.cpp - clang-tidy -------------------------===//

#include "GenericunusedparamCheck.h"
#include "clang/AST/ASTContext.h"
#include "clang/AST/DeclTemplate.h"
#include "clang/AST/RecursiveASTVisitor.h"
#include "clang/ASTMatchers/ASTMatchFinder.h"
#include "clang/ASTMatchers/ASTMatchers.h"

using namespace clang::ast_matchers;

namespace clang {
namespace tidy {
namespace trustc {

void GenericunusedparamCheck::registerMatchers(MatchFinder *Finder) {
  Finder->addMatcher(functionTemplateDecl().bind("func_template"), this);
  Finder->addMatcher(classTemplateDecl().bind("class_template"), this);
}

/// Whether a type mentions the template parameter at the given index/depth.
/// Only the written type is inspected: typedefs and elaborated types are
/// looked through, record bodies are not entered.
namespace {
class ParmUseVisitor : public RecursiveASTVisitor<ParmUseVisitor> {
public:
  ParmUseVisitor(unsigned Index, unsigned Depth) : Index(Index), Depth(Depth) {}

  bool VisitTemplateTypeParmType(const TemplateTypeParmType *T) {
    Used |= T->getIndex() == Index && T->getDepth() == Depth;
    return true;
  }

  bool VisitTypedefType(const TypedefType *T) {
    return TraverseType(T->desugar());
  }

  bool Used = false;

private:
  unsigned Index;
  unsigned Depth;
};
} // namespace

static bool mentionsParm(QualType QT, unsigned Index, unsigned Depth) {
  ParmUseVisitor Visitor(Index, Depth);
  // Traverse the written type, including expressions in dependent array
  // bounds/decltype/template arguments, without entering referenced records.
  Visitor.TraverseType(QT);
  return Visitor.Used;
}

void GenericunusedparamCheck::check(const MatchFinder::MatchResult &Result) {
  const SourceManager &SM = *Result.SourceManager;

  if (const auto *FTD =
          Result.Nodes.getNodeAs<FunctionTemplateDecl>("func_template")) {
    if (!FTD->isThisDeclarationADefinition())
      return;
    const FunctionDecl *FD = FTD->getTemplatedDecl();
    const TemplateParameterList *Params = FTD->getTemplateParameters();
    if (!FD || !Params)
      return;

    for (unsigned I = 0; I < Params->size(); ++I) {
      const auto *TP = dyn_cast<TemplateTypeParmDecl>(Params->getParam(I));
      if (!TP || TP->getLocation().isInvalid() ||
          SM.isInSystemHeader(TP->getLocation()))
        continue;

      bool Used = mentionsParm(FD->getReturnType(), TP->getIndex(),
                               TP->getDepth());
      for (const auto *P : FD->parameters())
        Used = Used || mentionsParm(P->getType(), TP->getIndex(),
                                    TP->getDepth());

      if (!Used)
        diag(TP->getLocation(),
             "generic type parameter '%0' is not used in the function "
             "signature")
            << TP->getName();
    }
    return;
  }

  if (const auto *CTD =
          Result.Nodes.getNodeAs<ClassTemplateDecl>("class_template")) {
    const RecordDecl *RD = dyn_cast<RecordDecl>(CTD->getTemplatedDecl());
    const TemplateParameterList *Params = CTD->getTemplateParameters();
    if (!RD || !Params)
      return;

    for (unsigned I = 0; I < Params->size(); ++I) {
      const auto *TP = dyn_cast<TemplateTypeParmDecl>(Params->getParam(I));
      if (!TP || TP->getLocation().isInvalid() ||
          SM.isInSystemHeader(TP->getLocation()))
        continue;

      bool Used = false;
      for (const auto *F : RD->fields()) {
        ParmUseVisitor Visitor(TP->getIndex(), TP->getDepth());
        Visitor.TraverseType(F->getType());
        for (const Attr *A : F->attrs())
          Visitor.TraverseAttr(const_cast<Attr *>(A));
        Used |= Visitor.Used;
      }

      if (!Used)
        diag(TP->getLocation(),
             "generic type parameter '%0' is not used in the record "
             "definition")
            << TP->getName();
    }
  }
}

} // namespace trustc
} // namespace tidy
} // namespace clang
