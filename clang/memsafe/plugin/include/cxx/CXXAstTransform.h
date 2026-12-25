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
    bool isRetain=false;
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
    CXXAstTransform(Sema &sema, std::string headerPath, ASTContext& ctx, clang::CompilerInstance &CI,bool syncModel) : Base(sema), Ctx(ctx),
                                                                                                        IdTable(sema.getPreprocessor().getIdentifierTable()),
                                                                                                        headerPath(std::move(headerPath)), asContext(ctx), CI(CI),syncModel(syncModel){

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

    // ---- Dedicated memsafe instrumentation (fixed join points, explicit loc) ----
    Expr* buildLocArg(const std::string& loc);
    clang::CallExpr* buildMsCall(const std::string& funcName,
                                 const std::vector<Param>& paramTypes,
                                 std::vector<clang::Expr*>& args);
    void memsafeFree(clang::CallExpr* freeCall);
    void memsafeMalloc(clang::CallExpr* mallocCall, bool isStack = false,
                       clang::Expr* sizeOverride = nullptr);
    void memsafeSafeMalloc(clang::CallExpr* safeMallocCall);  // safe_malloc<T>(t): size = sizeof(T)
    void memsafeForget(clang::CallExpr* forgetCall);          // forget<T>(t): deliberate leak
    void memsafeSafePrintf(clang::CallExpr* printfCall);      // safe_printf: check fmt (null/uninit/UAF)
    void memsafeSafeSwap(clang::CallExpr* swapCall);          // safe_swap: check both deref'd args
    clang::Stmt* resolveDirectChildAnchor(clang::Stmt* node, clang::Stmt* compound);
    clang::Expr* findInitListMemberReceiver(clang::CallExpr* call);  // {.a=malloc(..)} -> s.a
    void memsafeRealloc(clang::CallExpr* reallocCall);
    void memsafeMemFn(clang::CallExpr* call);    // bounded libc mem fns -> ms_load(src)+ms_store(dst)
    void memsafeStrFn(clang::CallExpr* call);    // libc string fns -> ms_check_str/strcpy/strcat
    void memsafeAddrOf(clang::UnaryOperator* addrOfOp);   // &var -> ms_alloc_stack

    // --- variable-level init tracking helpers ---
    clang::Expr* buildVarAddrArg(clang::Expr* varExpr);  // (void*)&var or null
    clang::CompoundStmt* injectMarkInit(clang::CompoundStmt* compound,
            clang::Expr* varExpr, clang::Stmt* matchSt);
    clang::CompoundStmt* injectCheckUninit(clang::CompoundStmt* compound,
            clang::Expr* varExpr, const std::string& loc, clang::Stmt* matchSt,
            bool before = true);
    // ---- shared injection-safety guards ----
    clang::VarDecl* getRootVarDecl(clang::Expr* e);
    int anchorVarSafety(clang::Stmt* matchSt, clang::Expr* expr);   // 0 safe / 1 after / 2 skip
    bool inShortCircuitPath(clang::Stmt* node);
    static bool exprHasSideEffects(clang::Expr* e);
    void memsafeDeref(clang::UnaryOperator* derefOp);   // *p -> ms_load
    void memsafeSubscript(clang::ArraySubscriptExpr* subExpr);  // p[i] -> ms_load with offset
    void memsafeExit(clang::ReturnStmt* retStmt);               // return in main -> ms_finalize (leak)
    void memsafeStackArray(clang::VarDecl* vd);                 // int a[N] -> ms_alloc_stack
    void memsafeMemberArrow(clang::MemberExpr* me);             // p->f -> ms_load
    void memsafeAssign(clang::BinaryOperator* assignOp);        // q=p / q=p+n -> ms_arith
    void memsafeDeclInit(clang::VarDecl* vd);                  // T*q=p / T*q=p+n -> ms_arith
    ExprResult CreateOpCallExpr(Expr *lhs,Expr *rhs, FunctionDecl *funcDecl,OverloadedOperatorKind) ;
    Expr* getOpCallExpr(Expr *lhs,Expr *rhs, CXXRecordDecl *recordDecl,OverloadedOperatorKind) ;
    bool checkType(QualType declType,FunctionDecl *);


    void TransformAssignStmt(BinaryOperator *pOperator, BasePointcut pointcut, JointPoint &point);

    void TransformAssignDecl(VarDecl *pDecl, BasePointcut pointcut, JointPoint &point);

    void TransformUDStmt(clang::Stmt* stmt,BasePointcut pointcut,JointPoint &point);
    void TransformUDDecl(clang::Decl* decl,BasePointcut pointcut,JointPoint &point);
    //std::map<std::string, std::vector<int>> getParameterlist(JointPoint &jp);
};
string subreplace(string resource_str, string sub_str, string new_str);
#endif //ASPECTC_CXXASTTRANSFORM_H
