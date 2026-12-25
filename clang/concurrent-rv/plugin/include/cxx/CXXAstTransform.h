//
// Created by sd on 2022/7/29.
//

#ifndef ASPECTC_CXXASTTRANSFORM_H
#define ASPECTC_CXXASTTRANSFORM_H
#include "llvm/Support/Error.h"
#include "clang/Frontend/CompilerInstance.h"
#include "clang/Basic/TargetInfo.h"
#include "clang/Frontend/ASTUnit.h"
#include"clang/AST/ASTImporter.h"
//
#include "clang/Lex/Preprocessor.h"
#include "clang/ASTMatchers/ASTMatchFinder.h"
#include "clang/ASTMatchers/ASTMatchers.h"
#include "clang/Tooling/Tooling.h"
#include "util/AspectMapContext.h"
#include "pointcut.h"
#include <fstream>
#include <sstream>
#include <utility>
#include "clang/Sema/Sema.h"

#if defined LLVM_VERSION_MAJOR
#if LLVM_VERSION_MAJOR > 11
#include "llvm/Config/config.h"
#else
#include "llvm/Config/llvm-config.h"
#endif
#endif

#if defined LLVM_VERSION_MAJOR
#if LLVM_VERSION_MAJOR > 11
#include"clang/AST/ASTImportError.h"
#include "TreeTransform-15.h"
#define RVALUE VK_PRValue
#define CompoundStmt_Create(A,B,C,D,E) clang::CompoundStmt::Create(A,B,C,D,E)
#define ImplicitCastExpr_Create(A,B,C,D,E,F,G) ImplicitCastExpr::Create(A,B,C,D,E,F,G)
#define CallExpr_Create(A,B,C,D,E,F,G) clang::CallExpr::Create(A,B,C,D,E,F,G)
#else
#include "TreeTransform.h"
#define RVALUE VK_RValue
#define CompoundStmt_Create(A,B,C,D,E) clang::CompoundStmt::Create(A,B,D,E)
#define ImplicitCastExpr_Create(A,B,C,D,E,F,G) ImplicitCastExpr::Create(A,B,C,D,E,F)
#define CallExpr_Create(A,B,C,D,E,F,G) clang::CallExpr::Create(A,B,C,D,E,F)
#endif
#else
#include "TreeTransform.h"
#endif

using namespace clang;
using namespace llvm;
using namespace tooling;
using namespace ast_matchers;
/// transform ast node
class CXXAstTransform : public TreeTransform<CXXAstTransform> {
public:
    Env env;
    /// *RVC.h path
    std::string headerPath;
    /// flag for a node is in cond or not
    /// example: if(t=malloc(3))
    ///                 ....
    bool isInCond = false;
    bool isIninit = false;
    bool isInsertLoopOnly=false;
    bool isInsertToLoop=false;
    bool syncModel=false;
    bool concurrentMode=false;
    bool deadlockMode=false;
    bool dataraceMode=false;
    bool isRetain=false;
    /// monitor prefix for direct __RVC_* calls (e.g. "__RVC_uaf_")
    std::string monitorPrefix;
    /// represent the ast of *RVC.h
    std::unique_ptr<clang::ASTUnit> aspectUnit;
    AspectMapContext asContext;
    vector<FunctionDecl *> importFunctions;
    set<ValueDecl *> mutexDecls;
    CXXConstructorDecl * mutexRdDecl;
    CXXRecordDecl* cxxRecordDecl;
    vector<Stmt*> retainStmts;
private:
    typedef TreeTransform<CXXAstTransform> Base;
    /// contain id of all ast
    IdentifierTable &IdTable;
    ASTContext &Ctx;
    CompilerInstance &CI;


public:
    CXXAstTransform(Sema &sema, std::string headerPath, ASTContext& ctx, clang::CompilerInstance &CI,bool syncModel, bool concurrentMode=false,const std::string& monitorPrefix="",bool deadlockMode=false,bool dataraceMode=false) : Base(sema), Ctx(ctx),
                                                                                                        IdTable(sema.getPreprocessor().getIdentifierTable()),
                                                                                                        headerPath(std::move(headerPath)), asContext(ctx), CI(CI),syncModel(syncModel),concurrentMode(concurrentMode),monitorPrefix(monitorPrefix),deadlockMode(deadlockMode),dataraceMode(dataraceMode){

    };

    void setMutexsyncDecl(CXXConstructorDecl*);

    void setMUtexsyncClass(CXXRecordDecl*);

    CallExpr* CreateMutexCallExpr(DeclStmt* declStmt,int block, FunctionDecl *funcDecl);

    void addMutexDecl(clang::DeclRefExpr*);

    void addRetainStmts(vector<clang::Stmt*>);

