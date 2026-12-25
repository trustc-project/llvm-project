//
// Created by sd on 2022/7/29.
//

#ifndef ASPECTC_ASTTRANSFORM_H
#define ASPECTC_ASTTRANSFORM_H
#include "llvm/Support/Error.h"
#include "clang/Frontend/CompilerInstance.h"
#include "clang/Basic/TargetInfo.h"
#include "clang/Frontend/ASTUnit.h"
#include"clang/AST/ASTImporter.h"
//#include"clang/AST/ASTImportError.h"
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
class AstTransform : public TreeTransform<AstTransform> {
public:
    Env env;
    /// *RVC.h path
    std::string headerPath;
    /// flag for a node is in cond or not
    /// example: if(t=malloc(3))
    ///                 ....
    bool isInCond = false;
    bool isInsertLoopOnly=false;
    bool isInsertToLoop=false;
    /// represent the ast of *RVC.h
    std::unique_ptr<clang::ASTUnit> aspectUnit;
private:
    typedef TreeTransform<AstTransform> Base;
    /// contain id of all ast
    IdentifierTable &IdTable;
    ASTContext &Ctx;
    AspectMapContext asContext;
    CompilerInstance &CI;

public:
    AstTransform(Sema &sema, std::string headerPath, ASTContext& ctx, clang::CompilerInstance &CI) : Base(sema), Ctx(ctx),
                                                                                                        IdTable(sema.getPreprocessor().getIdentifierTable()),
                                                                                                        headerPath(std::move(headerPath)), asContext(ctx), CI(CI) {
        this->setAspectUnit();
    };
    void setEnv(const Env &);

    void setAspectUnit();
    bool importAspect();
    bool setCompoundStmt(Stmt *, Stmt *, CompoundStmt *);

    bool replaceCompoundStmt(CompoundStmt *, CompoundStmt *);

    bool isAncestor(Stmt *, Stmt *);

    Stmt *getCompoundParent(Stmt *);

    Stmt *getParentStmt(Expr *);

    DeclContext *getDeclContext(Stmt *);

    ExprResult CreateDeclRefExprForFunc(clang::FunctionDecl *func);

    ExprResult CreateDeclRefExprForVar(clang::VarDecl *var);

    StmtResult CreateDeclStmt(const std::string& varName, clang::Expr *expr,QualType ,DeclContext* declContext= nullptr);

    BinaryOperator* createBinaryOperator(DeclStmt*,Expr*);
    BinaryOperator* createBinaryOperator(Expr*,Expr*,clang::BinaryOperatorKind operatorKind);

    /// Check if a function name is an RVC monitoring function.
    /// __RVC_* (generated monitors) and ms_* (memsafe runtime) both receive the
    /// source-location argument appended by CreateCallExpr.
    static bool isRVCFunction(const string &funcName) {
        return funcName.find("__RVC") == 0 || funcName.find("ms_") == 0;
    }

    template<typename Node, typename Matcher>
    Node *getFuncDecl(Matcher M, std::unique_ptr<ASTUnit> &Unit);
    template<typename Node, typename Matcher>
    Node *getFuncDecl(Matcher M, ASTContext &Ctx);

    int getCallArgIndex(CallExpr *callExpr,Expr *arg);
    StmtResult  getImplicitExpr(Expr *expr,clang::CastKind kind,QualType type);
    StmtResult TransformReturnStmt( ReturnStmt *S, BasePointcut&,JointPoint &jp,Expr *originExpr=nullptr);

    DeclRefExpr* getDeclRefFromMemberOrArray(Expr *expr);

    ExprResult TransformBinaryOperator(BinaryOperator *E);

    ExprResult TransformCallExpr(CallExpr *E, BasePointcut &base, JointPoint &jp);

    DeclResult TransformFuncDecl(FunctionDecl* ,BasePointcut &base, JointPoint &jp);

    ExprResult TransformDeclRefExpr(DeclRefExpr*,BasePointcut &base,JointPoint &jp,clang::UnaryOperator *unaryOperator=nullptr);

    ExprResult TransformMemberExpr(MemberExpr* ,BasePointcut &base, JointPoint &jp);

    ExprResult  TransforArrayExpr(ArraySubscriptExpr *,BasePointcut &base,JointPoint &jp);

    auto TransformExpr(clang::Expr *expr);

    auto TransformStmt(Stmt *S, StmtDiscardKind SDK = SDK_Discarded);

//    ExprResult CreateCallExpr( const vector<DeclStmt*>& , FunctionDecl *funcDecl);
    ExprResult CreateCallExpr( const vector<DeclStmt*>& , FunctionDecl *funcDecl,Stmt* st=nullptr,Decl *decl= nullptr, bool isUserFunc=false);

    /// Convert VarType to Clang QualType for user-defined function parameters
    QualType getQualType(VarType varType);

    /// Look up function in AST; if not found, create a forward declaration
    /// using the advice parameter types (for user-defined assertion functions)
    FunctionDecl* getOrCreateFuncDecl(const string &funcName, vector<Param> params);
    ConditionalOperator* CreateConditionalOperator(clang::ConditionalOperator*,Expr*,Expr*,Expr*);
    bool setCondition(Stmt* ,Expr*);

    bool setBodyInCond(Stmt*,const vector<Stmt*>&,CallExpr*);

    CompoundStmt* InsertToBody(Stmt*,const vector<Stmt*>& ,CallExpr*);
    CompoundStmt* InsertToBody(Stmt*,const vector<DeclStmt*>& ,const vector<BinaryOperator *>& ,CallExpr*);
    CompoundStmt* InsertToBody(Stmt*,const vector<DeclStmt*>& ,const vector<BinaryOperator *>& ,vector<BinaryOperator *>,CallExpr*,Stmt*,AdviceType,bool,bool,bool);
    bool traverseDecl();

    // ---- Dedicated memsafe instrumentation (no Env/.ah/antlr) ----
    // Fixed join points injected directly with an explicit source-location arg.
    Expr* buildLocArg(const std::string& loc);                 // "<loc>" -> const char*
    clang::CallExpr* buildMsCall(const std::string& funcName,
                                 const std::vector<Param>& paramTypes,
                                 std::vector<clang::Expr*>& args);  // builds a call WITH the trailing loc arg
    void memsafeFree(clang::CallExpr* freeCall);               // inject ms_free(arg0, loc) before free
    void memsafeMalloc(clang::CallExpr* mallocCall);           // inject ms_alloc(base, size, loc) after malloc
};

#endif //ASPECTC_CXXASTTRANSFORM_H
