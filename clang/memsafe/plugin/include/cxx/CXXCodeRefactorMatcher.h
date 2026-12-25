//
// Created by sd on 2022/7/30.
//

#ifndef ASPECTC_CXXCODEREFACTORMATCHER_H
#define ASPECTC_CXXCODEREFACTORMATCHER_H

#include <fstream>
#include <stdlib.h>
#include <unordered_map>
#include <utility>
#include "pointcut.h"
#include "CXXAstTransform.h"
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
class CXXCodeRefactorMatcher
        : public clang::ast_matchers::MatchFinder::MatchCallback {
public:

    explicit CXXCodeRefactorMatcher(vector<string> &bindList, std::string file,
                                    clang::CompilerInstance &CI, std::string aspectPath, bool printSource,
                                    bool syncModel,string result,bool isrtems)
            : bindList(bindList), isInsertHeaders(false), CI(CI),
              Ctx(CI.getASTContext()) {
        this->result = result;
        this->isrtems = isrtems;
        this->printSource = printSource;
        this->syncModel = syncModel;
        this->aspectPath = std::move(aspectPath);
        this->oldFileName = std::move(file);
        this->setNewFileName2(oldFileName.substr(0, oldFileName.find_last_of('.')) + "_instrumentation.i");
        //if(isrtems)
        this->setNewFileName(oldFileName.substr(0, oldFileName.find_last_of('.')) + "_instrumentation.c");

    }

    void onEndOfTranslationUnit() override;
    void run(const clang::ast_matchers::MatchFinder::MatchResult &) override;
    void handleFuncDecl(clang::FunctionDecl &, JointPoint &);
    void handleMain(clang::FunctionDecl &, JointPoint &);
    void handleReturnStmt(clang::ReturnStmt &, JointPoint &);
    void handleCallExpr(clang::CallExpr &, JointPoint &);
    void handleOperatorCallExpr(clang::CallExpr &, JointPoint &);
    void handleCXXExpr(clang::Expr &, JointPoint &);
    void handleDeclRefExpr(clang::UnaryOperator *unaryOperator, JointPoint &);
    void handleMemberExpr(clang::MemberExpr &, JointPoint &);
    void handleArrayExpr(clang::ArraySubscriptExpr &, JointPoint &);

    bool checkFunc(clang::FunctionDecl *, JointPoint &jp);
    bool checkConsturctExpr(clang::Expr &expr, JointPoint &jp);
    bool checkOpScope(clang::FunctionDecl *, JointPoint &jp);
    bool checkNewDelete(clang::Expr *, JointPoint &jp);


    void setEnv(const Env &);
    void setNewFileName(const string &fName);
    void setNewFileName2(const string &fName);
    std::string ridTypePrefix(basic_string<char> originString);
    std::string getNewFileName();
    std::string getNewFileName2();
    void initializeTransForm();
    void setRVCHeaderPath();
    bool importFunc(Decl *decl);
    bool getInitializedFLag() const;
    BasePointcut getBaseFromJp(JointPoint &);
    vector<string> getDerefType();
    void addType2Deref(string type);
    bool getisImported();
    bool isInTemplate(Stmt *stmt);
    void traverseDecl();
    bool checkTypeInDeref(string type);

    bool getModify();

    bool processEnd = false;
    bool isrtems =false;

    void handleMutexCallExpr(clang::CallExpr &, JointPoint &);
    void handlePthreadMutexCallExpr(clang::CallExpr &, JointPoint &);
    void handleMutexWaitCallExpr(clang::CallExpr &, JointPoint &);
    void handleMutexGuardDecl(clang::VarDecl &, JointPoint &);
    void handleDumpExit(clang::CallExpr &);
    void handleDumpRt(clang::ReturnStmt &);
    void handleAssignStmt(BinaryOperator &assignStmt, JointPoint &jp);
    void handleUDStmt(clang::Stmt &stmt,JointPoint &jp);
    void handleUDDecl(clang::Decl &decl,JointPoint &jp);
    void handleAssignDecl(VarDecl &assignDecl, JointPoint &jp);
    void dumpASTToFile(clang::ASTContext&, const string&);
    void print();
    int getCount(){
        return count;
    }
    void setcount(int x){
        count = x;
    }
    std::unordered_map<std::string, std::string> udkeyfunc;



private:
    llvm::SmallPtrSet<const void*, 16> SeenNodes;
    std:: string result;
    /// the path of libaspect.so
    std::string aspectPath;
    /// the path of *_RVC*.h
    std::string rvcheaderPath;
    /// a ptr point to AstTransform which transform the ast
    CXXAstTransform *astTransform;
    CompilerInstance &CI;
    /// the path of input file
    std::string oldFileName;
    /// the path of output file
    std::string newFileName;
    std::string newFileName2;
    /// the stream of output file
    llvm::raw_fd_ostream *outputFile;
    llvm::raw_fd_ostream *outputFile2;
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
    bool isModified = false;
    /// origin user headers
    vector<string> originUserHeaders;
    /// system user headers
    vector<string> originSystemHeaders;
    /// flag of aspectUnit initial or not
    bool isInitialized = false;
    /// flag of print precossed file or not
    bool printSource = false;
    /// flag of sync model
    bool syncModel = false;
    /// list of type for deref pointcut
    vector<string> derefTypeList;

    bool isImport = false;

    /// 自定义切点的数量
    int  count=0;



};


#endif //ASPECTC_CXXCODEREFACTORMATCHER_H
