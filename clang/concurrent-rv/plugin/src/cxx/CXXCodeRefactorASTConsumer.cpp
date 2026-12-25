//
// Created by sd on 2022/7/30.
//
#include "cxx/CXXCodeRefactorASTConsumer.h"
#include "util/env.h"
#include <utility>

using namespace clang::ast_matchers;
using namespace clang::ast_matchers::dynamic;
using namespace clang;
using namespace llvm;
using namespace ast_matchers;


/// read info from ah file to exEnv
/// represent the main info for each jointPoint in aspect by a string
/// add the matcher to astFinder for each jointPoint


CXXCodeRefactorASTConsumer::CXXCodeRefactorASTConsumer(const std::string &aspectPath, std::string file,
                                                       clang::CompilerInstance &CI, bool printSource, bool syncModel,bool afl,string result,bool isrtems,bool concurrentMode,const std::string& monitorPrefix,bool deadlockMode,bool dataraceMode,const std::string& ikosResultPath)
        : CodeRefactorHandler(bindList, std::move(file), CI, aspectPath, printSource, syncModel,result,isrtems,concurrentMode,monitorPrefix,deadlockMode,dataraceMode,ikosResultPath) {


    this->syncModel = syncModel;
    this->concurrentMode = concurrentMode;
    this->deadlockMode = deadlockMode;
    this->dataraceMode = dataraceMode;
    exEnv = getInfoFromPath(aspectPath);//2s
    this->CodeRefactorHandler.setEnv(exEnv);
    const auto funcdecl = functionDecl(isExpansionInMainFile(),
                                       hasName("main")).bind("main-Func");
    Finder.addMatcher(funcdecl, &CodeRefactorHandler);
    bindList.push_back("main-Func");
    /*const auto xAssignment = anyOf(
            //（such as x = 5）
            binaryOperator(
                    hasOperatorName("="),
                    hasLHS(declRefExpr(to(varDecl(hasName("x")))))
            ).bind("assign-stmt"),

            //（such as int x = 1）
            varDecl(
                    hasName("x"),
                    hasInitializer(anything())
            ).bind("assign-stmt")
    );
    Finder.addMatcher(xAssignment, &CodeRefactorHandler);
    bindList.push_back("assign-stmt");*/


    if (syncModel) {
        const auto mutexLK = cxxMemberCallExpr(isExpansionInMainFile(),anyOf(callee(functionDecl(hasName("lock"))),
                                                                             callee(functionDecl(hasName("unlock"))),
                                                                             callee(functionDecl(hasName("try_lock"))))).bind
                ("mutex-LK");

        bindList.push_back("mutex-LK");
        Finder.addMatcher(mutexLK, &CodeRefactorHandler);

        const auto mutexGuardOrUnique=varDecl(isExpansionInMainFile(),
                                              anyOf(hasType(cxxRecordDecl(hasName("lock_guard")))
                                                      ,hasType(cxxRecordDecl(hasName("unique_lock"))))).
                bind("mutex-Guard-Unique");

        bindList.push_back("mutex-Guard-Unique");
        Finder.addMatcher( mutexGuardOrUnique, &CodeRefactorHandler);

        const auto waitLK = cxxMemberCallExpr(isExpansionInMainFile(),callee(functionDecl(hasName("wait")))).bind
                ("wait-LK");

        bindList.push_back("wait-LK");
        Finder.addMatcher(waitLK, &CodeRefactorHandler);

        const auto pthreadMutexCall = callExpr(isExpansionInMainFile(),anyOf(callee(functionDecl(hasName("pthread_mutex_lock"))),
                                                                             callee(functionDecl(hasName("pthread_mutex_unlock"))),
                                                                             callee(functionDecl(hasName("pthread_mutex_trylock"))))).bind
                ("pthread-mutex");

        bindList.push_back("pthread-mutex");
        Finder.addMatcher(pthreadMutexCall , &CodeRefactorHandler);

    }

    if (concurrentMode) {
        // === Sync operations ===

        // C++ mutex lock/unlock/try_lock
        const auto concMutexLK = cxxMemberCallExpr(isExpansionInMainFile(),anyOf(callee(functionDecl(hasName("lock"))),
                                                                              callee(functionDecl(hasName("unlock"))),
                                                                              callee(functionDecl(hasName("try_lock"))))).bind
                ("conc-mutex");

        bindList.push_back("conc-mutex");
        Finder.addMatcher(concMutexLK, &CodeRefactorHandler);

        // lock_guard / unique_lock
        const auto concGuard=varDecl(isExpansionInMainFile(),
                                              anyOf(hasType(cxxRecordDecl(hasName("lock_guard")))
                                                      ,hasType(cxxRecordDecl(hasName("unique_lock"))))).
                bind("conc-guard");

        bindList.push_back("conc-guard");
        Finder.addMatcher(concGuard, &CodeRefactorHandler);

        // C++ condition_variable wait/notify_one/notify_all
        const auto concCondWait = cxxMemberCallExpr(isExpansionInMainFile(),anyOf(callee(functionDecl(hasName("wait"))),
                                                                              callee(functionDecl(hasName("notify_one"))),
                                                                              callee(functionDecl(hasName("notify_all"))))).bind
                ("conc-cond-cv");

        bindList.push_back("conc-cond-cv");
        Finder.addMatcher(concCondWait, &CodeRefactorHandler);

        // pthread mutex lock/unlock/trylock
        const auto concPthreadMutex = callExpr(isExpansionInMainFile(),anyOf(callee(functionDecl(hasName("pthread_mutex_lock"))),
                                                                             callee(functionDecl(hasName("pthread_mutex_unlock"))),
                                                                             callee(functionDecl(hasName("pthread_mutex_trylock"))))).bind
                ("conc-ptm");

        bindList.push_back("conc-ptm");
        Finder.addMatcher(concPthreadMutex, &CodeRefactorHandler);

        // pthread cond signal/broadcast/wait/timedwait
        const auto concPthreadCond = callExpr(isExpansionInMainFile(),anyOf(callee(functionDecl(hasName("pthread_cond_signal"))),
                                                                             callee(functionDecl(hasName("pthread_cond_broadcast"))),
                                                                             callee(functionDecl(hasName("pthread_cond_wait"))),
                                                                             callee(functionDecl(hasName("pthread_cond_timedwait"))))).bind
                ("conc-ptc");

        bindList.push_back("conc-ptc");
        Finder.addMatcher(concPthreadCond, &CodeRefactorHandler);

        // pthread_create / pthread_join
        const auto concPthreadThread = callExpr(isExpansionInMainFile(),anyOf(callee(functionDecl(hasName("pthread_create"))),
                                                                              callee(functionDecl(hasName("pthread_join"))))).bind
                ("conc-ptt");

        bindList.push_back("conc-ptt");
        Finder.addMatcher(concPthreadThread, &CodeRefactorHandler);

        // === Memory operations ===
        // Only instrument memory accesses when data-race detection is on
        // (-frv-datarace). Deadlock-only mode does not need them, and skipping
        // them avoids large overhead on every load/store.
        if (dataraceMode) {

          // Memory access: pointer dereference *p
          const auto concMemDeref =
              unaryOperator(isExpansionInMainFile(), hasOperatorName("*"),
                            hasUnaryOperand(hasType(isAnyPointer())))
                  .bind("conc-mem-deref");
          Finder.addMatcher(concMemDeref, &CodeRefactorHandler);
          bindList.push_back("conc-mem-deref");

          // Memory access: array subscript a[i] with pointer base
          const auto concMemArray =
              arraySubscriptExpr(isExpansionInMainFile(),
                                 hasBase(hasType(isAnyPointer())))
                  .bind("conc-mem-array");
          Finder.addMatcher(concMemArray, &CodeRefactorHandler);
          bindList.push_back("conc-mem-array");

          // Memory access: member access via arrow p->field
          const auto concMemArrow =
              memberExpr(isExpansionInMainFile(), isArrow())
                  .bind("conc-mem-arrow");
          Finder.addMatcher(concMemArrow, &CodeRefactorHandler);
          bindList.push_back("conc-mem-arrow");

          // Memory access: direct variable reference (global/static variables)
          // Matches DeclRefExpr referring to VarDecl at file scope or with static storage, complementing the pointer-based matchers above which handle *p, a[i], p->field.
          const auto concMemVar = declRefExpr(isExpansionInMainFile(),
                                              to(varDecl(unless(parmVarDecl()),
                                                         hasGlobalStorage())))
                                      .bind("conc-mem-var");
          Finder.addMatcher(concMemVar, &CodeRefactorHandler);
          bindList.push_back("conc-mem-var");
          // end if (dataraceMode)

          // Atomic RMW / atomic load/store builtins (e.g. __sync_val_compare_and_swap,
          // __atomic_compare_exchange_n). Modelled as acquire+release instead of plain read/write so lock-free code does not produce false races.
          // __sync_* / __atomic_* are CallExpr in this clang (callee FunctionDecl named e.g. __sync_val_compare_and_swap_4). The callee() matcher does not see through the BuiltinFnToFnPtr cast, so we match every CallExpr and filter by callee name + location in run() instead.
          // NOTE: isExpansionInMainFile() must NOT be used here: project headers
          // (e.g. lock-free-object-pool's wb_spin_lock.inl) carry the spinlock
          // __sync_lock_test_and_set / __sync_lock_release builtins — restricting
          // to the main file silently skipped them and the spinlock modeling
          // never fired. run() accepts the main file and files in its directory.
          const auto concAtomic =
              callExpr().bind("conc-atomic");
          Finder.addMatcher(concAtomic, &CodeRefactorHandler);
          bindList.push_back("conc-atomic");

          // malloc-family allocations (malloc-reuse shadow reset): the handler
          // only fires on the plain-assignment form p = malloc/calloc/realloc.
          const auto concMemAlloc =
              callExpr(isExpansionInMainFile(),
                       anyOf(callee(functionDecl(hasName("malloc"))),
                             callee(functionDecl(hasName("calloc"))),
                             callee(functionDecl(hasName("realloc"))))).bind("conc-mem-alloc");
          Finder.addMatcher(concMemAlloc, &CodeRefactorHandler);
          bindList.push_back("conc-mem-alloc");
        }
    }
/*    std::string matcherStr =
            "arraySubscriptExpr("
            "  hasBase(ignoringParenImpCasts(declRefExpr())),"
            "  hasIndex(integerLiteral(equals(0)))"
            ").bind(\"m\")";
    std:: string matcherStr2 ="binaryOperator(\n"
                              "  hasOperatorName(\"=\"),\n"
                              "  hasLHS(declRefExpr(to(varDecl(hasName(\"y\"))))),\n"
                              "  isExpansionInMainFile()\n"
                              ").bind(\"m\")";
    llvm::StringRef codeRef(matcherStr2);
    Diagnostics Error;
    llvm::Optional<DynTypedMatcher> OptM =
            clang::ast_matchers::dynamic::Parser::parseMatcherExpression(codeRef, &Error);
    if (!OptM) {
        llvm::errs() << "Matcher parse error: " << Error.toString() << "\n";
        return;
    }
    Finder.addDynamicMatcher(*OptM, &CodeRefactorHandler);

    std:: string matcherStr3 = "callExpr( isExpansionInMainFile(), callee(functionDecl( hasName(\"free\")))).bind(\"f\")";
    llvm::StringRef codeRef2(matcherStr3);
    llvm::Optional<DynTypedMatcher> OptM2 =
            clang::ast_matchers::dynamic::Parser::parseMatcherExpression(codeRef2, &Error);
    DynTypedMatcher fullDyn =*OptM2;
    auto onlyKind =
            ASTNodeKind::getFromNodeKind<clang::CallExpr>();
    auto restricted =
            clang::ast_matchers::dynamic::DynTypedMatcher::constructRestrictedWrapper(
                    fullDyn, onlyKind);

    Finder.addDynamicMatcher(restricted, &CodeRefactorHandler);*/

    for (auto jp: exEnv.getAspect().getJointPoint()) {
        auto orPointcuts = jp.getPoincut().getOrPointcuts();
        auto advice = jp.getAdvice();
        auto code = jp.getCode();
        Func *func;
        auto within=jp.getPoincut().getWithin();
        string funcScope = "";
        string nameScope = "";
        auto funcScopeMatcher=decl(hasDeclContext(translationUnitDecl()));
        auto nameSpaceScopeMatcher=decl(hasDeclContext(translationUnitDecl()));
        if(within.getPointcutType()==WITHIN)
        {

            funcScope = within.getFuncSpace();
            nameScope = within.getNameSpace();
            if (funcScope != "") {
                funcScopeMatcher=decl(hasDeclContext(functionDecl(hasName(funcScope))));
            }
            if (nameScope != "") {
                nameSpaceScopeMatcher= decl(hasDeclContext(functionDecl(hasName(nameScope))));
            }
        }

        for (int i = orPointcuts.size(); i > 0; i--) {
            auto orPointcut = orPointcuts[i - 1];
            for (auto basePointcut: orPointcut.getBasePointcuts()) {
                PointcutType pt = basePointcut.getPointcutType();
                //用户自定义AST matcher 切点
                if(pt == UD){
                    string Pointname = basePointcut.getVarname();
                    int number = this->CodeRefactorHandler.getCount();
                    Pointname=Pointname + ".bind("+"\"" + "udkey" + to_string(number) + "\")";
                    this->CodeRefactorHandler.setcount(number+1);
                    llvm::StringRef codeRef(Pointname);
                    Diagnostics Error;
                    llvm::Optional<DynTypedMatcher> OptM =
                            clang::ast_matchers::dynamic::Parser::parseMatcherExpression(codeRef, &Error);
                    if (!OptM) {
                        llvm::errs() << "Matcher parse error: " << Error.toString() << "\n";
                        return;
                    }
                    //basePointcut.setUDkey("udkey" + to_string(number));
                    this->CodeRefactorHandler.udkeyfunc.emplace("udkey" + to_string(number),basePointcut.getFuncString());
                    Finder.addDynamicMatcher(*OptM, &CodeRefactorHandler);

                }
                if(pt == ASSIGN){
                    string name = basePointcut.getVarname();
                    const auto assignStmtMatcher =
                            binaryOperator(
                                    hasOperatorName("="),
                                    hasLHS(declRefExpr(to(varDecl(hasName(name)))))
                            ).bind(name+"-assign-stmt"+advice.adviceTypeToString()+"-"+code);

                    const auto varDeclMatcher =
                            varDecl(
                                    hasName(name),
                                    hasInitializer(anything())
                            ).bind(name+"-decl-init"+advice.adviceTypeToString()+"-"+code);

                    Finder.addMatcher(assignStmtMatcher, &CodeRefactorHandler);
                    Finder.addMatcher(varDeclMatcher, &CodeRefactorHandler);
                    bindList.push_back(name+"-assign-stmt"+advice.adviceTypeToString()+"-"+code);
                    bindList.push_back(name+"-decl-init"+advice.adviceTypeToString()+"-"+code);
                }
                if (pt == CALL || pt == EXECUTION) {
                    func = basePointcut.getFunc();
                    if (pt == EXECUTION && advice.getAdviceType() != AFTER) {
                        const auto funcdecl = functionDecl(isExpansionInMainFile(),
                                                           hasName(func->getName())).bind(
                                func->getName() + "-execution-" + advice.adviceTypeToString() + "-" + code);

                        Finder.addMatcher(funcdecl, &CodeRefactorHandler);
                        bindList.push_back(func->getName() + "-execution-" + advice.adviceTypeToString() + "-" + code);
                    } else if (pt == EXECUTION && advice.getAdviceType() == AFTER) {
                        const auto rtstmt = returnStmt(isExpansionInMainFile(),
                                                       hasAncestor(functionDecl(hasName(func->getName())))).bind(
                                func->getName() + "-execution-rtstmt-" + advice.adviceTypeToString() + "-" + code);
                        Finder.addMatcher(rtstmt, &CodeRefactorHandler);
                        bindList.push_back(
                                func->getName() + "-execution-rtstmt-" + advice.adviceTypeToString() + "-" + code);
                    } else {//  Call
                        if (!func->getOperatorOp().empty()) {
                            if(within.getPointcutType()==WITHIN) {
                                const auto operatorCallExpr = cxxOperatorCallExpr(hasAncestor(funcScopeMatcher),
                                                                                  hasAncestor(nameSpaceScopeMatcher),
                                                                                  isExpansionInMainFile(),
                                                                                  hasOverloadedOperatorName(
                                                                                          func->getOperatorOp())).bind(
                                        func->getName() + "-operator-" + advice.adviceTypeToString() + "-" + code);
                                Finder.addMatcher(operatorCallExpr, &CodeRefactorHandler);

                                bindList.push_back(
                                        func->getName() + "-operator-" + advice.adviceTypeToString() + "-" + code);
                            }else
                            {
                                const auto operatorCallExpr = cxxOperatorCallExpr(
                                                                                  isExpansionInMainFile(),
                                                                                  hasOverloadedOperatorName(
                                                                                          func->getOperatorOp())).bind(
                                        func->getName() + "-operator-" + advice.adviceTypeToString() + "-" + code);
                                Finder.addMatcher(operatorCallExpr, &CodeRefactorHandler);

                                bindList.push_back(
                                        func->getName() + "-operator-" + advice.adviceTypeToString() + "-" + code);
                            }
                        } else {
                            if(within.getPointcutType()==WITHIN)
                            {
                                const auto callexpr = callExpr(hasAncestor(funcScopeMatcher),
                                                               hasAncestor(nameSpaceScopeMatcher),
                                                               isExpansionInMainFile(),
                                                               callee(functionDecl(hasName(func->getName())))).bind
                                                                       (func->getName() + "-call-" + advice.adviceTypeToString() + "-" + code);
                                Finder.addMatcher(callexpr, &CodeRefactorHandler);
                                bindList.push_back(func->getName() + "-call-" + advice.adviceTypeToString() + "-" + code);
                            }
                            else
                            {
                                const auto callexpr = callExpr( isExpansionInMainFile(),
                                                               callee(functionDecl(
                                                                       hasName(func->getName())))).bind(
                                        func->getName() + "-call-" + advice.adviceTypeToString() + "-" + code);
                                Finder.addMatcher(callexpr, &CodeRefactorHandler);
                                bindList.push_back(func->getName() + "-call-" + advice.adviceTypeToString() + "-" + code);
                            }

                        }
                    }
                } else if (pt == EXPR) {
                    func = basePointcut.getFunc();
                    if (func->getMethodKeyWord() != "") {
                        if (func->getMethodKeyWord() == "new") {
                            if(within.getPointcutType()==WITHIN)
                            {
                                auto expr = cxxNewExpr(hasAncestor(funcScopeMatcher), hasAncestor(nameSpaceScopeMatcher),isExpansionInMainFile()).bind(
                                        "new" + func->getName() + "-expr-" + advice.adviceTypeToString() + "-" + code);
                                Finder.addMatcher(expr, &CodeRefactorHandler);
                            }
                            else
                            {
                                auto expr = cxxNewExpr(isExpansionInMainFile()).bind(
                                        "new" + func->getName() + "-expr-" + advice.adviceTypeToString() + "-" + code);
                                Finder.addMatcher(expr, &CodeRefactorHandler);
                            }


                        } else {
                            if(within.getPointcutType()==WITHIN)
                            {
                                const auto expr = cxxDeleteExpr(hasAncestor(funcScopeMatcher), hasAncestor(nameSpaceScopeMatcher),
                                                                isExpansionInMainFile()).bind(
                                        "delete" + func->getName() + "-expr-" + advice.adviceTypeToString() + "-" + code);
                                Finder.addMatcher(expr, &CodeRefactorHandler);
                            }else
                            {
                                const auto expr = cxxDeleteExpr(isExpansionInMainFile()).bind(
                                        "delete" + func->getName() + "-expr-" + advice.adviceTypeToString() + "-" + code);
                                Finder.addMatcher(expr, &CodeRefactorHandler);
                            }

                        }
                    } else {
                        if(within.getPointcutType()==WITHIN)
                        {
                            const auto expr = cxxConstructExpr(hasAncestor(funcScopeMatcher), hasAncestor(nameSpaceScopeMatcher),isExpansionInMainFile(),
                                                               hasDeclaration(cxxConstructorDecl(
                                                                       hasName(func->getName())))).bind(
                                    func->getName() + "-expr-" + advice.adviceTypeToString() + "-" + code);
                            Finder.addMatcher(expr, &CodeRefactorHandler);
                        }
                        else
                        {
                            const auto expr = cxxConstructExpr(isExpansionInMainFile(),
                                                               hasDeclaration(cxxConstructorDecl(
                                                                       hasName(func->getName())))).bind(
                                    func->getName() + "-expr-" + advice.adviceTypeToString() + "-" + code);
                            Finder.addMatcher(expr, &CodeRefactorHandler);
                        }

                    }
                    bindList.push_back(
                            func->getMethodKeyWord() + func->getName() + "-expr-" + advice.adviceTypeToString() + "-" +
                            code);
                } else if (pt == DEREF) {
                    if(within.getPointcutType()==WITHIN)
                    {
                        const auto derefPointerUnary =
                                unaryOperator(hasAncestor(funcScopeMatcher), hasAncestor(nameSpaceScopeMatcher), isExpansionInMainFile(),
                                              hasUnaryOperand(hasType(isAnyPointer())),
                                              hasOperatorName("*")).bind(
                                        "unary-deref-" + advice.adviceTypeToString());

                        const auto derefPointerMember = memberExpr(hasAncestor(funcScopeMatcher), hasAncestor(nameSpaceScopeMatcher), isExpansionInMainFile(),
                                                                   isArrow(),
                                                                   hasObjectExpression(hasType(isAnyPointer()))).bind(
                                "member-deref-" + advice.adviceTypeToString());
                        const auto derefPointerArray = arraySubscriptExpr(hasAncestor(funcScopeMatcher), hasAncestor(nameSpaceScopeMatcher),
                                                                          isExpansionInMainFile(),
                                                                          hasBase(hasType(isAnyPointer()))).bind(
                                "array-deref-" + advice.adviceTypeToString());
                        Finder.addMatcher(derefPointerUnary, &CodeRefactorHandler);
                        Finder.addMatcher(derefPointerMember, &CodeRefactorHandler);
                        Finder.addMatcher(derefPointerArray, &CodeRefactorHandler);
                        bindList.push_back("unary-deref-" + advice.adviceTypeToString());
                        bindList.push_back("member-deref-" + advice.adviceTypeToString());
                        bindList.push_back(
                                "array-deref-" + advice.adviceTypeToString());// will make some errors in some context!
                    }
                    else
                    {
                        const auto derefPointerUnary =
                                unaryOperator( isExpansionInMainFile(),
                                              hasUnaryOperand(hasType(isAnyPointer())),
                                              hasOperatorName("*")).bind(
                                        "unary-deref-" + advice.adviceTypeToString());
                        Finder.addMatcher(derefPointerUnary, &CodeRefactorHandler);

                        const auto derefPointerMember = memberExpr(isExpansionInMainFile(),
                                                                   isArrow(),
                                                                   hasObjectExpression(hasType(isAnyPointer()))).bind(
                                "member-deref-" + advice.adviceTypeToString());
                        const auto derefPointerArray = arraySubscriptExpr(
                                                                          isExpansionInMainFile(),
                                                                          hasBase(hasType(isAnyPointer()))).bind(
                                "array-deref-" + advice.adviceTypeToString());
                        Finder.addMatcher(derefPointerUnary, &CodeRefactorHandler);
                        Finder.addMatcher(derefPointerMember, &CodeRefactorHandler);
                        Finder.addMatcher(derefPointerArray, &CodeRefactorHandler);
                        bindList.push_back("unary-deref-" + advice.adviceTypeToString());
                        bindList.push_back("member-deref-" + advice.adviceTypeToString());
                        bindList.push_back(
                                "array-deref-" + advice.adviceTypeToString());// will make some errors in some context!
                    }

                } else if (pt == END_PROGRAM) {
                    const auto exit = callExpr(isExpansionInMainFile(), callee(functionDecl(hasName("exit")))).bind
                            ("exit-endProgram-" + advice.adviceTypeToString());

                    const auto callRtStmt = returnStmt(forFunction(hasName("main"))).bind(
                            "calRt-endProgram-" + advice.adviceTypeToString());
                    Finder.addMatcher(exit, &CodeRefactorHandler);
                    bindList.push_back("exit-endProgram-" + advice.adviceTypeToString());
                    Finder.addMatcher(callRtStmt, &CodeRefactorHandler);
                    bindList.push_back("calRt-endProgram-" + advice.adviceTypeToString());
                } else if (pt == WITHIN) {
                    funcScope = basePointcut.getFuncSpace();
                    nameScope = basePointcut.getNameSpace();
                    if (funcScope != "") {
                        funcScopeMatcher=decl(hasDeclContext(functionDecl(hasName(funcScope))));
                    }
                    if (nameScope != "") {
                        nameSpaceScopeMatcher= decl(hasDeclContext(functionDecl(hasName(nameScope))));
                    }
                }
            }
        }
    }
    if(afl)
    {
        const auto exit = callExpr(isExpansionInMainFile(), callee(functionDecl(hasName("exit")))).bind
                ("exit-dump-before");
        const auto callRtStmt = returnStmt(forFunction(hasName("main"))).bind(
                "calRt-dump-before" );
        Finder.addMatcher(exit, &CodeRefactorHandler);
        bindList.push_back("exit-dump-before");
        Finder.addMatcher(callRtStmt, &CodeRefactorHandler);
        bindList.push_back("calRt-dump-before");
    }
}

