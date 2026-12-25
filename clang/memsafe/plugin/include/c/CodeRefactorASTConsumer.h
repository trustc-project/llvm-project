//
// Created by sd on 2022/7/30.
//

#ifndef ASPECTC_CXXCODEREFACTORASTCONSUMER_H
#define ASPECTC_CODEREFACTORASTCONSUMER_H

#include "CodeRefactorMatcher.h"
#include "antlr.h"
//-----------------------------------------------------------------------------
// ASTConsumer
//-----------------------------------------------------------------------------

class CodeRefactorASTConsumer : public clang::ASTConsumer {
public:
    CodeRefactorASTConsumer(const std::string& aspectPath, std::string file, clang::CompilerInstance &CI, bool printSource);
    void HandleTranslationUnit(clang::ASTContext &Ctx) override {
        Finder.matchAST(Ctx);
    }
private:
    clang::ast_matchers::MatchFinder Finder;
    CodeRefactorMatcher CodeRefactorHandler;
    /// represent each jointPoint by string
    vector<string> bindList;
};

#endif //ASPECTC_CXXCODEREFACTORASTCONSUMER_H
