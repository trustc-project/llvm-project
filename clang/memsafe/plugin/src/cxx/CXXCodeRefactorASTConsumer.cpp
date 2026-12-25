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
                                                       clang::CompilerInstance &CI, bool printSource, bool syncModel,bool afl,string result,bool isrtems)
        : CodeRefactorHandler(bindList, std::move(file), CI, aspectPath, printSource, syncModel,result,isrtems) {


    this->syncModel = syncModel;
    // Dedicated memsafe path: fixed AST matchers written here directly.
    // No .ah file, no antlr parsing, no Env/pointcut machinery.
    if (aspectPath == "memsafe") {
        exEnv = Env();
        this->CodeRefactorHandler.setEnv(exEnv);
        // Expressions inside sizeof/alignof are NEVER evaluated: instrumenting
        // them reuses an unevaluated-marked subtree in runtime position, which
        // trips "should not emit an unevaluated operand" in codegen (assert()
        // expands to a sizeof of its argument — this is how real TC code hits it).
        const auto msEvaluated = unless(hasAncestor(unaryExprOrTypeTraitExpr()));
        const auto msMalloc = callExpr(isExpansionInMainFile(),
                callee(functionDecl(hasAnyName("malloc", "calloc"))),
                // inside safe_malloc's body the caller-side safe-malloc matcher
                // already registers the block; a second ms_alloc would re-key it
                // and make every alias look like UAF
                unless(hasAncestor(functionDecl(hasName("safe_malloc")))),
                msEvaluated).bind("memsafe-malloc-call");
        const auto msAlloca = callExpr(isExpansionInMainFile(),
                callee(functionDecl(hasAnyName("alloca", "__builtin_alloca"))),
                msEvaluated).bind("memsafe-alloca-call");
        const auto msRealloc = callExpr(isExpansionInMainFile(),
                callee(functionDecl(hasName("realloc"))),
                msEvaluated).bind("memsafe-realloc-call");
        const auto msFree = callExpr(isExpansionInMainFile(),
                callee(functionDecl(hasName("free"))),
                // inside safe_free's body the caller-side safe-free matcher
                // already invalidates the block; a second ms_free would read
                // as double-free
                unless(hasAncestor(functionDecl(hasName("safe_free")))),
                msEvaluated).bind("memsafe-free-call");
        // trustc_safety.th wrappers: register/free the block at the caller
        // site — the wrapper bodies live in headers / prebuilt libs and may be
        // uninstrumented, so the caller is the only reliable join point.
        const auto msSafeMalloc = callExpr(isExpansionInMainFile(),
                callee(functionDecl(hasName("safe_malloc"))),
                msEvaluated).bind("memsafe-safe-malloc-call");
        const auto msSafeFree = callExpr(isExpansionInMainFile(),
                callee(functionDecl(hasName("safe_free"))),
                msEvaluated).bind("memsafe-safe-free-call");
        // forget<T>(): deliberate leak — mark the block so the exit leak scan
        // skips it (matches the TC static layer, which accepts forget).
        const auto msForget = callExpr(isExpansionInMainFile(),
                callee(functionDecl(hasName("forget"))),
                msEvaluated).bind("memsafe-forget-call");
        // safe_printf(fmt,...) / safe_swap(l,r) deref their args inside the
        // header body (uninstrumented) — check the args at the call site so
        // null / uninit / UAF / bounds violations are still caught.
        const auto msSafePrintf = callExpr(isExpansionInMainFile(),
                callee(functionDecl(hasName("safe_printf"))),
                msEvaluated).bind("memsafe-safe-printf-call");
        const auto msSafeSwap = callExpr(isExpansionInMainFile(),
                callee(functionDecl(hasName("safe_swap"))),
                msEvaluated).bind("memsafe-safe-swap-call");
        const auto msMemFn = callExpr(isExpansionInMainFile(),
                callee(functionDecl(hasAnyName(
                        "memcpy", "memmove", "memset", "memccpy", "memchr",
                        "bzero", "bcopy", "strncpy", "snprintf", "vsnprintf",
                        "fgets", "fread", "read"))),
                msEvaluated).bind("memsafe-memfn-call");
        const auto msStrFn = callExpr(isExpansionInMainFile(),
                callee(functionDecl(hasAnyName(
                        "strcpy", "strcat", "strlen", "strcmp",
                        "strchr", "strrchr", "strstr"))),
                msEvaluated).bind("memsafe-strfn-call");
        const auto msDeref = unaryOperator(isExpansionInMainFile(), hasOperatorName("*"),
                hasUnaryOperand(hasType(isAnyPointer())), msEvaluated).bind("memsafe-deref");
        const auto msSubscript = arraySubscriptExpr(isExpansionInMainFile(),
                msEvaluated).bind("memsafe-subscript");
        const auto msExit = returnStmt(isExpansionInMainFile(),
                hasAncestor(functionDecl(hasName("main")))).bind("memsafe-exit");
        const auto msStackArr = varDecl(isExpansionInMainFile(),
                hasType(arrayType())).bind("memsafe-stack-array");
        const auto msMember = memberExpr(isExpansionInMainFile(),
                isArrow(), msEvaluated).bind("memsafe-member-arrow");
        const auto msAssign = binaryOperator(isExpansionInMainFile(), hasOperatorName("="),
                hasLHS(ignoringParenImpCasts(declRefExpr(to(varDecl(hasType(pointerType())))))),
                msEvaluated).bind("memsafe-assign");
        const auto msDeclInit = varDecl(isExpansionInMainFile(),
                hasType(pointerType()), hasInitializer(anything())).bind("memsafe-decl-init");
        const auto msAddrOf = unaryOperator(isExpansionInMainFile(),
                hasOperatorName("&"), msEvaluated).bind("memsafe-addr-of");
        Finder.addMatcher(msMalloc, &CodeRefactorHandler);
        Finder.addMatcher(msAlloca, &CodeRefactorHandler);
        Finder.addMatcher(msRealloc, &CodeRefactorHandler);
        Finder.addMatcher(msFree, &CodeRefactorHandler);
        Finder.addMatcher(msSafeMalloc, &CodeRefactorHandler);
        Finder.addMatcher(msSafeFree, &CodeRefactorHandler);
        Finder.addMatcher(msForget, &CodeRefactorHandler);
        Finder.addMatcher(msSafePrintf, &CodeRefactorHandler);
        Finder.addMatcher(msSafeSwap, &CodeRefactorHandler);
        Finder.addMatcher(msMemFn, &CodeRefactorHandler);
        Finder.addMatcher(msStrFn, &CodeRefactorHandler);
        Finder.addMatcher(msDeref, &CodeRefactorHandler);
        Finder.addMatcher(msSubscript, &CodeRefactorHandler);
        Finder.addMatcher(msExit, &CodeRefactorHandler);
        Finder.addMatcher(msStackArr, &CodeRefactorHandler);
        Finder.addMatcher(msMember, &CodeRefactorHandler);
        Finder.addMatcher(msAssign, &CodeRefactorHandler);
        Finder.addMatcher(msDeclInit, &CodeRefactorHandler);
        Finder.addMatcher(msAddrOf, &CodeRefactorHandler);
        bindList.push_back("memsafe-malloc-call");
        bindList.push_back("memsafe-alloca-call");
        bindList.push_back("memsafe-realloc-call");
        bindList.push_back("memsafe-free-call");
        bindList.push_back("memsafe-safe-malloc-call");
        bindList.push_back("memsafe-safe-free-call");
        bindList.push_back("memsafe-forget-call");
        bindList.push_back("memsafe-safe-printf-call");
        bindList.push_back("memsafe-safe-swap-call");
        bindList.push_back("memsafe-memfn-call");
        bindList.push_back("memsafe-strfn-call");
        bindList.push_back("memsafe-deref");
        bindList.push_back("memsafe-subscript");
        bindList.push_back("memsafe-exit");
        bindList.push_back("memsafe-stack-array");
        bindList.push_back("memsafe-member-arrow");
        bindList.push_back("memsafe-assign");
        bindList.push_back("memsafe-decl-init");
        bindList.push_back("memsafe-addr-of");
        return;
    }
    exEnv = getInfoFromPath(aspectPath);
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

