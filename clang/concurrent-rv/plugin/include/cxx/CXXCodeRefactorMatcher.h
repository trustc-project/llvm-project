//
// Created by sd on 2022/7/30.
//

#ifndef ASPECTC_CXXCODEREFACTORMATCHER_H
#define ASPECTC_CXXCODEREFACTORMATCHER_H

#include <fstream>
#include <stdlib.h>
#include <tuple>
#include <utility>
#include <set>
#include <string>
#include <unordered_map>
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
                                    bool syncModel,string result,bool isrtems, bool concurrentMode=false,
                                    const std::string& monitorPrefix="",
                                    bool deadlockMode=false, bool dataraceMode=false,
                                    const std::string& ikosResultPath="")
            : bindList(bindList), isInsertHeaders(false), CI(CI),
              Ctx(CI.getASTContext()) {
        this->result = result;
        this->isrtems = isrtems;
        this->printSource = printSource;
        this->syncModel = syncModel;
        this->concurrentMode = concurrentMode;
        this->monitorPrefix = monitorPrefix;
        this->deadlockMode = deadlockMode;
        this->dataraceMode = dataraceMode;
        this->ikosResultPath = ikosResultPath;
        this->loadIkosResult();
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
    /// True if stmt sits inside a loop HEADER (the init/cond/inc of a for, or
    /// the cond of a while/do-while), NOT the body. Inserting a deref
    /// after-advice there splits the temp DeclStmt from its use across the loop
    /// boundary and crashes CodeGen (CGExpr.cpp:2894), so deref handlers skip
    /// such matches.
    bool isInLoopHeader(Stmt *stmt);
    /// True if stmt is the operand of address-of (&) — no deref happens there.
    bool isInAddrOf(clang::Stmt *stmt);
    /// True if the match references a var declared by its own enclosing
    /// DeclStmt (use-before-decl if woven; CGExpr.cpp:2894).
    bool referencesOwnDeclStmt(clang::Stmt *stmt);
    /// True if stmt sits inside the operand of sizeof/alignof/_Alignof (an
    /// unevaluated context, e.g. ck's `(void)sizeof(*(&b) = v)` idiom).
    /// Instrumenting there lifts unevaluated DeclRefExprs into evaluated
    /// positions and trips CodeGen: "should not emit an unevaluated operand"
    /// (CGExpr.cpp:2771), so deref handlers skip such matches.
    bool isInUnevaluatedContext(Stmt *stmt);
    void traverseDecl();
    bool checkTypeInDeref(string type);

    /// -frv-ikos: load the IKOS JSON report (files/statements/reports) and
    /// build the set of (source file, line) that IKOS proved safe for the
    /// buffer-overflow checkers. Any parse failure falls back to "instrument
    /// everything" (empty safe set) with a warning.
    void loadIkosResult();
    /// -frv-ikos: true if the expression's source line was proven safe by
    /// IKOS buffer-overflow analysis (only then may instrumentation be
    /// skipped; unknown lines always instrument).
    bool isIkosSafeLine(clang::Expr *expr);

    bool getModify();

    /// Check if a JointPoint's filter condition is satisfied
    /// Returns true if no filter, or filter passes (should instrument)
    /// Returns false if filter fails (skip instrumentation)
    bool checkFilter(JointPoint &jp, clang::Stmt *matchedStmt);
    bool checkMayReachDelete(clang::Stmt *funcBody, clang::Expr *derefExpr);
    bool collectDeleteVars(clang::Stmt *stmt, std::set<std::string> &deleteVars);
    std::string getVarNameFromExpr(clang::Expr *expr);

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

    // Concurrent monitoring handlers
    void handleConcMutex(clang::CallExpr &callExpr);
    void handleConcGuard(clang::VarDecl &varDecl);
    void handleConcCondCV(clang::CallExpr &callExpr);
    void handleConcPthreadMutex(clang::CallExpr &callExpr);
    void handleConcPthreadCond(clang::CallExpr &callExpr);
    void handleConcPthreadThread(clang::CallExpr &callExpr);
    void handleConcMemDeref(clang::UnaryOperator &unaryOp);
    void handleConcMemArray(clang::ArraySubscriptExpr &arrayExpr);
    void handleConcMemArrow(clang::MemberExpr &memberExpr);
    void handleConcMemVar(clang::DeclRefExpr &declRefExpr);
    void handleConcAtomic(clang::CallExpr &callExpr, const std::string &builtinName = "");
    void handleConcMemAlloc(clang::CallExpr &callExpr);
    /// Return true if `stmt` is (an operand of) an argument to an atomic builtin
    /// call (e.g. the `arr[i]` inside `__sync_val_compare_and_swap(&arr[i],...)`).
    /// Used to suppress plain read/write instrumentation that would otherwise
    /// double-instrument the atomic's target address.
    bool isArgumentOfAtomicCall(clang::Stmt *stmt);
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
    /// Separate dedup for deref events: subscripts match both ud() and deref
    /// matchers and both monitors must be woven on the same node.
    llvm::SmallPtrSet<const void*, 16> SeenDerefNodes;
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
    /// flag of concurrent monitoring mode
    bool concurrentMode = false;
    /// enable default deadlock / datarace detectors (drive memory-matcher
    /// selection and the __RVC_set_* enable calls injected into main)
    bool deadlockMode = false;
    bool dataraceMode = false;
    /// monitor prefix for direct __RVC_* calls (e.g. "__RVC_uaf_")
    std::string monitorPrefix;
    /// -frv-ikos: path to the IKOS JSON report (empty = feature off)
    std::string ikosResultPath;
    /// -frv-ikos: source files containing IKOS-safe lines (matched by
    /// UniqueID, i.e. device+inode, so relative/absolute paths don't matter)
    std::set<std::pair<uint64_t, uint64_t>> ikosSafeFiles;
    /// -frv-ikos: (file UniqueID device, inode, line) proven safe by the
    /// IKOS buffer-overflow analysis
    std::set<std::tuple<uint64_t, uint64_t, unsigned>> ikosSafeLines;
    /// list of type for deref pointcut
    vector<string> derefTypeList;

    bool isImport = false;

    /// 自定义切点的数量
    int  count=0;



};


#endif //ASPECTC_CXXCODEREFACTORMATCHER_H
