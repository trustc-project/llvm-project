//
// Created by sd on 2022/7/30.
//

#ifndef ASPECTC_CXXCODEREFACTORASTCONSUMER_H
#define ASPECTC_CXXCODEREFACTORASTCONSUMER_H

#include "CXXCodeRefactorMatcher.h"
#include "antlr.h"
#include "clang/ASTMatchers/Dynamic/Registry.h"
#include "clang/ASTMatchers/Dynamic/Parser.h"
#include "clang/Tooling/Tooling.h"
#include "clang/ASTMatchers/ASTMatchFinder.h"
//-----------------------------------------------------------------------------
// ASTConsumer
//-----------------------------------------------------------------------------
/*using namespace clang::ast_matchers;
using namespace clang::ast_matchers::dynamic;*/

class CXXCodeRefactorASTConsumer: public clang::ASTConsumer {
public:
    CXXCodeRefactorASTConsumer(const std::string& aspectPath,std::string file,clang::CompilerInstance &CI,bool printSource,bool syncModel,bool afl,string result,bool isrtems,bool concurrentMode=false,const std::string& monitorPrefix="",bool deadlockMode=false,bool dataraceMode=false,const std::string& ikosResultPath="");
    void HandleTranslationUnit(clang::ASTContext &Ctx) override {//在 Clang 处理完整个翻译单元（即一个源文件）后调用，用于执行收尾操作。
        CodeRefactorHandler.processEnd=true;
        CodeRefactorHandler.onEndOfTranslationUnit();
        //exit(0);
        //Ctx.getTranslationUnitDecl()->dump();
        ;
//        Finder.matchAST(Ctx);//1s
//        if(!CodeRefactorHandler.getModify())
//
    }
    bool HandleTopLevelDecl(DeclGroupRef DG) override{
        //i++;
        for(auto decl:DG)
        {
            //decl->dump();
            auto *Ctx=&decl->getASTContext();
            if(!Ctx->getSourceManager().isInSystemHeader(decl->getBeginLoc()))
            {
                //printf("%d\n",i);
                //i++;
                if(isa<TemplateDecl>(decl))
                {
                    //decl->dump();
                    continue;
                }
                Ctx->setTraversalScope({decl});//避免遍历整个 AST，仅处理当前声明的子树。
                if(CodeRefactorHandler.getInitializedFLag())
                {
                    if(!CodeRefactorHandler.getisImported())
                         if(isa<FunctionDecl>(decl)||isa<LinkageSpecDecl>(decl)||isa<CXXRecordDecl>(decl))
                             this->CodeRefactorHandler.importFunc(decl);
                   // printf("%d\n",i);
                    //decl->dump();
                    this->CodeRefactorHandler.traverseDecl();
                    Finder.matchAST(*Ctx);
                    //Finder.match(*decl, *Ctx);
                }else{
                    if(isa<FunctionDecl>(decl)||isa<LinkageSpecDecl>(decl)||isa<VarDecl>(decl)||isa<CXXRecordDecl>(decl)) {
                        CodeRefactorHandler.initializeTransForm();
                                if(!CodeRefactorHandler.getisImported())
                                    this->CodeRefactorHandler.importFunc(decl);
                        Finder.matchAST(*Ctx);
                        //printf("%d\n",i);
                        //decl->dump();
                    }
                }
            }
        }
        //CodeRefactorHandler.onEndOfTranslationUnit();
        return true;
    }
private:
    int i=0;
    bool syncModel=false;
    bool concurrentMode=false;
    bool deadlockMode=false;
    bool dataraceMode=false;
    //string result;
    clang::ast_matchers::MatchFinder Finder;
    CXXCodeRefactorMatcher CodeRefactorHandler;
    /// represent each jointPoint by string
    vector<string> bindList;
};

#endif //ASPECTC_CXXCODEREFACTORASTCONSUMER_H