    VarDecl* getMutexDecl(string mutexName);

    void traverseDecl();
    void setEnv(const Env &);
    void setAspectUnit();
    bool importAspect();
    bool setImportFunctions(vector<string> funcNames);

    bool setCompoundStmt(Stmt *, Stmt *, CompoundStmt *);
    bool replaceCompoundStmt(CompoundStmt *, CompoundStmt *);

    bool isAncestor(Stmt *, Stmt *);

    Stmt *getCompoundParent(Stmt *);

    Stmt *getParentStmt(Stmt *);

    Stmt *getParentStmt2(Stmt *);

    DeclContext *getDeclContext(Stmt *);

    ExprResult CreateDeclRefExprForFunc(clang::FunctionDecl *func);

    ExprResult CreateUnaryOperatorExpr(clang::Expr *expr,clang::UnaryOperator::Opcode);
    clang::ParenExpr* CreateParenExpr(clang::Expr *subExpr);
    /// Replace oldExpr with newExpr inside parent. Handles the AST node types that
    /// an atomic builtin call can appear under as a sub-expression: BinaryOperator,
    /// UnaryOperator, ParenExpr, CastExpr (implicit/explicit), WhileStmt/DoStmt/
    /// ForStmt/IfStmt conditions, and CallExpr arguments. Returns false if parent
    /// type is unhandled or oldExpr is not a direct child.
    bool replaceExprInParent(clang::Stmt *parent, clang::Expr *oldExpr, clang::Expr *newExpr);

    ExprResult CreateDeclRefExprForVar(clang::VarDecl *var);

    StmtResult CreateDeclStmt(const std::string& varName, clang::Expr *expr,QualType ,DeclContext* declContext= nullptr,bool isInit=false);
    StmtResult CreateDeclStmt(const string &varName, Stmt *expr, QualType declType, DeclContext* declContext= nullptr,bool isInit=false);
    BinaryOperator* createBinaryOperator(DeclStmt*,Expr*);
    BinaryOperator* createBinaryOperator(Expr*,Expr*,clang::BinaryOperatorKind operatorKind,QualType resTy);
    BinaryOperator *createBinaryOperator(DeclStmt *declStmt, Stmt *expr);

    StmtResult TransformDeclStmt(std::string newName,DeclStmt* declStmt ,DeclContext* declContext= nullptr);


    template<typename Node, typename Matcher>
    Node *getFuncDecl(Matcher M, std::unique_ptr<ASTUnit> &Unit);

    template<typename Node, typename Matcher>
    Node *getFuncDecl(Matcher M, ASTContext &Ctx);

    int getCallArgIndex(Expr *callExpr,Expr *arg);

    StmtResult  getImplicitExpr(Expr *expr,clang::CastKind kind,QualType type);

    QualType getDeclStmtType(QualType type,JointPoint&jp,BasePointcut &base);

    StmtResult getMostRecentExpr(Expr *parentExpr,Expr *childExpr);
    Expr* getDeclRefFromMemberOrArray(Expr *expr);

    Expr* getTargetExpr(CallExpr *);

    ExprResult TransformBinaryOperator(BinaryOperator *E);

    ExprResult TransformDumpExit(CallExpr *E);

    StmtResult TransformDumpRt(ReturnStmt *rt);

    DeclResult TransformMainFunc(clang::FunctionDecl *func);

    ExprResult TransformCallExpr(CallExpr *E, BasePointcut &base,JointPoint &jp);

    DeclResult TransformFuncDecl(FunctionDecl* ,BasePointcut &base, JointPoint &jp);

    ExprResult TransformConstructExpr(CXXConstructExpr *E, BasePointcut &base,JointPoint &jp);
    ExprResult TransformNewExpr(CXXNewExpr *E, BasePointcut &base,JointPoint &jp);
    ExprResult TransformDeleteExpr(CXXDeleteExpr *E, BasePointcut &base,JointPoint &jp);

    ExprResult TransformUnaryOperator(clang::UnaryOperator *unaryOperator,BasePointcut &base,JointPoint &jp);
    ExprResult TransformMemberExpr(MemberExpr* ,BasePointcut &base, JointPoint &jp);
    ExprResult  TransforArrayExpr(ArraySubscriptExpr *,BasePointcut &base,JointPoint &jp);

    StmtResult TransformReturnStmt( ReturnStmt *S, BasePointcut&,JointPoint &jp);

    ExprResult TransformMutexCallExpr(CallExpr* ,JointPoint&);

    ExprResult TransformMutexWaitCallExpr(CallExpr* ,JointPoint&);

    DeclResult TransformMutexVarDecl(VarDecl* ,JointPoint&);

