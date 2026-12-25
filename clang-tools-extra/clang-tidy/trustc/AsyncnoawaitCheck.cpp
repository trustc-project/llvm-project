//===--- AsyncnoawaitCheck.cpp - clang-tidy -------------------------------===//

#include "AsyncnoawaitCheck.h"
#include "clang/AST/ASTContext.h"
#include "clang/AST/Decl.h"
#include "clang/ASTMatchers/ASTMatchFinder.h"
#include "clang/ASTMatchers/ASTMatchers.h"

using namespace clang::ast_matchers;

namespace clang {
namespace tidy {
namespace trustc {

void AsyncnoawaitCheck::registerMatchers(MatchFinder *Finder) {
  // _Async functions are transformed by the compiler:
  //   _Async int get_value(void) -> compiler generates __get_value() which
  //   returns struct _Futureget_value * (a pointer to a struct whose name
  //   starts with "_Future"). The CallExpr in the AST references the generated
  //   function, not the original _Async function, so isAsyncSpecified() cannot
  //   be used directly on the callee.
  //
  // Instead, match all CallExpr not inside _Await, and check in the callback
  // whether the callee is a compiler-generated _Future wrapper function.
  // Also bind the immediately enclosing function so we can skip calls that
  // occur inside _Future struct method implementations (compiler-generated).
  Finder->addMatcher(
      callExpr(unless(hasAncestor(awaitExpr())),
               hasAncestor(functionDecl().bind("caller_func")))
          .bind("async_call"),
      this);
}

void AsyncnoawaitCheck::check(const MatchFinder::MatchResult &Result) {
  const auto *CE = Result.Nodes.getNodeAs<CallExpr>("async_call");
  // Dependent calls in a template pattern have no callable prototype yet.
  // getCallReturnType() assumes that prototype exists; wait for instantiation.
  if (!CE || CE->isTypeDependent() || CE->getCallee()->isTypeDependent())
    return;

  // The compiler rewrites _Async functions: a call to _Async get_value()
  // becomes a call to __get_value() which returns "struct _Future<name> *".
  // We identify such calls by checking if the call expression's return type
  // is a pointer to a struct whose name starts with "_Future".
  // TrustC intrinsics may have a placeholder callee type rather than a
  // FunctionType. The expression already carries their semantic result type.
  QualType CallType = CE->getType();
  if (CallType.isNull() || CallType->isDependentType())
    return;
  const auto *PtrTy = CallType->getAs<PointerType>();
  if (!PtrTy)
    return;
  const auto *RT = dyn_cast<RecordType>(PtrTy->getPointeeType().getTypePtr());
  if (!RT || !RT->getDecl()->getIdentifier() ||
      !RT->getDecl()->getName().startswith("_Future"))
    return;

  // Skip calls that occur inside compiler-generated _Future struct methods
  // (e.g. __get_value, free, poll inside _Futureget_value).  Those internal
  // calls do not need _Await.
  const auto *Caller = Result.Nodes.getNodeAs<FunctionDecl>("caller_func");
  if (Caller) {
    const auto *CallerRD = dyn_cast<RecordDecl>(Caller->getDeclContext());
    if (CallerRD && CallerRD->getIdentifier() &&
        CallerRD->getName().startswith("_Future"))
      return;
  }

  SourceLocation Loc = CE->getBeginLoc();
  if (Loc.isInvalid() ||
      Result.Context->getSourceManager().isInSystemHeader(Loc))
    return;

  diag(Loc, "calling '_Async' function without '_Await' may discard "
            "the return value");
}

} // namespace trustc
} // namespace tidy
} // namespace clang
