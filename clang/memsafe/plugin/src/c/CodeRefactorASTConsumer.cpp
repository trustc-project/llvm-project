//
// Created by sd on 2022/7/30.
//
#include "c/CodeRefactorASTConsumer.h"
#include "util/env.h"
#include <utility>

using namespace clang;
using namespace llvm;
using namespace ast_matchers;

/// read info from ah file to exEnv
/// represent the main info for each jointPoint in aspect by a string
/// add the matcher to astFinder for each jointPoint
CodeRefactorASTConsumer::CodeRefactorASTConsumer( const std::string& aspectPath, std::string file,
                                                       clang::CompilerInstance &CI, bool printSource)
        : CodeRefactorHandler(bindList, std::move(file), CI, aspectPath,printSource) {


    // Dedicated memsafe path: fixed AST matchers written here directly.
    // No .ah file, no antlr parsing, no Env/pointcut machinery.
    if (aspectPath == "memsafe") {
        exEnv = Env();   // unused for memsafe (handled by dedicated binds in run())
        this->CodeRefactorHandler.setEnv(exEnv);
        const auto msMalloc = callExpr(isExpansionInMainFile(),
                callee(functionDecl(hasAnyName("malloc", "calloc", "realloc")))).bind("memsafe-malloc-call");
        const auto msFree = callExpr(isExpansionInMainFile(),
                callee(functionDecl(hasName("free")))).bind("memsafe-free-call");
        Finder.addMatcher(msMalloc, &CodeRefactorHandler);
        Finder.addMatcher(msFree, &CodeRefactorHandler);
        bindList.push_back("memsafe-malloc-call");
        bindList.push_back("memsafe-free-call");
        return;
    }
    exEnv = getInfoFromPath(aspectPath);
    this->CodeRefactorHandler.setEnv(exEnv);
    for (auto jp: exEnv.getAspect().getJointPoint()) {
        auto orPointcuts = jp.getPoincut().getOrPointcuts();
        auto advice = jp.getAdvice();
        auto code = jp.getCode();
        string funcString;
        Func *func;
        bool withinScope=false;
        string funcScope="";
        for (int i=orPointcuts.size();i>0;i--) {
            auto orPointcut=orPointcuts[i-1];
            for (auto basePointcut: orPointcut.getBasePointcuts()) {
                PointcutType pt = basePointcut.getPointcutType();
                if (pt == CALL || pt == EXECUTION) {
                    funcString = basePointcut.getFuncString().substr(1, basePointcut.getFuncString().size() - 2);
                    func = basePointcut.getFunc();
                    if (pt == EXECUTION && advice.getAdviceType() != AFTER) {
                        const auto funcdecl = functionDecl(isExpansionInMainFile(),
                                                           hasName(func->getName())).bind(
                                func->getName() + "-execution-" + advice.adviceTypeToString());

                        Finder.addMatcher(funcdecl, &CodeRefactorHandler);
                        bindList.push_back(func->getName() + "-execution-" + advice.adviceTypeToString());
                    } else if (pt == EXECUTION && advice.getAdviceType() == AFTER) {
                        const auto rtstmt = returnStmt(isExpansionInMainFile(),
                                                       hasAncestor(functionDecl(hasName(func->getName())))).bind(
                                func->getName() + "-execution-rtstmt-" + advice.adviceTypeToString());
                        Finder.addMatcher(rtstmt, &CodeRefactorHandler);
                        bindList.push_back(func->getName() + "-execution-rtstmt-" + advice.adviceTypeToString());
                    } else {
                        if(withinScope)
                        {
                            auto funcAdopter=hasAncestor(functionDecl(hasName(funcScope)));
                            const auto callexpr = callExpr(funcAdopter,isExpansionInMainFile(),
                                                           callee(functionDecl(hasName(func->getName())))).bind(
                                    func->getName() + "-call-" + advice.adviceTypeToString());
                            Finder.addMatcher(callexpr, &CodeRefactorHandler);
                        }
                        else{
                            const auto callexpr = callExpr(isExpansionInMainFile(),
                                                           callee(functionDecl(hasName(func->getName())))).bind(
                                    func->getName() + "-call-" + advice.adviceTypeToString());
                            Finder.addMatcher(callexpr, &CodeRefactorHandler);
                        }
                        bindList.push_back(func->getName() + "-call-" + advice.adviceTypeToString());
                    }
                } else if (pt == DEREF) {
                    if(withinScope) {
                        auto funcAdopter = hasAncestor(functionDecl(hasName(funcScope)));
                        const auto derefPointerUnary =
                                declRefExpr(funcAdopter,isExpansionInMainFile(), to(varDecl(hasType(isAnyPointer()))),
                                            hasAncestor(unaryOperator(hasOperatorName("*")).bind("unary"))).bind(
                                        "unary-deref-" + advice.adviceTypeToString());

                        const auto derefPointerMember = memberExpr(funcAdopter,isExpansionInMainFile(), isArrow()).bind(
                                "member-deref-" + advice.adviceTypeToString());
                        const auto derefPointerArray = arraySubscriptExpr(funcAdopter,isExpansionInMainFile(),
                                                                          hasBase(implicitCastExpr(
                                                                                  hasSourceExpression(anyOf(
                                                                                          declRefExpr(to(varDecl(
                                                                                                  hasType(isAnyPointer())))),
                                                                                          memberExpr(
                                                                                                  isArrow())))))).bind(
                                "array-deref-" + advice.adviceTypeToString());
                        Finder.addMatcher(derefPointerUnary, &CodeRefactorHandler);
                        Finder.addMatcher(derefPointerMember, &CodeRefactorHandler);
                        Finder.addMatcher(derefPointerArray, &CodeRefactorHandler);
                    } else {
                        /// add deref pointer to matcher
                        const auto derefPointerUnary =
                                declRefExpr(isExpansionInMainFile(), to(varDecl(hasType(isAnyPointer()))),
                                            hasAncestor(unaryOperator(hasOperatorName("*")).bind("unary"))).bind(
                                        "unary-deref-" + advice.adviceTypeToString());

                        const auto derefPointerMember = memberExpr(isExpansionInMainFile(), isArrow()).bind(
                                "member-deref-" + advice.adviceTypeToString());
                        const auto derefPointerArray = arraySubscriptExpr(isExpansionInMainFile(),
                                                                          hasBase(implicitCastExpr(
                                                                                  hasSourceExpression(anyOf(
                                                                                          declRefExpr(to(varDecl(
                                                                                                  hasType(isAnyPointer())))),
                                                                                          memberExpr(
                                                                                                  isArrow())))))).bind(
                                "array-deref-" + advice.adviceTypeToString());
                        Finder.addMatcher(derefPointerUnary, &CodeRefactorHandler);
                        Finder.addMatcher(derefPointerMember, &CodeRefactorHandler);
                        Finder.addMatcher(derefPointerArray, &CodeRefactorHandler);
                    }
                    bindList.push_back("unary-deref-" + advice.adviceTypeToString());
                    bindList.push_back("member-deref-" + advice.adviceTypeToString());
                    bindList.push_back("array-deref-" + advice.adviceTypeToString());
                } else if (pt == END_PROGRAM) {
                    const auto exit = callExpr(isExpansionInMainFile(), callee(functionDecl(hasName("exit")))).bind
                            ("exit-endProgram-" + advice.adviceTypeToString());
                    const auto originRtStmt = returnStmt(isExpansionInMainFile(),
                                                         hasAncestor(functionDecl(hasName("main"))),
                                                         unless(hasReturnValue(callExpr()))).bind(
                            "originRt-endProgram-" + advice.adviceTypeToString());
                    const auto callRtStmt = returnStmt(isExpansionInMainFile(),
                                                       hasAncestor(functionDecl(hasName("main"))),
                                                       hasReturnValue(callExpr())).bind(
                            "calRt-endProgram-" + advice.adviceTypeToString());
                    Finder.addMatcher(exit, &CodeRefactorHandler);
                    bindList.push_back("exit-endProgram-" + advice.adviceTypeToString());
                    Finder.addMatcher(originRtStmt, &CodeRefactorHandler);
                    bindList.push_back("originRt-endProgram-" + advice.adviceTypeToString());
                    Finder.addMatcher(callRtStmt, &CodeRefactorHandler);
                    bindList.push_back("calRt-endProgram-" + advice.adviceTypeToString());
                }else if(pt == WITHIN) {
                    withinScope = true;
                    funcScope = basePointcut.getFuncSpace();
                }
            }
        }
    }
}

