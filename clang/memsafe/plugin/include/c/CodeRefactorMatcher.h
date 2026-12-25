//
// Created by sd on 2022/7/30.
//

#ifndef ASPECTC_CXXCODEREFACTORMATCHER_H
#define ASPECTC_CODEREFACTORMATCHER_H

#include <fstream>
#include <utility>
#include "pointcut.h"
#include "AstTransform.h"
#include "clang/AST/ASTConsumer.h"
#include "clang/ASTMatchers/ASTMatchFinder.h"
#include "clang/Rewrite/Core/Rewriter.h"
#include "clang/Rewrite/Frontend/FixItRewriter.h"
#include "clang/Tooling/CommonOptionsParser.h"
#include "clang/Frontend/CompilerInstance.h"
#include "clang/Frontend/FrontendPluginRegistry.h"
#include "clang/Tooling/CommonOptionsParser.h"

//-----------------------------------------------------------------------------
// ASTFinder callback
//-----------------------------------------------------------------------------
class CodeRefactorMatcher
        : public clang::ast_matchers::MatchFinder::MatchCallback {
public:

    explicit CodeRefactorMatcher( vector<string> &bindList, std::string file,
                                    clang::CompilerInstance &CI, std::string aspectPath, bool printSource)
            :  bindList(bindList), isInsertHeaders(false), CI(CI),
              Ctx(CI.getASTContext()) {
        this->printSource=printSource;
        this->aspectPath=std::move(aspectPath);
        this->oldFileName = std::move(file);
        this->setNewFileName(oldFileName.substr(0, oldFileName.find_last_of('.')) + "_instrumentation.i");
        std::error_code EC;
        this->outputFile = new llvm::raw_fd_ostream(this->getNewFileName(), EC, llvm::sys::fs::CD_CreateAlways);
    }

    void onEndOfTranslationUnit() override;

    void run(const clang::ast_matchers::MatchFinder::MatchResult &) override;

    void handleFuncDecl(clang::FunctionDecl &, JointPoint &);

    void handleReturnStmt(clang::ReturnStmt &,JointPoint &);

    void handleCallExpr(clang::CallExpr &, JointPoint &);

    void handleDeclRefExpr(clang::DeclRefExpr &,JointPoint &,clang::UnaryOperator *unaryOperator= nullptr);

    void handleMemberExpr(clang::MemberExpr &,JointPoint &);

    void handleArrayExpr(clang::ArraySubscriptExpr &,JointPoint &);


    void setEnv(const Env &);

//    void insertHeaders();

    void setNewFileName(const string &fName);

//     bool getInsertHeadersFlag() const;
//
//    void setInsertHeadersFlag();

    std::string getNewFileName();

    void initializeTransForm();

    void setRVCHeaderPath();

//    void setHeaders();

//    void setOriginHeaders();

    bool getInitializedFLag() const;

    BasePointcut getBaseFromJp(JointPoint&);

    vector<string> getDerefType();

    void addType2Deref(string type);

    bool checkTypeInDeref(string type);
private:
    /// the path of libaspect.so
    std::string aspectPath;
    /// the path of *_RVC*.h
    std::string rvcheaderPath;
    /// a ptr point to AstTransform which transform the ast
    AstTransform *astTransform;
    CompilerInstance &CI;
    /// the path of input file
    std::string oldFileName;
    /// the path of output file
    std::string newFileName;
    /// the stream of output file
    llvm::raw_fd_ostream *outputFile;
    /// contain the info read from ah file
    Env env;
    /// represent each jointPoint by string
    vector<string> &bindList;
    /// flag for insert headers to output or not
    bool isInsertHeaders;
    clang::ASTContext &Ctx;
    /// list of headers
    vector<string> headerList;
    /// flag of modify the origin file or not
    bool isModified=false;
    /// origin user headers
    vector<string> originUserHeaders;
    /// system user headers
    vector<string> originSystemHeaders;
    /// flag of aspectUnit initial or not
    bool isInitialized=false;
    /// flag of print precossed file or not
    bool printSource= false;
    /// list of type for deref pointcut
    vector<string> derefTypeList;
};

#endif //ASPECTC_CXXCODEREFACTORMATCHER_H
