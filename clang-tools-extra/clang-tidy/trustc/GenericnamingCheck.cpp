//===--- GenericnamingCheck.cpp - clang-tidy ------------------------------===//

#include "GenericnamingCheck.h"
#include "clang/AST/ASTContext.h"
#include "clang/AST/DeclTemplate.h"
#include "clang/ASTMatchers/ASTMatchFinder.h"
#include "clang/ASTMatchers/ASTMatchers.h"

using namespace clang::ast_matchers;

namespace clang {
namespace tidy {
namespace trustc {

void GenericnamingCheck::registerMatchers(MatchFinder *Finder) {
  // Match instantiations of TC generic records.  We retrieve the template
  // parameter names from the ClassTemplateSpecializationDecl.
  Finder->addMatcher(
      recordDecl(isTCGenericRecord()).bind("generic_record"),
      this);
}

void GenericnamingCheck::check(const MatchFinder::MatchResult &Result) {
  const auto *RD = Result.Nodes.getNodeAs<RecordDecl>("generic_record");
  if (!RD)
    return;

  const auto *CTSD = dyn_cast<ClassTemplateSpecializationDecl>(RD);
  if (!CTSD)
    return;

  // Get the template declaration to inspect parameter names.
  const ClassTemplateDecl *CTD = CTSD->getSpecializedTemplate();
  if (!CTD)
    return;

  TemplateParameterList *TPL = CTD->getTemplateParameters();
  if (!TPL)
    return;

  SourceLocation Loc = RD->getLocation();
  if (Loc.isInvalid() ||
      Result.Context->getSourceManager().isInSystemHeader(Loc))
    return;

  for (const NamedDecl *ND : *TPL) {
    if (!ND->getIdentifier())
      continue;
    StringRef Name = ND->getName();
    if (Name.size() <= 1) {
      diag(Loc, "generic type parameter '%0' should have a meaningful name")
          << Name;
    }
  }
}

} // namespace trustc
} // namespace tidy
} // namespace clang