    // Concurrent monitoring transforms
    ExprResult TransformConcurrentSync(CallExpr *E, const std::string &opType);
    ExprResult TransformConcurrentThread(CallExpr *E, const std::string &opType);
    DeclResult TransformConcurrentGuardDecl(VarDecl *varDecl);
    ExprResult TransformConcurrentMemAccess(Expr *E, bool generateDref = false);
    ExprResult TransformConcurrentAtomic(clang::CallExpr *E, const std::string &builtinName = "");
    ExprResult TransformMemAlloc(clang::CallExpr *E);
    CallExpr* CreateConcurrentCallExpr(const std::string &funcName,
                                        const vector<Expr*> &args, Stmt *locStmt);
    CallExpr* CreateMemAllocCallExpr(const std::string &funcName, Expr *baseExpr, Expr *sizeExpr);
    CallExpr* CreateConcurrentWaitCallExpr(const std::string &funcName,
                                            Expr *condvarExpr, Expr *mutexExpr,
                                            Stmt *locStmt);
    CallExpr* CreateConcurrentThreadCallExpr(const std::string &funcName,
                                              Expr *childTidExpr, Stmt *locStmt);
    FunctionDecl* getOrCreateConcurrentFuncDecl(const string &funcName);
    FunctionDecl* getOrCreateConcurrentWaitFuncDecl(const string &funcName);
    FunctionDecl* getOrCreateMemAllocFuncDecl(const string &funcName);
    FunctionDecl* getOrCreateConcurrentThreadFuncDecl(const string &funcName);
    FunctionDecl* getOrCreateConcurrentInitFuncDecl(const string &funcName);
    Expr* CreatePthreadSelfCall();

    CompoundStmt *InsertMutexCallToBody(clang::Stmt *oldBody,clang::CallExpr *callExprBefore,clang::CallExpr *callExprAfter
    ,DeclStmt*  declStmt, Stmt *matchSt,DeclStmt*  rvcStmt);

    auto TransformExpr(clang::Expr *expr);

    auto TransformStmt(Stmt *S, StmtDiscardKind SDK = SDK_Discarded);
    FunctionDecl * getImportFunction(string funcName);
    FunctionDecl * getMutexFunction(int lock);
    CallExpr* getMutexCall(int lock);
    CallExpr* CreateCallExpr( const vector<DeclStmt*>& , FunctionDecl *funcDecl,const vector<Expr*> additionExprs,Stmt* st=nullptr,Decl *decl= nullptr);
    //CreateCallExprDecl

    /// Convert VarType to Clang QualType for user-defined function parameters
    QualType getQualType(VarType varType);

    /// Look up function in AST; if not found, create a forward declaration
    /// using the advice parameter types (for user-defined assertion functions)
    FunctionDecl* getOrCreateFuncDecl(const string &funcName, vector<Param> params);

    /// Check if a function name is an RVC monitoring function
    static bool isRVCFunction(const string &funcName) {
        return funcName.find("__RVC") == 0;
    }

    ConditionalOperator* CreateConditionalOperator(clang::ConditionalOperator*,Expr*,Expr*,Expr*);
    bool setCondition(Stmt* ,Expr*);

    bool setBodyInCond(Stmt*,const vector<Stmt*>&,CallExpr*);
    string ridTypePrefix(string originString);
    CompoundStmt* InsertToBody(Stmt*,const vector<Stmt*>& ,CallExpr*,AdviceType);
    CompoundStmt* InsertToBody(Stmt*,const vector<DeclStmt*>& ,const vector<BinaryOperator *>& ,CallExpr*);
    CompoundStmt* InsertToBody(Stmt*,const vector<DeclStmt*>& ,const vector<BinaryOperator *>& ,CallExpr*,Stmt*,AdviceType,bool,bool,bool);
    ExprResult CreateOpCallExpr(Expr *lhs,Expr *rhs, FunctionDecl *funcDecl,OverloadedOperatorKind) ;
    Expr* getOpCallExpr(Expr *lhs,Expr *rhs, CXXRecordDecl *recordDecl,OverloadedOperatorKind) ;
    bool checkType(QualType declType,FunctionDecl *);
    QualType decayArrayType(QualType declType);


    void TransformAssignStmt(BinaryOperator *pOperator, BasePointcut pointcut, JointPoint &point);

    void TransformAssignDecl(VarDecl *pDecl, BasePointcut pointcut, JointPoint &point);

    void TransformUDStmt(clang::Stmt* stmt,BasePointcut pointcut,JointPoint &point);
    void TransformUDDecl(clang::Decl* decl,BasePointcut pointcut,JointPoint &point);
    //std::map<std::string, std::vector<int>> getParameterlist(JointPoint &jp);
};
string subreplace(string resource_str, string sub_str, string new_str);
#endif //ASPECTC_CXXASTTRANSFORM_H
