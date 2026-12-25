//
// Created by sd on 2022/7/29.
//


#include "cxx/CXXAstTransform.h"
#include <functional>


#include "clang/ASTMatchers/Dynamic/Parser.h"
#include "clang/ASTMatchers/Dynamic/Diagnostics.h"
#include "clang/ASTMatchers/Dynamic/VariantValue.h"
#include "clang/Basic/SourceManager.h"
#include "clang/Sema/Sema.h"
#include "clang/AST/ASTContext.h"
#include "clang/ASTMatchers/ASTMatchFinder.h"
#include "llvm/Support/Error.h"

/*using namespace clang::ast_matchers;
using namespace clang::ast_matchers::dynamic;*/
using namespace clang;

// True if evaluating E (or any subexpression) has side effects: ++/--,
// (compound) assignment, comma, or any function call. The instrumentation
// re-evaluates the matched expression when building the monitor callback's
// address argument (the callback is emitted as a separate statement BEFORE
// the original one), so a side-effecting expression would execute TWICE —
// e.g. `pool->ptr[--pool->curr]` decremented curr twice per alloc and
// corrupted the whole pool. Callers must skip instrumentation of such
// expressions: losing one event beats breaking the program.
static bool exprHasSideEffects(const Expr *E) {
    if (!E) return false;
    if (const auto *UO = dyn_cast<UnaryOperator>(E)) {
        if (UO->isIncrementDecrementOp()) return true;
    } else if (const auto *BO = dyn_cast<BinaryOperator>(E)) {
        if (BO->isAssignmentOp() || BO->getOpcode() == BO_Comma) return true;
    } else if (isa<CallExpr>(E)) {
        return true;   // conservative: any call may have side effects
    }
    for (const auto *ChildStmt : E->children())
        if (const auto *Child = dyn_cast_or_null<Expr>(ChildStmt))
            if (exprHasSideEffects(Child)) return true;
    return false;
}

// True if E contains a DeclRefExpr marked NOUR_Unevaluated (inside sizeof/
// alignof/decltype). Reusing such an expression as a callback argument makes
// CodeGen try to emit an unevaluated operand → assertion crash. Used by
// TransformMemAlloc to skip `malloc(sizeof(*p))` indirect-size patterns.
static bool containsUnevaluatedDeref(const Expr *E) {
    if (!E) return false;
    if (const auto *UO = dyn_cast<UnaryOperator>(E)) {
        if (UO->getOpcode() == clang::UO_Deref ||
            UO->getOpcode() == clang::UO_AddrOf) {
            // Check the operand subtree for unevaluated DREs
            if (const auto *sub = UO->getSubExpr()->IgnoreParenImpCasts()) {
                if (const auto *dre = dyn_cast<DeclRefExpr>(sub))
                    if (dre->isNonOdrUse() == NOUR_Unevaluated) return true;
            }
        }
    }
    if (const auto *dre = dyn_cast<DeclRefExpr>(E))
        if (dre->isNonOdrUse() == NOUR_Unevaluated) return true;
    for (const auto *ChildStmt : E->children())
        if (const auto *Child = dyn_cast_or_null<Expr>(ChildStmt))
            if (containsUnevaluatedDeref(Child)) return true;
    return false;
}



void CXXAstTransform::setEnv(const Env &pEnv) {
    this->env = pEnv;
}


///  transform a ReturnStmt
/// get the compoundParent of this ReturnStmt
/// in this method we need to build a new declStmt 、binaryStmt and callExpr
/// and we need to add the new nodes to compoundParent
/// finally we need to deal with the return value for different type
/// example: void *key_1; //declStmt
///         key_1=malloc(1); //binaryStmt
///         _RVC_MF_malloc(key_1); //callexpr
///         rerurn key_1; // refactor the returnStmt
StmtResult CXXAstTransform::TransformReturnStmt(ReturnStmt *S, BasePointcut &base, JointPoint &jp) {
    this->isInCond = false;
    this->isInsertToLoop = false;
    this->isInsertLoopOnly = false;
    auto oldRtValue = S->getRetValue()->IgnoreCasts()->IgnoreParens();
    if (!oldRtValue)
        return S;
    std::vector<clang::Stmt *> stmts;
    std::vector<DeclStmt *> declStmts;
    vector<BinaryOperator *> binaryOperatorForLoop;
    std::vector<BinaryOperator *> binaryOperators;
    string varIndex;
    string declVarName;
    DeclStmt *declStmt = nullptr;
    BinaryOperator *binaryOperator = nullptr;
    QualType declType;
    vector<Expr *> additionalArgs;
    string calleeName = jp.getCallRVCName();
    /// get the ast node of *RVC.h file
    auto *funcDecl = getOrCreateFuncDecl(calleeName, jp.getAdvice().getParam());
    varIndex = this->env.getVarIndex();
    auto compoundParent = this->getCompoundParent(S);
    if (compoundParent == nullptr)
        return S;
    if (isa<CallExpr>(oldRtValue)) {
        auto oldRtValueCallExpr = dyn_cast_or_null<CallExpr>(oldRtValue);
        if (oldRtValueCallExpr != nullptr) {
            declType = oldRtValueCallExpr->getDirectCallee()->getReturnType().getUnqualifiedType();
            /// deal with endProg in main func

            if (base.getPointcutType() == END_PROGRAM) {
                declVarName = "RVC_rt" + varIndex;
            } else if (!jp.getAdvice().getParam().empty()) {
                declVarName = jp.getAdvice().getCorreParam(base.getIdentifier()[0]).getVarName() + varIndex;
                if (!checkType(declType, funcDecl))
                    return S;
            } else if (base.getPointcutType() == HOLDLOCK) {
                string mutexName = base.getIdentifier()[0];
                VarDecl *varDecl = this->getMutexDecl(mutexName);
                if(varDecl) {
                    auto additionExpr = CreateDeclRefExprForVar(varDecl).getAs<DeclRefExpr>();
                    auto unoperatorExpr = CreateUnaryOperatorExpr(additionExpr,
                                                                  clang::UnaryOperatorKind::UO_AddrOf).getAs<Expr>();
                    auto declContext = this->getDeclContext(S);
                    string varName = "hd_mutex";
                    DeclStmt *declStmt = this->CreateDeclStmt(varName + this->env.getVarIndex(), unoperatorExpr,
                                                              Ctx.getPointerType(additionExpr->getType()),
                                                              declContext, true).getAs<DeclStmt>();
                    declStmts.push_back(declStmt);
                }
            }
            if ((declType)->isPointerType()) {
                declStmt = CreateDeclStmt(declVarName, oldRtValue, declType).getAs<DeclStmt>();
                binaryOperator = this->createBinaryOperator(declStmt, oldRtValue);
                binaryOperators.push_back(binaryOperator);
            } else
                declStmt = CreateDeclStmt(declVarName, oldRtValue, declType, nullptr,
                                          true).getAs<DeclStmt>();
            declStmts.push_back(declStmt);
            S->setRetValue(
                    CreateDeclRefExprForVar(dyn_cast<VarDecl>(declStmt->getSingleDecl())).getAs<DeclRefExpr>());
        }
    } else if (isa<DeclRefExpr>(oldRtValue)) {
        auto oldRtValueDeclRefExpr = dyn_cast_or_null<DeclRefExpr>(oldRtValue);

        if (oldRtValueDeclRefExpr != nullptr) {
            if (base.getPointcutType() == END_PROGRAM) {
                declVarName = "RVC_rt" + varIndex;
                declType = oldRtValueDeclRefExpr->getType();
            } else if (!jp.getAdvice().getParam().empty()) {
                declVarName = jp.getAdvice().getParam().at(0).paramToString() + varIndex;
                declType = getDeclStmtType(oldRtValueDeclRefExpr->getType().getUnqualifiedType(), jp, base);
                if (!checkType(declType, funcDecl))
                    return S;
            }
            if ((declType)->isPointerType()) {
                declStmt = CreateDeclStmt(declVarName, oldRtValueDeclRefExpr, declType).getAs<DeclStmt>();
                binaryOperator = this->createBinaryOperator(declStmt, oldRtValueDeclRefExpr);
                binaryOperators.push_back(binaryOperator);
            } else
                declStmt = CreateDeclStmt(declVarName, oldRtValueDeclRefExpr, declType, nullptr,
                                          true).getAs<DeclStmt>();

            declStmts.push_back(declStmt);
            S->setRetValue(
                    CreateDeclRefExprForVar(dyn_cast<VarDecl>(declStmt->getSingleDecl())).getAs<DeclRefExpr>());
        }
    } else// deal with return const like: return 1;
    {
        declType=oldRtValue->getType();
        if (base.getPointcutType() == END_PROGRAM)
            declVarName = "RVC_rt" + varIndex;
        else
            declVarName= declVarName = jp.getAdvice().getParam().at(0).paramToString() + varIndex;
        declStmt = CreateDeclStmt(declVarName, oldRtValue, declType,nullptr,true).getAs<DeclStmt>();
        declStmts.push_back(declStmt);
    }
    auto callExpr = CreateCallExpr(declStmts, funcDecl, additionalArgs, S);
    std::vector<DeclStmt *> localDeclStmts;
    for (auto it = declStmts.begin(); it != declStmts.end(); it++) {
        if (dyn_cast_or_null<VarDecl>((*it)->getSingleDecl())->isLocalVarDecl()) {
            localDeclStmts.push_back(*it);
        }
    }

    ///add the new node to compound
    clang::CompoundStmt *newCompound = InsertToBody(compoundParent, localDeclStmts, binaryOperators,
                                                    callExpr, S,
                                                    AdviceType::BEFORE, true, false, false);
    if (!this->setCompoundStmt(S, compoundParent, newCompound))
        llvm::errs() << "modify Compound failed!" << "\n";
    return S;
}

///  transform a CallExpr
/// get the compoundParent of this callExpr
/// in this method we need to build a new declStmt 、binaryStmt and callExpr
/// and we need to add the new nodes to compoundParent
/// finally we need to deal with the return value for different type
/// example:   t=malloc(1); //origin callexpr
///         void *key_1; //declStmt
///         key_1=t;
///         _RVC_MF_malloc(key_1);//callexpr
ExprResult CXXAstTransform::TransformCallExpr(CallExpr *E, BasePointcut &base, JointPoint &jp) {
    this->isInCond = false;
    this->isInsertToLoop = false;
    this->isInsertLoopOnly = false;
    this->isRetain=false;
    auto callExprParent = this->getCompoundParent(E);


    if (callExprParent == nullptr&&!this->isRetain)
        return E;
    Stmt *parentStmt = this->getParentStmt(E);
    if(callExprParent) {
        if (isa<ReturnStmt>(callExprParent)) {
            parentStmt = callExprParent;
            callExprParent = const_cast<Stmt *>( asContext.getParents(*callExprParent)[0].get<Stmt>());
        }
    }
    std::vector<clang::Stmt *> stmts;
    auto argCount = E->getNumArgs();
    string declVarName;
    string varIndex;
    DeclStmt *declStmt;
    CallExpr *callExpr;
    BinaryOperator *binaryOperator;
    bool insertOrignSt = true;
    bool forceInsertAfter = false;
    bool forceInsertBefore = false;
    QualType declType = E->getCallReturnType(Ctx);
    string calleeName = jp.getCallRVCName();
    /// get the ast node of *RVC.h file
    auto *funcDecl = getOrCreateFuncDecl(calleeName, jp.getAdvice().getParam());
    vector<DeclStmt *> declStmts;
    vector<BinaryOperator *> binaryOperators;
    vector<Expr *> binaryOperatorForLoop;
    CallExpr *callExprForLoop;
    vector<DeclStmt *> declStmtsForLoop;
    vector<Expr *> additionalArgs;
    varIndex = this->env.getVarIndex();
    /// deal with the pointcut type is args
    for (auto orPointcut: jp.getPoincut().getOrPointcuts()) {
        auto basePointcuts = orPointcut.getBasePointcuts();
        for (auto base: basePointcuts) {
            if (base.getPointcutType() == ARGS) {
                auto idList = base.getIdentifier();
                for (int i = 0; i < idList.size(); i++) {
                    assert(i <= argCount && "id index in ARGS out of range of CallExpr.");
                    if (idList[i] == "none")
                        continue;
                    /// `_` is a wildcard in args(_, b): skip binding, keep index alignment
                    if (idList[i] == "_")
                        continue;
                    auto argExpr = E->getArg(i)->IgnoreCasts();
                    declVarName = jp.getAdvice().getCorreParam(idList[i]).paramToString() + varIndex;
                    /// TODO:no test
                    if (isa<DeclRefExpr>(argExpr))
                        declType = getDeclStmtType(argExpr->getType().getUnqualifiedType(), jp, base);
                    else
                        declType = argExpr->getType();
                    /// an array argument decays to a pointer to its element type
                    /// (int[4] -> int*, and pointer-to-array int(*)[4] -> int*)
                    declType = decayArrayType(declType);

                    if (!checkType(declType, funcDecl)) {
                        llvm::errs() << "ConcurrentRV warning: skip weaving at "
                                     << E->getBeginLoc().printToString(Ctx.getSourceManager())
                                     << ": argument type \"" << declType.getAsString()
                                     << "\" does not match any parameter of " << funcDecl->getNameAsString() << "\n";
                        return E;
                    }
                    if (declType->isPointerType()) {
                        declStmt = CreateDeclStmt(declVarName, E->getArg(i),
                                                  declType).getAs<DeclStmt>();
                        binaryOperator = this->createBinaryOperator(declStmt, E->getArg(i));
                        binaryOperators.push_back(binaryOperator);
                    } else {
                        declStmt = CreateDeclStmt(declVarName, E->getArg(i),
                                                  declType, nullptr, true).getAs<DeclStmt>();
                        binaryOperator = this->createBinaryOperator(declStmt, E->getArg(i));
                    }
                    //printf("Free()的插装");
                    declStmts.push_back(declStmt);
                   // declStmt->dump();
                    //binaryOperator->dump();
                   // callExpr->dump();
                    //decl
                    if (isInsertToLoop && binaryOperator) {
                        if (declType->isPointerType())
                            binaryOperatorForLoop.push_back(binaryOperator);
                        else if (declType.getNonReferenceType()->isRecordType()) {
                            CXXRecordDecl *recordDecl = declType.getNonReferenceType()->getAsCXXRecordDecl();
                            auto opCallExpr = this->getOpCallExpr(CreateDeclRefExprForVar(
                                                                          dyn_cast<VarDecl>(declStmt->getSingleDecl())).getAs<DeclRefExpr>(), E->getArg(i),
                                                                  recordDecl, OO_Equal);
                            if (!opCallExpr) {
                                declStmtsForLoop.push_back(
                                        TransformDeclStmt(declVarName + "_loop", declStmt).getAs<DeclStmt>());
                                continue;
                            }
                            declStmtsForLoop.push_back(declStmt);
                            binaryOperatorForLoop.push_back(opCallExpr);
                        }
                    }
                }
            }   /// deal with the pointcut type is result
            else if (base.getPointcutType() == RESULT) {
                declVarName = jp.getAdvice().getCorreParam(base.getIdentifier()[0]).getVarName() + varIndex;
//                declType = E->getCallReturnType(Ctx);
//                if (!checkType(declType, funcDecl)) {
//                    return E;
//                }
                auto parents = asContext.getParents(*E);
                auto st = parents[0].get<Stmt>();
                auto decl = parents[0].get<Decl>();
                CStyleCastExpr *castExpr = nullptr;
                CXXConstructExpr *constructExpr = nullptr;
                ConditionalOperator *conditionalOperator = nullptr;
                /// get the ancestor of callExpr until the ancestor is a stmt or decl
                /// decl  happen in on case : void *t=malloc(1);
                /// this is a DeclStmt
                /// and deal with for different type of the find ancestor
                Expr *preSt = E;
                while (st || decl) {
                    if (st) {
                        /// parse s=((void *)malloc(11)) like this.
                        if (isa<ImplicitCastExpr>(st) || isa<CStyleCastExpr>(st) || isa<ParenExpr>(st) ||
                            isa<ConditionalOperator>(st) || isa<MaterializeTemporaryExpr>(st) ||
                            isa<CXXConstructExpr>(st) || isa<ExprWithCleanups>(st) || isa<CXXFunctionalCastExpr>(st)
                            || isa<CXXUnresolvedConstructExpr>(st) || isa<CXXUnresolvedConstructExpr>(st)
                            || isa<ExplicitCastExpr>(st)) {
                            if (isa<ConditionalOperator>(st) || isa<CXXBindTemporaryExpr>(st))
                                conditionalOperator = const_cast<ConditionalOperator *>(dyn_cast<ConditionalOperator>(
                                        st));
                            if (!castExpr && isa<CStyleCastExpr>(st))
                                castExpr = const_cast<CStyleCastExpr *>(dyn_cast<CStyleCastExpr>(st));
//                            if (!constructExpr && isa<CXXConstructExpr>(st)&&!isa<CXXTemporaryObjectExpr>(st)) {
//                                constructExpr = const_cast<CXXConstructExpr *>(dyn_cast<CXXConstructExpr>(st));
//                                if(constructExpr->getType().getAsString()!=E->getType().getAsString())
//                                    break ;
//                            }
                            parents = asContext.getParents(*st);
                            preSt = const_cast<Expr *>(static_cast<const Expr *>(st));
                            st = parents[0].get<Stmt>();
                            decl = parents[0].get<Decl>();
                        } else {
                            break;
                        }
                    }
                    if (decl) {
                        break;
                    }
                }
                if (st) {
                    if (isa<UnaryOperator>(st)) {
                        if (isInCond)
                            forceInsertBefore = true;
                        auto unarySt = const_cast<UnaryOperator *>(dyn_cast_or_null<UnaryOperator>(st));
                        declType = unarySt->getSubExpr()->getType().getUnqualifiedType();
                        if (declType->isPointerType()) {
                            declStmt = CreateDeclStmt(declVarName, unarySt->getSubExpr(),
                                                      declType.getUnqualifiedType()).getAs<DeclStmt>();
                            binaryOperator = this->createBinaryOperator(declStmt, unarySt->getSubExpr());
                            binaryOperators.push_back(binaryOperator);
                        } else
                            declStmt = CreateDeclStmt(declVarName, unarySt->getSubExpr(), declType.getUnqualifiedType(),
                                                      nullptr, true).getAs<DeclStmt>();
                        declStmts.push_back(declStmt);
                        Expr *declRefExpr = CreateDeclRefExprForVar(
                                dyn_cast<VarDecl>(declStmt->getSingleDecl())).getAs<DeclRefExpr>();
                        clang::Expr *implicitCastExpr;
                        if (declType->isPointerType()) {
                            implicitCastExpr = getImplicitExpr(declRefExpr,
                                                               clang::CastKind::CK_LValueToRValue,
                                                               dyn_cast<VarDecl>(
                                                                       declStmt->getSingleDecl())->getType()).getAs<Expr>();
                        } else
                            implicitCastExpr = declRefExpr;
                        unarySt->setSubExpr(implicitCastExpr);
                    } else if (isa<BinaryOperator>(st)) {
                        auto binarySt = const_cast<BinaryOperator *>(dyn_cast_or_null<BinaryOperator>(st));
                        auto lhs = binarySt->getLHS()->IgnoreCasts();
                        if (binarySt->isAssignmentOp()) {
                            declType = binarySt->getLHS()->getType().getUnqualifiedType();
                            if (!checkType(declType, funcDecl))
                                return E;
                            declType = getDeclStmtType(declType, jp, base);
                            if (!isInCond) {
                                forceInsertAfter = true;
                                if (declType->isPointerType()) {
                                    declStmt = CreateDeclStmt(declVarName, binarySt->getLHS(),
                                                              declType).getAs<DeclStmt>();
                                    binaryOperator = this->createBinaryOperator(declStmt, binarySt->getLHS());
                                    binaryOperators.push_back(binaryOperator);
                                } else {
                                    declStmt = CreateDeclStmt(declVarName, binarySt->getLHS(), declType, nullptr,
                                                              true).getAs<DeclStmt>();
                                    binaryOperator = this->createBinaryOperator(declStmt, binarySt->getLHS());
                                }
                            } else {/// handle with pointcut appear in for init with declStmt,///if(p=malloc(8))-->change the situation?
                                if (declType->isPointerType()) {
                                    declStmt = CreateDeclStmt(declVarName, preSt,
                                                              declType).getAs<DeclStmt>();
                                    binaryOperator = this->createBinaryOperator(declStmt, preSt);
                                    binaryOperators.push_back(binaryOperator);
                                } else {
                                    declStmt = CreateDeclStmt(declVarName, preSt, declType.getNonReferenceType(),
                                                              nullptr,
                                                              true).getAs<DeclStmt>();
                                    binaryOperator = this->createBinaryOperator(declStmt, E);
                                }
                                Expr *declRefExpr = CreateDeclRefExprForVar(
                                        dyn_cast<VarDecl>(declStmt->getSingleDecl())).getAs<DeclRefExpr>();
                                clang::Expr *implicitCastExpr;
                                if (declType->isPointerType()) {
                                    implicitCastExpr = getImplicitExpr(declRefExpr,
                                                                       clang::CastKind::CK_LValueToRValue,
                                                                       dyn_cast<VarDecl>(
                                                                               declStmt->getSingleDecl())->getType()).getAs<Expr>();
                                } else
                                    implicitCastExpr = declRefExpr;


                                binarySt->setRHS(implicitCastExpr);

                                forceInsertBefore = true;
                            }
                            declStmts.push_back(declStmt);

                        } else {
                            if (declType->isPointerType()) {
                                declStmt = CreateDeclStmt(declVarName, preSt,
                                                          declType.getUnqualifiedType()).getAs<DeclStmt>();
                                binaryOperator = this->createBinaryOperator(declStmt, preSt);
                                binaryOperators.push_back(binaryOperator);
                            } else {
                                declStmt = CreateDeclStmt(declVarName, preSt,
                                                          declType.getNonReferenceType().getUnqualifiedType(), nullptr,
                                                          true).getAs<DeclStmt>();
                                binaryOperator = this->createBinaryOperator(declStmt, preSt);
                            }
                            declStmts.push_back(declStmt);
                            if (lhs == preSt)/// lhs==preSt?
                                binarySt->setLHS(CreateDeclRefExprForVar(
                                        dyn_cast<VarDecl>(declStmt->getSingleDecl())).getAs<DeclRefExpr>());
                            else
                                binarySt->setRHS(CreateDeclRefExprForVar(
                                        dyn_cast<VarDecl>(declStmt->getSingleDecl())).getAs<DeclRefExpr>());
                            forceInsertBefore = true;
                        }
                    } else if (isa<CallExpr>(st)) {
                        auto callParent = const_cast<CallExpr *>(dyn_cast_or_null<CallExpr>(st));
                        int argIndex = getCallArgIndex(callParent, preSt);
                        // The ORIGINAL argument may carry an implicit cast from the
                        // callee's return type (e.g. malloc's void*) to the enclosing
                        // callee's parameter type. Replacing the arg with our temp
                        // (typed as the return type) would drop that cast and trip
                        // CodeGen's "type mismatch in call argument" (CGCall.cpp:4188),
                        // so capture the original type to re-apply below.
                        QualType origArgType = callParent->getArg(argIndex)->getType().getNonReferenceType();
                        declType = E->getType();
                        if (declType->isPointerType()) {
                            declStmt = CreateDeclStmt(declVarName, callParent->getArg(argIndex),
                                                      declType.getUnqualifiedType()).getAs<DeclStmt>();
                            binaryOperator = this->createBinaryOperator(declStmt, callParent->getArg(argIndex));//key=t;
                            binaryOperators.push_back(binaryOperator);
                        } else {
                            declStmt = CreateDeclStmt(declVarName, callParent->getArg(argIndex),
                                                      declType.getUnqualifiedType(), nullptr,
                                                      true).getAs<DeclStmt>();
                            binaryOperator = this->createBinaryOperator(declStmt, callParent->getArg(argIndex));
                        }
                        declStmts.push_back(declStmt);
                        Expr *declRefExpr = CreateDeclRefExprForVar(
                                dyn_cast<VarDecl>(declStmt->getSingleDecl())).getAs<DeclRefExpr>();
                        clang::Expr *implicitCastExpr;
                        if (declType->isPointerType()) {
                            implicitCastExpr = getImplicitExpr(declRefExpr, clang::CastKind::CK_LValueToRValue,
                                                               dyn_cast<VarDecl>(
                                                                       declStmt->getSingleDecl())->getType()).getAs<Expr>();
                        } else
                            implicitCastExpr = declRefExpr;
                        // Re-apply the original argument type if the temp's type
                        // differs (e.g. void* temp into a struct foo* parameter).
                        if (implicitCastExpr &&
                            implicitCastExpr->getType().getCanonicalType() !=
                                origArgType.getCanonicalType()) {
                            Expr *restoreCast = getImplicitExpr(
                                implicitCastExpr, clang::CastKind::CK_BitCast,
                                origArgType).getAs<Expr>();
                            if (restoreCast)
                                implicitCastExpr = restoreCast;
                        }
                        forceInsertBefore = true;
                        if (!constructExpr)
                            callParent->setArg(argIndex, implicitCastExpr);

                    } else if (isa<CXXConstructExpr>(st)) {

                        auto exprParent = const_cast<CXXConstructExpr *>(dyn_cast_or_null<CXXConstructExpr>(st));

                        int argIndex = getCallArgIndex(exprParent, preSt);
                        declType = exprParent->getArg(argIndex)->getType().getUnqualifiedType();
                        if (!checkType(declType, funcDecl))
                            return E;
                        if (declType->isPointerType()) {
                            declStmt = CreateDeclStmt(declVarName, exprParent->getArg(argIndex),
                                                      declType).getAs<DeclStmt>();
                            binaryOperator = this->createBinaryOperator(declStmt, exprParent->getArg(argIndex));//key=t;
                            binaryOperators.push_back(binaryOperator);
                        } else {
                            declStmt = CreateDeclStmt(declVarName, exprParent->getArg(argIndex), declType, nullptr,
                                                      true).getAs<DeclStmt>();
                        }

                        declStmts.push_back(declStmt);

                        Expr *declRefExpr = CreateDeclRefExprForVar(
                                dyn_cast<VarDecl>(declStmt->getSingleDecl())).getAs<DeclRefExpr>();
                        clang::Expr *implicitCastExpr;
                        implicitCastExpr = getImplicitExpr(declRefExpr, clang::CastKind::CK_LValueToRValue,
                                                           dyn_cast<VarDecl>(
                                                                   declStmt->getSingleDecl())->getType()).getAs<Expr>();
                        forceInsertBefore = true;
                        exprParent->setArg(argIndex, implicitCastExpr);

                    } else if (isa<ReturnStmt>(st)) {
                        forceInsertBefore = true;
                        auto S = const_cast<ReturnStmt *>(dyn_cast<ReturnStmt>(st));
                        declType=S->getRetValue()->getType();
                        if (conditionalOperator) {
                            preSt = getMostRecentExpr(conditionalOperator, E).getAs<Expr>();
                            /// deal with x>1?malloc(sizeof (int)*2):calloc(sizeof (int),2); in return
                            auto lhsExpr = conditionalOperator->getLHS()->IgnoreCasts();
                            auto rhsExpr = conditionalOperator->getRHS()->IgnoreCasts();
                            if (!jp.getAdvice().getParam().empty()) {
                                varIndex = this->env.getVarIndex();
                                declVarName = jp.getAdvice().getCorreParam(base.getIdentifier()[0]).paramToString() +
                                              varIndex;
                                if (isAncestor(E, lhsExpr)) {
                                    if (declType->isPointerType()) {
                                        declStmt = CreateDeclStmt(declVarName,
                                                                  conditionalOperator->getLHS(),
                                                                  declType.getUnqualifiedType()).getAs<DeclStmt>();
                                        binaryOperator = this->createBinaryOperator(declStmt,
                                                                                    conditionalOperator->getLHS());
                                        binaryOperators.push_back(binaryOperator);
                                    } else {
                                        declStmt = CreateDeclStmt(declVarName,
                                                                  conditionalOperator->getLHS(),
                                                                  declType.getUnqualifiedType(), nullptr,
                                                                  true).getAs<DeclStmt>();
                                        binaryOperator = this->createBinaryOperator(declStmt,
                                                                                    conditionalOperator->getLHS());
                                    }
                                    declStmts.push_back(declStmt);
                                    auto newConditionOperator = CreateConditionalOperator(conditionalOperator,
                                                                                          conditionalOperator->getCond(),
                                                                                          CreateDeclRefExprForVar(
                                                                                                  dyn_cast<VarDecl>(
                                                                                                          declStmt->getSingleDecl())).getAs<DeclRefExpr>(),
                                                                                          conditionalOperator->getRHS());
                                    S->setRetValue(newConditionOperator);
                                    asContext.updateParentMap(conditionalOperator->getRHS(),
                                                              clang::DynTypedNode::create(*newConditionOperator));
                                    asContext.updateParentMap(newConditionOperator, clang::DynTypedNode::create(*S));

                                } else if (isAncestor(E, rhsExpr)) {
                                    if (declType->isPointerType()) {
                                        declStmt = CreateDeclStmt(declVarName,
                                                                  conditionalOperator->getRHS(),
                                                                  declType.getUnqualifiedType()).getAs<DeclStmt>();
                                        binaryOperator = this->createBinaryOperator(declStmt,
                                                                                    conditionalOperator->getRHS());
                                        binaryOperators.push_back(binaryOperator);
                                    } else {
                                        declStmt = CreateDeclStmt(declVarName, conditionalOperator->getRHS(),
                                                                  declType.getUnqualifiedType(),
                                                                  nullptr, true).getAs<DeclStmt>();
                                        binaryOperator = this->createBinaryOperator(declStmt,
                                                                                    conditionalOperator->getRHS());
                                    }
                                    declStmts.push_back(declStmt);
                                    auto newConditionOperator = CreateConditionalOperator(conditionalOperator,
                                                                                          conditionalOperator->getCond(),
                                                                                          conditionalOperator->getLHS(),
                                                                                          CreateDeclRefExprForVar(
                                                                                                  dyn_cast<VarDecl>(
                                                                                                          declStmt->getSingleDecl())).getAs<DeclRefExpr>());
                                    S->setRetValue(newConditionOperator);
                                    asContext.updateParentMap(conditionalOperator->getLHS(),
                                                              clang::DynTypedNode::create(*newConditionOperator));
                                    asContext.updateParentMap(newConditionOperator, clang::DynTypedNode::create(*S));

                                } else
                                    return E;
                            }
                        } else {
                            if (declType->isPointerType()) {
                                declStmt = CreateDeclStmt(declVarName, preSt,
                                                          declType.getUnqualifiedType()).getAs<DeclStmt>();
                                binaryOperator = this->createBinaryOperator(declStmt,
                                                                            preSt);
                                binaryOperators.push_back(binaryOperator);
                            } else {
                                declStmt = CreateDeclStmt(declVarName, preSt, declType.getUnqualifiedType(), nullptr,
                                                          true).getAs<DeclStmt>();
                                binaryOperator = this->createBinaryOperator(declStmt,
                                                                            preSt);
                            }
                            declStmts.push_back(declStmt);
                            S->setRetValue(
                                    CreateDeclRefExprForVar(
                                            dyn_cast<VarDecl>(declStmt->getSingleDecl())).getAs<DeclRefExpr>());
                        }
                    } else {
                        if (!checkType(declType, funcDecl))
                            return E;
                        if (declType->isPointerType()) {
                            declStmt = CreateDeclStmt(declVarName, E, declType.getUnqualifiedType()).getAs<DeclStmt>();
                            binaryOperator = this->createBinaryOperator(declStmt, E);
                        } else {
                            declStmt = CreateDeclStmt(declVarName, E, declType.getUnqualifiedType(), nullptr,
                                                      true).getAs<DeclStmt>();
                            binaryOperator = this->createBinaryOperator(declStmt, E);
                        }
                        declStmts.push_back(declStmt);
                        if (declType->isPointerType())
                            binaryOperators.push_back(binaryOperator);
                        if (!isInCond) {
                            insertOrignSt = false;
                        } else {
                            auto declRefExpr = this->CreateDeclRefExprForVar(
                                    dyn_cast<VarDecl>(declStmt->getSingleDecl())).getAs<DeclRefExpr>();
                            this->setCondition(parentStmt, declRefExpr);
                            if (isa<DoStmt>(parentStmt)) {
                                isInsertLoopOnly = true;
                            } else
                                forceInsertBefore = true;
                            isInCond = false;
                        }

                    }
                } else if (decl) {///
                    auto varDecl = const_cast<VarDecl *>(dyn_cast_or_null<VarDecl>(decl));
                    if(!decl)
                        return E;
                    declType = getDeclStmtType(varDecl->getType().getUnqualifiedType(), jp, base);
                    if (declType->isPointerType()) {/// preSt
                        if (!isInCond) {
                            declStmt = CreateDeclStmt(declVarName, CreateDeclRefExprForVar(
                                                              varDecl).getAs<DeclRefExpr>(),
                                                      declType.getUnqualifiedType(),
                                                      varDecl->getDeclContext()).getAs<DeclStmt>();
                        } else {
                            declStmt = CreateDeclStmt(declVarName, preSt,
                                                      declType.getUnqualifiedType(),
                                                      varDecl->getDeclContext()).getAs<DeclStmt>();
                        }
                    } else {

                        if (!isInCond) {
                            declStmt = CreateDeclStmt(declVarName, CreateDeclRefExprForVar(
                                                              varDecl).getAs<DeclRefExpr>(),
                                                      declType.getUnqualifiedType(), varDecl->getDeclContext(),
                                                      true).getAs<DeclStmt>();
                        } else {
                            declStmt = CreateDeclStmt(declVarName, preSt,
                                                      declType.getNonReferenceType().getUnqualifiedType(),
                                                      varDecl->getDeclContext(),
                                                      true).getAs<DeclStmt>();
                        }
                    }
                    declStmts.push_back(declStmt);
                    if (!isInCond) {
                        forceInsertAfter = true;
                        binaryOperator = this->createBinaryOperator(declStmt, CreateDeclRefExprForVar(
                                varDecl).getAs<DeclRefExpr>());
                        if (declType->isPointerType()) {
                            binaryOperators.push_back(binaryOperator);
                        }
                    } else {/// handle with pointcut appear in for init with declStmt
                        Expr *declRefExpr = CreateDeclRefExprForVar(
                                dyn_cast<VarDecl>(declStmt->getSingleDecl())).getAs<DeclRefExpr>();

                        clang::Expr *implicitCastExpr;
                        if (declType->isPointerType()) {
                            implicitCastExpr = getImplicitExpr(declRefExpr, clang::CastKind::CK_LValueToRValue,
                                                               dyn_cast<VarDecl>(
                                                                       declStmt->getSingleDecl())->getType()).getAs<Expr>();
                        } else
                            implicitCastExpr = declRefExpr;
                        varDecl->setInit(implicitCastExpr);
                        binaryOperator = this->createBinaryOperator(declStmt, preSt);
                        if (declType->isPointerType()) {
                            binaryOperators.push_back(binaryOperator);
                        }
                        forceInsertBefore = true;
                    }
                }
                if (isInsertToLoop && binaryOperator) {
                    if (declType->isPointerType())
                        binaryOperatorForLoop.push_back(binaryOperator);
                    else if (declType.getNonReferenceType()->isRecordType()) {
                        CXXRecordDecl *recordDecl = declType.getNonReferenceType()->getAsCXXRecordDecl();
                        auto opCallExpr = this->getOpCallExpr(CreateDeclRefExprForVar(
                                                                      dyn_cast<VarDecl>(declStmt->getSingleDecl())).getAs<DeclRefExpr>(), preSt, recordDecl,
                                                              OO_Equal);
                        if (!opCallExpr) {
                            declStmtsForLoop.push_back(
                                    TransformDeclStmt(declVarName + "_loop", declStmt).getAs<DeclStmt>());
                            continue;
                        }
                        declStmtsForLoop.push_back(declStmt);
                        binaryOperatorForLoop.push_back(opCallExpr);
                    }
                }
            }
            else if (base.getPointcutType() == TARGET) {
                declVarName = jp.getAdvice().getCorreParam(base.getIdentifier()[0]).getVarName() + varIndex;
                auto declRefExpr = (getTargetExpr(E)->IgnoreCasts());
                if(isa<UnaryOperator>(declRefExpr))
                    declRefExpr= getDeclRefFromMemberOrArray(declRefExpr);
                DeclContext *declContext = getDeclContext(declRefExpr);
                if (!declRefExpr)
                    assert("Can not get the target!");
                declType = getDeclStmtType(declRefExpr->getType().getUnqualifiedType(), jp, base);

                if (!checkType(declType, funcDecl)) {//检查类型是否匹配
                    return E;
                }
                if (declType->isPointerType() != declRefExpr->getType()->isPointerType()) {
                    if (!declType->isPointerType() && declRefExpr->getType()->isPointerType()) {
                        declRefExpr = CreateDeclRefExprForVar(
                                dyn_cast<VarDecl>(dyn_cast<DeclRefExpr>(declRefExpr)->getDecl())).getAs<DeclRefExpr>();
                        declRefExpr = CreateUnaryOperatorExpr(declRefExpr,
                                                              clang::UnaryOperatorKind::UO_Deref).getAs<Expr>();
                    }
                    else {
                        if(dyn_cast<DeclRefExpr>(declRefExpr)!=NULL) {
                            declRefExpr = CreateDeclRefExprForVar(
                                    dyn_cast<VarDecl>(
                                            dyn_cast<DeclRefExpr>(declRefExpr)->getDecl())).getAs<DeclRefExpr>();
                        }
                        declRefExpr = CreateUnaryOperatorExpr(declRefExpr,
                                                              clang::UnaryOperatorKind::UO_AddrOf).getAs<Expr>();
                    }
                }

                if (declType->isPointerType()) {
                    declStmt = CreateDeclStmt(declVarName, declRefExpr,
                                              declType,declContext).getAs<DeclStmt>();
                    binaryOperator = this->createBinaryOperator(declStmt, declRefExpr);
                    binaryOperators.push_back(binaryOperator);
                } else {
                    declStmt = CreateDeclStmt(declVarName, declRefExpr,
                                              declType.getUnqualifiedType(), declContext, true).getAs<DeclStmt>();
                    binaryOperator = this->createBinaryOperator(declStmt, declRefExpr);
                }
                declStmts.push_back(declStmt);
                if (isInsertToLoop && binaryOperator) {
                    if (declType->isPointerType()) {
                        binaryOperatorForLoop.push_back(binaryOperator);
                        declStmtsForLoop.push_back(declStmt);
                    }
                    else if (declType.getNonReferenceType()->isRecordType()) {
                        //declStmtsForLoop.push_back(TransformDeclStmt(declVarName + "_loop", declStmt).getAs<DeclStmt>());
                        CXXRecordDecl *recordDecl = declType.getNonReferenceType()->getAsCXXRecordDecl();
                        auto opCallExpr = this->getOpCallExpr(CreateDeclRefExprForVar(
                                                                      dyn_cast<VarDecl>(declStmt->getSingleDecl())).getAs<DeclRefExpr>(), declRefExpr,
                                                              recordDecl, OO_Equal);
                        if (!opCallExpr) {
                            declStmtsForLoop.push_back(
                                    TransformDeclStmt(declVarName + "_loop", declStmt).getAs<DeclStmt>());
                            continue;
                        }
                        declStmtsForLoop.push_back(declStmt);
                        binaryOperatorForLoop.push_back(opCallExpr);
                    }
                }
            }
            else if (base.getPointcutType() == HOLDLOCK) {
                string mutexName = base.getIdentifier()[0];
                VarDecl *varDecl = this->getMutexDecl(mutexName);
                if(varDecl) {
                    auto additionExpr = CreateDeclRefExprForVar(varDecl).getAs<DeclRefExpr>();
                    auto unoperatorExpr = CreateUnaryOperatorExpr(additionExpr,
                                                                  clang::UnaryOperatorKind::UO_AddrOf).getAs<Expr>();
                    auto declContext=this->getDeclContext(E);
                    string varName="hd_mutex";
                    DeclStmt *declStmt = this->CreateDeclStmt(varName + this->env.getVarIndex(), unoperatorExpr, Ctx.getPointerType(additionExpr->getType()),
                                                              declContext, true).getAs<DeclStmt>();
                    declStmts.push_back(declStmt);
                }else
                    return E;
            }
        }
    }
    callExpr = CreateCallExpr(declStmts, funcDecl, additionalArgs, E);
    if (isInsertToLoop && !declStmtsForLoop.empty())
        callExprForLoop = CreateCallExpr(declStmtsForLoop, funcDecl, additionalArgs, E);
    else
        callExprForLoop = callExpr;
    std::vector<DeclStmt *> localDeclStmts;
    for (auto it = declStmts.begin(); it != declStmts.end(); it++) {
        if (dyn_cast_or_null<VarDecl>((*it)->getSingleDecl())->isLocalVarDecl()) {
            localDeclStmts.push_back(*it);
        }
    }
    if (isRetain)
    {
        vector<Stmt*> allStmts;
        for(auto stmt:declStmts)
        {
            allStmts.push_back(stmt);
        };
        for(auto binary:binaryOperators)
        {
            allStmts.push_back(binary);
        };
        if(callExpr)
            allStmts.push_back(callExpr);
        this->addRetainStmts(allStmts);
        this->isRetain=false;
        return E;
    }
    if (this->isInsertLoopOnly) {
        vector<Stmt *> sts;
        for (auto _declStmt: localDeclStmts)
            sts.push_back(_declStmt);
        for (auto binary: binaryOperators)
            sts.push_back(binary);
        auto flag = this->setBodyInCond(parentStmt, sts, callExpr);
        assert(flag && "Wrong happens in pointcut in forStmt inc or cond in doStmt!\n");
        binaryOperators.clear();
        callExpr = nullptr;
        this->isInsertLoopOnly = false;
        return E;
    }
    if (jp.getAdvice().getAdviceType() == AROUND)
        insertOrignSt = false;
    clang::CompoundStmt *newCompound = InsertToBody(callExprParent, localDeclStmts, binaryOperators,
                                                    callExpr, parentStmt,
                                                    jp.getAdvice().getAdviceType(), insertOrignSt, forceInsertAfter,
                                                    forceInsertBefore);

    if (!this->setCompoundStmt(parentStmt, callExprParent, newCompound))
        llvm::errs() << "modify Compound failed!" << "\n";

    this->isInCond = false;
    if (this->isInsertToLoop) {
        vector<Stmt *> sts;
        for (auto _declStmt: declStmtsForLoop) {
            if (dyn_cast<VarDecl>(_declStmt->getSingleDecl())->getNameAsString().find("_loop") != string::npos)
                sts.push_back(_declStmt);
        }
        for (auto binary: binaryOperatorForLoop)
            sts.push_back(binary);
        auto flag = this->setBodyInCond(parentStmt, sts, callExprForLoop);
        assert(flag && "Wrong happens in pointcut in loop cond !\n");
        this->isInsertToLoop = false;
    }
    //callExpr->dump();

    return E;
}

ExprResult CXXAstTransform::TransformMutexCallExpr(CallExpr *E, JointPoint &jp) {

    bool insertOrignSt = true;
    bool forceInsertAfter = false;
    bool forceInsertBefore = false;
    auto callExprParent = this->getCompoundParent(E);
    if (callExprParent == nullptr)
        return E;
    Stmt *parentStmt = this->getParentStmt(E);
    std::vector<clang::Stmt *> stmts;
    std::vector<DeclStmt *> localDeclStmts;
    CallExpr *callExpr;
    Expr *declRefExpr;
    /// get the ast node of *RVC.h file
    vector<DeclStmt *> declStmts;
    vector<BinaryOperator *> binaryOperators;
    const string calleeName = E->getDirectCallee()->getQualifiedNameAsString();
    if (calleeName.find("trylock") != string::npos) {
        forceInsertAfter = true;
    }
    auto *funcDecl = getImportFunction("__RVC_update");
    int blocked = 1;
    AdviceType adviceType = AdviceType::AFTER;
    if (!funcDecl)
        return E;
    if (isa<CXXMemberCallExpr>(E)) {
        declRefExpr = (getTargetExpr(E));
        if (!declRefExpr)
            assert("Can not get the target!");
        if (calleeName.find("unlock") != string::npos) {
            adviceType = AdviceType::BEFORE;
            blocked = 0;
        }
    } else {
        declRefExpr = E->getArg(0)->IgnoreCasts();
        if (isa<UnaryOperator>(declRefExpr)) {
            declRefExpr = dyn_cast<UnaryOperator>(declRefExpr)->getSubExpr();
        }
        declRefExpr = CreateDeclRefExprForVar(
                dyn_cast<VarDecl>(dyn_cast<DeclRefExpr>(declRefExpr)->getDecl())).getAs<DeclRefExpr>();
        if (!declRefExpr)
            assert("Can not get the target!");
        if (calleeName.find("unlock") != string::npos) {
            adviceType = AdviceType::BEFORE;
            blocked = 0;
        }
    }
    this->addMutexDecl(dyn_cast<DeclRefExpr>(declRefExpr));
    auto unoperatorExpr = CreateUnaryOperatorExpr(declRefExpr,
                                                  clang::UnaryOperatorKind::UO_AddrOf).getAs<Expr>();
    auto declContext=this->getDeclContext(E);
    string varName="rvc_mutex";
    DeclStmt *declStmt = this->CreateDeclStmt(varName + this->env.getVarIndex(), unoperatorExpr, Ctx.getPointerType(declRefExpr->getType()),
                                              declContext, true).getAs<DeclStmt>();
    localDeclStmts.push_back(declStmt);
    callExpr = CreateMutexCallExpr(
           declStmt, blocked,
            funcDecl);
    vector<Stmt *> sts;
    sts.push_back(declStmt);
    if (!setBodyInCond(parentStmt, sts, callExpr)) {
        clang::CompoundStmt *newCompound = InsertToBody(callExprParent, localDeclStmts, binaryOperators,
                                                        callExpr, parentStmt,
                                                        adviceType, insertOrignSt, forceInsertAfter,
                                                        forceInsertBefore);

        if (!this->setCompoundStmt(parentStmt, callExprParent, newCompound))
            llvm::errs() << "modify Compound failed!" << "\n";
    }
    //callExpr->dump();
    return E;

}

ExprResult CXXAstTransform::TransformMutexWaitCallExpr(CallExpr *E, JointPoint &jp) {
    bool insertOrignSt = true;
    bool forceInsertAfter = false;
    bool forceInsertBefore = false;
    auto callExprParent = this->getCompoundParent(E);
    if (callExprParent == nullptr)
        return E;
    Stmt *parentStmt = this->getParentStmt(E);
    std::vector<clang::Stmt *> stmts;
    std::vector<DeclStmt *> localDeclStmts;
    Expr *declRefExpr;
    /// get the ast node of *RVC.h file
    const string calleeName = E->getDirectCallee()->getQualifiedNameAsString();
    auto *funcDecl = getImportFunction("__RVC_update_UniqueLock");
    if (!funcDecl)
        return E;
    declRefExpr = E->getArg(0);
    if (isa<UnaryOperator>(declRefExpr)) {
        declRefExpr = dyn_cast<UnaryOperator>(declRefExpr)->getSubExpr();
    }
    if (!declRefExpr)
        assert("Can not get the target!");
    declRefExpr=CreateDeclRefExprForVar(
            dyn_cast<VarDecl>(dyn_cast<DeclRefExpr>(declRefExpr)->getDecl())).getAs<DeclRefExpr>();
    string declVarName = "__RVC_uniqueMutex";
    string varIndex = this->env.getVarIndex();
    auto unoperatorExpr = CreateUnaryOperatorExpr(declRefExpr,
                                                  clang::UnaryOperatorKind::UO_AddrOf).getAs<Expr>();
    auto declContext=this->getDeclContext(E);
    DeclStmt *declStmt = this->CreateDeclStmt(declVarName + this->env.getVarIndex(),unoperatorExpr , Ctx.getPointerType(declRefExpr->getType()),
                                              declContext, true).getAs<DeclStmt>();
    this->addMutexDecl(dyn_cast<DeclRefExpr>(declRefExpr));
//    DeclRefExpr* unlockDeclRefExpr=CreateDeclRefExprForVar(dyn_cast<VarDecl>(declStmt->getSingleDecl())).getAs<DeclRefExpr>();
//    DeclRefExpr* lockDeclRefExpr=CreateDeclRefExprForVar(dyn_cast<VarDecl>(declStmt->getSingleDecl())).getAs<DeclRefExpr>();
    auto callExprBefore = CreateMutexCallExpr(declStmt, 0, funcDecl);
    auto callExprAfter = CreateMutexCallExpr(declStmt, 1, funcDecl);
    clang::CompoundStmt *newCompound = InsertMutexCallToBody(callExprParent, callExprBefore, callExprAfter, declStmt,parentStmt,
                                                             nullptr);
    if (!this->setCompoundStmt(parentStmt, callExprParent, newCompound))
        llvm::errs() << "modify Compound failed!" << "\n";
    return E;
}

DeclResult CXXAstTransform::TransformMutexVarDecl(VarDecl *varDecl, JointPoint &jp) {
    if (this->mutexRdDecl == nullptr)
        return varDecl;
    auto parents = asContext.getParents(*varDecl);
    if (parents.empty()) {
        varDecl->dump();
        llvm::errs() << "The parent of upon stmt is empty !";
        llvm::errs() << varDecl->getBeginLoc().printToString(Ctx.getSourceManager()) << "\n";
    }
    auto parent = parents[0];
    auto parentStmt = const_cast<Stmt *>(parent.get<Stmt>());
    if (!parentStmt)
        return varDecl;
    if (!isa<DeclStmt>(parentStmt))
        return varDecl;
    auto varDeclParent = this->getCompoundParent(parentStmt);
    if (varDeclParent == nullptr)
        return varDecl;
    CXXConstructExpr *initEXpr;
    if (!varDecl->hasInit())
        return varDecl;

    initEXpr = dyn_cast<CXXConstructExpr>(varDecl->getInit());
    DeclRefExpr *declRefExpr = dyn_cast<DeclRefExpr>(initEXpr->getArg(0));
    this->addMutexDecl(declRefExpr);
    declRefExpr=CreateDeclRefExprForVar(
            dyn_cast<VarDecl>(dyn_cast<DeclRefExpr>(declRefExpr)->getDecl())).getAs<DeclRefExpr>();

    string declVarName = "__rvc_mutex";
    string varIndex = this->env.getVarIndex();
    declVarName = declVarName + varIndex;

    auto declType = Ctx.getRecordType(this->cxxRecordDecl);

    vector<Expr *> argsVec;
    auto unoperatorExpr = CreateUnaryOperatorExpr(declRefExpr,
                                                  clang::UnaryOperatorKind::UO_AddrOf).getAs<Expr>();
    auto declContext=varDecl->getDeclContext();
    string varName="rvc_mutex_cp";
    DeclStmt *declStmt = this->CreateDeclStmt(varName + this->env.getVarIndex(), unoperatorExpr, Ctx.getPointerType(declRefExpr->getType()),
                                              declContext, true).getAs<DeclStmt>();
    auto argsDeclRefExpr=CreateDeclRefExprForVar(dyn_cast<VarDecl>(declStmt->getSingleDecl())).getAs<Expr>();
    auto argsImplicitExpr=ImplicitCastExpr_Create(
            Ctx,
            Ctx.VoidPtrTy,
            /* CastKind=*/clang::CastKind::CK_LValueToRValue,
            /* Expr=*/argsDeclRefExpr,
            /* CXXCastPath=*/nullptr,
            /* ExprValueKind=*/RVALUE,
            *new FPOptionsOverride());
    argsVec.push_back(argsImplicitExpr);
    llvm::ArrayRef<Expr *> args(argsVec);
    auto cxxConstuctExpr = clang::CXXConstructExpr::Create(Ctx,
                                                           declType, clang::SourceLocation(), mutexRdDecl,
                                                           initEXpr->isElidable(), args,
                                                           initEXpr->hadMultipleCandidates(),
                                                           initEXpr->isListInitialization(),
                                                           initEXpr->isStdInitListInitialization(),
                                                           initEXpr->requiresZeroInitialization(),
                                                           clang::CXXConstructExpr::ConstructionKind::CK_Complete,
                                                           clang::SourceRange());

    clang::Decl *varDeclTemp = clang::VarDecl::Create(
            Ctx,
            varDecl->getDeclContext(),
            clang::SourceLocation(),
            clang::SourceLocation(),
            &IdTable.get(declVarName),
            declType,
            nullptr,
            clang::SC_None
    );
    if (varDecl->getDeclContext()->isTranslationUnit()) {
        Ctx.getTranslationUnitDecl()->addDecl(varDecl);
    }
    auto tmp = dyn_cast<clang::VarDecl>(varDeclTemp);
    tmp->setInitStyle(clang::VarDecl::InitializationStyle::CallInit);
    tmp->setInit(cxxConstuctExpr);
    auto declStmtClass = new(Ctx) clang::DeclStmt(
            clang::DeclGroupRef::Create(
                    Ctx,
                    &varDeclTemp,
                    1
            ),
            clang::SourceLocation(),
            clang::SourceLocation()
    );
    clang::CompoundStmt *newCompound = InsertMutexCallToBody(varDeclParent, nullptr, nullptr, declStmt,parentStmt,
                                                             declStmtClass);

    if (!this->setCompoundStmt(parentStmt, varDeclParent, newCompound))
        llvm::errs() << "modify Compound failed!" << "\n";
    return varDecl;
}
DeclResult CXXAstTransform::TransformMainFunc(clang::FunctionDecl *func)
{
    for(auto stmt:this->retainStmts)
    {
        if(isa<DeclStmt>(stmt))
        {
            auto declStmt= dyn_cast<DeclStmt>(stmt);
            auto varDecl= dyn_cast<VarDecl>(declStmt->getSingleDecl());
            varDecl->setDeclContext(func->getPrimaryContext());
        }
    }
    // In concurrent mode, insert __rvc_concurrent_init() at the beginning of main
    if (concurrentMode) {
        auto *initBody = dyn_cast<CompoundStmt>(func->getBody());
        if (initBody) {
            FunctionDecl *initFuncDecl = getOrCreateConcurrentInitFuncDecl("__rvc_concurrent_init");
            if (initFuncDecl) {
                Expr *funcRef = new(Ctx) DeclRefExpr(Ctx, initFuncDecl, false,
                    initFuncDecl->getType().getNonReferenceType(), RVALUE, SourceLocation());
                auto *funcCast = ImplicitCastExpr_Create(Ctx,
                    Ctx.getPointerType(initFuncDecl->getType()),
                    CK_FunctionToPointerDecay, funcRef, nullptr, RVALUE, *new FPOptionsOverride());
                // Create pthread_self() as argument
                Expr *pthreadSelfCall = CreatePthreadSelfCall();
                llvm::ArrayRef<Expr*> initArgs;
                initArgs = llvm::ArrayRef<Expr*>(&pthreadSelfCall, 1);
                CallExpr *initCall = CallExpr_Create(Ctx, funcCast, initArgs, Ctx.VoidTy,
                    RVALUE, SourceLocation(), *new FPOptionsOverride());

                vector<Stmt*> initStmts;
                initStmts.push_back(initCall);

                // Turn on the default detectors requested via -frv-deadlock /
                // -frv-datarace. CPattern emits extern "C" setters
                // __RVC_set_deadlock / __RVC_set_datarace into the generated
                // monitor; calling them flips the matching __crv_enable_* flag
                // so the detector handlers stop early-returning. Without this
                // both detectors stay dormant (the default).
                auto injectEnable = [&](const char *setterName, bool on) {
                    if (!on) return;
                    // Setters are void(pthread_t) with C linkage (same shape as
                    // __rvc_concurrent_init), so reuse that helper + the proven
                    // pthread_self() arg construction. NB: the driver's
                    // patchRVSignatures only skips __RVC_* fns whose params begin
                    // with pthread_t, so the setter MUST take pthread_t (not be
                    // void(void) or int) or it gets mangled.
                    FunctionDecl *setFD = getOrCreateConcurrentInitFuncDecl(setterName);
                    if (!setFD) return;
                    Expr *ref = new(Ctx) DeclRefExpr(Ctx, setFD, false,
                        setFD->getType().getNonReferenceType(), RVALUE, SourceLocation());
                    auto *cast = ImplicitCastExpr_Create(Ctx,
                        Ctx.getPointerType(setFD->getType()),
                        CK_FunctionToPointerDecay, ref, nullptr, RVALUE,
                        *new FPOptionsOverride());
                    Expr *selfCall = CreatePthreadSelfCall();
                    llvm::ArrayRef<Expr*> args(&selfCall, 1);
                    CallExpr *call = CallExpr_Create(Ctx, cast, args, Ctx.VoidTy,
                        RVALUE, SourceLocation(), *new FPOptionsOverride());
                    initStmts.push_back(call);
                };
                injectEnable("__RVC_set_deadlock", deadlockMode);
                injectEnable("__RVC_set_datarace", dataraceMode);

                auto *newComp = InsertToBody(initBody, initStmts, nullptr, BEFORE);
                if (newComp && !this->replaceCompoundStmt(initBody, newComp))
                    llvm::errs() << "modify Compound for concurrent init failed!" << "\n";
            }
        }
    }

    // Use the (possibly updated) current body for retainStmts insertion
    auto *currentBody = dyn_cast<CompoundStmt>(func->getBody());
    if (!this->retainStmts.empty() && currentBody) {
        auto newCompound = this->InsertToBody(currentBody, this->retainStmts, nullptr, BEFORE);
        if (!this->replaceCompoundStmt(currentBody, newCompound))
            llvm::errs() << "modify Compound failed!" << "\n";
    }
    return func;

}
ExprResult CXXAstTransform::TransformDumpExit(CallExpr *E)
{
    vector<DeclStmt *> declStmts;
    vector<DeclStmt *> localDeclStmts;
    vector<BinaryOperator *> binaryOperators;
    vector<Expr*> additionalArgs;
    string calleeName = "RVC_dump";
    /// get the ast node of *RVC.h file
    auto *funcDecl = getImportFunction(calleeName);
    auto compoundParent = this->getCompoundParent(E);
    if (compoundParent == nullptr)
        return E;
    CallExpr* callExpr= CreateCallExpr(declStmts,funcDecl,additionalArgs,E);
    ///add the new node to compound
    clang::CompoundStmt *newCompound = InsertToBody(compoundParent, localDeclStmts, binaryOperators,
                                                    callExpr, E,
                                                    AdviceType::BEFORE, true, false, false);
    if (!this->setCompoundStmt(E, compoundParent, newCompound))
        llvm::errs() << "modify Compound failed!" << "\n";
    return E;
}

StmtResult CXXAstTransform::TransformDumpRt(ReturnStmt *rt)
{
    vector<DeclStmt *> declStmts;
    vector<DeclStmt *> localDeclStmts;
    vector<BinaryOperator *> binaryOperators;
    vector<Expr*> additionalArgs;
    string calleeName = "RVC_dump";
    /// get the ast node of *RVC.h file
    auto *funcDecl = getImportFunction(calleeName);
    auto compoundParent = this->getCompoundParent(rt);
    if (compoundParent == nullptr)
        return rt;
    CallExpr* callExpr= CreateCallExpr(declStmts,funcDecl,additionalArgs,rt);
    ///add the new node to compound
    clang::CompoundStmt *newCompound = InsertToBody(compoundParent, localDeclStmts, binaryOperators,
                                                    callExpr, rt,
                                                    AdviceType::BEFORE, true, false, false);
    if (!this->setCompoundStmt(rt, compoundParent, newCompound))
        llvm::errs() << "modify Compound failed!" << "\n";
    return rt;
}

//-----------------------------------------------------------------------------
// Concurrent monitoring transforms
//-----------------------------------------------------------------------------

FunctionDecl* CXXAstTransform::getOrCreateConcurrentInitFuncDecl(const string &funcName) {
    FunctionDecl *found = getImportFunction(funcName);
    if (found) return found;

    for (auto *D : Ctx.getTranslationUnitDecl()->decls()) {
        if (auto *FD = dyn_cast<FunctionDecl>(D)) {
            if (FD->getNameAsString() == funcName) return FD;
        }
    }

    // Create: void funcName(pthread_t tid)
    auto &Idents = Ctx.Idents;
    IdentifierInfo &funcII = Idents.get(funcName);

    // Find or create pthread_t type
    QualType pthreadTy = Ctx.UnsignedLongTy;
    auto *tuDecl = Ctx.getTranslationUnitDecl();
    for (auto *D : tuDecl->decls()) {
        if (auto *TD = dyn_cast<TypedefDecl>(D)) {
            if (TD->getNameAsString() == "pthread_t") {
                pthreadTy = TD->getUnderlyingType();
                break;
            }
        }
    }

    QualType voidTy = Ctx.VoidTy;
    SmallVector<QualType, 1> paramTypes;
    paramTypes.push_back(pthreadTy);
    TypeSourceInfo *funcTSI = Ctx.getTrivialTypeSourceInfo(
        Ctx.getFunctionType(voidTy, paramTypes, FunctionProtoType::ExtProtoInfo()));

    // 把合成 decl 放进 extern "C" 块，保证调用方按 C 链接 mangle。
    // 否则默认是 C++ 链接，调用点会变成 mangled 符号，
    // 而 __RVC_*_Monitor.cc 里的定义是 extern "C"（未 mangle），
    // 链接时报 undefined reference。镜像 CreatePthreadSelfCall 的写法。
    auto *externC = LinkageSpecDecl::Create(Ctx, tuDecl,
        SourceLocation(), SourceLocation(), LinkageSpecDecl::lang_c, false);
    tuDecl->addDecl(externC);
    FunctionDecl *funcDecl = FunctionDecl::Create(
        Ctx, externC, SourceLocation(), SourceLocation(),
        DeclarationName(&funcII), funcTSI->getType(), funcTSI, SC_Extern);

    // Create parameter: pthread_t tid
    IdentifierInfo &tidII = Idents.get("tid");
    auto *paramDecl = ParmVarDecl::Create(Ctx, funcDecl, SourceLocation(),
        SourceLocation(), &tidII, pthreadTy,
        Ctx.getTrivialTypeSourceInfo(pthreadTy), SC_None, nullptr);
    funcDecl->setParams({paramDecl});
    externC->addDecl(funcDecl);
    return funcDecl;
}

Expr* CXXAstTransform::CreatePthreadSelfCall() {
    auto &Idents = Ctx.Idents;
    IdentifierInfo &psII = Idents.get("pthread_self");
    FunctionDecl *psDecl = nullptr;
    // Search the translation unit for an existing pthread_self decl. pthread.h
    // declares it inside an `extern "C"` LinkageSpecDecl, so we must recurse
    // one level into LinkageSpecDecls to find it. We must pick a decl that
    // actually has C language linkage; otherwise the call site gets C++ name
    // mangling (e.g. `_Z12pthread_selfv`) and the link fails because libc only
    // exports the unmangled `pthread_self` symbol.
    auto matchesPthreadSelf = [](Decl *D) -> FunctionDecl * {
        auto *FD = dyn_cast<FunctionDecl>(D);
        if (!FD) return nullptr;
        return FD->getNameAsString() == "pthread_self" ? FD : nullptr;
    };
    for (auto *D : Ctx.getTranslationUnitDecl()->decls()) {
        if (auto *FD = matchesPthreadSelf(D)) { psDecl = FD; break; }
        if (auto *LSD = dyn_cast<LinkageSpecDecl>(D)) {
            for (auto *inner : LSD->decls()) {
                if (auto *FD = matchesPthreadSelf(inner)) { psDecl = FD; break; }
            }
            if (psDecl) break;
        }
    }
    if (!psDecl) {
        // Build a synthetic `extern "C"` decl so the call gets C linkage and
        // links against libc's `pthread_self` symbol. Wrapping in a
        // LinkageSpecDecl is the canonical way to express language linkage in
        // Clang's AST.
        QualType pthreadTy = Ctx.UnsignedLongTy;
        TypeSourceInfo *psTSI = Ctx.getTrivialTypeSourceInfo(
            Ctx.getFunctionType(pthreadTy, {}, FunctionProtoType::ExtProtoInfo()));
        auto *externC = LinkageSpecDecl::Create(Ctx, Ctx.getTranslationUnitDecl(),
            SourceLocation(), SourceLocation(), LinkageSpecDecl::lang_c, false);
        Ctx.getTranslationUnitDecl()->addDecl(externC);
        psDecl = FunctionDecl::Create(Ctx, externC,
            SourceLocation(), SourceLocation(), DeclarationName(&psII),
            psTSI->getType(), psTSI, SC_Extern);
        externC->addDecl(psDecl);
    }
    Expr *psRef = new(Ctx) DeclRefExpr(Ctx, psDecl, false,
        psDecl->getType().getNonReferenceType(), RVALUE, SourceLocation());
    auto *psFuncPtr = ImplicitCastExpr_Create(Ctx,
        Ctx.getPointerType(psDecl->getType()),
        CK_FunctionToPointerDecay, psRef, nullptr, RVALUE, *new FPOptionsOverride());
    llvm::ArrayRef<Expr*> psArgs;
    return CallExpr_Create(Ctx, psFuncPtr, psArgs, psDecl->getReturnType(),
        RVALUE, SourceLocation(), *new FPOptionsOverride());
}

FunctionDecl* CXXAstTransform::getOrCreateConcurrentFuncDecl(const string &funcName) {
    // Check if already created
    FunctionDecl *found = getImportFunction(funcName);
    if (found) return found;

    // Check main AST context
    for (auto *D : Ctx.getTranslationUnitDecl()->decls()) {
        if (auto *FD = dyn_cast<FunctionDecl>(D)) {
            if (FD->getNameAsString() == funcName) return FD;
        }
    }

    // Create function declaration: void funcName(pthread_t, void*, const char*)
    auto &Idents = Ctx.Idents;
    IdentifierInfo &funcII = Idents.get(funcName);
    IdentifierInfo &tidII = Idents.get("tid");
    IdentifierInfo &addrII = Idents.get("addr");
    IdentifierInfo &locII = Idents.get("loc");

    QualType voidTy = Ctx.VoidTy;
    QualType voidPtrTy = Ctx.getPointerType(Ctx.VoidTy);
    QualType charPtrTy = Ctx.getPointerType(Ctx.CharTy);

    // pthread_t is typically unsigned long
    QualType pthreadTy = Ctx.UnsignedLongTy;

    TypeSourceInfo *funcTSI = Ctx.getTrivialTypeSourceInfo(
        Ctx.getFunctionType(voidTy, {pthreadTy, voidPtrTy, charPtrTy}, FunctionProtoType::ExtProtoInfo()));

    FunctionDecl *funcDecl = FunctionDecl::Create(
        Ctx, Ctx.getTranslationUnitDecl(), SourceLocation(), SourceLocation(),
        DeclarationName(&funcII), funcTSI->getType(), funcTSI, SC_Extern);

    ParmVarDecl *param0 = ParmVarDecl::Create(Ctx, funcDecl, SourceLocation(), SourceLocation(),
        &tidII, pthreadTy, Ctx.getTrivialTypeSourceInfo(pthreadTy), SC_None, nullptr);
    ParmVarDecl *param1 = ParmVarDecl::Create(Ctx, funcDecl, SourceLocation(), SourceLocation(),
        &addrII, voidPtrTy, Ctx.getTrivialTypeSourceInfo(voidPtrTy), SC_None, nullptr);
    ParmVarDecl *param2 = ParmVarDecl::Create(Ctx, funcDecl, SourceLocation(), SourceLocation(),
        &locII, charPtrTy, Ctx.getTrivialTypeSourceInfo(charPtrTy), SC_None, nullptr);

    funcDecl->setParams({param0, param1, param2});
    Ctx.getTranslationUnitDecl()->addDecl(funcDecl);
    return funcDecl;
}

FunctionDecl* CXXAstTransform::getOrCreateConcurrentWaitFuncDecl(const string &funcName) {
    // Check if already created
    FunctionDecl *found = getImportFunction(funcName);
    if (found) return found;

    for (auto *D : Ctx.getTranslationUnitDecl()->decls()) {
        if (auto *FD = dyn_cast<FunctionDecl>(D)) {
            if (FD->getNameAsString() == funcName) return FD;
        }
    }

    // Create function declaration: void funcName(pthread_t, void* condvar, void* mutex, char*)
    auto &Idents = Ctx.Idents;
    IdentifierInfo &funcII = Idents.get(funcName);
    IdentifierInfo &tidII = Idents.get("tid");
    IdentifierInfo &addrII = Idents.get("addr");
    IdentifierInfo &mutexII = Idents.get("mutex_addr");
    IdentifierInfo &locII = Idents.get("loc");

    QualType voidTy = Ctx.VoidTy;
    QualType voidPtrTy = Ctx.getPointerType(Ctx.VoidTy);
    QualType charPtrTy = Ctx.getPointerType(Ctx.CharTy);
    QualType pthreadTy = Ctx.UnsignedLongTy;

    TypeSourceInfo *funcTSI = Ctx.getTrivialTypeSourceInfo(
        Ctx.getFunctionType(voidTy, {pthreadTy, voidPtrTy, voidPtrTy, charPtrTy}, FunctionProtoType::ExtProtoInfo()));

    FunctionDecl *funcDecl = FunctionDecl::Create(
        Ctx, Ctx.getTranslationUnitDecl(), SourceLocation(), SourceLocation(),
        DeclarationName(&funcII), funcTSI->getType(), funcTSI, SC_Extern);

    ParmVarDecl *param0 = ParmVarDecl::Create(Ctx, funcDecl, SourceLocation(), SourceLocation(),
        &tidII, pthreadTy, Ctx.getTrivialTypeSourceInfo(pthreadTy), SC_None, nullptr);
    ParmVarDecl *param1 = ParmVarDecl::Create(Ctx, funcDecl, SourceLocation(), SourceLocation(),
        &addrII, voidPtrTy, Ctx.getTrivialTypeSourceInfo(voidPtrTy), SC_None, nullptr);
    ParmVarDecl *param2 = ParmVarDecl::Create(Ctx, funcDecl, SourceLocation(), SourceLocation(),
        &mutexII, voidPtrTy, Ctx.getTrivialTypeSourceInfo(voidPtrTy), SC_None, nullptr);
    ParmVarDecl *param3 = ParmVarDecl::Create(Ctx, funcDecl, SourceLocation(), SourceLocation(),
        &locII, charPtrTy, Ctx.getTrivialTypeSourceInfo(charPtrTy), SC_None, nullptr);

    funcDecl->setParams({param0, param1, param2, param3});
    Ctx.getTranslationUnitDecl()->addDecl(funcDecl);
    return funcDecl;
}

CallExpr* CXXAstTransform::CreateConcurrentWaitCallExpr(const string &funcName,
                                                         Expr *condvarExpr,
                                                         Expr *mutexExpr,
                                                         Stmt *locStmt) {
    FunctionDecl *funcDecl = getOrCreateConcurrentWaitFuncDecl(funcName);
    if (!funcDecl) return nullptr;

    Expr *psCall = CreatePthreadSelfCall();

    // Cast condvar to void*
    auto *voidCastCond = ImplicitCastExpr_Create(Ctx, Ctx.getPointerType(Ctx.VoidTy),
        CK_BitCast, condvarExpr, nullptr, RVALUE, *new FPOptionsOverride());

    // Cast mutex to void*
    auto *voidCastMutex = ImplicitCastExpr_Create(Ctx, Ctx.getPointerType(Ctx.VoidTy),
        CK_BitCast, mutexExpr, nullptr, RVALUE, *new FPOptionsOverride());

    vector<Expr*> allArgs = {psCall, voidCastCond, voidCastMutex};

    if (locStmt) {
        std::string locStr = locStmt->getBeginLoc().printToString(Ctx.getSourceManager());
        QualType strType = Ctx.getConstantArrayType(Ctx.CharTy, llvm::APInt(32, locStr.size() + 1), nullptr,
                                                     clang::ArrayType::ArraySizeModifier::Normal, 0);
        auto *pathExpr = clang::StringLiteral::Create(Ctx, locStr, clang::StringLiteral::StringKind::Ordinary, false, strType,
                                                       SourceLocation());
        auto *constPtr = ImplicitCastExpr_Create(
                Ctx, Ctx.getPointerType(Ctx.getConstType(Ctx.CharTy)),
                clang::CastKind::CK_ArrayToPointerDecay,
                pathExpr, nullptr, RVALUE, *new FPOptionsOverride());
        auto *charPtr = ImplicitCastExpr_Create(
                Ctx, Ctx.getPointerType(Ctx.CharTy),
                clang::CastKind::CK_BitCast,
                constPtr, nullptr, RVALUE, *new FPOptionsOverride());
        allArgs.push_back(charPtr);
    }

    Expr *funcRef = new(Ctx) DeclRefExpr(Ctx, funcDecl, false,
        funcDecl->getType().getNonReferenceType(), RVALUE, SourceLocation());
    auto *funcCast = ImplicitCastExpr_Create(Ctx,
        Ctx.getPointerType(funcDecl->getType()),
        CK_FunctionToPointerDecay, funcRef, nullptr, RVALUE, *new FPOptionsOverride());

    llvm::ArrayRef<Expr*> argArr(allArgs);
    return CallExpr_Create(Ctx, funcCast, argArr, Ctx.VoidTy, RVALUE,
                           SourceLocation(), *new FPOptionsOverride());
}

CallExpr* CXXAstTransform::CreateConcurrentCallExpr(const string &funcName,
                                                      const vector<Expr*> &args,
                                                      Stmt *locStmt) {
    FunctionDecl *funcDecl = getOrCreateConcurrentFuncDecl(funcName);
    if (!funcDecl) return nullptr;

    // Build pthread_self() call as the first argument (thread ID)
    Expr *psCall = CreatePthreadSelfCall();

    vector<Expr*> allArgs = {psCall};
    allArgs.insert(allArgs.end(), args.begin(), args.end());

    // Add source location string
    if (locStmt) {
        std::string locStr = locStmt->getBeginLoc().printToString(Ctx.getSourceManager());
        QualType strType = Ctx.getConstantArrayType(Ctx.CharTy, llvm::APInt(32, locStr.size() + 1), nullptr,
                                                     clang::ArrayType::ArraySizeModifier::Normal, 0);
        auto *pathExpr = clang::StringLiteral::Create(Ctx, locStr, clang::StringLiteral::StringKind::Ordinary, false, strType,
                                                       SourceLocation());
        // Decay array to const char*, then cast to char* to match generated header signature
        auto *constPtr = ImplicitCastExpr_Create(
                Ctx, Ctx.getPointerType(Ctx.getConstType(Ctx.CharTy)),
                clang::CastKind::CK_ArrayToPointerDecay,
                pathExpr, nullptr, RVALUE, *new FPOptionsOverride());
        auto *charPtr = ImplicitCastExpr_Create(
                Ctx, Ctx.getPointerType(Ctx.CharTy),
                clang::CastKind::CK_BitCast,
                constPtr, nullptr, RVALUE, *new FPOptionsOverride());
        allArgs.push_back(charPtr);
    }

    // Create function reference
    Expr *funcRef = new(Ctx) DeclRefExpr(Ctx, funcDecl, false,
        funcDecl->getType().getNonReferenceType(), RVALUE, SourceLocation());
    auto *funcCast = ImplicitCastExpr_Create(Ctx,
        Ctx.getPointerType(funcDecl->getType()),
        CK_FunctionToPointerDecay, funcRef, nullptr, RVALUE, *new FPOptionsOverride());

    llvm::ArrayRef<Expr*> argArr(allArgs);
    return CallExpr_Create(Ctx, funcCast, argArr, Ctx.VoidTy, RVALUE,
                           SourceLocation(), *new FPOptionsOverride());
}

ExprResult CXXAstTransform::TransformConcurrentSync(CallExpr *E, const string &opType) {
    // NOTE (latent, not handled): a side-effecting lock argument (e.g.
    // pthread_mutex_lock(pool->mutexes[i++])) is re-evaluated by the
    // pre/post callbacks. Hoisting it would require rebuilding the original
    // call's argument; left as-is to preserve event coverage.
    auto callExprParent = this->getCompoundParent(E);
    if (callExprParent == nullptr)
        return E;
    Stmt *parentStmt = this->getParentStmt(E);
    if (parentStmt == nullptr)
        return E;

    // Determine the runtime function name based on opType
    string funcName;
    AdviceType adviceType = AdviceType::BEFORE;
    if (opType == "lock") {
        funcName = monitorPrefix.empty() ? "__concurrent_lock" : monitorPrefix + "lock";
        adviceType = AdviceType::BEFORE;
    } else if (opType == "unlock") {
        funcName = monitorPrefix.empty() ? "__concurrent_unlock" : monitorPrefix + "unlock";
        adviceType = AdviceType::BEFORE;
    } else if (opType == "signal") {
        funcName = monitorPrefix.empty() ? "__concurrent_signal" : monitorPrefix + "signal";
        adviceType = AdviceType::BEFORE;
    } else if (opType == "wait") {
        funcName = monitorPrefix.empty() ? "__concurrent_wait" : monitorPrefix + "wait";
        adviceType = AdviceType::BEFORE;
    } else {
        return E;
    }

    // Get the lock/cond object address
    Expr *objExpr = nullptr;
    if (isa<CXXMemberCallExpr>(E)) {
        objExpr = getTargetExpr(E);
        if (!objExpr) return E;
        // Take address: &obj
        objExpr = CreateUnaryOperatorExpr(objExpr, clang::UO_AddrOf).getAs<Expr>();
    } else {
        // pthread function: first arg is already a pointer
        objExpr = E->getArg(0)->IgnoreCasts();
        // If it's &mutex, strip the & and re-add to normalize
        if (auto *UO = dyn_cast<UnaryOperator>(objExpr)) {
            if (UO->getOpcode() == UO_AddrOf) {
                objExpr = UO->getSubExpr();
                objExpr = CreateUnaryOperatorExpr(objExpr, clang::UO_AddrOf).getAs<Expr>();
            }
        }
    }
    if (!objExpr) return E;

    CallExpr *concCall = nullptr;

    if (opType == "wait") {
        // For wait: also capture the second argument (mutex pointer)
        Expr *mutexExpr = nullptr;
        if (!isa<CXXMemberCallExpr>(E) && E->getNumArgs() >= 2) {
            mutexExpr = E->getArg(1)->IgnoreCasts();
            if (auto *UO = dyn_cast<UnaryOperator>(mutexExpr)) {
                if (UO->getOpcode() == UO_AddrOf) {
                    mutexExpr = UO->getSubExpr();
                    mutexExpr = CreateUnaryOperatorExpr(mutexExpr, clang::UO_AddrOf).getAs<Expr>();
                }
            }
        }
        if (!mutexExpr) return E;
        concCall = CreateConcurrentWaitCallExpr(funcName, objExpr, mutexExpr, E);
    } else {
        // Cast to void*
        auto *voidCast = ImplicitCastExpr_Create(Ctx, Ctx.getPointerType(Ctx.VoidTy),
            CK_BitCast, objExpr, nullptr, RVALUE, *new FPOptionsOverride());
        vector<Expr*> args = {voidCast};
        concCall = CreateConcurrentCallExpr(funcName, args, E);
    }

    if (!concCall) return E;

    /* [FIX return-form] `return (pthread_mutex_lock(&m) == 0);` — getCompoundParent
     * treats a ReturnStmt as a container-like parent and hands it back as the
     * "compound", which sends the insertion below into its non-Compound branch
     * and the whole instrumentation silently fails (zero lock events; seen on
     * pthreads' monitor_lock wrappers). Normalize: the real target compound is
     * the one CONTAINING the ReturnStmt; the anchor statement is the ReturnStmt. */
    if (auto *RS = dyn_cast_or_null<clang::ReturnStmt>(callExprParent)) {
        auto rsParents = asContext.getParents(*RS);
        if (!rsParents.empty()) {
            if (auto *CS = const_cast<clang::CompoundStmt*>(
                    rsParents[0].get<clang::CompoundStmt>())) {
                callExprParent = CS;
                parentStmt = RS;
            }
        }
    }

    // Insert into the compound stmt
    vector<DeclStmt*> emptyDeclStmts;
    vector<BinaryOperator*> emptyBinOps;
    clang::CompoundStmt *newCompound = nullptr;
    if (opType == "lock") {
        // After the lock is acquired, also emit an `acquire` callback carrying the
        // same (tid, lock_id, loc) arguments as __concurrent_lock.
        string acquireName = monitorPrefix.empty() ? "acquire" : monitorPrefix + "acquire";
        auto *acqVoidCast = ImplicitCastExpr_Create(Ctx, Ctx.getPointerType(Ctx.VoidTy),
            CK_BitCast, objExpr, nullptr, RVALUE, *new FPOptionsOverride());
        vector<Expr*> acqArgs = {acqVoidCast};
        CallExpr *acquireCall = CreateConcurrentCallExpr(acquireName, acqArgs, E);
        if (acquireCall) {
            if (isa<clang::ReturnStmt>(parentStmt)) {
                /* Return-form: there is no reachable position AFTER a ReturnStmt,
                 * so emit both callbacks BEFORE it (lock first, then acquire).
                 * The acquire fires marginally before the real lock instruction;
                 * callers enter their critical section only after this wrapper
                 * returns, so their accesses still observe it. */
                clang::CompoundStmt *nc1 = InsertMutexCallToBody(
                    callExprParent, concCall, nullptr, nullptr, parentStmt, nullptr);
                if (nc1 && this->setCompoundStmt(parentStmt, callExprParent, nc1)) {
                    /* Re-locate after the AST mutation, re-applying the same
                     * ReturnStmt->parent-compound normalization: the raw helper
                     * hands back the ReturnStmt again, not its compound. */
                    Stmt *raw2 = this->getCompoundParent(E);
                    clang::CompoundStmt *cp2 = nullptr;
                    Stmt *ps2 = nullptr;
                    if (auto *RS2 = dyn_cast_or_null<clang::ReturnStmt>(raw2)) {
                        auto p2 = asContext.getParents(*RS2);
                        if (!p2.empty()) {
                            cp2 = const_cast<clang::CompoundStmt*>(
                                p2[0].get<clang::CompoundStmt>());
                            ps2 = RS2;
                        }
                    }
                    if (cp2 && ps2) {
                        clang::CompoundStmt *nc2 = InsertMutexCallToBody(
                            cp2, acquireCall, nullptr, nullptr, ps2, nullptr);
                        if (nc2 && !this->setCompoundStmt(ps2, cp2, nc2))
                            llvm::errs() << "return-form acquire splice failed\n";
                    }
                }
                return E;
            }
            // concCall (__concurrent_lock) goes BEFORE, acquireCall goes AFTER the lock.
            newCompound = InsertMutexCallToBody(callExprParent, concCall, acquireCall,
                                                nullptr, parentStmt, nullptr);
        }
    }
    if (!newCompound) {
        newCompound = InsertToBody(callExprParent, emptyDeclStmts, emptyBinOps,
                                   concCall, parentStmt,
                                   adviceType, true, false, false);
    }
    if (!this->setCompoundStmt(parentStmt, callExprParent, newCompound))
        llvm::errs() << "modify Compound failed!" << "\n";
    return E;
}

//-----------------------------------------------------------------------------
// Concurrent thread create/join instrumentation
//-----------------------------------------------------------------------------

FunctionDecl* CXXAstTransform::getOrCreateConcurrentThreadFuncDecl(const string &funcName) {
    FunctionDecl *found = getImportFunction(funcName);
    if (found) return found;

    for (auto *D : Ctx.getTranslationUnitDecl()->decls()) {
        if (auto *FD = dyn_cast<FunctionDecl>(D)) {
            if (FD->getNameAsString() == funcName) return FD;
        }
    }

    // Signature: void funcName(pthread_t parent_tid, pthread_t child_tid, char* loc)
    auto &Idents = Ctx.Idents;
    IdentifierInfo &funcII = Idents.get(funcName);
    IdentifierInfo &parentTidII = Idents.get("parent_tid");
    IdentifierInfo &childTidII = Idents.get("child_tid");
    IdentifierInfo &locII = Idents.get("loc");

    QualType voidTy = Ctx.VoidTy;
    QualType pthreadTy = Ctx.UnsignedLongTy;
    QualType charPtrTy = Ctx.getPointerType(Ctx.CharTy);

    TypeSourceInfo *funcTSI = Ctx.getTrivialTypeSourceInfo(
        Ctx.getFunctionType(voidTy, {pthreadTy, pthreadTy, charPtrTy}, FunctionProtoType::ExtProtoInfo()));

    FunctionDecl *funcDecl = FunctionDecl::Create(
        Ctx, Ctx.getTranslationUnitDecl(), SourceLocation(), SourceLocation(),
        DeclarationName(&funcII), funcTSI->getType(), funcTSI, SC_Extern);

    ParmVarDecl *param0 = ParmVarDecl::Create(Ctx, funcDecl, SourceLocation(), SourceLocation(),
        &parentTidII, pthreadTy, Ctx.getTrivialTypeSourceInfo(pthreadTy), SC_None, nullptr);
    ParmVarDecl *param1 = ParmVarDecl::Create(Ctx, funcDecl, SourceLocation(), SourceLocation(),
        &childTidII, pthreadTy, Ctx.getTrivialTypeSourceInfo(pthreadTy), SC_None, nullptr);
    ParmVarDecl *param2 = ParmVarDecl::Create(Ctx, funcDecl, SourceLocation(), SourceLocation(),
        &locII, charPtrTy, Ctx.getTrivialTypeSourceInfo(charPtrTy), SC_None, nullptr);

    funcDecl->setParams({param0, param1, param2});
    Ctx.getTranslationUnitDecl()->addDecl(funcDecl);
    return funcDecl;
}

CallExpr* CXXAstTransform::CreateConcurrentThreadCallExpr(const string &funcName,
                                                           Expr *childTidExpr,
                                                           Stmt *locStmt) {
    FunctionDecl *funcDecl = getOrCreateConcurrentThreadFuncDecl(funcName);
    if (!funcDecl) return nullptr;

    Expr *psCall = CreatePthreadSelfCall();

    // Cast child tid to void* to match the function signature (pthread_t tid, void* addr, char* loc)
    auto *childIntCast = ImplicitCastExpr_Create(Ctx, Ctx.UnsignedLongTy,
        CK_IntegralCast, childTidExpr, nullptr, RVALUE, *new FPOptionsOverride());
    auto *childPtrCast = ImplicitCastExpr_Create(Ctx, Ctx.getPointerType(Ctx.VoidTy),
        CK_IntegralToPointer, childIntCast, nullptr, RVALUE, *new FPOptionsOverride());

    vector<Expr*> allArgs = {psCall, childPtrCast};

    // Source location
    if (locStmt) {
        std::string locStr = locStmt->getBeginLoc().printToString(Ctx.getSourceManager());
        QualType strType = Ctx.getConstantArrayType(Ctx.CharTy, llvm::APInt(32, locStr.size() + 1), nullptr,
                                                     clang::ArrayType::ArraySizeModifier::Normal, 0);
        auto *pathExpr = clang::StringLiteral::Create(Ctx, locStr, clang::StringLiteral::StringKind::Ordinary, false, strType,
                                                       SourceLocation());
        auto *constPtr = ImplicitCastExpr_Create(
                Ctx, Ctx.getPointerType(Ctx.getConstType(Ctx.CharTy)),
                clang::CastKind::CK_ArrayToPointerDecay,
                pathExpr, nullptr, RVALUE, *new FPOptionsOverride());
        auto *charPtr = ImplicitCastExpr_Create(
                Ctx, Ctx.getPointerType(Ctx.CharTy),
                clang::CastKind::CK_BitCast,
                constPtr, nullptr, RVALUE, *new FPOptionsOverride());
        allArgs.push_back(charPtr);
    }

    Expr *funcRef = new(Ctx) DeclRefExpr(Ctx, funcDecl, false,
        funcDecl->getType().getNonReferenceType(), RVALUE, SourceLocation());
    auto *funcCast = ImplicitCastExpr_Create(Ctx,
        Ctx.getPointerType(funcDecl->getType()),
        CK_FunctionToPointerDecay, funcRef, nullptr, RVALUE, *new FPOptionsOverride());

    llvm::ArrayRef<Expr*> argArr(allArgs);
    return CallExpr_Create(Ctx, funcCast, argArr, Ctx.VoidTy, RVALUE,
                           SourceLocation(), *new FPOptionsOverride());
}

ExprResult CXXAstTransform::TransformConcurrentThread(CallExpr *E, const string &opType) {
    auto *callExprParent = this->getCompoundParent(E);
    if (callExprParent == nullptr)
        return E;
    Stmt *parentStmt = this->getParentStmt(E);
    if (parentStmt == nullptr)
        return E;

    string funcName;
    AdviceType adviceType;

    /* [FIX double-eval] The AFTER-positioned callback re-evaluates Arg0
     * (create: *arg0, join: arg0). A side-effecting Arg0 (&w[n++] /
     * tids[idx++]) would run TWICE and corrupt the program (probe:
     * `while (n < 2) pthread_create(&w[n++], ...)` ended up creating one
     * thread instead of two). Same hoist as TransformConcurrentMemAccess:
     * evaluate Arg0 once into a temp, splice the call's Arg0 to the temp,
     * and let the callback read the temp:
     *     pthread_t *__crv_tid_N = &w[n++];    // side effect runs ONCE
     *     pthread_create(__crv_tid_N, ...);
     *     __RVC_thread_create(self, *__crv_tid_N, loc);
     * The hoist decl must go BEFORE the call — the AFTER branch of
     * InsertToBody places declStmts after the anchor stmt (use-before-decl),
     * so the insertion is two-step, like the drefCall handling. */
    DeclStmt *hoistDecl = nullptr;
    Expr *childTidExpr = nullptr;
    Expr *tidArg = E->getArg(0)->IgnoreCasts();
    bool hoist = exprHasSideEffects(tidArg);

    if (opType == "create") {
        funcName = monitorPrefix.empty() ? "__concurrent_thread_create" : monitorPrefix + "thread_create";
        adviceType = AdviceType::AFTER;
        // pthread_create(&tid, attr, func, arg) — first arg is pthread_t*
        // AFTER the call, dereference to get the actual child tid
        if (!hoist)
            childTidExpr = CreateUnaryOperatorExpr(tidArg, clang::UO_Deref).getAs<Expr>();
    } else if (opType == "join") {
        funcName = monitorPrefix.empty() ? "__concurrent_thread_join" : monitorPrefix + "thread_join";
        adviceType = AdviceType::AFTER;
        // pthread_join(tid, retval) — first arg is pthread_t (value)
        if (!hoist)
            childTidExpr = E->getArg(0)->IgnoreCasts();
    } else {
        return E;
    }

    if (hoist) {
        static unsigned hoistCounter = 0;
        string keyName = "__crv_tid_" + std::to_string(++hoistCounter);
        QualType argTy = E->getArg(0)->getType();
        DeclContext *hoistDC = getDeclContext(E);
        if (!hoistDC) {
            llvm::errs() << "TransformConcurrentThread: no decl context for hoist; "
                            "event left uninstrumented.\n";
            return E;
        }
        hoistDecl = CreateDeclStmt(keyName, tidArg, argTy,
                                   hoistDC, /*isInit=*/true).getAs<DeclStmt>();
        if (!hoistDecl || !isa<VarDecl>(hoistDecl->getSingleDecl())) {
            llvm::errs() << "TransformConcurrentThread: hoist decl failed; "
                            "event left uninstrumented.\n";
            return E;
        }
        auto *keyDecl = cast<VarDecl>(hoistDecl->getSingleDecl());
        auto *keyArg = clang::DeclRefExpr::Create(Ctx, NestedNameSpecifierLoc(),
            SourceLocation(), keyDecl, false, SourceLocation(), argTy, RVALUE);
        E->setArg(0, keyArg);   // splice: the original call now uses the temp
        if (opType == "create")
            childTidExpr = CreateUnaryOperatorExpr(keyArg, clang::UO_Deref).getAs<Expr>();
        else
            childTidExpr = keyArg;
    }
    if (!childTidExpr) return E;

    CallExpr *concCall = CreateConcurrentThreadCallExpr(funcName, childTidExpr, E);
    if (!concCall) return E;

    vector<DeclStmt*> emptyDeclStmts;
    vector<BinaryOperator*> emptyBinOps;
    clang::CompoundStmt *newCompound = nullptr;
    if (hoistDecl) {
        /* Step 1: hoist decl BEFORE the call statement. */
        vector<DeclStmt*> decls = {hoistDecl};
        newCompound = InsertToBody(callExprParent, decls, emptyBinOps,
                                   nullptr, parentStmt,
                                   AdviceType::BEFORE, true, false, false);
        if (newCompound)
            this->setCompoundStmt(parentStmt, callExprParent, newCompound);
        /* Refresh pointers after the AST mutation (two-step, like drefCall). */
        callExprParent = this->getCompoundParent(E);
        parentStmt = this->getParentStmt(E);
        if (!callExprParent || !parentStmt) return E;
    }
    newCompound = InsertToBody(callExprParent, emptyDeclStmts, emptyBinOps,
                               concCall, parentStmt,
                               adviceType, true, false, false);
    if (!this->setCompoundStmt(parentStmt, callExprParent, newCompound))
        llvm::errs() << "modify Compound failed!" << "\n";
    return E;
}

DeclResult CXXAstTransform::TransformConcurrentGuardDecl(VarDecl *varDecl) {
    if (!varDecl->hasInit())
        return varDecl;

    auto parents = asContext.getParents(*varDecl);
    if (parents.empty()) return varDecl;
    auto parentStmt = const_cast<Stmt*>(parents[0].get<Stmt>());
    if (!parentStmt || !isa<DeclStmt>(parentStmt)) return varDecl;

    auto varDeclParent = this->getCompoundParent(parentStmt);
    if (varDeclParent == nullptr) return varDecl;

    CXXConstructExpr *initExpr = dyn_cast<CXXConstructExpr>(varDecl->getInit());
    if (!initExpr || initExpr->getNumArgs() < 1) return varDecl;

    // Get the mutex object from the constructor arg
    Expr *mutexArg = initExpr->getArg(0)->IgnoreCasts();
    DeclRefExpr *declRef = dyn_cast<DeclRefExpr>(mutexArg);
    if (!declRef) return varDecl;

    Expr *objExpr = CreateDeclRefExprForVar(dyn_cast<VarDecl>(declRef->getDecl())).getAs<Expr>();
    objExpr = CreateUnaryOperatorExpr(objExpr, clang::UO_AddrOf).getAs<Expr>();
    auto *voidCast = ImplicitCastExpr_Create(Ctx, Ctx.getPointerType(Ctx.VoidTy),
        CK_BitCast, objExpr, nullptr, RVALUE, *new FPOptionsOverride());

    vector<Expr*> args = {voidCast};
    CallExpr *concCall = CreateConcurrentCallExpr(monitorPrefix.empty() ? "__concurrent_lock" : monitorPrefix + "lock", args, parentStmt);
    if (!concCall) return varDecl;

    // After the guard acquires the lock, also emit an `acquire` callback with the
    // same (tid, lock_id, loc) arguments as __concurrent_lock.
    string acquireName = monitorPrefix.empty() ? "acquire" : monitorPrefix + "acquire";
    auto *acqVoidCast = ImplicitCastExpr_Create(Ctx, Ctx.getPointerType(Ctx.VoidTy),
        CK_BitCast, objExpr, nullptr, RVALUE, *new FPOptionsOverride());
    vector<Expr*> acqArgs = {acqVoidCast};
    CallExpr *acquireCall = CreateConcurrentCallExpr(acquireName, acqArgs, parentStmt);

    vector<DeclStmt*> emptyDeclStmts;
    vector<BinaryOperator*> emptyBinOps;
    clang::CompoundStmt *newCompound = nullptr;
    if (acquireCall) {
        // concCall (__concurrent_lock) goes BEFORE, acquireCall goes AFTER the guard decl.
        newCompound = InsertMutexCallToBody(varDeclParent, concCall, acquireCall,
                                            nullptr, parentStmt, nullptr);
    }
    if (!newCompound) {
        newCompound = InsertToBody(varDeclParent, emptyDeclStmts, emptyBinOps,
                                   concCall, parentStmt,
                                   AdviceType::BEFORE, true, false, false);
    }
    if (!this->setCompoundStmt(parentStmt, varDeclParent, newCompound))
        llvm::errs() << "modify Compound failed!" << "\n";
    return varDecl;
}

ExprResult CXXAstTransform::TransformConcurrentMemAccess(Expr *E, bool generateDref) {
    // Reset traversal flags that getCompoundParent/getParentStmt read as side-effects.
    // Without this, a previous call that walked through a cond/init/inc branch leaves
    // isInCond=true, which makes getParentStmt return the wrong node (e.g. the ForStmt
    // itself instead of its body) - causing self-referencing CompoundStmt cycles.
    this->isInCond = false;
    this->isInsertToLoop = false;
    this->isInsertLoopOnly = false;
    this->isIninit = false;

    /* [FIX stale parent-map] Earlier handlers mutated the AST (atomic splice,
     * compound rebuilds); the cached parent map can be stale, making
     * getCompoundParent / replaceCompoundStmt resolve against orphaned nodes
     * — events silently vanish from the final AST (nondeterministically:
     * DenseMap iteration order is ASLR-sensitive). clear() here forces every
     * getParents() below to recompute from the current, fully-mutated AST. */
    Ctx.getParentMapContext().clear();

    // The callback's address argument re-evaluates the matched expression in
    // a separate statement; a side-effecting expression (++/--, assignment,
    // call — e.g. pool->ptr[--pool->curr]) would run twice and corrupt the
    // program. Instead of skipping (these accesses are exactly what race
    // detection must see), hoist the address into a local:
    //     void* key_N = (void*)&E;   // evaluated ONCE
    //     __RVC_read/write(tid, key_N, loc);
    //     ...original statement with E replaced by *(T*)key_N;
    bool hoist = exprHasSideEffects(E);

    // Check if this is a write to the accessed memory.
    //   - LHS of a (compound) assignment: x = ..., x += ..., arr[i] = ... etc.
    //     CompoundAssignOperator (+,-,*,/,%,...) derives from BinaryOperator, so
    //     isAssignmentOp() covers BO_Assign as well as every compound-assign opcode
    //     (+=, -=, *=, /=, %=, <<=, >>=, &=, |=, ^=). Previously only BO_Assign was
    //     recognised, which made `x += 1` look like a pure read and hid the write.
    //   - Pre/post increment & decrement: ++x, x++, --x, x--. The operand is a
    //     read-modify-write; we record it as a write so the modification is visible
    //     to race detection (a write conflicts with both reads and writes, so a
    //     single write event is sufficient — mirrors how `x = ...` is handled).
    //   Otherwise the access is a read.
    bool isWrite = false;
    auto parents = asContext.getParents(*E);
    if (!parents.empty()) {
        if (auto *binOp = parents[0].get<BinaryOperator>()) {
            if (binOp->isAssignmentOp() && binOp->getLHS() == E)
                isWrite = true;
        } else if (auto *unOp = parents[0].get<UnaryOperator>()) {
            if (unOp->isIncrementDecrementOp())
                isWrite = true;
        }
    }

    // Avoid instrumenting our own generated code (heuristic: skip if in compound insert)
    auto *compoundParent = this->getCompoundParent(E);
    if (compoundParent == nullptr)
        return E;
    Stmt *parentStmt = this->getParentStmt(E);
    if (parentStmt == nullptr)
        return E;

    /* [FIX stale-anchor overwrite] When the anchor statement (parentStmt) is
     * NOT a member of the resolved insertion target (compoundParent), the
     * rebuild below would copy that stale compound — silently discarding
     * every callback inserted into the live body earlier in this traversal
     * (seen: a memory access on an atomic-spliced expression resolves
     * through a pre-splice parent chain and replaces the whole while-body
     * with an 11-stmt snapshot, losing 6 events; nondeterministic through
     * DenseMap/ASLR iteration order). Bail out instead: losing THIS event
     * beats destroying the accumulated ones. */
    if (auto *CP = dyn_cast<clang::CompoundStmt>(compoundParent)) {
        bool anchorInside = false;
        for (auto it = CP->body_begin(); it != CP->body_end(); ++it)
            if (*it == parentStmt) { anchorInside = true; break; }
        if (!anchorInside) {
            llvm::errs() << "TransformConcurrentMemAccess: anchor not in target "
                            "compound (stale parent chain); access left uninstrumented @ "
                         << E->getBeginLoc().printToString(Ctx.getSourceManager()) << "\n";
            return E;
        }
    }

    /* [FIX cond-position cycle] For a memory access inside an if/while/for/do
     * CONDITION, the isInCond walk can hand back the CONTROL STATEMENT itself
     * as the "compound parent". The insertion below would then embed that
     * control statement into a new compound and re-attach the compound to the
     * statement (setThen/setBody/...) — the statement becomes its OWN
     * ancestor. The AST cycle is harmless until a parent-map rebuild walks it
     * (which our clear()-after-mutation triggers), and the rebuild then loops
     * forever allocating (else-if chains: 4.5GB OOM). Normalize instead: the
     * insertion target is the compound CONTAINING the control statement, with
     * the control statement as the anchor — the callback is emitted right
     * before the whole if/while, which is also the semantically right spot. */
    /* [FIX for-cond loop-var scope] When the memory access sits in a for's
     * CONDITION and parentStmt resolves to the ForStmt itself (via the
     * isInCond walk), inserting the callback before the for puts the loop
     * variable `i` (declared in for's init) out of scope → CodeGen
     * "DeclRefExpr for Decl not entered in LocalDeclMap" (CGExpr:2894, seen:
     * wrk units.c/http_parser.c, iperf3 cjson.c/units.c).
     *
     * Solution: if parentStmt is a ForStmt, redirect the insertion INTO the
     * for's BODY (start of body compound) — the loop variable is in scope
     * there, and the AST-cycle fix (else-if OOM) is preserved because we
     * build a new body compound rather than embedding the for in itself. */
    if (auto *FS = dyn_cast_or_null<clang::ForStmt>(parentStmt)) {
        if (auto *body = FS->getBody()) {
            if (auto *BC = dyn_cast<clang::CompoundStmt>(body)) {
                /* Callback goes at the START of the for body: anchor = the
                 * first statement in the body, compoundParent = the body
                 * compound itself (InsertToBody inserts BEFORE parentStmt). */
                if (BC->size() == 0) return E;   // empty body: skip
                parentStmt = BC->body_begin()[0];
                compoundParent = BC;
            } else {
                /* Body is a single non-compound stmt: wrap it */
                return E;   // too complex to handle safely — skip
            }
        }
    }

    /* [FIX cond-position cycle] For a memory access inside an if/while/for/do
     * CONDITION, the isInCond walk can hand back the CONTROL STATEMENT itself
     * as the "compound parent". The insertion below would then embed that
     * control statement into a new compound and re-attach the compound to the
     * statement (setThen/setBody/...) — the statement becomes its OWN
     * ancestor. The AST cycle is harmless until a parent-map rebuild walks it
     * (which our clear()-after-mutation triggers), and the rebuild then loops
     * forever allocating (else-if chains: 4.5GB OOM). Normalize instead: the
     * insertion target is the compound CONTAINING the control statement, with
     * the control statement as the anchor — the callback is emitted right
     * before the whole if/while, which is also the semantically right spot. */
    /* [FIX for-body loop-var scope] When the memory access sits in the BODY of a
     * for / range-for whose body is a single (non-compound) statement,
     * getCompoundParent walks up and returns the loop statement ITSELF (the body
     * is not a CompoundStmt, so the walk hits the ForStmt's else-break). The
     * generic "lift the callback before the control statement" below would then
     * place the callback BEFORE the loop, where the loop variable `i` (declared
     * in the for's init / range) is out of scope → CodeGen
     * "DeclRefExpr for Decl not entered in LocalDeclMap" (CGExpr:2894, seen:
     * iperf3 repro.c:22 `for (...) test.streams[i].result = calloc(...)`).
     * For ForStmt/CXXForRangeStmt we therefore do NOT lift: keep the loop
     * statement as the insertion target, so InsertToBody's non-compound branch
     * builds {callback; original body stmt;} and setCompoundStmt re-attaches it
     * via ForStmt::setBody — the callback is wrapped INTO the loop body (loop
     * variable in scope, fires once per iteration). Same mechanism the
     * lock/unlock path (TransformConcurrentSync) already uses. */
    if (isa<clang::IfStmt>(compoundParent) || isa<clang::WhileStmt>(compoundParent) ||
        isa<clang::DoStmt>(compoundParent) ||
        isa<clang::SwitchStmt>(compoundParent)) {
        auto cps = asContext.getParents(*compoundParent);
        if (!cps.empty()) {
            if (auto *CS = const_cast<clang::CompoundStmt*>(
                    cps[0].get<clang::CompoundStmt>())) {
                parentStmt = compoundParent;   // anchor = the control statement
                compoundParent = CS;           // target = its enclosing compound
            } else {
                return E;
            }
        } else {
            return E;
        }
    }

    // Get the address of the accessed memory
    // For *p: addr = (void*)p  (the pointer itself)
    // For a[i]: addr = (void*)(&a[i])
    // For p->field: addr = (void*)(&(p->field))
    Expr *addrExpr = nullptr;
    if (auto *UO = dyn_cast<UnaryOperator>(E)) {
        // *p → use p as the address
        addrExpr = UO->getSubExpr();
    } else {
        // For array subscript and arrow: take address of the whole expression
        addrExpr = CreateUnaryOperatorExpr(E, clang::UO_AddrOf).getAs<Expr>();
    }
    if (!addrExpr) return E;

    // Cast to void*
    auto *voidCast = ImplicitCastExpr_Create(Ctx, Ctx.getPointerType(Ctx.VoidTy),
        CK_BitCast, addrExpr, nullptr, RVALUE, *new FPOptionsOverride());

    // ---- Side-effect hoisting (see `hoist` above) ----
    DeclStmt *hoistDecl = nullptr;
    Expr *hoistArg = nullptr;
    if (hoist) {
        static unsigned hoistCounter = 0;
        string keyName = "__crv_addr_" + std::to_string(++hoistCounter);
        // Derive the DeclContext from E (an original, in-map node). CreateDeclStmt
        // would otherwise call getDeclContext(voidCast), and voidCast is a freshly
        // created node that is NOT in the parent map → empty parents → OOB assert.
        DeclContext *hoistDC = getDeclContext(E);
        if (!hoistDC) {
            llvm::errs() << "TransformConcurrentMemAccess: no decl context for hoist; "
                            "access left uninstrumented.\n";
            return E;
        }
        hoistDecl = CreateDeclStmt(keyName, voidCast, Ctx.getPointerType(Ctx.VoidTy),
                                   hoistDC, /*isInit=*/true).getAs<DeclStmt>();
        if (!hoistDecl || !isa<VarDecl>(hoistDecl->getSingleDecl())) {
            llvm::errs() << "TransformConcurrentMemAccess: hoist decl failed; "
                            "access left uninstrumented.\n";
            return E;
        }
        auto *keyDecl = cast<VarDecl>(hoistDecl->getSingleDecl());
        // key_N as an rvalue function argument and as an lvalue for the cast back
        auto *keyArg = clang::DeclRefExpr::Create(Ctx, NestedNameSpecifierLoc(),
            SourceLocation(), keyDecl, false, SourceLocation(),
            Ctx.getPointerType(Ctx.VoidTy), RVALUE);
        auto *keyLVal = clang::DeclRefExpr::Create(Ctx, NestedNameSpecifierLoc(),
            SourceLocation(), keyDecl, false, SourceLocation(),
            Ctx.getPointerType(Ctx.VoidTy), clang::ExprValueKind::VK_LValue);
        // *(T*)key_N — same type/value-kind as E
        QualType resTy = E->getType();
        QualType resPtrTy = Ctx.getPointerType(resTy);
        auto *backCast = ImplicitCastExpr_Create(Ctx, resPtrTy, CK_BitCast,
            keyLVal, nullptr, RVALUE, *new FPOptionsOverride());
        auto *deref = clang::UnaryOperator::Create(Ctx, backCast, clang::UO_Deref,
            resTy, E->getValueKind(), E->getObjectKind(), SourceLocation(),
            /*CanOverflow=*/false, *new clang::FPOptionsOverride());
        // Splice FIRST: replace E with *(T*)key_N in its immediate parent, so the
        // side effect runs exactly once — inside the hoisted declaration. If the
        // parent kind is unsupported, abort WITHOUT inserting anything; falling
        // back to the cloned-callback form would double-evaluate the effect.
        auto hoistParents = asContext.getParents(*E);
        if (hoistParents.empty()) {
            llvm::errs() << "TransformConcurrentMemAccess: no parent for hoist; "
                            "access left uninstrumented.\n";
            return E;
        }
        bool spliced = false;
        if (auto *immParent = const_cast<Stmt*>(hoistParents[0].get<Stmt>()))
            spliced = replaceExprInParent(immParent, E, deref);
        else if (auto *vdParent = const_cast<VarDecl*>(hoistParents[0].get<VarDecl>())) {
            vdParent->setInit(deref);
            spliced = true;
        }
        if (!spliced) {
            llvm::errs() << "TransformConcurrentMemAccess: cannot splice into parent ("
                         << hoistParents[0].getNodeKind().asStringRef()
                         << "); access left uninstrumented.\n";
            return E;
        }
        hoistArg = keyArg;
    }

    // Check if any joint point has a deref pointcut — if so, also generate dref
    // for pointer dereferences. Capture the advice type (before/after) to respect
    // the user's .mop specification.
    bool hasDerefPointcut = false;
    AdviceType derefAdviceType = AdviceType::BEFORE;
    for (auto& jp : env.getAspect().getJointPoint()) {
        for (auto& orPc : jp.getPoincut().getOrPointcuts()) {
            for (auto& base : orPc.getBasePointcuts()) {
                if (base.getPointcutType() == DEREF) {
                    hasDerefPointcut = true;
                    derefAdviceType = jp.getAdvice().getAdviceType();
                    break;
                }
            }
            if (hasDerefPointcut) break;
        }
        if (hasDerefPointcut) break;
    }

    // Generate read/write call (for race detection)
    string funcName;
    if (monitorPrefix.empty()) {
        funcName = isWrite ? "__concurrent_memory_write" : "__concurrent_memory_read";
    } else {
        funcName = isWrite ? monitorPrefix + "write" : monitorPrefix + "read";
    }
    vector<Expr*> args;
    if (hoistArg) args = {hoistArg};
    else          args = {voidCast};
    CallExpr *concCall = CreateConcurrentCallExpr(funcName, args, E);
    if (!concCall) return E;

    // Generate dref call only for actual pointer dereferences (*p, a[i], p->field),
    // NOT for direct variable access. Controlled by the generateDref parameter.
    CallExpr *drefCall = nullptr;
    if (generateDref && hasDerefPointcut && !monitorPrefix.empty()) {
        string drefFuncName = monitorPrefix + "dref";
        drefCall = CreateConcurrentCallExpr(drefFuncName, args, E);
    }

    // Insert calls before the expression's parent stmt
    vector<DeclStmt*> emptyDeclStmts;
    vector<BinaryOperator*> emptyBinOps;
    if (hoistDecl) {
        emptyDeclStmts.push_back(hoistDecl);
        /* [FIX nested-hoist order] With nested side-effecting accesses (e.g.
         * the isspace() macro: the outer subscript hoists first, then the
         * inner __ctype_b_loc() deref / ++tmp hoist and splice INTO the outer
         * temp's init), a later-processed hoist's declaration must come
         * BEFORE the earlier ones — otherwise the outer temp forward-
         * references an inner one → CodeGen "DeclRefExpr for Decl not
         * entered in LocalDeclMap" (CGExpr:2894, seen: axel conf.c).
         * Walk this hoist's anchor backwards over any adjacent __crv_addr
         * decl / __RVC callback chain, so later insertions stack to the
         * FRONT of the chain (declared first). */
        while (auto *CS = dyn_cast<clang::CompoundStmt>(compoundParent)) {
            const Stmt *prev = nullptr;
            bool anchorFound = false;
            for (auto it = CS->body_begin(); it != CS->body_end(); ++it) {
                if (*it == parentStmt) { anchorFound = true; break; }
                prev = *it;
            }
            if (!anchorFound || !prev) break;
            bool isCrvChain = false;
            if (auto *DS = dyn_cast<DeclStmt>(prev)) {
                if (DS->isSingleDecl())
                    if (auto *VD = dyn_cast<VarDecl>(DS->getSingleDecl()))
                        isCrvChain = VD->getNameAsString().rfind("__crv_addr_", 0) == 0;
            } else if (auto *CE = dyn_cast<CallExpr>(prev)) {
                if (auto *FD = CE->getDirectCallee()) {
                    const string &cn = FD->getNameAsString();
                    isCrvChain = cn.rfind("__RVC_", 0) == 0 || cn.rfind("__rvc", 0) == 0;
                }
            }
            if (!isCrvChain) break;
            parentStmt = const_cast<Stmt *>(prev);
        }
    }

    // Insert the read/write monitor BEFORE the statement, carrying the hoist
    // decl with it. The hoist decl must precede EVERY reference to key_N: the
    // spliced *(T*)key_N sits inside the statement and the read/write monitor
    // precedes the statement, so letting the decl's position follow an AFTER
    // dref advice puts it after its own uses — CodeGen aborts with
    // "DeclRefExpr for Decl not entered in LocalDeclMap" (CGExpr.cpp:2894;
    // seen: tinyhttpd httpd.c accept_request, `path[strlen(path) - 1]`
    // hoisted under -datarace).
    clang::CompoundStmt *newCompound = InsertToBody(compoundParent, emptyDeclStmts,
                                                    emptyBinOps, concCall, parentStmt,
                                                    AdviceType::BEFORE, true, false, false);
    if (!this->setCompoundStmt(parentStmt, compoundParent, newCompound))
        llvm::errs() << "modify Compound failed!" << "\n";

    if (drefCall) {
        // Insert dref on its own, using the advice type from .mop (before/
        // after). Both positions land after the hoist decl inserted above:
        // BEFORE goes between the read/write monitor and the statement, AFTER
        // goes behind the statement.
        // Refresh pointers after AST modification for the second insertion.
        compoundParent = this->getCompoundParent(E);
        parentStmt = this->getParentStmt(E);
        if (!compoundParent || !parentStmt) return E;
        vector<DeclStmt*> noDeclStmts;
        newCompound = InsertToBody(compoundParent, noDeclStmts, emptyBinOps,
                                   drefCall, parentStmt,
                                   derefAdviceType, true, false, false);
        if (!this->setCompoundStmt(parentStmt, compoundParent, newCompound))
            llvm::errs() << "modify Compound failed!" << "\n";
    }

    return E;
}

ExprResult CXXAstTransform::TransformConcurrentAtomic(clang::CallExpr *E, const std::string &builtinName) {
    // NOTE (latent, not handled): a side-effecting first argument (e.g.
    // __sync_fetch_and_add(counters[i++], 1)) is re-evaluated by the monitor
    // call spliced next to the atomic. Hoisting requires rebuilding the atomic
    // call's argument; left as-is to preserve event coverage.
    // Spinlock primitives (__sync_lock_test_and_set / __sync_lock_release) are
    // routed to atomic_lock (lock-like H+P modeling); RMW CAS/fetch_* go to
    // atomic_rmw (pure WCP, H-only) so lost-update defects stay detectable.
    bool isLockRelease = (builtinName == "__sync_lock_release");
    bool isLockAcquire = (builtinName == "__sync_lock_test_and_set");
    bool lockPrimitive = isLockAcquire || isLockRelease;

    // Address of the atomic's target (first arg), normalised to a clean &x form.
    Expr *objExpr = E->getArg(0)->IgnoreCasts();
    if (auto *UO = dyn_cast<UnaryOperator>(objExpr)) {
        if (UO->getOpcode() == UO_AddrOf) {
            objExpr = UO->getSubExpr();
            objExpr = CreateUnaryOperatorExpr(objExpr, clang::UO_AddrOf).getAs<Expr>();
        }
    }
    if (!objExpr) return E;

    auto *voidCast = ImplicitCastExpr_Create(Ctx, Ctx.getPointerType(Ctx.VoidTy),
        CK_BitCast, objExpr, nullptr, RVALUE, *new FPOptionsOverride());

    string atomicEvent = lockPrimitive ? "atomic_lock" : "atomic_rmw";
    string funcName = monitorPrefix.empty()
        ? (lockPrimitive ? "__RVC_RaceHB_atomic_lock" : "__RVC_RaceHB_atomic_rmw")
        : monitorPrefix + atomicEvent;
    vector<Expr*> args = {voidCast};
    CallExpr *concCall = CreateConcurrentCallExpr(funcName, args, E);
    if (!concCall) return E;

    // Spinlock ACQUIRE (__sync_lock_test_and_set): instrument ONLY after the
    // enclosing statement, never per spin iteration. A pre-CAS join has a
    // window — the releaser's publish can land between our monitor call and
    // our test_and_set, so we would enter the critical section without the
    // releaser's clocks and the whole CS looks unordered. The post position
    // (loop exit = CS entry) closes the window and fires once per acquire.
    if (isLockAcquire) {
        auto *compoundParent = this->getCompoundParent(E);
        Stmt *insertAfter = this->getParentStmt(E);
        if (compoundParent && insertAfter) {
            vector<DeclStmt*> noDecls;
            vector<BinaryOperator*> noBinOps;
            auto *newCompound = InsertToBody(compoundParent, noDecls, noBinOps,
                                             concCall, insertAfter,
                                             AdviceType::AFTER, true, false, false);
            if (!newCompound ||
                !this->setCompoundStmt(insertAfter, compoundParent, newCompound)) {
                llvm::errs() << "TransformConcurrentAtomic: acquire join could not "
                                "be inserted; spinlock left unmodeled here.\n";
            }
        } else {
            llvm::errs() << "TransformConcurrentAtomic: no insertion point for "
                            "acquire join; spinlock left unmodeled here.\n";
        }
        return E;
    }

    // Build (atomic_rmw, CAS) so the monitor call evaluates immediately before
    // the CAS no matter where the CAS sits — independent statement, while/if/do
    // condition, or macro-expanded comma/==/! expression. The comma expression
    // takes the CAS's type and value category, so downstream uses (==, !, =,
    // casts, ...) are unaffected.
    auto *comma = clang::BinaryOperator::Create(Ctx,
        concCall, E,
        clang::BO_Comma,
        E->getType(),
        E->getValueKind(),
        E->getObjectKind(),
        clang::SourceLocation(),
        *new clang::FPOptionsOverride());
    auto *paren = CreateParenExpr(comma);

    // Splice into the CAS's slot in its parent (expression-level rewrite).
    auto parents = asContext.getParents(*E);
    if (parents.empty()) return E;
    auto *parentStmt = const_cast<clang::Stmt*>(parents[0].get<clang::Stmt>());
    if (!parentStmt) return E;
    if (!replaceExprInParent(parentStmt, E, paren)) {
        llvm::errs() << "TransformConcurrentAtomic: could not splice into parent ("
                     << parentStmt->getStmtClassName()
                     << "); atomic_rmw not emitted for this CAS.\n";
        return E;
    }
    return paren;
}

//-----------------------------------------------------------------------------
// malloc-family shadow reset (malloc-reuse false positive, see the generated
// __RVC_RaceHB_mem_alloc). Handles the assignment form
//     p = malloc(sz) / p = calloc(n, sz) / p = realloc(p, sz)
// (explicit casts around either side tolerated): inserts
//     __RVC_<prop>mem_alloc(pthread_self(), p, sz)
// right AFTER the assignment statement, so the reused block's W/R shadow is
// dropped before the producer writes its fields. Only the plain-assignment
// form is handled (result discarded / return-form calls are covered by the
// caller's own assignment site).
//-----------------------------------------------------------------------------
FunctionDecl* CXXAstTransform::getOrCreateMemAllocFuncDecl(const string &funcName) {
    FunctionDecl *found = getImportFunction(funcName);
    if (found) return found;

    for (auto *D : Ctx.getTranslationUnitDecl()->decls()) {
        if (auto *FD = dyn_cast<FunctionDecl>(D)) {
            if (FD->getNameAsString() == funcName) return FD;
        }
    }

    // void funcName(pthread_t /*unsigned long*/, void*, unsigned long)
    auto &Idents = Ctx.Idents;
    IdentifierInfo &funcII = Idents.get(funcName);
    IdentifierInfo &tidII = Idents.get("tid");
    IdentifierInfo &baseII = Idents.get("base");
    IdentifierInfo &sizeII = Idents.get("size");

    QualType voidTy = Ctx.VoidTy;
    QualType voidPtrTy = Ctx.getPointerType(Ctx.VoidTy);
    QualType ulTy = Ctx.UnsignedLongTy;

    TypeSourceInfo *funcTSI = Ctx.getTrivialTypeSourceInfo(
        Ctx.getFunctionType(voidTy, {ulTy, voidPtrTy, ulTy}, FunctionProtoType::ExtProtoInfo()));

    FunctionDecl *funcDecl = FunctionDecl::Create(
        Ctx, Ctx.getTranslationUnitDecl(), SourceLocation(), SourceLocation(),
        DeclarationName(&funcII), funcTSI->getType(), funcTSI, SC_Extern);

    ParmVarDecl *param0 = ParmVarDecl::Create(Ctx, funcDecl, SourceLocation(), SourceLocation(),
        &tidII, ulTy, Ctx.getTrivialTypeSourceInfo(ulTy), SC_None, nullptr);
    ParmVarDecl *param1 = ParmVarDecl::Create(Ctx, funcDecl, SourceLocation(), SourceLocation(),
        &baseII, voidPtrTy, Ctx.getTrivialTypeSourceInfo(voidPtrTy), SC_None, nullptr);
    ParmVarDecl *param2 = ParmVarDecl::Create(Ctx, funcDecl, SourceLocation(), SourceLocation(),
        &sizeII, ulTy, Ctx.getTrivialTypeSourceInfo(ulTy), SC_None, nullptr);

    funcDecl->setParams({param0, param1, param2});
    Ctx.getTranslationUnitDecl()->addDecl(funcDecl);
    return funcDecl;
}

CallExpr* CXXAstTransform::CreateMemAllocCallExpr(const std::string &funcName,
                                                  Expr *baseExpr, Expr *sizeExpr) {
    FunctionDecl *funcDecl = getOrCreateMemAllocFuncDecl(funcName);
    if (!funcDecl) return nullptr;

    Expr *psCall = CreatePthreadSelfCall();

    auto *baseCast = ImplicitCastExpr_Create(Ctx, Ctx.getPointerType(Ctx.VoidTy),
        CK_BitCast, baseExpr, nullptr, RVALUE, *new FPOptionsOverride());

    Expr *sizeArg = sizeExpr;
    if (sizeArg->getType() != Ctx.UnsignedLongTy) {
        sizeArg = ImplicitCastExpr_Create(Ctx, Ctx.UnsignedLongTy,
            CK_IntegralCast, sizeArg, nullptr, RVALUE, *new FPOptionsOverride());
    }

    vector<Expr*> allArgs = {psCall, baseCast, sizeArg};

    Expr *funcRef = new(Ctx) DeclRefExpr(Ctx, funcDecl, false,
        funcDecl->getType().getNonReferenceType(), RVALUE, SourceLocation());
    auto *funcCast = ImplicitCastExpr_Create(Ctx,
        Ctx.getPointerType(funcDecl->getType()),
        CK_FunctionToPointerDecay, funcRef, nullptr, RVALUE, *new FPOptionsOverride());

    llvm::ArrayRef<Expr*> argArr(allArgs);
    return CallExpr_Create(Ctx, funcCast, argArr, Ctx.VoidTy, RVALUE,
                           SourceLocation(), *new FPOptionsOverride());
}

ExprResult CXXAstTransform::TransformMemAlloc(clang::CallExpr *E) {
    // Reset traversal flags (mirrors TransformConcurrentMemAccess).
    this->isInCond = false;
    this->isInsertToLoop = false;
    this->isInsertLoopOnly = false;
    this->isIninit = false;

    // 1) Locate the enclosing plain assignment `lhs = <cast*> malloc(...)`
    clang::BinaryOperator *assign = nullptr;
    {
        auto parents = asContext.getParents(*E);
        const clang::Stmt *cur = parents.empty() ? nullptr : parents[0].get<clang::Stmt>();
        // skip one level of casts (CStyle/Implicit) around the call
        if (cur && isa<clang::CastExpr>(cur)) {
            auto gps = asContext.getParents(*cur);
            cur = gps.empty() ? nullptr : gps[0].get<clang::Stmt>();
        }
        if (auto *B = const_cast<clang::BinaryOperator*>(llvm::dyn_cast_or_null<clang::BinaryOperator>(cur))) {
            if (B->isAssignmentOp() && B->getRHS()->IgnoreParenImpCasts() == E)
                assign = B;
        }
    }
    if (!assign) return E;   // not the plain-assignment form: nothing to do

    Expr *lhs = assign->getLHS();
    if (!lhs || exprHasSideEffects(lhs)) return E;   // never re-evaluate impure LHS

    // 2) Size expression per allocator flavor
    std::string callee = E->getDirectCallee() ? E->getDirectCallee()->getNameAsString() : "";
    Expr *sizeExpr = nullptr;
    if (callee == "malloc") {
        sizeExpr = E->getArg(0);
    } else if (callee == "realloc") {
        sizeExpr = E->getArg(1);
    } else if (callee == "calloc") {
        Expr *a0 = E->getArg(0);
        Expr *a1 = E->getArg(1);
        QualType ul = Ctx.UnsignedLongTy;
        auto *c0 = ImplicitCastExpr_Create(Ctx, ul, CK_IntegralCast, a0, nullptr, RVALUE, *new FPOptionsOverride());
        auto *c1 = ImplicitCastExpr_Create(Ctx, ul, CK_IntegralCast, a1, nullptr, RVALUE, *new FPOptionsOverride());
        sizeExpr = clang::BinaryOperator::Create(Ctx, c0, c1, clang::BO_Mul, ul,
            RVALUE, clang::OK_Ordinary,
            clang::SourceLocation(), *new clang::FPOptionsOverride());
    }
    if (!sizeExpr) return E;

    /* [FIX sizeof-deref crash] `malloc(sizeof(*p))` / `malloc(sizeof(**data))`:
     * the size expression contains dereference sub-expressions that Sema marks
     * NOUR_Unevaluated (they live inside sizeof). Reusing such an expression
     * as a callback ARGUMENT forces CodeGen to emit it, tripping the
     * `EmitDeclRefLValue` assertion (seen: pigz zopfli util.h:149 macro
     * `malloc(sizeof(**data))`). Skip the mem_alloc event for these — the
     * shadow-reset is best-effort and these indirect-size allocations are
     * typically single-threaded (zopfli's internal buffers). */
    if (containsUnevaluatedDeref(sizeExpr)) return E;

    // 3) Build __RVC_<prop>mem_alloc(tid, lhs, size) and insert AFTER the stmt
    string funcName = monitorPrefix.empty() ? "__RVC_RaceHB_mem_alloc"
                                            : monitorPrefix + "mem_alloc";
    CallExpr *cb = CreateMemAllocCallExpr(funcName, lhs, sizeExpr);
    if (!cb) return E;

    auto *compoundParent = this->getCompoundParent(E);
    Stmt *parentStmt = this->getParentStmt(E);
    if (!compoundParent || !parentStmt || !isa<clang::CompoundStmt>(compoundParent))
        return E;
    vector<DeclStmt*> noDecls;
    vector<BinaryOperator*> noBinOps;
    auto *nc = InsertToBody(compoundParent, noDecls, noBinOps, cb, parentStmt,
                            AdviceType::AFTER, true, false, false);
    if (!nc || !this->setCompoundStmt(parentStmt, compoundParent, nc))
        llvm::errs() << "TransformMemAlloc: insert failed (malloc-reuse shadow "
                        "reset missing for this allocation)\n";
    return E;
}

void CXXAstTransform::addMutexDecl(clang::DeclRefExpr *mutexRef) {
    auto mutexDecl = mutexRef->getDecl();
    if (this->mutexDecls.find(mutexDecl) == this->mutexDecls.end()) {
        this->mutexDecls.insert(mutexDecl);
    }
};

VarDecl *CXXAstTransform::getMutexDecl(string mutexName) {
    for (auto decl: this->mutexDecls) {
        if (decl->getNameAsString() == mutexName)
            return dyn_cast<VarDecl>(decl);
    }
    return nullptr;
}

CallExpr *CXXAstTransform::CreateMutexCallExpr(DeclStmt* declStmt, int block, FunctionDecl *funcDecl) {
    vector<clang::Expr *> argsVec;

            auto varDecl = declStmt->getSingleDecl();
            auto type = dyn_cast<VarDecl>(varDecl)->getType().getNonReferenceType();
            clang::Expr *declRefExprForArg = new(Ctx) clang::DeclRefExpr(
                    Ctx,
                    dyn_cast<clang::ValueDecl>(varDecl),
                    false,
                    type,
                    clang::ExprValueKind::VK_LValue,
                    clang::SourceLocation()
            );
            clang::Expr *implicitCastExprForArg = ImplicitCastExpr_Create(
                        Ctx,
                        Ctx.VoidPtrTy,
                        /* CastKind=*/clang::CastKind::CK_LValueToRValue,
                        /* Expr=*/const_cast<Expr *>(declRefExprForArg),
                        /* CXXCastPath=*/nullptr,
                        /* ExprValueKind=*/RVALUE,
                        *new FPOptionsOverride());

    auto blockedExpr = clang::IntegerLiteral::Create(Ctx, llvm::APInt(32, block), Ctx.IntTy, SourceLocation());
    argsVec.push_back(implicitCastExprForArg);
    argsVec.push_back(blockedExpr);
    llvm::ArrayRef<clang::Expr *> args(argsVec);
    clang::Expr *declRefExprForFunc = new(Ctx) clang::DeclRefExpr(
            Ctx,
            dyn_cast<clang::ValueDecl>(funcDecl),
            false,
            funcDecl->getType().getNonReferenceType(),
            clang::ExprValueKind::RVALUE,
            clang::SourceLocation()
    );
    auto implicitCastExpr = ImplicitCastExpr_Create(
            Ctx,
            Ctx.getPointerType(funcDecl->getType()),
            clang::CastKind::CK_FunctionToPointerDecay,
            const_cast<Expr *>(declRefExprForFunc),
            nullptr,
            clang::ExprValueKind::RVALUE,
            *new FPOptionsOverride()
    );
    auto callExpr = CallExpr_Create(
            Ctx,
            implicitCastExpr,
            args,
            Ctx.VoidTy,
            clang::ExprValueKind::RVALUE,
            clang::SourceLocation(),
            *new FPOptionsOverride()
    );
    return callExpr;

};

ExprResult CXXAstTransform::TransformConstructExpr(CXXConstructExpr *E, BasePointcut &base, JointPoint &jp) {
    this->isInCond = false;
    this->isInsertToLoop = false;
    this->isInsertLoopOnly = false;
    this->isRetain=false;
    auto constructExprParent = this->getCompoundParent(E);
    if (constructExprParent == nullptr && !this->isRetain)
        return E;
    Stmt *parentStmt = this->getParentStmt(E);
    if(constructExprParent) {
        if (isa<ReturnStmt>(constructExprParent)) {
            parentStmt = constructExprParent;
            constructExprParent = const_cast<Stmt *>( asContext.getParents(*constructExprParent)[0].get<Stmt>());
        }
    }
    std::vector<clang::Stmt *> stmts;
    auto argCount = E->getNumArgs();
    string declVarName;
    string varIndex;
    DeclStmt *declStmt;
    CallExpr *callExpr;
    BinaryOperator *binaryOperator;
    CallExpr *callExprForLoop;
    vector<DeclStmt *> declStmtsForLoop;
    vector<Expr *> additionalArgs;
    bool insertOrignSt = true;
    bool forceInsertAfter = false;
    bool forceInsertBefore = false;
    string calleeName = jp.getCallRVCName();
    /// get the ast node of *RVC.h file

    auto *funcDecl = getOrCreateFuncDecl(calleeName, jp.getAdvice().getParam());
    auto declType = E->getType().getUnqualifiedType();

    vector<DeclStmt *> declStmts;
    vector<BinaryOperator *> binaryOperators;
    vector<Expr *> binaryOperatorForLoop;
    varIndex = this->env.getVarIndex();
    for (auto orPointcut: jp.getPoincut().getOrPointcuts()) {
        auto basePointcuts = orPointcut.getBasePointcuts();
        for (auto base: basePointcuts) {
            if (base.getPointcutType() == ARGS) {
                auto idList = base.getIdentifier();
                for (int i = 0; i < idList.size(); i++) {
                    assert(i <= argCount && "id index in ARGS out of range of CallExpr.");
                    if (idList[i] == "none")
                        continue;
                    /// `_` is a wildcard in args(_, b): skip binding, keep index alignment
                    if (idList[i] == "_")
                        continue;

                    auto argExpr = E->getArg(i)->IgnoreCasts();
                    declVarName = jp.getAdvice().getCorreParam(idList[i]).paramToString() + varIndex;
                    /// TODO:no test
                    if (isa<DeclRefExpr>(argExpr))
                        declType = getDeclStmtType(argExpr->getType().getUnqualifiedType(), jp, base);
                    else
                        declType = argExpr->getType().getUnqualifiedType();
                    /// an array argument decays to a pointer to its element type
                    /// (int[4] -> int*, and pointer-to-array int(*)[4] -> int*)
                    declType = decayArrayType(declType);
                    if (!checkType(declType, funcDecl)) {
                        llvm::errs() << "ConcurrentRV warning: skip weaving at "
                                     << E->getBeginLoc().printToString(Ctx.getSourceManager())
                                     << ": argument type \"" << declType.getAsString()
                                     << "\" does not match any parameter of " << funcDecl->getNameAsString() << "\n";
                        return E;
                    }
                    if (declType->isPointerType()) {
                        declStmt = CreateDeclStmt(declVarName, E->getArg(i),
                                                  declType).getAs<DeclStmt>();
                        binaryOperator = this->createBinaryOperator(declStmt, E->getArg(i));
                        binaryOperators.push_back(binaryOperator);
                    } else {
                        declStmt = CreateDeclStmt(declVarName, E->getArg(i),
                                                  declType, nullptr, true).getAs<DeclStmt>();
                    }
                    declStmts.push_back(declStmt);
                    if (isInsertToLoop && binaryOperator) {
                        if (declType->isPointerType())
                            binaryOperatorForLoop.push_back(binaryOperator);
                        else if (declType.getNonReferenceType()->isRecordType()) {
                            CXXRecordDecl *recordDecl = declType.getNonReferenceType()->getAsCXXRecordDecl();
                            auto opCallExpr = this->getOpCallExpr(CreateDeclRefExprForVar(
                                                                          dyn_cast<VarDecl>(declStmt->getSingleDecl())).getAs<DeclRefExpr>(), E->getArg(i),
                                                                  recordDecl, OO_Equal);
                            if (!opCallExpr) {
                                declStmtsForLoop.push_back(
                                        TransformDeclStmt(declVarName + "_loop", declStmt).getAs<DeclStmt>());
                                continue;
                            }
                            declStmtsForLoop.push_back(declStmt);
                            binaryOperatorForLoop.push_back(opCallExpr);
                        }
                    }
                }

                /// deal with the pointcut type is result
            } else if (base.getPointcutType() == RESULT) {
                declVarName = jp.getAdvice().getCorreParam(base.getIdentifier()[0]).getVarName() + varIndex;
                auto parents = asContext.getParents(*E);
                auto st = parents[0].get<Stmt>();
                auto decl = parents[0].get<Decl>();
                CXXNewExpr *newExpr = nullptr;
                CXXConstructExpr *constructExpr = nullptr;
                ConditionalOperator *conditionalOperator = nullptr;
                /// get the ancestor of callExpr until the ancestor is a stmt or decl
                /// decl  happen in on case : void *t=malloc(1);
                /// this is a DeclStmt
                /// and deal with for different type of the find ancestor
                Expr *preSt = E;
                while (st || decl) {
                    if (st) {
                        /// parse s=((void *)malloc(11)) like this.
                        if (isa<ImplicitCastExpr>(st) || isa<CStyleCastExpr>(st) || isa<ParenExpr>(st) ||
                            isa<ConditionalOperator>(st) || isa<MaterializeTemporaryExpr>(st) || isa<CXXNewExpr>(st) ||
                            isa<CXXConstructExpr>(st) || isa<ExprWithCleanups>(st) || isa<CXXBindTemporaryExpr>(st)
                            || isa<CXXFunctionalCastExpr>(st) || isa<CXXUnresolvedConstructExpr>(st)) {
                            if (isa<ConditionalOperator>(st) || isa<CXXBindTemporaryExpr>(st) ||
                                isa<ExplicitCastExpr>(st))
                                conditionalOperator = const_cast<ConditionalOperator *>(dyn_cast<ConditionalOperator>(
                                        st));
                            if (isa<CXXNewExpr>(st))
                                newExpr = const_cast<CXXNewExpr *>(dyn_cast<CXXNewExpr>(st));
                            if (!constructExpr && isa<CXXConstructExpr>(st) && !isa<CXXTemporaryObjectExpr>(st)) {
                                constructExpr = const_cast<CXXConstructExpr *>(dyn_cast<CXXConstructExpr>(st));
                                if (constructExpr->getType().getAsString() != E->getType().getAsString())
                                    break;
                            }
                            parents = asContext.getParents(*st);
                            preSt = const_cast<Expr *>(static_cast<const Expr *>(st));
                            st = parents[0].get<Stmt>();
                            decl = parents[0].get<Decl>();
                        } else {
                            break;
                        }
                    }
                    if (decl) {
                        break;
                    }
                }
                if (conditionalOperator)
                    return E;
//                if (newExpr &&
//                    (jp.getAdvice().getCorreParam(base.getIdentifier()[0]).getVarType().getPointer().size() == 0))
//                    return E;
//                E->dump();
//                if (!newExpr &&
//                    (jp.getAdvice().getCorreParam(base.getIdentifier()[0]).getVarType().getPointer().size() != 0))
//                    return E;
                if (st) {
                    if (isa<UnaryOperator>(st)) {
                        forceInsertBefore = true;
                        auto unarySt = const_cast<UnaryOperator *>(dyn_cast_or_null<UnaryOperator>(st));
                        declType = unarySt->getSubExpr()->getType().getUnqualifiedType();
                        if (!checkType(declType, funcDecl))
                            return E;
                        if (declType->isPointerType()) {
                            declStmt = CreateDeclStmt(declVarName, unarySt->getSubExpr(),
                                                      declType.getUnqualifiedType()).getAs<DeclStmt>();
                            binaryOperator = this->createBinaryOperator(declStmt, unarySt->getSubExpr());
                            binaryOperators.push_back(binaryOperator);
                        } else
                            declStmt = CreateDeclStmt(declVarName, unarySt->getSubExpr(), declType.getUnqualifiedType(),
                                                      nullptr, true).getAs<DeclStmt>();
                        declStmts.push_back(declStmt);
                        Expr *declRefExpr = CreateDeclRefExprForVar(
                                dyn_cast<VarDecl>(declStmt->getSingleDecl())).getAs<DeclRefExpr>();
                        clang::Expr *implicitCastExpr;
                        if (declType->isPointerType()) {
                            implicitCastExpr = getImplicitExpr(declRefExpr,
                                                               clang::CastKind::CK_LValueToRValue,
                                                               dyn_cast<VarDecl>(
                                                                       declStmt->getSingleDecl())->getType()).getAs<Expr>();
                        } else
                            implicitCastExpr = declRefExpr;
                        unarySt->setSubExpr(implicitCastExpr);
                    } else if (isa<BinaryOperator>(st)) {
                        auto binarySt = const_cast<BinaryOperator *>(dyn_cast_or_null<BinaryOperator>(st));
                        auto lhs = binarySt->getLHS()->IgnoreCasts();
                        if (binarySt->isAssignmentOp()) {
                            declType = binarySt->getLHS()->getType().getUnqualifiedType();
                            if (!checkType(declType, funcDecl))
                                return E;
                            declType = getDeclStmtType(declType, jp, base);
                            if (!checkType(declType, funcDecl))
                                return E;
                            if (!isInCond) {
                                forceInsertAfter = true;
                                if (declType->isPointerType()) {
                                    declStmt = CreateDeclStmt(declVarName, binarySt->getLHS(),
                                                              declType.getUnqualifiedType()).getAs<DeclStmt>();
                                    binaryOperator = this->createBinaryOperator(declStmt, binarySt->getLHS());
                                    binaryOperators.push_back(binaryOperator);
                                } else
                                    declStmt = CreateDeclStmt(declVarName, binarySt->getLHS(),
                                                              declType.getUnqualifiedType(), nullptr,
                                                              true).getAs<DeclStmt>();
                            } else {/// handle with pointcut appear in for init with declStmt
                                if (declType->isPointerType()) {
                                    declStmt = CreateDeclStmt(declVarName, E,
                                                              declType.getUnqualifiedType()).getAs<DeclStmt>();
                                    binaryOperator = this->createBinaryOperator(declStmt, binarySt->getLHS());
                                    binaryOperators.push_back(binaryOperator);
                                } else {
                                    declStmt = CreateDeclStmt(declVarName, E, declType.getUnqualifiedType(), nullptr,
                                                              true).getAs<DeclStmt>();
                                }
                                Expr *declRefExpr = CreateDeclRefExprForVar(
                                        dyn_cast<VarDecl>(declStmt->getSingleDecl())).getAs<DeclRefExpr>();
                                clang::Expr *implicitCastExpr;
                                if (declType->isPointerType()) {
                                    implicitCastExpr = getImplicitExpr(declRefExpr,
                                                                       clang::CastKind::CK_LValueToRValue,
                                                                       dyn_cast<VarDecl>(
                                                                               declStmt->getSingleDecl())->getType()).getAs<Expr>();
                                } else
                                    implicitCastExpr = declRefExpr;
                                binarySt->setRHS(implicitCastExpr);

                                forceInsertBefore = true;
                            }
                            declStmts.push_back(declStmt);

                        }
                    } else if (isa<CallExpr>(st)) {
                        auto callParent = const_cast<CallExpr *>(dyn_cast_or_null<CallExpr>(st));
                        int argIndex = getCallArgIndex(callParent, preSt);
                        declType = callParent->getArg(argIndex)->getType().getUnqualifiedType();
                        if (!checkType(declType, funcDecl))
                            return E;
                        if (declType->isPointerType()) {
                            declStmt = CreateDeclStmt(declVarName, callParent->getArg(argIndex),
                                                      declType.getUnqualifiedType()).getAs<DeclStmt>();
                            binaryOperator = this->createBinaryOperator(declStmt, callParent->getArg(argIndex));//key=t;
                            binaryOperators.push_back(binaryOperator);
                        } else {
                            declStmt = CreateDeclStmt(declVarName, callParent->getArg(argIndex),
                                                      declType.getUnqualifiedType(), nullptr,
                                                      true).getAs<DeclStmt>();
                        }

                        declStmts.push_back(declStmt);

                        Expr *declRefExpr = CreateDeclRefExprForVar(
                                dyn_cast<VarDecl>(declStmt->getSingleDecl())).getAs<DeclRefExpr>();
                        clang::Expr *implicitCastExpr;
                        if (declType->isPointerType()) {
                            implicitCastExpr = getImplicitExpr(declRefExpr, clang::CastKind::CK_LValueToRValue,
                                                               dyn_cast<VarDecl>(
                                                                       declStmt->getSingleDecl())->getType()).getAs<Expr>();
                        } else
                            implicitCastExpr = declRefExpr;
                        forceInsertBefore = true;
                        callParent->setArg(argIndex, implicitCastExpr);

                    } else if (isa<CXXConstructExpr>(st)) {
                        return E;
                        auto exprParent = const_cast<CXXConstructExpr *>(dyn_cast_or_null<CXXConstructExpr>(st));

                        int argIndex = getCallArgIndex(exprParent, preSt);
                        declType = exprParent->getArg(argIndex)->getType().getUnqualifiedType();
                        if (!checkType(declType, funcDecl))
                            return E;
                        if (declType->isPointerType()) {
                            declStmt = CreateDeclStmt(declVarName, exprParent->getArg(argIndex),
                                                      declType).getAs<DeclStmt>();
                            binaryOperator = this->createBinaryOperator(declStmt, exprParent->getArg(argIndex));//key=t;
                            binaryOperators.push_back(binaryOperator);
                        } else {
                            declStmt = CreateDeclStmt(declVarName, exprParent->getArg(argIndex), declType, nullptr,
                                                      true).getAs<DeclStmt>();
                        }

                        declStmts.push_back(declStmt);

                        Expr *declRefExpr = CreateDeclRefExprForVar(
                                dyn_cast<VarDecl>(declStmt->getSingleDecl())).getAs<DeclRefExpr>();
                        clang::Expr *implicitCastExpr;
                        implicitCastExpr = getImplicitExpr(declRefExpr, clang::CastKind::CK_LValueToRValue,
                                                           dyn_cast<VarDecl>(
                                                                   declStmt->getSingleDecl())->getType()).getAs<Expr>();
                        forceInsertBefore = true;
                        exprParent->setArg(argIndex, implicitCastExpr);

                    } else if (isa<ReturnStmt>(st)) {
                        forceInsertBefore = true;
                        auto S = const_cast<ReturnStmt *>(dyn_cast<ReturnStmt>(st));
                        if (conditionalOperator)
                            return E;
                        if (S) {
                            declType = S->getRetValue()->getType();
                            if (newExpr)
                                declType = Ctx.getPointerType(declType);
                            if (!checkType(declType, funcDecl))
                                return E;
                            if (declType->isPointerType()) {
                                declStmt = CreateDeclStmt(declVarName, preSt, declType).getAs<DeclStmt>();
                                binaryOperator = this->createBinaryOperator(declStmt,
                                                                            preSt);
                                binaryOperators.push_back(binaryOperator);
                            } else {
                                declStmt = CreateDeclStmt(declVarName, preSt, declType, nullptr,
                                                          true).getAs<DeclStmt>();
                            }
                            declStmts.push_back(declStmt);
                            S->setRetValue(
                                    CreateDeclRefExprForVar(
                                            dyn_cast<VarDecl>(declStmt->getSingleDecl())).getAs<DeclRefExpr>());
                        }
                    } else {
                        if (!checkType(declType, funcDecl))
                            return E;
                        if (declType->isPointerType()) {
                            declStmt = CreateDeclStmt(declVarName, E, declType).getAs<DeclStmt>();
                            binaryOperator = this->createBinaryOperator(declStmt, E);
                        } else {
                            declStmt = CreateDeclStmt(declVarName, E, declType, nullptr, true).getAs<DeclStmt>();
                        }
                        declStmts.push_back(declStmt);
                        if (!isInCond && declType->isPointerType()) {
                            insertOrignSt = false;
                            binaryOperators.push_back(binaryOperator);
                        } else {
                            auto declRefExpr = this->CreateDeclRefExprForVar(
                                    dyn_cast<VarDecl>(declStmt->getSingleDecl())).getAs<DeclRefExpr>();
                            this->setCondition(parentStmt, declRefExpr);
                            isInCond = false;
                        }
                    }
                } else if (decl) {
                    auto varDecl = const_cast<VarDecl *>(dyn_cast_or_null<VarDecl>(decl));
                    if(!decl)
                        return E;
                    declType = getDeclStmtType(varDecl->getType().getUnqualifiedType(), jp, base);
                    if (!checkType(declType, funcDecl))
                        return E;
                    if (declType->isPointerType()) {
                        if (!isInCond) {
                            declStmt = CreateDeclStmt(declVarName, CreateDeclRefExprForVar(
                                                              varDecl).getAs<DeclRefExpr>(),
                                                      declType, varDecl->getDeclContext()).getAs<DeclStmt>();
                        } else {
                            declStmt = CreateDeclStmt(declVarName, preSt,
                                                      declType, varDecl->getDeclContext()).getAs<DeclStmt>();
                        }
                    } else {
                        if (!isInCond) {
                            declStmt = CreateDeclStmt(declVarName, CreateDeclRefExprForVar(
                                                              varDecl).getAs<DeclRefExpr>(),
                                                      declType, varDecl->getDeclContext(), true).getAs<DeclStmt>();
                        } else {
                            declStmt = CreateDeclStmt(declVarName, preSt,
                                                      declType.getNonReferenceType(), varDecl->getDeclContext(),
                                                      true).getAs<DeclStmt>();
                        }
                    }
                    declStmts.push_back(declStmt);
                    if (!isInCond) {
                        forceInsertAfter = true;
                        Expr *declRefExpr = CreateDeclRefExprForVar(
                                dyn_cast<VarDecl>(varDecl)).getAs<DeclRefExpr>();
                        if (declType->isPointerType()) {
                            declRefExpr=   CreateUnaryOperatorExpr(declRefExpr,
                                                                   clang::UnaryOperatorKind::UO_AddrOf).getAs<Expr>();
                        }
                        binaryOperator = this->createBinaryOperator(declStmt,
                                                                    declRefExpr);
                    } else {/// handle with pointcut appear in for init with declStmt
                        Expr *declRefExpr = CreateDeclRefExprForVar(
                                dyn_cast<VarDecl>(varDecl)).getAs<DeclRefExpr>();
                        clang::Expr *implicitCastExpr;
                        if (declType->isPointerType()) {
                            declRefExpr=   CreateUnaryOperatorExpr(declRefExpr,
                                                                   clang::UnaryOperatorKind::UO_AddrOf).getAs<Expr>();
                            implicitCastExpr = getImplicitExpr(declRefExpr, clang::CastKind::CK_LValueToRValue,
                                                               dyn_cast<VarDecl>(
                                                                       declStmt->getSingleDecl())->getType()).getAs<Expr>();
                        } else
                            implicitCastExpr = declRefExpr;
                        varDecl->setInit(implicitCastExpr);
                        binaryOperator = this->createBinaryOperator(declStmt, preSt);
                        forceInsertBefore = true;
                    }
                    if (declType->isPointerType()) {
                        binaryOperators.push_back(binaryOperator);
                    }
                }
                if (isInsertToLoop && binaryOperator) {
                    if (declType->isPointerType())
                        binaryOperatorForLoop.push_back(binaryOperator);
                    else if (declType.getNonReferenceType()->isRecordType()) {
                        CXXRecordDecl *recordDecl = declType.getNonReferenceType()->getAsCXXRecordDecl();
                        auto opCallExpr = this->getOpCallExpr(CreateDeclRefExprForVar(
                                                                      dyn_cast<VarDecl>(declStmt->getSingleDecl())).getAs<DeclRefExpr>(), preSt, recordDecl,
                                                              OO_Equal);
                        if (!opCallExpr) {
                            declStmtsForLoop.push_back(
                                    TransformDeclStmt(declVarName + "_loop", declStmt).getAs<DeclStmt>());
                            continue;
                        }
                        declStmtsForLoop.push_back(declStmt);
                        binaryOperatorForLoop.push_back(opCallExpr);
                    }
                }
            } else if (base.getPointcutType() == HOLDLOCK) {
                string mutexName = base.getIdentifier()[0];
                VarDecl *varDecl = this->getMutexDecl(mutexName);
                if (varDecl) {
                    auto additionExpr = CreateDeclRefExprForVar(varDecl).getAs<DeclRefExpr>();
                    auto unoperatorExpr = CreateUnaryOperatorExpr(additionExpr,
                                                                  clang::UnaryOperatorKind::UO_AddrOf).getAs<Expr>();
                    auto declContext = this->getDeclContext(E);
                    string varName = "hd_mutex";
                    DeclStmt *declStmt = this->CreateDeclStmt(varName + this->env.getVarIndex(), unoperatorExpr,
                                                              Ctx.getPointerType(additionExpr->getType()),
                                                              declContext, true).getAs<DeclStmt>();
                    declStmts.push_back(declStmt);
                }
            }
        }
    }
    callExpr = CreateCallExpr(declStmts, funcDecl, additionalArgs, E);
    if (isInsertToLoop && !declStmtsForLoop.empty())
        callExprForLoop = CreateCallExpr(declStmtsForLoop, funcDecl, additionalArgs, E);
    else
        callExprForLoop = callExpr;
    std::vector<DeclStmt *> localDeclStmts;
    for (auto it = declStmts.begin(); it != declStmts.end(); it++) {
        if (dyn_cast_or_null<VarDecl>((*it)->getSingleDecl())->isLocalVarDecl()) {
            localDeclStmts.push_back(*it);
        }
    }

    if (isRetain)
    {
        vector<Stmt*> allStmts;
        for(auto stmt:declStmts)
        {
            allStmts.push_back(stmt);
        };
        for(auto binary:binaryOperators)
        {
            allStmts.push_back(binary);
        };
        if(callExpr)
            allStmts.push_back(callExpr);
        this->addRetainStmts(allStmts);
        this->isRetain=false;
        return E;
    }
    if (this->isInsertLoopOnly) {
        vector<Stmt *> sts;
        for (auto _declStmt: localDeclStmts)
            sts.push_back(_declStmt);
        for (auto binary: binaryOperators)
            sts.push_back(binary);
        auto flag = this->setBodyInCond(parentStmt, sts, callExpr);
        assert(flag && "Wrong happens in pointcut in forStmt inc or cond in doStmt!\n");
        binaryOperators.clear();
        callExpr = nullptr;
        this->isInsertLoopOnly = false;
        return E;
    }
    if (jp.getAdvice().getAdviceType() == AROUND)
        insertOrignSt = false;
    clang::CompoundStmt *newCompound = InsertToBody(constructExprParent, localDeclStmts, binaryOperators,
                                                    callExpr, parentStmt,
                                                    jp.getAdvice().getAdviceType(), insertOrignSt, forceInsertAfter,
                                                    forceInsertBefore);

    if (!this->setCompoundStmt(parentStmt, constructExprParent, newCompound))
        llvm::errs() << "modify Compound failed!" << "\n";
    this->isInCond = false;
    if (this->isInsertToLoop) {
        vector<Stmt *> sts;
        for (auto _declStmt: declStmtsForLoop) {
            if (dyn_cast<VarDecl>(_declStmt->getSingleDecl())->getNameAsString().find("_loop") != string::npos)
                sts.push_back(_declStmt);
        }
        for (auto binary: binaryOperatorForLoop)
            sts.push_back(binary);
        auto flag = this->setBodyInCond(parentStmt, sts, callExprForLoop);
        assert(flag && "Wrong happens in pointcut in loop cond !\n");
        this->isInsertToLoop = false;
    }
    return E;
}
/*std::unordered_map<std::string, std::vector<int>> getParameterlist(JointPoint &jp) {
    std::unordered_map<std::string, std::vector<int>> ParaMap; // 使用 unordered_map
    auto orPointcuts = jp.getPoincut().getOrPointcuts();
    if (orPointcuts.size() >= 2) {
        for (int i = orPointcuts.size() - 1; i > 0; i--) {
            auto astpos = orPointcuts[i];
            for (auto basePointcut : astpos.getBasePointcuts()) {
                if (basePointcut.getPointcutType() == ASTPOS) {
                    std::string parastring = basePointcut.getVarname();
                    std::stringstream ss(parastring);
                    std::string item;

                    while (std::getline(ss, item, ',')) {
                        size_t colonPos = item.find(':');
                        if (colonPos == std::string::npos) continue;

                        std::string key = item.substr(0, colonPos);
                        std::string val = item.substr(colonPos + 1);

                        std::vector<int> nums;
                        std::stringstream valStream(val);
                        std::string numStr;

                        while (std::getline(valStream, numStr, '.')) {
                            try {
                                nums.push_back(std::stoi(numStr));
                            } catch (...) {
                                // 非法数字，跳过
                                printf("Illegal numbers\n");
                            }
                        }

                        ParaMap[key] = nums;
                    }
                }
            }
        }
    }
    return ParaMap;
}*/
/*std::map<std::string, std::vector<int>> getParameterlist(JointPoint &jp){
    std::map<std::string, std::vector<int>> ParaMap;//parameter
    auto orPointcuts = jp.getPoincut().getOrPointcuts();
    if(orPointcuts.size()>=2) {
        for (int i = orPointcuts.size() - 1; i > 0; i--) {
            auto astpos = orPointcuts[i];
            for (auto basePointcut: astpos.getBasePointcuts()) {
                if(basePointcut.getPointcutType()==ASTPOS){
                    std::string parastring = basePointcut.getVarname();
                    std::stringstream ss(parastring);
                    std::string item;

                    while (std::getline(ss, item, ',')) {
                        size_t colonPos = item.find(':');
                        if (colonPos == std::string::npos) continue;

                        std::string key = item.substr(0, colonPos);
                        std::string val = item.substr(colonPos + 1);

                        std::vector<int> nums;
                        std::stringstream valStream(val);
                        std::string numStr;

                        while (std::getline(valStream, numStr, '.')) {
                            try {
                                nums.push_back(std::stoi(numStr));
                            } catch (...) {
                                // 非法数字，跳过
                                printf("Illegal numbers\n");
                            }
                        }

                        ParaMap[key] = nums;
                    }
                }
            }
        }
    }
    return ParaMap;

}*/
/*/// 在给定 AST 子树 root 内，用 clang-query 风格字符串匹配
bool matchStringInSubtree(const DynTypedNode &rootNode,
                          ASTContext &Ctx,
                          const std::string &matcherCode,
                          std::vector<DynTypedNode> &outMatches,
                          bool includeSelf = true) {

    clang::ast_matchers::dynamic::Diagnostics diag;

// 使用默认的 Sema 实例
    clang::ast_matchers::dynamic::Parser::Sema* sema = nullptr;
    llvm::StringRef matcherCodeRef(matcherCode);
// 调用 parseMatcherExpression 来解析 matcher 字符串
    llvm::Optional<clang::ast_matchers::dynamic::DynTypedMatcher> matcher =
            clang::ast_matchers::dynamic::Parser::parseMatcherExpression(matcherCodeRef, sema, &diag);

    if (!matcher) {
        llvm::errs() << "Matcher parse error: " << matcherCode << "\n";
        return false;
    }

    // 创建 ASTMatchFinder 和 BoundNodesTreeBuilder 对象
    //clang::ast_matchers::MatchFinder finder;
    clang::ast_matchers::internal::ASTMatchFinder finder;
   // clang::ast_matchers::BoundNodesTreeBuilder builder;
    // 如果 includeSelf 为 true，首先检查 rootNode 是否匹配
    if (includeSelf && matcher->matches(rootNode, &finder, nullptr)) {
        outMatches.push_back(rootNode);
    }
   *//* // 对于根节点的所有后代节点进行递归匹配
    // 假设 rootNode 是一个可以转换成 Statement 或 Declaration 类型的节点
    if (auto stmt = rootNode.get<Stmt>()) {
        for (const auto &childNode : stmt->children()) { // Statement 的子节点可以通过 children() 访问
            if (matcher->matches(childNode, nullptr, nullptr)) {
                outMatches.push_back(childNode);
            }
            // 递归调用
            matchStringInSubtree(childNode, Ctx, matcherCode, outMatches, includeSelf);
        }
    } else if (auto decl = rootNode.get<Decl>()) {
        for (auto &childNode : decl->getBody()) { // Declaration 的子节点可以通过 children() 访问
            if (matcher->matches(childNode, nullptr, nullptr)) {
                outMatches.push_back(childNode);
            }
            // 递归调用
            matchStringInSubtree(childNode, Ctx, matcherCode, outMatches, includeSelf);
        }
    }*//*

  *//*  // 对于根节点的所有后代节点进行递归匹配
    for (const auto &childNode : rootNode) {  // 遍历子节点
        if (matcher->matches(childNode, nullptr, nullptr)) {
            outMatches.push_back(childNode);
        }

        // 递归调用，检查子节点的子树
        if (childNode.getNodeKind()) {
            matchStringInSubtree(childNode, Ctx, matcherCode, outMatches, includeSelf);
        }
    }*//*

    return true;
}*/

/*bool matchStringInSubtreeUniversal(const DynTypedNode &rootNode,
                                   ASTContext &Ctx,
                                   const std::string &matcherCode,
                                   std::vector<DynTypedNode> &outMatches,
                                   bool includeSelf = true) {
    clang::ast_matchers::dynamic::Diagnostics diag;

    clang::ast_matchers::dynamic::Parser parser(matcherCode.c_str(), nullptr, &diag);

    llvm::Optional<clang::ast_matchers::dynamic::VariantValue> parsed = parser.parseMatcherExpression();
    if (!parsed || !parsed->isMatcher()) {
        llvm::errs() << "Matcher parse error: " << matcherCode << "\n";
        return false;
    }

    clang::ast_matchers::dynamic::DynTypedMatcher matcher = parsed->getMatcher();

    // 自动根据 root 类型加范围限制
    if (!includeSelf) {
        ASTNodeKind kind = rootNode.getNodeKind();

        if (kind.isSame(ASTNodeKind::getFromNodeKind<Stmt>())) {
            matcher = stmt(hasDescendant(matcher)).dynCastTo<clang::ast_matchers::dynamic::DynTypedMatcher>();
        } else if (kind.isSame(ASTNodeKind::getFromNodeKind<Decl>())) {
            matcher = decl(hasDescendant(matcher)).dynCastTo<clang::ast_matchers::dynamic::DynTypedMatcher>();
        } else if (kind.isSame(ASTNodeKind::getFromNodeKind<Type>())) {
            matcher = type(hasDescendant(matcher)).dynCastTo<clang::ast_matchers::dynamic::DynTypedMatcher>();
        } else if (kind.isSame(ASTNodeKind::getFromNodeKind<TypeLoc>())) {
            matcher = typeLoc(hasDescendant(matcher)).dynCastTo<clang::ast_matchers::dynamic::DynTypedMatcher>();
        }
    }

    // 执行匹配
    auto results = matcher.match(rootNode, Ctx);
    for (auto &m : results) {
        outMatches.push_back(m.getNode());
    }

    return true;
}*/

struct Parameter {
    std::string key;
    std::vector<int> value;
};

std::vector<Parameter> getParameterlist(JointPoint &jp) {
    std::vector<Parameter> ParaMap;
    auto orPointcuts = jp.getPoincut().getOrPointcuts();
    if (orPointcuts.size() >= 2) {
        for (int i = orPointcuts.size() - 1; i > 0; i--) {
            auto astpos = orPointcuts[i];
            for (auto basePointcut : astpos.getBasePointcuts()) {
                if (basePointcut.getPointcutType() == ASTPOS) {
                    std::string parastring = basePointcut.getVarname();
                    std::stringstream ss(parastring);
                    std::string item;

                    while (std::getline(ss, item, ',')) {
                        size_t colonPos = item.find(':');
                        if (colonPos == std::string::npos) continue;

                        std::string key = item.substr(0, colonPos);
                        std::string val = item.substr(colonPos + 1);

                        std::vector<int> nums;
                        std::stringstream valStream(val);
                        std::string numStr;

                        while (std::getline(valStream, numStr, '.')) {
                            try {
                                nums.push_back(std::stoi(numStr));
                            } catch (...) {
                                // 非法数字，跳过
                                printf("Illegal numbers\n");
                            }
                        }

                        ParaMap.push_back({key, nums});
                    }
                }
            }
        }
    }
    return ParaMap;
}


void CXXAstTransform::TransformUDStmt(clang::Stmt *stmt,BasePointcut pointcut,JointPoint &jp) {
   // printf("Sucessfully\n");
    // isInCond & co are walk scratch state shared across matches: an earlier
    // match inside an if/loop condition leaves isInCond=true behind (nothing
    // resets it on this path), and getParentStmt then returns the enclosing
    // loop instead of the match's own statement — hoisting the wrapper above
    // the whole loop where loop-scoped indices (for's `int i`) are out of
    // scope and crash CodeGen "DeclRefExpr for Decl not entered in
    // LocalDeclMap" (chibicc tokenize.c is_keyword). Reset per entry so only
    // this match's own getCompoundParent walk sets them.
    this->isInCond = false;
    this->isInsertToLoop = false;
    this->isInsertLoopOnly = false;
    this->isIninit = false;
    bool insertOrignSt = true;
    bool forceInsertAfter = false;
    bool forceInsertBefore = false;
    DeclStmt *declStmt;
    CallExpr *callExpr;
    BinaryOperator *binaryOperator;
    vector<Expr *> additionalArgs;
    vector<DeclStmt *> declStmts;
    vector<BinaryOperator *> binaryOperators;
    string varIndex;
    //varIndex = this->env.getVarIndex();
    string calleeName = jp.getCallRVCName();
    /// get the ast node of *RVC.h file
    auto *funcDecl = getOrCreateFuncDecl(calleeName, jp.getAdvice().getParam());/*
    auto key = stmt->children();
    for(auto st:key){
        if(st){
            st->dump();
        }
    }*/
    auto advicetype = jp.getAdvice();
   /* std::unordered_map<std::string, std::vector<int>> ParameterMap;//parameter
    ParameterMap = getParameterlist(jp);*/
    std::vector<Parameter> Parametervector ;
    Parametervector = getParameterlist(jp);
    if(Parametervector.empty()){
        callExpr = CreateCallExpr(declStmts, funcDecl, additionalArgs,stmt);
        auto stmtParent = this->getCompoundParent(stmt);
        std::vector<DeclStmt *> localDeclStmts;
        for (auto it = declStmts.begin(); it != declStmts.end(); it++) {
            if (dyn_cast_or_null<VarDecl>((*it)->getSingleDecl())->isLocalVarDecl()) {
                localDeclStmts.push_back(*it);
            }
        }
        Stmt *parentStmt = this->getParentStmt(stmt);
        clang::CompoundStmt *newCompound = InsertToBody(stmtParent, localDeclStmts, binaryOperators,
                                                        callExpr, parentStmt,
                                                        jp.getAdvice().getAdviceType(), insertOrignSt, forceInsertAfter,
                                                        forceInsertBefore);
        if (!this->setCompoundStmt(parentStmt, stmtParent, newCompound))
            llvm::errs() << "modify Compound failed!" << "\n";
        return;
    }
  /*  auto key = stmt->children();
    for(auto st:key){
        if(st){
            st->dump();
        }
    }*/
    int Paracount = 0;
    varIndex = this->env.getVarIndex();
    //for (const auto& [key, vec] : ParameterMap) {
      for(int Parai=0; Parai<Parametervector.size(); Parai++){
          string key = Parametervector[Parai].key;
          vector<int> vec = Parametervector[Parai].value;
         string declname = key+varIndex;
        auto Dtype = funcDecl->getParamDecl(Paracount)->getType();
        auto *arraySubscript = clang::dyn_cast<clang::ArraySubscriptExpr>(stmt);
            if (arraySubscript && vec.size()>=2) {
     /*           DynTypedNode rootNode = DynTypedNode::create(*arraySubscript);
                // 定义下标匹配逻辑
                std::vector<DynTypedNode> subscriptResults;
               matchStringInSubtree(rootNode, Ctx,
                                     "arraySubscriptExpr()", subscriptResults, true);*/

                if (Paracount == 0) {
                    Expr *indexExpr = arraySubscript->getIdx();
                    DeclStmt *indexDecl = CreateDeclStmt(declname, indexExpr, Dtype, nullptr, true).getAs<DeclStmt>();
                    declStmts.push_back(indexDecl);

                    int i = 0;
                    for (auto child: stmt->children()) {
                        if (child && i == 1) { // 第二个是 i==1
                            DeclStmt *indexDecl = CreateDeclStmt(declname, child, Dtype, nullptr,
                                                                 true).getAs<DeclStmt>();
                            declStmts.push_back(indexDecl);
                            break;
                        }
                        ++i;
                    }
                } else {
                    DeclRefExpr *arrRef = dyn_cast<DeclRefExpr>(
                            cast<ImplicitCastExpr>(arraySubscript->getBase())->getSubExpr()
                    );

                    VarDecl *arrVar = dyn_cast<VarDecl>(arrRef->getDecl());
                    QualType arrType = arrVar->getType();
                    const ConstantArrayType *arrayTy = dyn_cast<ConstantArrayType>(arrType);
                    uint64_t len = arrayTy->getSize().getZExtValue();
                    IntegerLiteral *lenLiteral = IntegerLiteral::Create(
                            Ctx,                        // ASTContext
                            llvm::APInt(32, len),       // 数值
                            Ctx.IntTy,                  // 类型 int
                            SourceLocation()            // 源码位置
                    );
                    DeclContext *declContext = getDeclContext(arraySubscript);
                    DeclStmt *lenDecl = CreateDeclStmt(declname, lenLiteral, Dtype, declContext,
                                                       true).getAs<DeclStmt>();
                    declStmts.push_back(lenDecl);
                }

            }
        else{
            clang::Stmt*  newstmt = stmt;
            clang::Decl* newdecl =NULL;
            Expr* newdeclRef;
            int vardeclflag=0;
            for(int i=0; i<vec.size();i++){
                if(vardeclflag){
                    break;
                }
                if(vec[i]>0){
                    int index = 1;
                    for (auto child : newstmt->children()) {
                        if (child && index == vec[i]) { // 第二个是 i==1
                            newstmt = child;
                            break;
                        }
                        ++index;
                    }
                }
                else if(vec[i]==0){
                    continue;
                }
                else{
                    int num = -vec[i];
                    for(int j=0;j<num;j++) {
                        auto parents = asContext.getParents(*newstmt);
                        newstmt = const_cast<Stmt *>(parents[0].get<Stmt>());
                        if(newstmt ==NULL){
                            newdecl = const_cast<Decl *>(parents[0].get<Decl>());
                            if (auto* funcDecl = llvm::dyn_cast<clang::FunctionDecl>(newdecl)) {
                                newstmt = funcDecl->getBody();
                            }
                            else if (auto* varDecl = llvm::dyn_cast<clang::VarDecl>(newdecl)) {
                                newstmt = varDecl->getInit();
                                newdeclRef=CreateDeclRefExprForVar(varDecl).getAs<DeclRefExpr>();
                               /* clang::DeclRefExpr* varRef = clang::DeclRefExpr::Create(
                                        Ctx,                                  // AST 上下文
                                        clang::NestedNameSpecifierLoc(),      // 空的命名空间限定符
                                        clang::SourceLocation(),              // 模板关键字位置，使用默认位置
                                        varDecl,                              // 变量声明
                                        false,                                // 是否引用外部变量或捕获，通常为 false
                                        clang::SourceLocation(),              // 变量名的位置
                                        varDecl->getType(),                   // 变量的类型
                                        clang::ExprValueKind::VK_LValue,         // 表达式值种类，假设是左值
                                        nullptr,                              // 找到的声明，默认为 nullptr
                                        nullptr,                              // 模板参数信息，默认为 nullptr
                                        clang::NonOdrUseReason::NOUR_None     // 非 ODR 使用的原因，默认为 NONE
                                );
                                newstmt = varRef;*/
                                newstmt = newdeclRef;
                                vardeclflag = 1;
                                break;
                            }
                            else{
                                newstmt = newdecl->getBody();
                            }
                        }
                    }
                }
            }
                clang::Expr *unoperatorExpr = NULL;
            if(declname.find("Point")!=std::string::npos) {
                clang::Expr *newexpr = dyn_cast<clang::Expr>(newstmt);
                if (newexpr) {
                    unoperatorExpr = CreateUnaryOperatorExpr(newexpr,
                                                                  clang::UnaryOperatorKind::UO_AddrOf).getAs<Expr>();
                }
            }
            DeclStmt *indexDecl;
            if(unoperatorExpr)
            {
                indexDecl = CreateDeclStmt(declname, unoperatorExpr, Dtype, getDeclContext(stmt), true).getAs<DeclStmt>();
            }
            else
           indexDecl = CreateDeclStmt(declname, newstmt, Dtype, getDeclContext(stmt), true).getAs<DeclStmt>();

            declStmts.push_back(indexDecl);
            /*auto bin = createBinaryOperator(indexDecl,newdeclRef);
            binaryOperators.push_back(bin);*/
        }
        Paracount++;
    }
    // The extracted idx temp re-evaluates the original index expression, but
    // the program statement below still holds that same expression — any side
    // effect in it (byacc reader.c `line[i++]`, gzip/bzip2 decode loops)
    // executes TWICE and corrupts program state. Find the temp whose
    // initializer IS the subscript's index (node identity — works for both
    // the vec-walk path and the arraySubscript path, and skips mops whose
    // first parameter is not the index) and replace the subscript's index
    // with a reference to it: evaluated exactly once, and the monitor sees
    // the same value the program uses.
    if (auto *ASE = dyn_cast<ArraySubscriptExpr>(stmt)) {
        // CreateDeclStmt wraps the init in an ImplicitCastExpr, and getIdx()
        // may itself be cast-wrapped — strip both sides before comparing.
        Expr *OrigIdx = ASE->getIdx()->IgnoreParenImpCasts();
        // Constant indices have no side effects — nothing to protect. And
        // replacing one breaks every constant context the subscript may sit
        // in (case labels, static initializers, array bounds): clang's
        // constant evaluator then asserts EvaluateIntegerOrLValue
        // (byacc main.c). Leave ICEs untouched.
        llvm::APSInt ICE;
        if (OrigIdx->isIntegerConstantExpr(Ctx))
            OrigIdx = nullptr;
        // Only side-effecting indices (i++, --j, f()...) actually need the
        // replacement — a pure index evaluates to the same value twice.
        // Restricting to those keeps every other woven shape untouched:
        // nested subscripts (`tag_table[i][len]`), if-condition positions
        // and other fragile spots keep their original expression and the
        // replacement can never dangle there.
        if (OrigIdx && !OrigIdx->HasSideEffects(Ctx))
            OrigIdx = nullptr;
        // Skip replacement when a return/case/label statement sits between
        // the subscript and its enclosing block: the weave machinery can
        // DROP that site's wrapper entirely during later tree rebuilds, and
        // a replacement referencing the lost temp = undeclared identifier
        // (tree color.c `return cmds[idx_35].cmdnum`). Those positions are
        // plain reads with pure indices in practice.
        if (OrigIdx) {
            const Stmt *Walk = ASE;
            std::set<const void *> Seen;
            while (Walk && !isa<CompoundStmt>(Walk) && Seen.insert(Walk).second) {
                if (isa<ReturnStmt>(Walk) || isa<CaseStmt>(Walk) ||
                    isa<DefaultStmt>(Walk) || isa<LabelStmt>(Walk)) {
                    OrigIdx = nullptr;
                    break;
                }
                auto Ps = asContext.getParents(*Walk);
                if (Ps.empty())
                    break;
                Walk = Ps[0].get<Stmt>();
            }
        }
        for (auto *DS : declStmts) {
            if (!OrigIdx)
                break;
            if (auto *VD = dyn_cast_or_null<VarDecl>(DS->getSingleDecl())) {
                if (VD->getInit() &&
                    VD->getInit()->IgnoreParenImpCasts() == OrigIdx) {
                    if (auto *IdxRef = CreateDeclRefExprForVar(VD).getAs<Expr>()) {
                        // Wrap in LValueToRValue like sema does: a bare
                        // DeclRefExpr is an lvalue, and clang's constant
                        // evaluator (run speculatively by EmitIfStmt's
                        // ConstantFoldsToSimpleInteger) asserts isPRValue on
                        // subscript indices (ExprConstant.cpp:11098).
                        auto *IdxVal =
                            getImplicitExpr(IdxRef, clang::CastKind::CK_LValueToRValue,
                                            IdxRef->getType()).getAs<Expr>();
                        ASE->setRHS(IdxVal ? IdxVal : IdxRef); // getIdx()==getRHS()
                    }
                    break;
                }
            }
        }
    }
        callExpr = CreateCallExpr(declStmts, funcDecl, additionalArgs, stmt);
        auto stmtParent = this->getCompoundParent(stmt);
        std::vector<DeclStmt *> localDeclStmts;
        for (auto it = declStmts.begin(); it != declStmts.end(); it++) {
            if (dyn_cast_or_null<VarDecl>((*it)->getSingleDecl())->isLocalVarDecl()) {
                localDeclStmts.push_back(*it);
            }
        }
    Stmt *parentStmt = this->getParentStmt(stmt);
    clang::CompoundStmt *newCompound = InsertToBody(stmtParent, localDeclStmts, binaryOperators,
                                                    callExpr, parentStmt,
                                                    jp.getAdvice().getAdviceType(), insertOrignSt, forceInsertAfter,
                                                    forceInsertBefore);
    if (!this->setCompoundStmt(parentStmt, stmtParent, newCompound))
        llvm::errs() << "modify Compound failed!" << "\n";
    return;

}

void CXXAstTransform::TransformUDDecl(clang::Decl *decl,BasePointcut pointcut,JointPoint &jp) {
    // Same scratch-state reset as TransformUDStmt: a stale isInCond from an
    // earlier match misroutes this decl's getParentStmt/getCompoundParent.
    this->isInCond = false;
    this->isInsertToLoop = false;
    this->isInsertLoopOnly = false;
    this->isIninit = false;
    bool insertOrignSt = true;
    bool forceInsertAfter = false;
    bool forceInsertBefore = false;
    DeclStmt *declStmt;
    CallExpr *callExpr;
    BinaryOperator *binaryOperator;
    vector<Expr *> additionalArgs;
    vector<DeclStmt *> declStmts;
    vector<BinaryOperator *> binaryOperators;
    string varIndex;
    std::vector<Parameter> Parametervector ;
    Parametervector = getParameterlist(jp);
    string calleeName = jp.getCallRVCName();
    /// get the ast node of *RVC.h file
    auto *funcDecl = getOrCreateFuncDecl(calleeName, jp.getAdvice().getParam());
    auto parents = asContext.getParents(*decl);
    Stmt *declstmt = const_cast<Stmt *>(parents[0].get<Stmt>());
    if(Parametervector.empty()) {
        varIndex = this->env.getVarIndex();
        string calleeName = jp.getCallRVCName();
        /// get the ast node of *RVC.h file
        auto *funcDecl = getOrCreateFuncDecl(calleeName, jp.getAdvice().getParam());
        auto advicetype = jp.getAdvice();
        callExpr = CreateCallExpr(declStmts, funcDecl, additionalArgs, nullptr, decl);
        // auto stmtParent = this->getCompoundParent(stmt);
        auto parents = asContext.getParents(*decl);
        Stmt *lhs = const_cast<Stmt *>(parents[0].get<Stmt>());
        std::vector<DeclStmt *> localDeclStmts;
        for (auto it = declStmts.begin(); it != declStmts.end(); it++) {
            if (dyn_cast_or_null<VarDecl>((*it)->getSingleDecl())->isLocalVarDecl()) {
                localDeclStmts.push_back(*it);
            }
        }
        Stmt *parentStmt = this->getParentStmt(lhs);
        auto ExprParent = this->getCompoundParent(lhs);
        clang::CompoundStmt *newCompound = InsertToBody(ExprParent, localDeclStmts, binaryOperators,
                                                        callExpr, parentStmt,
                                                        jp.getAdvice().getAdviceType(), insertOrignSt, forceInsertAfter,
                                                        forceInsertBefore);
        if (!this->setCompoundStmt(parentStmt, ExprParent, newCompound))
            llvm::errs() << "modify Compound failed!" << "\n";
        return;
    }
    else{
        int Paracount = 0;
        varIndex = this->env.getVarIndex();
        DeclRefExpr * declRef;
        if(auto* varDecl = llvm::dyn_cast<clang::VarDecl>(decl))
         declRef = CreateDeclRefExprForVar(varDecl).getAs<DeclRefExpr>();
            for (int Parai = 0; Parai < Parametervector.size(); Parai++) {
                string key = Parametervector[Parai].key;
                vector<int> vec = Parametervector[Parai].value;
                string declname = key + varIndex;

                auto Dtype = funcDecl->getParamDecl(Paracount)->getType();

                /*auto *arraySubscript = clang::dyn_cast<clang::ArraySubscriptExpr>(stmt);
                if (arraySubscript && vec.size()>=2) {
                }*/
                if(declname.find("len")!=std::string::npos){
                    DeclRefExpr *arrRef = declRef;
                    VarDecl *arrVar = dyn_cast<VarDecl>(arrRef->getDecl());
                    QualType arrType = arrVar->getType();
                    const ConstantArrayType *arrayTy = dyn_cast<ConstantArrayType>(arrType);
                    if (!arrayTy)
                        return;  // VLA/不完整数组无常量长度：跳过该声明
                                  // （redis evict.c 变长数组曾在此空指针段错误）
                    uint64_t len = arrayTy->getSize().getZExtValue();
                    IntegerLiteral *lenLiteral = IntegerLiteral::Create(
                            Ctx,                        // ASTContext
                            llvm::APInt(32, len),       // 数值
                            Ctx.IntTy,                  // 类型 int
                            SourceLocation()            // 源码位置
                    );
                    DeclContext *declContext = getDeclContext(declstmt);
                    DeclStmt *lenDecl = CreateDeclStmt(declname, lenLiteral, Dtype, declContext,
                                                       true).getAs<DeclStmt>();
                    declStmts.push_back(lenDecl);
                }
                else{
                    // 创建 ImplicitCastExpr 节点，表示将 declRefExpr 从 int[2] 转换为 int*
                 /*   clang::Expr* castedExpr = new (Ctx) clang::ImplicitCastExpr(
                            Dtype,  // 目标类型 int*
                            clang::CK_ArrayToPointerDecay,// 转换类型
                            declRef,                    // 源表达式（原始的 DeclRefExpr）
                            clang::VK_LValue,               // 结果是左值
                            clang::OK_Ordinary,
                            decl->getBeginLoc(),
                            FPOptionsOverride()
                    );*/
                    clang::Expr* castedExpr = ImplicitCastExpr_Create(
                            Ctx,                             // ASTContext
                            Dtype,                      // 目标类型，int* 类型
                            clang::CK_ArrayToPointerDecay,   // 转换类型：数组到指针衰减
                            declRef,  // 输入表达式，数组引用
                            nullptr,                         // CXXCastPath 为 nullptr
                            clang::RVALUE,                    // 转换结果是右值
                            *new clang::FPOptionsOverride()   // 浮点选项
                    );
                   auto indexDecl = CreateDeclStmt(declname, castedExpr, Dtype, getDeclContext(declstmt), true).getAs<DeclStmt>();
                    declStmts.push_back(indexDecl);

                }
                Paracount++;
            }

        callExpr = CreateCallExpr(declStmts, funcDecl, additionalArgs, nullptr, decl);
        auto parents = asContext.getParents(*decl);
        Stmt *lhs = const_cast<Stmt *>(parents[0].get<Stmt>());
        std::vector<DeclStmt *> localDeclStmts;
        for (auto it = declStmts.begin(); it != declStmts.end(); it++) {
            if (dyn_cast_or_null<VarDecl>((*it)->getSingleDecl())->isLocalVarDecl()) {
                localDeclStmts.push_back(*it);
            }
        }
        Stmt *parentStmt = this->getParentStmt(lhs);
        auto ExprParent = this->getCompoundParent(lhs);
        clang::CompoundStmt *newCompound = InsertToBody(ExprParent, localDeclStmts, binaryOperators,
                                                        callExpr, parentStmt,
                                                        jp.getAdvice().getAdviceType(), insertOrignSt, forceInsertAfter,
                                                        forceInsertBefore);
        if (!this->setCompoundStmt(parentStmt, ExprParent, newCompound))
            llvm::errs() << "modify Compound failed!" << "\n";
        return;
    }
}

void CXXAstTransform::TransformAssignStmt(BinaryOperator *pOperator, BasePointcut pointcut, JointPoint &jp) {
    this->isInCond = false;
    this->isInsertToLoop = false;
    this->isInsertLoopOnly = false;
    bool insertOrignSt = true;
    bool forceInsertAfter = false;
    bool forceInsertBefore = false;
    Expr* lhs;
    if(pOperator->isAssignmentOp()){
        lhs = pOperator->getLHS()->IgnoreParenImpCasts();
    }
    std::vector<clang::Stmt *> stmts;
    string declVarName;
    string varIndex;
    DeclStmt *declStmt;
    CallExpr *callExpr;
    BinaryOperator *binaryOperator;
    vector<DeclStmt *> declStmts;
    vector<BinaryOperator *> binaryOperators;
    vector<Expr *> additionalArgs;
    varIndex = this->env.getVarIndex();
    string calleeName = jp.getCallRVCName();
    auto *funcDecl = getOrCreateFuncDecl(calleeName, jp.getAdvice().getParam());
    auto declType = lhs->getType();
    string adviceParamname = jp.getAdvice().getParam().at(0).getVarName();
    declVarName=adviceParamname+varIndex;
    auto adviceParamType = jp.getAdvice().getParam().at(0).getVarType();
    if(adviceParamType.getPointer()=="*"){
        declType = Ctx.getPointerType(declType);
    }
    declStmt = CreateDeclStmt(declVarName, lhs,
                              declType).getAs<DeclStmt>();
    binaryOperator = this->createBinaryOperator(declStmt, lhs);
    binaryOperators.push_back(binaryOperator);
    declStmts.push_back(declStmt);
    //callExpr = nullptr;
    callExpr = CreateCallExpr(declStmts, funcDecl, additionalArgs,pOperator);
    // get the local declStmt
    std::vector<DeclStmt *> localDeclStmts;
    for (auto it = declStmts.begin(); it != declStmts.end(); it++) {
        if (dyn_cast_or_null<VarDecl>((*it)->getSingleDecl())->isLocalVarDecl()) {
            localDeclStmts.push_back(*it);
        }
    }
    auto deleteExprParent = this->getCompoundParent(pOperator);
    if (deleteExprParent == nullptr)
        return;
    Stmt *parentStmt = this->getParentStmt(pOperator);
    if (isa<ReturnStmt>(deleteExprParent)) {
        parentStmt = deleteExprParent;
        deleteExprParent = const_cast<Stmt *>( asContext.getParents(*deleteExprParent)[0].get<Stmt>());
    }
    if (jp.getAdvice().getAdviceType() == AROUND)
        insertOrignSt = false;
    clang::CompoundStmt *newCompound = InsertToBody(deleteExprParent, localDeclStmts, binaryOperators,
                                                    callExpr, parentStmt,
                                                    jp.getAdvice().getAdviceType(), insertOrignSt, forceInsertAfter,
                                                    forceInsertBefore);

    if (!this->setCompoundStmt(parentStmt, deleteExprParent, newCompound))
        llvm::errs() << "modify Compound failed!" << "\n";
    this->isInCond = false;
    return;
}

void CXXAstTransform::TransformAssignDecl(VarDecl *pDecl, BasePointcut pointcut, JointPoint &jp) {
    this->isInCond = false;
    this->isInsertToLoop = false;
    this->isInsertLoopOnly = false;
    bool insertOrignSt = true;
    // A VarDecl initializer event must be woven AFTER the declaration: the
    // generated key_N = &declared_var initializer references the declared
    // variable, which does not exist before its own DeclStmt. Weaving BEFORE
    // emits a use-before-declaration and CodeGen aborts with
    // "DeclRefExpr for Decl not entered in LocalDeclMap" (CGExpr.cpp:2894).
    bool forceInsertAfter = true;
    bool forceInsertBefore = false;
    std::vector<clang::Stmt *> stmts;
    string declVarName;
    string varIndex;
    DeclStmt *declStmt;
    CallExpr *callExpr;
    BinaryOperator *binaryOperator;
    vector<DeclStmt *> declStmts;
    vector<BinaryOperator *> binaryOperators;
    vector<Expr *> additionalArgs;
    varIndex = this->env.getVarIndex();
    string calleeName = jp.getCallRVCName();
    auto *funcDecl = getOrCreateFuncDecl(calleeName, jp.getAdvice().getParam());
    auto declType = pDecl->getType();
    string adviceParamname = jp.getAdvice().getParam().at(0).getVarName();
    declVarName=adviceParamname+varIndex;
    auto adviceParamType = jp.getAdvice().getParam().at(0).getVarType();
    if(adviceParamType.getPointer()=="*"){
        declType = Ctx.getPointerType(declType);
    }
    //auto lhs = pDecl->getBody();
    auto parents = asContext.getParents(*pDecl);
    Stmt *lhs = const_cast<Stmt *>(parents[0].get<Stmt>());
    // A file-scope VarDecl has no Stmt parent (its parent is the TU), and
    // CreateDeclStmt/getDeclContext would dereference null further down
    // (isa<> on a null Stmt asserts in debug builds). There is also no
    // statement position to weave a handler call into — skip globals.
    if (!lhs) {
        llvm::errs() << "warning: assign pointcut skipped file-scope declaration '"
                     << pDecl->getNameAsString() << "' (no statement context)\n";
        return;
    }

    declStmt = CreateDeclStmt(declVarName, lhs,
                              declType).getAs<DeclStmt>();
    
    binaryOperator = this->createBinaryOperator(declStmt, lhs);
    binaryOperators.push_back(binaryOperator);
    declStmts.push_back(declStmt);
//callExpr = nullptr;
    callExpr = CreateCallExpr(declStmts, funcDecl, additionalArgs,lhs);
// get the local declStmt
    std::vector<DeclStmt *> localDeclStmts;
    for (auto it = declStmts.begin(); it != declStmts.end(); it++) {
        if (dyn_cast_or_null<VarDecl>((*it)->getSingleDecl())->isLocalVarDecl()) {
            localDeclStmts.push_back(*it);
        }
    }
    auto deleteExprParent = this->getCompoundParent(lhs);
    if (deleteExprParent == nullptr)
        return;
    Stmt *parentStmt = this->getParentStmt2(lhs);
    if (isa<ReturnStmt>(deleteExprParent)) {
        parentStmt = deleteExprParent;
        deleteExprParent = const_cast<Stmt *>( asContext.getParents(*deleteExprParent)[0].get<Stmt>());
    }
    if (jp.getAdvice().getAdviceType() == AROUND)
        insertOrignSt = false;
    clang::CompoundStmt *newCompound = InsertToBody(deleteExprParent, localDeclStmts, binaryOperators,
                                                    callExpr, parentStmt,
                                                    jp.getAdvice().getAdviceType(), insertOrignSt, forceInsertAfter,
                                                    forceInsertBefore);

    if (!this->setCompoundStmt(parentStmt, deleteExprParent, newCompound))
        llvm::errs() << "modify Compound failed!" << "\n";
    this->isInCond = false;
    return;
}

ExprResult CXXAstTransform::TransformNewExpr(CXXNewExpr *E, BasePointcut &base, JointPoint &jp) {
    this->isInCond = false;
    this->isIninit = false;
    this->isInsertToLoop = false;
    this->isInsertLoopOnly = false;
    this->isRetain=false;
    CXXConstructExpr *constructExpr= nullptr;
    if(E->hasInitializer()) {
        constructExpr = const_cast<CXXConstructExpr *>(E->getConstructExpr());
    }
//    if (constructExpr) {
//        this->TransformConstructExpr(constructExpr, base, jp);
//        return E;
//    }
    auto constructExprParent = this->getCompoundParent(E);
    if (constructExprParent == nullptr&&!this->isRetain)
        return E;
    Stmt *parentStmt = this->getParentStmt(E);
    if(constructExprParent) {
        if (isa<ReturnStmt>(constructExprParent)) {
            parentStmt = constructExprParent;
            constructExprParent = const_cast<Stmt *>( asContext.getParents(*constructExprParent)[0].get<Stmt>());
        }
    }
    std::vector<clang::Stmt *> stmts;
    string declVarName;
    string varIndex;
    DeclStmt *declStmt;
    CallExpr *callExpr;
    BinaryOperator *binaryOperator;
    bool insertOrignSt = true;
    bool forceInsertAfter = false;
    bool forceInsertBefore = false;
    string calleeName = jp.getCallRVCName();
    /// get the ast node of *RVC.h file
    auto *funcDecl = getOrCreateFuncDecl(calleeName, jp.getAdvice().getParam());
    auto declType = E->getType();
    vector<DeclStmt *> declStmts;
    vector<Expr *> additionalArgs;
    vector<BinaryOperator *> binaryOperators;
    vector<BinaryOperator *> binaryOperatorForLoop;
    varIndex = this->env.getVarIndex();
    for (auto orPointcut: jp.getPoincut().getOrPointcuts()) {
        auto basePointcuts = orPointcut.getBasePointcuts();
        for (auto base: basePointcuts) {
            if (base.getPointcutType() == RESULT) {
//                if (jp.getAdvice().getCorreParam(base.getIdentifier()[0]).getVarType().getPointer().size() == 0)
//                    return E;
                declVarName = jp.getAdvice().getCorreParam(base.getIdentifier()[0]).getVarName() + varIndex;
                auto parents = asContext.getParents(*E);
                auto st = parents[0].get<Stmt>();
                auto decl = parents[0].get<Decl>();
                CXXNewExpr *newExpr = nullptr;
                CXXConstructExpr *constructExpr = nullptr;
                ConditionalOperator *conditionalOperator = nullptr;
                /// get the ancestor of callExpr until the ancestor is a stmt or decl
                /// decl  happen in on case : void *t=malloc(1);
                /// this is a DeclStmt
                /// and deal with for different type of the find ancestor
                Expr *preSt = E;
                while (st || decl) {
                    if (st) {
                        /// parse s=((void *)malloc(11)) like this.
                        if (isa<ImplicitCastExpr>(st) || isa<CStyleCastExpr>(st) || isa<ParenExpr>(st) ||
                            isa<ConditionalOperator>(st) || isa<MaterializeTemporaryExpr>(st) || isa<CXXNewExpr>(st) ||
                            isa<CXXConstructExpr>(st) || isa<ExprWithCleanups>(st) || isa<CXXBindTemporaryExpr>(st)
                            || isa<CXXFunctionalCastExpr>(st) || isa<CXXUnresolvedConstructExpr>(st) ||
                            isa<ExplicitCastExpr>(st)) {
                            if (isa<ConditionalOperator>(st) || isa<CXXBindTemporaryExpr>(st))//三目运算符
                                conditionalOperator = const_cast<ConditionalOperator *>(dyn_cast<ConditionalOperator>(
                                        st));
                            if (isa<CXXNewExpr>(st))
                                newExpr = const_cast<CXXNewExpr *>(dyn_cast<CXXNewExpr>(st));
                            if (!constructExpr && isa<CXXConstructExpr>(st))
                                constructExpr = const_cast<CXXConstructExpr *>(dyn_cast<CXXConstructExpr>(st));
                            parents = asContext.getParents(*st);
                            preSt = const_cast<Expr *>(static_cast<const Expr *>(st));
                            st = parents[0].get<Stmt>();
                            decl = parents[0].get<Decl>();
                        } else {
                            break;
                        }
                    }
                    if (decl) {
                        break;
                    }
                }
                if (conditionalOperator)
                    return E;
                if (st) {
                    if (isa<UnaryOperator>(st)) {
                        auto unarySt = const_cast<UnaryOperator *>(dyn_cast_or_null<UnaryOperator>(st));
                        declType = unarySt->getSubExpr()->getType().getUnqualifiedType();
                        if (!checkType(declType, funcDecl))
                            return E;
                        if (declType->isPointerType()) {
                            declStmt = CreateDeclStmt(declVarName, unarySt->getSubExpr(),
                                                      declType).getAs<DeclStmt>();
                            binaryOperator = this->createBinaryOperator(declStmt, unarySt->getSubExpr());
                            binaryOperators.push_back(binaryOperator);
                        } else
                            declStmt = CreateDeclStmt(declVarName, unarySt->getSubExpr(), declType, nullptr,
                                                      true).getAs<DeclStmt>();
                        declStmts.push_back(declStmt);
                        Expr *declRefExpr = CreateDeclRefExprForVar(
                                dyn_cast<VarDecl>(declStmt->getSingleDecl())).getAs<DeclRefExpr>();
                        clang::Expr *implicitCastExpr;
                        if (declType->isPointerType()) {
                            implicitCastExpr = getImplicitExpr(declRefExpr,
                                                               clang::CastKind::CK_LValueToRValue,
                                                               dyn_cast<VarDecl>(
                                                                       declStmt->getSingleDecl())->getType()).getAs<Expr>();
                        } else
                            implicitCastExpr = declRefExpr;
                        unarySt->setSubExpr(implicitCastExpr);
                    } else if (isa<BinaryOperator>(st)) {
                        auto binarySt = const_cast<BinaryOperator *>(dyn_cast_or_null<BinaryOperator>(st));
                        auto lhs = binarySt->getLHS()->IgnoreCasts();
                        if (binarySt->isAssignmentOp()) {
                            declType = binarySt->getLHS()->getType().getUnqualifiedType();
                            if (!checkType(declType, funcDecl))
                                return E;
                            declType = getDeclStmtType(declType, jp, base);

                            if (!isInCond) {
                                forceInsertAfter = true;
                                declStmt = CreateDeclStmt(declVarName, binarySt->getLHS(),
                                                          declType).getAs<DeclStmt>();
                                binaryOperator = this->createBinaryOperator(declStmt, binarySt->getLHS());
                                binaryOperators.push_back(binaryOperator);

                            } else {/// handle with pointcut appear in for init with declStmt
                                declStmt = CreateDeclStmt(declVarName, E,
                                                          declType.getUnqualifiedType()).getAs<DeclStmt>();
                                binaryOperator = this->createBinaryOperator(declStmt, binarySt->getRHS());
                                Expr *declRefExpr = CreateDeclRefExprForVar(
                                        dyn_cast<VarDecl>(declStmt->getSingleDecl())).getAs<DeclRefExpr>();
                                clang::Expr *implicitCastExpr = getImplicitExpr(declRefExpr,
                                                                                clang::CastKind::CK_LValueToRValue,
                                                                                dyn_cast<VarDecl>(
                                                                                        declStmt->getSingleDecl())->getType()).getAs<Expr>();
                                implicitCastExpr = getImplicitExpr(declRefExpr,
                                                                   clang::CastKind::CK_LValueToRValue,
                                                                   dyn_cast<VarDecl>(
                                                                           declStmt->getSingleDecl())->getType()).getAs<Expr>();
                              /*  if(isIninit){
                                    binarySt->setRHS(implicitCastExpr);
                                }
                                implicitCastExpr = declRefExpr;
                                binarySt->setRHS(implicitCastExpr);*/
                                binarySt->setRHS(implicitCastExpr);


                                binaryOperators.push_back(binaryOperator);
                                forceInsertBefore = true;
                            }
                            declStmts.push_back(declStmt);
                        }
                    } else if (isa<CallExpr>(st)) {
                        auto callParent = const_cast<CallExpr *>(dyn_cast_or_null<CallExpr>(st));

                        int argIndex = getCallArgIndex(callParent, preSt);
                        declType = callParent->getArg(argIndex)->getType().getUnqualifiedType();
                        if (!checkType(declType, funcDecl))
                            return E;
                        if (declType->isPointerType()) {
                            declStmt = CreateDeclStmt(declVarName, callParent->getArg(argIndex),
                                                      declType).getAs<DeclStmt>();
                            binaryOperator = this->createBinaryOperator(declStmt, callParent->getArg(argIndex));//key=t;
                            binaryOperators.push_back(binaryOperator);
                        } else {
                            declStmt = CreateDeclStmt(declVarName, callParent->getArg(argIndex), declType, nullptr,
                                                      true).getAs<DeclStmt>();
                        }

                        declStmts.push_back(declStmt);

                        Expr *declRefExpr = CreateDeclRefExprForVar(
                                dyn_cast<VarDecl>(declStmt->getSingleDecl())).getAs<DeclRefExpr>();
                        clang::Expr *implicitCastExpr;
                        implicitCastExpr = getImplicitExpr(declRefExpr, clang::CastKind::CK_LValueToRValue,
                                                           dyn_cast<VarDecl>(
                                                                   declStmt->getSingleDecl())->getType()).getAs<Expr>();

                        forceInsertBefore = true;
                        callParent->setArg(argIndex, implicitCastExpr);

                    } else if (isa<CXXConstructExpr>(st)) {
                        auto exprParent = const_cast<CXXConstructExpr *>(dyn_cast_or_null<CXXConstructExpr>(st));
                        int argIndex = getCallArgIndex(exprParent, preSt);
                        declType = exprParent->getArg(argIndex)->getType().getUnqualifiedType();
                        if (!checkType(declType, funcDecl))
                            return E;
                        if (declType->isPointerType()) {
                            declStmt = CreateDeclStmt(declVarName, exprParent->getArg(argIndex),
                                                      declType).getAs<DeclStmt>();
                            binaryOperator = this->createBinaryOperator(declStmt, exprParent->getArg(argIndex));//key=t;
                            binaryOperators.push_back(binaryOperator);
                        } else {
                            declStmt = CreateDeclStmt(declVarName, exprParent->getArg(argIndex), declType, nullptr,
                                                      true).getAs<DeclStmt>();
                        }

                        declStmts.push_back(declStmt);

                        Expr *declRefExpr = CreateDeclRefExprForVar(
                                dyn_cast<VarDecl>(declStmt->getSingleDecl())).getAs<DeclRefExpr>();
                        clang::Expr *implicitCastExpr;
                        implicitCastExpr = getImplicitExpr(declRefExpr, clang::CastKind::CK_LValueToRValue,
                                                           dyn_cast<VarDecl>(
                                                                   declStmt->getSingleDecl())->getType()).getAs<Expr>();

                        forceInsertBefore = true;
                        exprParent->setArg(argIndex, implicitCastExpr);

                    } else if (isa<ReturnStmt>(st)) {
                        forceInsertBefore = true;
                        auto S = const_cast<ReturnStmt *>(dyn_cast<ReturnStmt>(st));
                        declType=S->getRetValue()->getType();
                        if (conditionalOperator)
                            return E;
                        if (S) {
                            declType = S->getRetValue()->getType();
                            if (!checkType(declType, funcDecl))
                                return E;
                            declStmt = CreateDeclStmt(declVarName, preSt, declType).getAs<DeclStmt>();
                            binaryOperator = this->createBinaryOperator(declStmt,
                                                                        preSt);
                            binaryOperators.push_back(binaryOperator);
                            declStmts.push_back(declStmt);
                            S->setRetValue(
                                    CreateDeclRefExprForVar(
                                            dyn_cast<VarDecl>(declStmt->getSingleDecl())).getAs<DeclRefExpr>());
                        }
                    } else {
                        if (!checkType(declType, funcDecl))
                            return E;
                        if (declType->isPointerType()) {
                            declStmt = CreateDeclStmt(declVarName, E, declType).getAs<DeclStmt>();
                            binaryOperator = this->createBinaryOperator(declStmt, E);
                        } else {
                            declStmt = CreateDeclStmt(declVarName, E, declType, nullptr, true).getAs<DeclStmt>();
                        }
                        declStmts.push_back(declStmt);
                        if (!isInCond && declType->isPointerType()) {
                            insertOrignSt = false;
                            binaryOperators.push_back(binaryOperator);
                        } else {
                            auto declRefExpr = this->CreateDeclRefExprForVar(
                                    dyn_cast<VarDecl>(declStmt->getSingleDecl())).getAs<DeclRefExpr>();
                            this->setCondition(parentStmt, declRefExpr);
                            isInCond = false;
                        }
                    }
                }
                else if (decl) {
                    auto varDecl = const_cast<VarDecl *>(dyn_cast_or_null<VarDecl>(decl));
                    if(!decl)
                        return E;
                    declType = getDeclStmtType(varDecl->getType().getUnqualifiedType(), jp, base);
                    if (!checkType(declType, funcDecl))
                        return E;
                    if (!isInCond) {
                        declStmt = CreateDeclStmt(declVarName, CreateDeclRefExprForVar(
                                                          varDecl).getAs<DeclRefExpr>(),
                                                  declType, varDecl->getDeclContext()).getAs<DeclStmt>();
                    } else {
                        declStmt = CreateDeclStmt(declVarName, preSt,
                                                  declType, varDecl->getDeclContext()).getAs<DeclStmt>();
                    }
                    declStmts.push_back(declStmt);
                    if (!isInCond) {
                        forceInsertAfter = true;
                        Expr *declRefExpr = CreateDeclRefExprForVar(
                                dyn_cast<VarDecl>(varDecl)).getAs<DeclRefExpr>();
                        if (declType->isPointerType() != declRefExpr->getType()->isPointerType()) {
                            if (!declType->isPointerType() && declRefExpr->getType()->isPointerType()) {
                                declRefExpr = CreateDeclRefExprForVar(
                                        dyn_cast<VarDecl>(dyn_cast<DeclRefExpr>(declRefExpr)->getDecl())).getAs<DeclRefExpr>();
                                declRefExpr = CreateUnaryOperatorExpr(declRefExpr,
                                                                      clang::UnaryOperatorKind::UO_Deref).getAs<Expr>();//解引用操作符 (*) 的表达式
                            }
                            else {
                                declRefExpr = CreateDeclRefExprForVar(
                                        dyn_cast<VarDecl>(dyn_cast<DeclRefExpr>(declRefExpr)->getDecl())).getAs<DeclRefExpr>();
                                declRefExpr = CreateUnaryOperatorExpr(declRefExpr,
                                                                      clang::UnaryOperatorKind::UO_AddrOf).getAs<Expr>();//创建一个取地址操作符 (&) 的表达式
                            }
                        }
                        binaryOperator = this->createBinaryOperator(declStmt,
                                                                    declRefExpr);
                    } else {/// handle with pointcut appear in for init with declStmt
                        Expr *declRefExpr = CreateDeclRefExprForVar(
                                dyn_cast<VarDecl>(varDecl)).getAs<DeclRefExpr>();
                        if (declType->isPointerType() != declRefExpr->getType()->isPointerType()) {
                            if (!declType->isPointerType() && declRefExpr->getType()->isPointerType()) {
                                declRefExpr = CreateDeclRefExprForVar(
                                        dyn_cast<VarDecl>(dyn_cast<DeclRefExpr>(declRefExpr)->getDecl())).getAs<DeclRefExpr>();
                                declRefExpr = CreateUnaryOperatorExpr(declRefExpr,
                                                                      clang::UnaryOperatorKind::UO_Deref).getAs<Expr>();
                            }
                            else {
                                declRefExpr = CreateDeclRefExprForVar(
                                        dyn_cast<VarDecl>(dyn_cast<DeclRefExpr>(declRefExpr)->getDecl())).getAs<DeclRefExpr>();
                                declRefExpr = CreateUnaryOperatorExpr(declRefExpr,
                                                                      clang::UnaryOperatorKind::UO_AddrOf).getAs<Expr>();
                            }
                        }
                        clang::Expr *implicitCastExpr;

                        implicitCastExpr = getImplicitExpr(declRefExpr, clang::CastKind::CK_LValueToRValue,
                                                           dyn_cast<VarDecl>(
                                                                   declStmt->getSingleDecl())->getType()).getAs<Expr>();

                        varDecl->setInit(implicitCastExpr);
                        binaryOperator = this->createBinaryOperator(declStmt, preSt);
                        forceInsertBefore = true;
                    }
                    binaryOperators.push_back(binaryOperator);
                }
            }
            else if (base.getPointcutType() == ARGS) {
                auto idList = base.getIdentifier();
                for (int i = 0; i < idList.size(); i++) {
                    if (idList[i] == "none")
                        continue;
                    /// transform the actual size

                    declVarName = jp.getAdvice().getCorreParam(idList[i]).paramToString() + varIndex;
                    Expr *argExpr;
                    if (declVarName.find("size") != string::npos) {
                        if(E->isArray())
                            argExpr = E->getArraySize().getValue();
                        else
                            return E;
                    } else {
                        argExpr = E->getInitializer();
                    }
                    /// TODO:no test
                    if (isa<DeclRefExpr>(argExpr))
                        declType = getDeclStmtType(argExpr->IgnoreCasts()->getType().getUnqualifiedType(), jp, base);
                    else
                        declType = argExpr->IgnoreCasts()->getType();

                    if (!checkType(declType, funcDecl))
                        return E;
                    auto declContext = getDeclContext(E);
                    if (declVarName.find("size") != string::npos) {
                        auto sizeofExpr = new(Ctx) UnaryExprOrTypeTraitExpr(UnaryExprOrTypeTrait::UETT_SizeOf,
                                                                            Ctx.CreateTypeSourceInfo(
                                                                                    E->getType()->getPointeeType()),
                                                                            argExpr->getType(), argExpr->getBeginLoc(),
                                                                            argExpr->getEndLoc());

                        auto *fpOptionsOverride = new clang::FPOptionsOverride();
                        auto sizeExpr = clang::BinaryOperator::Create(Ctx, argExpr, sizeofExpr,
                                                                      BinaryOperatorKind::BO_Mul, Ctx.UnsignedLongTy,
                                                                      clang::ExprValueKind::RVALUE,
                                                                      clang::ExprObjectKind::OK_Ordinary,
                                                                      SourceLocation(),
                                                                      *fpOptionsOverride);
                        auto implicitCast = getImplicitExpr(sizeExpr, CastKind::CK_IntegralCast,
                                                            declType).getAs<Expr>();
                        declStmt = CreateDeclStmt(declVarName, implicitCast,
                                                  declType, declContext, true).getAs<DeclStmt>();
                    } else {
                        declStmt = CreateDeclStmt(declVarName, argExpr,
                                                  declType, declContext, true).getAs<DeclStmt>();
                    }

                    declStmts.push_back(declStmt);
                }
            }
            else if (base.getPointcutType() == HOLDLOCK) {
                string mutexName = base.getIdentifier()[0];
                VarDecl *varDecl = this->getMutexDecl(mutexName);
                if(varDecl) {
                    auto additionExpr = CreateDeclRefExprForVar(varDecl).getAs<DeclRefExpr>();
                    auto unoperatorExpr = CreateUnaryOperatorExpr(additionExpr,
                                                                  clang::UnaryOperatorKind::UO_AddrOf).getAs<Expr>();
                    auto declContext = this->getDeclContext(E);
                    string varName = "hd_mutex";
                    DeclStmt *declStmt = this->CreateDeclStmt(varName + this->env.getVarIndex(), unoperatorExpr,
                                                              Ctx.getPointerType(additionExpr->getType()),
                                                              declContext, true).getAs<DeclStmt>();
                    declStmts.push_back(declStmt);
                }
            }
        }
    }
    callExpr = CreateCallExpr(declStmts, funcDecl, additionalArgs, E);
    std::vector<DeclStmt *> localDeclStmts;
    for (auto it = declStmts.begin(); it != declStmts.end(); it++) {
        if (dyn_cast_or_null<VarDecl>((*it)->getSingleDecl())->isLocalVarDecl()) {
            localDeclStmts.push_back(*it);
        }
    }

    if (isRetain)//在main函数的外面
    {
        vector<Stmt*> allStmts;
        for(auto stmt:declStmts)
        {
            allStmts.push_back(stmt);
        };
        for(auto binary:binaryOperators)
        {
            allStmts.push_back(binary);
        };
        if(callExpr)
            allStmts.push_back(callExpr);
        this->addRetainStmts(allStmts);
        this->isRetain=false;
        return E;
    }

    if (this->isInsertLoopOnly) {
        vector<Stmt *> sts;
        for (auto _declStmt: localDeclStmts)
            sts.push_back(_declStmt);
        for (auto binary: binaryOperators)
            sts.push_back(binary);
        auto flag = this->setBodyInCond(parentStmt, sts, callExpr);
        assert(flag && "Wrong happens in pointcut in forStmt inc or cond in doStmt!\n");
        binaryOperators.clear();
        callExpr = nullptr;
        this->isInsertLoopOnly = false;
        return E;
    }
    if (jp.getAdvice().getAdviceType() == AROUND)
        insertOrignSt = false;
    clang::CompoundStmt *newCompound = InsertToBody(constructExprParent, localDeclStmts, binaryOperators,
                                                    callExpr, parentStmt,
                                                    jp.getAdvice().getAdviceType(), insertOrignSt, forceInsertAfter,
                                                    forceInsertBefore);

    if (!this->setCompoundStmt(parentStmt, constructExprParent, newCompound))
        llvm::errs() << "modify Compound failed!" << "\n";
    this->isInCond = false;
    if (this->isInsertToLoop) {//循环里外都插
        vector<Stmt *> sts;
//        for(auto decl:localDeclStmts)
//            sts.push_back(decl);
        for (auto binary: binaryOperatorForLoop)
            sts.push_back(binary);
        auto flag = this->setBodyInCond(parentStmt, sts, callExpr);
        assert(flag && "Wrong happens in pointcut in loop cond !\n");
        this->isInsertToLoop = false;
    }
    return E;
}

ExprResult CXXAstTransform::TransformDeleteExpr(CXXDeleteExpr *E, BasePointcut &base, JointPoint &jp) {
    this->isInCond = false;
    this->isInsertToLoop = false;
    this->isInsertLoopOnly = false;
    auto deleteExprParent = this->getCompoundParent(E);
    if (deleteExprParent == nullptr)
        return E;
    Stmt *parentStmt = this->getParentStmt(E);
    if (isa<ReturnStmt>(deleteExprParent)) {
        parentStmt = deleteExprParent;
        deleteExprParent = const_cast<Stmt *>( asContext.getParents(*deleteExprParent)[0].get<Stmt>());
    }
    std::vector<clang::Stmt *> stmts;
    string declVarName;
    string varIndex;
    DeclStmt *declStmt;
    CallExpr *callExpr;
    BinaryOperator *binaryOperator;
    vector<Expr *> additionalArgs;
    bool insertOrignSt = true;
    bool forceInsertAfter = false;
    bool forceInsertBefore = false;
    string calleeName = jp.getCallRVCName();
    /// get the ast node of *RVC.h file
    auto *funcDecl = getOrCreateFuncDecl(calleeName, jp.getAdvice().getParam());
    auto declType = E->getType();
    vector<DeclStmt *> declStmts;
    vector<BinaryOperator *> binaryOperators;
    vector<BinaryOperator *> binaryOperatorForLoop;
    varIndex = this->env.getVarIndex();
    for (auto orPointcut: jp.getPoincut().getOrPointcuts()) {
        auto basePointcuts = orPointcut.getBasePointcuts();
        for (auto base: basePointcuts) {
            if (base.getPointcutType() == ARGS) {
                auto idList = base.getIdentifier();
                auto argExpr = E->getArgument()->IgnoreCasts();
                declVarName = jp.getAdvice().getCorreParam(idList[0]).paramToString() + varIndex;
                if (isa<DeclRefExpr>(argExpr))
                    declType = getDeclStmtType(argExpr->getType().getUnqualifiedType(), jp, base);
                else
                    declType = argExpr->getType().getUnqualifiedType();
                declStmt = CreateDeclStmt(declVarName, E->getArgument(),
                                          declType).getAs<DeclStmt>();
                binaryOperator = this->createBinaryOperator(declStmt, E->getArgument());
                binaryOperators.push_back(binaryOperator);
                declStmts.push_back(declStmt);
                /// deal with the pointcut type is result
            } else if (base.getPointcutType() == HOLDLOCK) {
                string mutexName = base.getIdentifier()[0];
                VarDecl *varDecl = this->getMutexDecl(mutexName);
                if(varDecl) {
                    auto additionExpr = CreateDeclRefExprForVar(varDecl).getAs<DeclRefExpr>();
                    auto unoperatorExpr = CreateUnaryOperatorExpr(additionExpr,
                                                                  clang::UnaryOperatorKind::UO_AddrOf).getAs<Expr>();
                    auto declContext = this->getDeclContext(E);
                    string varName = "hd_mutex";
                    DeclStmt *declStmt = this->CreateDeclStmt(varName + this->env.getVarIndex(), unoperatorExpr,
                                                              Ctx.getPointerType(additionExpr->getType()),
                                                              declContext, true).getAs<DeclStmt>();
                    declStmts.push_back(declStmt);
                }
            }
        }
    }
    callExpr = CreateCallExpr(declStmts, funcDecl, additionalArgs, E);
    // get the local declStmt
    std::vector<DeclStmt *> localDeclStmts;
    for (auto it = declStmts.begin(); it != declStmts.end(); it++) {
        if (dyn_cast_or_null<VarDecl>((*it)->getSingleDecl())->isLocalVarDecl()) {
            localDeclStmts.push_back(*it);
        }
    }
    if (jp.getAdvice().getAdviceType() == AROUND)
        insertOrignSt = false;
    clang::CompoundStmt *newCompound = InsertToBody(deleteExprParent, localDeclStmts, binaryOperators,
                                                    callExpr, parentStmt,
                                                    jp.getAdvice().getAdviceType(), insertOrignSt, forceInsertAfter,
                                                    forceInsertBefore);

    if (!this->setCompoundStmt(parentStmt, deleteExprParent, newCompound))
        llvm::errs() << "modify Compound failed!" << "\n";
    this->isInCond = false;
    return E;
}

///  transform a FuncDecl
/// in this method we need to build a new declStmt 、binaryStmt and callExpr
/// and we need to add the new nodes to compoundParent
/// deal with funcDecl for two pointcut type : Args or Result
DeclResult CXXAstTransform::TransformFuncDecl(FunctionDecl *funcDecl, BasePointcut &base, JointPoint &jp) {
    std::vector<clang::Stmt *> stmts;
    auto argCount = funcDecl->getNumParams();
    string declVarName;
    string varIndex;
    DeclStmt *declStmt;
    CallExpr *callExpr;
    BinaryOperator *binaryOperator;
    DeclRefExpr *declRefExpr;
    string calleeName = jp.getCallRVCName();
    auto *insertFuncDecl = getOrCreateFuncDecl(calleeName, jp.getAdvice().getParam());
    vector<DeclStmt *> declStmts;
    vector<BinaryOperator *> binaryOperators;
    vector<Expr *> additionalArgs;
    QualType declType;
    /// deal with pointcut type is args
    /// ARGS before:add code to the front of func
    /// ARGS after:? not recommend
    /// RESULT before:add code to before the return ,not recommend
    /// RESULT after: replace all original code by RVC code ,not recommend

    if (base.getPointcutType() == ARGS) {
        auto idList = base.getIdentifier();
        for (int i = 0; i < idList.size(); i++) {
            assert(i <= argCount && "id index in ARGS out of range of CallExpr.");
            if (idList[i] == "none")
                continue;
            auto paramDecl = funcDecl->getParamDecl(i);
            varIndex = this->env.getVarIndex();
            declVarName = jp.getAdvice().getCorreParam(idList[i]).paramToString() + varIndex;
            declRefExpr = this->CreateDeclRefExprForVar(paramDecl).getAs<DeclRefExpr>();
            declType = declRefExpr->getType().getUnqualifiedType();
            if (!checkType(declType, funcDecl))
                return funcDecl;
            if (declType->isPointerType()) {
                declStmt = CreateDeclStmt(declVarName, declRefExpr, declType,
                                          paramDecl->getDeclContext()).getAs<DeclStmt>();
                binaryOperator = this->createBinaryOperator(declStmt, declRefExpr);
                binaryOperators.push_back(binaryOperator);
            } else {
                declStmt = CreateDeclStmt(declVarName, declRefExpr,
                                          declType.getUnqualifiedType(), nullptr, true).getAs<DeclStmt>();
                binaryOperator = this->createBinaryOperator(declStmt, declRefExpr);
            }
            declStmts.push_back(declStmt);
        }
        callExpr = CreateCallExpr(declStmts, insertFuncDecl, additionalArgs, nullptr, funcDecl);
        if (jp.getAdvice().getAdviceType() == BEFORE) {

            auto newCompound = this->InsertToBody(funcDecl->getBody(), declStmts,
                                                  binaryOperators, callExpr);
            funcDecl->setBody(newCompound);
            asContext.updateParentMap(newCompound, DynTypedNode::create(*funcDecl));
        } else {
            for (auto _declStmt: declStmts)
                stmts.push_back(_declStmt);
            for (auto binary: binaryOperators)
                stmts.push_back(binary);
            stmts.push_back(callExpr);
            ArrayRef<clang::Stmt *> fd(stmts);
            clang::CompoundStmt *newCompound =  CompoundStmt_Create(Ctx, fd,*new clang::FPOptionsOverride(),
                                                                             clang::SourceLocation(),
                                                                             clang::SourceLocation());
            funcDecl->setBody(newCompound);
            asContext.updateParentMap(newCompound, DynTypedNode::create(*funcDecl));
        }

    } else if (base.getPointcutType() == RESULT) {/// deal with pointcut type is result
        auto body = funcDecl->getBody();
        StmtIterator sit;
        ReturnStmt *rtStmt;

        for (sit = body->children().begin(); sit != body->children().end(); sit++) {
            auto st = (*sit);
            if (st->getStmtClass() == Stmt::ReturnStmtClass) {
                rtStmt = dyn_cast<ReturnStmt>(st);
                if (jp.getAdvice().getAdviceType() == BEFORE)
                    this->TransformReturnStmt(rtStmt, base, jp);
                else {
                    varIndex = this->env.getVarIndex();
                    declVarName = jp.getAdvice().getParam().at(0).paramToString() + varIndex;
                    declType = rtStmt->getRetValue()->getType().getUnqualifiedType();
                    if (!checkType(declType, funcDecl))
                        return funcDecl;
                    if (declType->isPointerType()) {
                        declStmt = CreateDeclStmt(declVarName, rtStmt->getRetValue(), declType).getAs<DeclStmt>();
                        binaryOperator = this->createBinaryOperator(declStmt, rtStmt->getRetValue());
                        binaryOperators.push_back(binaryOperator);
                    } else {
                        declStmt = CreateDeclStmt(declVarName, rtStmt->getRetValue(),
                                                  declType.getUnqualifiedType(), nullptr, true).getAs<DeclStmt>();
                        binaryOperator = this->createBinaryOperator(declStmt, declRefExpr);
                    }
                    declStmts.push_back(declStmt);
                    callExpr = CreateCallExpr(declStmts, insertFuncDecl, additionalArgs, nullptr, funcDecl);
                    rtStmt->setRetValue(this->CreateDeclRefExprForVar(
                            dyn_cast<VarDecl>(declStmt->getSingleDecl())).getAs<DeclRefExpr>());
                    if (dyn_cast<VarDecl>(declStmt->getSingleDecl())->isLocalVarDecl())
                        stmts.push_back(declStmt);
                    stmts.push_back(binaryOperator);
                    stmts.push_back(callExpr);
                    stmts.push_back(rtStmt);
                    ArrayRef<clang::Stmt *> fd(stmts);
                    clang::CompoundStmt *newCompound = CompoundStmt_Create(Ctx, fd,*new clang::FPOptionsOverride(),
                                                                                     clang::SourceLocation(),
                                                                                     clang::SourceLocation());
                    funcDecl->setBody(newCompound);
                    asContext.updateParentMap(newCompound, DynTypedNode::create(*funcDecl));
                    break;
                }

            }
        }
    }

    return funcDecl;
}

///todo:test with in forStmt
ExprResult CXXAstTransform::TransformMemberExpr(MemberExpr *memberExpr, BasePointcut &base, JointPoint &jp) {
    this->isInCond = false;
    this->isInsertToLoop = false;
    this->isInsertLoopOnly = false;
    auto memberExprParent = this->getCompoundParent(memberExpr);
    if (memberExprParent == nullptr)
        return memberExpr;
    // Skip unevaluated contexts (sizeof/alignof/_Alignof/decltype/noexcept):
    // MemberExpr::isNonOdrUse() only carries the bit for static members, so
    // also check the base DeclRefExpr which Sema marks NOUR_Unevaluated
    // regardless. Reusing such a DRE as a DeclStmt initializer trips CodeGen.
    if (auto *baseDRE = dyn_cast<DeclRefExpr>(memberExpr->getBase()->IgnoreCasts())) {
        if (baseDRE->isNonOdrUse() == NOUR_Unevaluated)
            return memberExpr;
    }
    Stmt *parentStmt = this->getParentStmt(memberExpr);
    /// deal with deref pointcut in return stmt
    if (isa<ReturnStmt>(memberExprParent)) {
        parentStmt = memberExprParent;
        memberExprParent = const_cast<Stmt *>( asContext.getParents(*memberExprParent)[0].get<Stmt>());
    }
    std::vector<clang::Stmt *> stmts;
    string declVarName;
    string varIndex;
    DeclStmt *declStmt = nullptr;
    CallExpr *callExpr = nullptr;
    CStyleCastExpr *castExpr = nullptr;
    BinaryOperator *binaryOperator = nullptr;
    bool insertOrignSt = true;
    bool forceInsertAfter = false;
    bool forceInsertBefore = false;
    string calleeName = jp.getCallRVCName();
    /// get the ast node of *RVC.h file
    auto *funcDecl = getOrCreateFuncDecl(calleeName, jp.getAdvice().getParam());
    vector<DeclStmt *> declStmts;
    vector<BinaryOperator *> binaryOperators;
    vector<Expr *> additionalArgs;
    varIndex = this->env.getVarIndex();
    declVarName = jp.getAdvice().getParam().at(0).paramToString() + varIndex;
    Expr *member = memberExpr->getBase();
    if (isa<ExplicitCastExpr>(member))
        member = dyn_cast<ExplicitCastExpr>(member)->getSubExpr();
    if (isa<CallExpr>(member->IgnoreCasts()->IgnoreParens()) ||
        isa<UnaryOperator>((member->IgnoreCasts()->IgnoreParens()))
        || isa<VAArgExpr>((member->IgnoreCasts()->IgnoreParens())) ||
        isa<CXXNewExpr>(member->IgnoreCasts()->IgnoreParens()))
        return memberExpr;
    auto typeString = member->getType().getUnqualifiedType().getAsString();
    if (typeString.find("(") != string::npos)
        return memberExpr;
    declStmt = CreateDeclStmt(declVarName, member, member->getType().getUnqualifiedType()).getAs<DeclStmt>();

    vector<BinaryOperator *> binaryOperatorForLoop;

    if (this->isInsertToLoop && isa<ForStmt>(parentStmt)) {
        auto forStmt = dyn_cast<ForStmt>(parentStmt);
        auto init = forStmt->getInit();
        if (init == nullptr) {///deal with for(;e->a==10;) give up instrumentation
            binaryOperator = this->createBinaryOperator(declStmt, member);
        } else if (isa<DeclStmt>(init)) {/// deal with for(pointer *e=E->row;e->a==10;)
            forceInsertBefore = true;
            VarDecl *varDecl;
            if (dyn_cast<DeclStmt>(init)->isSingleDecl()) {
                varDecl = dyn_cast<VarDecl>(dyn_cast<DeclStmt>(init)->getSingleDecl());
                auto expr = this->getDeclRefFromMemberOrArray(memberExpr);
                if (expr) {
                    DeclRefExpr *_declRefExpr = nullptr;
                    if (isa<DeclRefExpr>(expr))
                        _declRefExpr = dyn_cast_or_null<DeclRefExpr>(expr);
                    if (_declRefExpr) {
                        if (_declRefExpr->getNameInfo().getAsString() == varDecl->getNameAsString() &&
                            varDecl->hasInit()) {
                            auto initExpr = varDecl->getInit();
                            binaryOperator = this->createBinaryOperator(declStmt, initExpr);
                            if (isa<CallExpr>(initExpr->IgnoreCasts())) {

//                            auto innerParent = const_cast<Stmt *>(asContext.getParents(*initExpr)[0].get<Stmt>());
//                            if (isa<CStyleCastExpr>(innerParent))
//                                castExpr = dyn_cast<CStyleCastExpr>(innerParent);
//                            if (castExpr) {
//                                castExpr->setSubExpr(CreateDeclRefExprForVar(
//                                        dyn_cast<VarDecl>(declStmt->getSingleDecl())).getAs<DeclRefExpr>());
//                            } else {
                                varDecl->setInit(CreateDeclRefExprForVar(
                                        dyn_cast<VarDecl>(declStmt->getSingleDecl())).getAs<DeclRefExpr>());
                            }
                        } else
                            binaryOperator = this->createBinaryOperator(declStmt, member);
                    } else {
                        binaryOperator = this->createBinaryOperator(declStmt, member);
                    }
                } else
                    binaryOperator = this->createBinaryOperator(declStmt, member);
            } else {
                auto declRefExpr = dyn_cast_or_null<DeclRefExpr>(
                        memberExpr->getBase()->IgnoreCasts()->IgnoreParens());
                for (auto decl = declStmt->decl_begin(); decl != declStmt->decl_end(); decl++) {
                    if (isa<VarDecl>(*decl)) {
                        varDecl = dyn_cast<VarDecl>(*decl);
                        if (declRefExpr) {
                            if (declRefExpr->getNameInfo().getAsString() == varDecl->getNameAsString() &&
                                varDecl->hasInit()) {
                                auto initExpr = varDecl->getInit();
                                binaryOperator = this->createBinaryOperator(declStmt, initExpr);
                                if (isa<CallExpr>(initExpr->IgnoreCasts())) {
//                                    auto innerParent = const_cast<Stmt *>(asContext.getParents(
//                                            *initExpr)[0].get<Stmt>());
//                                    if (isa<CStyleCastExpr>(innerParent))
//                                        castExpr = dyn_cast<CStyleCastExpr>(innerParent);
//                                    if (castExpr) {
//                                        castExpr->setSubExpr(CreateDeclRefExprForVar(
//                                                dyn_cast<VarDecl>(declStmt->getSingleDecl())).getAs<DeclRefExpr>());
//                                    } else {
                                    varDecl->setInit(CreateDeclRefExprForVar(
                                            dyn_cast<VarDecl>(declStmt->getSingleDecl())).getAs<DeclRefExpr>());
                                }
                                break;
                            }
                        } else
                            binaryOperator = this->createBinaryOperator(declStmt, member);
                    }
                }
                if (!binaryOperator)
                    binaryOperator = this->createBinaryOperator(declStmt, member);
            }
        } else if (isa<BinaryOperator>(init)) {/// deal with/// deal with for(e=E->row;e->a==10;)
            auto lhs = dyn_cast<BinaryOperator>(init)->getLHS()->IgnoreCasts();
            if (isa<DeclRefExpr>(lhs)) {
                auto declRefExpr = dyn_cast_or_null<DeclRefExpr>(
                        memberExpr->getBase()->IgnoreCasts()->IgnoreParens());
                auto lhsDeclRefExpr = dyn_cast<DeclRefExpr>(lhs);
                if (declRefExpr) {/// TODO: deal with :p+=3
                    if (declRefExpr->getNameInfo().getAsString() == lhsDeclRefExpr->getNameInfo().getAsString()) {
                        if (isa<CompoundAssignOperator>(init)) {
                            auto compoundAssignOperator = dyn_cast<CompoundAssignOperator>(init);
                            /// cast compoundAssign operator to binary operator
                            unsigned opCode = static_cast<BinaryOperatorKind>(compoundAssignOperator->getOpcode() - 20);
                            auto binaryOperator_rhs = this->createBinaryOperator(compoundAssignOperator->getLHS(),
                                                                                 compoundAssignOperator->getRHS(),
                                                                                 static_cast<BinaryOperatorKind>(opCode),
                                                                                 Ctx.VoidTy);
                            binaryOperator = this->createBinaryOperator(declStmt, binaryOperator_rhs);
                        } else if (
                                dyn_cast<BinaryOperator>(init)->getRHS()->IgnoreCasts()->getType().getAsString().find(
                                        '*') != string::npos) {

                            auto initExpr = dyn_cast<BinaryOperator>(init)->getRHS();
                            binaryOperator = this->createBinaryOperator(declStmt, initExpr);
                            if (isa<CallExpr>(initExpr)) {
//                                auto innerParent = const_cast<Stmt *>(asContext.getParents(*initExpr)[0].get<Stmt>());
//                                if (isa<CStyleCastExpr>(innerParent))
//                                    castExpr = dyn_cast<CStyleCastExpr>(innerParent);
//                                if (castExpr) {
//                                    castExpr->setSubExpr(CreateDeclRefExprForVar(
//                                            dyn_cast<VarDecl>(declStmt->getSingleDecl())).getAs<DeclRefExpr>());
//                                } else {
                                dyn_cast<BinaryOperator>(init)->setRHS(CreateDeclRefExprForVar(
                                        dyn_cast<VarDecl>(declStmt->getSingleDecl())).getAs<DeclRefExpr>());
                            }
                        } else
                            binaryOperator = this->createBinaryOperator(declStmt, member);
                    } else
                        binaryOperator = this->createBinaryOperator(declStmt, member);
                } else
                    binaryOperator = this->createBinaryOperator(declStmt, member);
            } else
                binaryOperator = this->createBinaryOperator(declStmt, member);
        } else
            binaryOperator = this->createBinaryOperator(declStmt, member);
        binaryOperators.push_back(binaryOperator);
        binaryOperator = this->createBinaryOperator(declStmt, member);
        binaryOperatorForLoop.push_back(binaryOperator);
    } else {
        if (!binaryOperator)
            binaryOperator = this->createBinaryOperator(declStmt, member);
        binaryOperators.push_back(binaryOperator);
        if (isInsertToLoop)
            binaryOperatorForLoop.push_back(binaryOperator);
    }
    declStmts.push_back(declStmt);
    /// handle TARGET in deref pointer
    for (auto orPointcut: jp.getPoincut().getOrPointcuts()) {
        auto basePointcuts = orPointcut.getBasePointcuts();
        for (auto base: basePointcuts) {
            if (base.getPointcutType() == TARGET) {
                auto idList = base.getIdentifier();
                auto declVarName = jp.getAdvice().getCorreParam(idList[0]).paramToString() + varIndex;

                auto pointeree_type = getDeclStmtType(memberExpr->getType().getUnqualifiedType(), jp, base);
                Expr *pointeree_expr = memberExpr->IgnoreCasts();
                if (pointeree_type->isPointerType() != memberExpr->getType()->isPointerType()) {
                    if (!pointeree_type->isPointerType() && memberExpr->getType()->isPointerType())
                        pointeree_expr = CreateUnaryOperatorExpr(memberExpr,
                                                                 clang::UnaryOperatorKind::UO_Deref).getAs<Expr>();
                    else
                        pointeree_expr = CreateUnaryOperatorExpr(memberExpr,
                                                                 clang::UnaryOperatorKind::UO_AddrOf).getAs<Expr>();
                }
                auto declContext = getDeclContext(memberExpr);

                auto pointeree_declStmt = CreateDeclStmt(declVarName, pointeree_expr,
                                                         pointeree_type, declContext).getAs<DeclStmt>();
                auto pointeree_binaryOperator = this->createBinaryOperator(pointeree_declStmt,
                                                                           pointeree_expr);
                binaryOperators.push_back(pointeree_binaryOperator);
                if (isInsertToLoop)
                    binaryOperatorForLoop.push_back(pointeree_binaryOperator);
                declStmts.push_back(pointeree_declStmt);
            } else if (base.getPointcutType() == HOLDLOCK) {
                string mutexName = base.getIdentifier()[0];
                VarDecl *varDecl = this->getMutexDecl(mutexName);
                if(varDecl) {
                    auto additionExpr = CreateDeclRefExprForVar(varDecl).getAs<DeclRefExpr>();
                    auto unoperatorExpr = CreateUnaryOperatorExpr(additionExpr,
                                                                  clang::UnaryOperatorKind::UO_AddrOf).getAs<Expr>();
                    auto declContext = this->getDeclContext(memberExpr);
                    string varName = "hd_mutex";
                    DeclStmt *declStmt = this->CreateDeclStmt(varName + this->env.getVarIndex(), unoperatorExpr,
                                                              Ctx.getPointerType(additionExpr->getType()),
                                                              declContext, true).getAs<DeclStmt>();
                    declStmts.push_back(declStmt);
                }
            }
        }
    }


    callExpr = CreateCallExpr(declStmts, funcDecl, additionalArgs, memberExpr);
    if (isa<DeclStmt>(parentStmt)) {
        VarDecl *varDecl;
        auto expr = this->getDeclRefFromMemberOrArray(memberExpr);
        if (expr) {
            DeclRefExpr *_declRefExpr = nullptr;
            if (isa<DeclRefExpr>(expr))
                _declRefExpr = dyn_cast_or_null<DeclRefExpr>(expr);
            auto parentDeclStmt = dyn_cast<DeclStmt>(parentStmt);
            if (_declRefExpr) {
                if (parentDeclStmt->isSingleDecl()) {
                    varDecl = dyn_cast<VarDecl>(parentDeclStmt->getSingleDecl());
                    if (varDecl->getNameAsString() == _declRefExpr->getNameInfo().getAsString()) {
                        forceInsertAfter = true;
                    }
                } else {
                    for (auto decl = parentDeclStmt->decl_begin(); decl != parentDeclStmt->decl_end(); decl++) {
                        if (isa<VarDecl>(*decl)) {
                            varDecl = dyn_cast<VarDecl>(*decl);
                            if (varDecl->getNameAsString() == _declRefExpr->getNameInfo().getAsString()) {
                                forceInsertAfter = true;
                                break;
                            }
                        }
                    }
                }
            }
        }
    }
    std::vector<DeclStmt *> localDeclStmts;
    for (auto it = declStmts.begin(); it != declStmts.end(); it++) {
        if (dyn_cast_or_null<VarDecl>((*it)->getSingleDecl())->isLocalVarDecl()) {
            localDeclStmts.push_back(*it);
        }
    }
    if (this->isInsertLoopOnly) {
        vector<Stmt *> sts;
        for (auto _declStmt: localDeclStmts)
            sts.push_back(_declStmt);
        for (auto binary: binaryOperators)
            sts.push_back(binary);
        auto flag = this->setBodyInCond(parentStmt, sts, callExpr);
        assert(flag && "Wrong happens in pointcut in forStmt inc !\n");
        callExpr = nullptr;
        this->isInsertLoopOnly = false;
        return memberExpr;
    }
    if (jp.getAdvice().getAdviceType() == AROUND)
        insertOrignSt = false;
    clang::CompoundStmt *newCompound = InsertToBody(memberExprParent, localDeclStmts, binaryOperators,
                                                    callExpr, parentStmt,
                                                    jp.getAdvice().getAdviceType(), insertOrignSt, forceInsertAfter,
                                                    forceInsertBefore);
    //newCompound->dump();
    if (!this->setCompoundStmt(parentStmt, memberExprParent, newCompound))
        llvm::errs() << "modify Compound failed!" << "\n";
    this->isInCond = false;
    if (this->isInsertToLoop) {
        vector<Stmt *> sts;
//        for (auto _declStmt: declStmts)
//            sts.push_back(_declStmt);
        for (auto binary: binaryOperatorForLoop)
            sts.push_back(binary);
        auto flag = this->setBodyInCond(parentStmt, sts, callExpr);
        assert(flag && "Wrong happens in pointcut in loop cond !\n");
        this->isInsertToLoop = false;
    }
    return memberExpr;
}

/// matched with deref pointcut
/// includes unaryOperator (*)  and ArraySubcriptExpr
/// build new stmt such as:
/// void *key=p;
/// __RVC_UAF_derefPoint();
/// *p++;
ExprResult CXXAstTransform::TransformUnaryOperator(UnaryOperator *unaryOperator, BasePointcut &base, JointPoint &jp) {
    this->isInCond = false;
    this->isInsertToLoop = false;
    this->isInsertLoopOnly = false;
    auto declRefExprParent = this->getCompoundParent(unaryOperator);
    if (declRefExprParent == nullptr)
        return unaryOperator;
    Stmt *parentStmt = this->getParentStmt(unaryOperator);
    /// deal with deref pointcut in return stmt
    if (isa<ReturnStmt>(declRefExprParent)) {
        parentStmt = declRefExprParent;
        declRefExprParent = const_cast<Stmt *>( asContext.getParents(*declRefExprParent)[0].get<Stmt>());
    }
    std::vector<clang::Stmt *> stmts;
    string declVarName;
    string varIndex;
    DeclStmt *declStmt = nullptr;
    CallExpr *callExpr = nullptr;
    CStyleCastExpr *castExpr = nullptr;
    BinaryOperator *binaryOperator = nullptr;
    vector<Expr *> additionalArgs;
    bool insertOrignSt = true;
    bool forceInsertAfter = false;
    bool forceInsertBefore = false;
    string calleeName = jp.getCallRVCName();
    /// get the ast node of *RVC.h file
    auto *funcDecl = getOrCreateFuncDecl(calleeName, jp.getAdvice().getParam());
    vector<DeclStmt *> declStmts;
    vector<BinaryOperator *> binaryOperators;
    varIndex = this->env.getVarIndex();
    declVarName = jp.getAdvice().getParam().at(0).paramToString() + varIndex;

    if (isa<CallExpr>(unaryOperator->getSubExpr()->IgnoreCasts()->IgnoreParens())
        || isa<VAArgExpr>(unaryOperator->getSubExpr()->IgnoreCasts()->IgnoreParens()) ||
        isa<UnaryOperator>(unaryOperator->getSubExpr()->IgnoreCasts()->IgnoreParens())||
        isa<CXXNewExpr>(unaryOperator->getSubExpr()->IgnoreCasts()->IgnoreParens()))
        return unaryOperator;
    auto typeString = unaryOperator->getSubExpr()->getType().getUnqualifiedType().getAsString();
    if (typeString.find("(") != string::npos)
        return unaryOperator;
    Expr *targetExpr;
    if (!isa<ParenExpr>(unaryOperator->getSubExpr()))
        targetExpr = unaryOperator->getSubExpr();
    else
        targetExpr = getDeclRefFromMemberOrArray(unaryOperator);
    if (!targetExpr)
        targetExpr = unaryOperator->getSubExpr();
    declStmt = CreateDeclStmt(declVarName, targetExpr, targetExpr->getType().getUnqualifiedType()).getAs<DeclStmt>();

    vector<BinaryOperator *> binaryOperatorForLoop;
    if (this->isInsertToLoop && isa<ForStmt>(parentStmt)) {
        auto forStmt = dyn_cast<ForStmt>(parentStmt);
        auto init = forStmt->getInit();
        if (init == nullptr) {///deal with for(;e->a==10;) give up instrumentation
            binaryOperator = this->createBinaryOperator(declStmt, unaryOperator->getSubExpr());
        } else if (isa<DeclStmt>(init)) {/// deal with for(pointer *e=E->row;e->a==10;)
            forceInsertBefore = true;
            VarDecl *varDecl;
            auto expr = this->getDeclRefFromMemberOrArray(unaryOperator);
            if (expr) {
                DeclRefExpr *_declRefExpr = nullptr;
                if (isa<DeclRefExpr>(expr))
                    _declRefExpr = dyn_cast_or_null<DeclRefExpr>(expr);
                if (_declRefExpr) {
                    if (dyn_cast<DeclStmt>(init)->isSingleDecl()) {
                        varDecl = dyn_cast<VarDecl>(dyn_cast<DeclStmt>(init)->getSingleDecl());
                        if (_declRefExpr->getNameInfo().getAsString() == varDecl->getNameAsString() &&
                            varDecl->hasInit()) {
                            auto initExpr = varDecl->getInit();
                            binaryOperator = this->createBinaryOperator(declStmt, initExpr);
                            if (isa<CallExpr>(initExpr->IgnoreCasts())) {
//                        auto innerParent = const_cast<Stmt *>(asContext.getParents(*initExpr)[0].get<Stmt>());
//                        if (isa<CStyleCastExpr>(innerParent))
//                            castExpr = dyn_cast<CStyleCastExpr>(innerParent);
//                        if (castExpr) {
//                            castExpr->setSubExpr(CreateDeclRefExprForVar(
//                                    dyn_cast<VarDecl>(declStmt->getSingleDecl())).getAs<DeclRefExpr>());
//                        } else {
                                varDecl->setInit(CreateDeclRefExprForVar(
                                        dyn_cast<VarDecl>(declStmt->getSingleDecl())).getAs<DeclRefExpr>());

                            }
                        } else
                            binaryOperator = this->createBinaryOperator(declStmt, unaryOperator->getSubExpr());
                    } else {
                        for (auto decl = declStmt->decl_begin(); decl != declStmt->decl_end(); decl++) {
                            if (isa<VarDecl>(*decl)) {
                                varDecl = dyn_cast<VarDecl>(*decl);
                                if (_declRefExpr) {
                                    if (_declRefExpr->getNameInfo().getAsString() == varDecl->getNameAsString() &&
                                        varDecl->hasInit()) {
                                        auto initExpr = varDecl->getInit();
                                        binaryOperator = this->createBinaryOperator(declStmt, initExpr);
                                        if (isa<CallExpr>(initExpr->IgnoreCasts())) {
//                                    auto innerParent = const_cast<Stmt *>(asContext.getParents(
//                                            *initExpr)[0].get<Stmt>());
//                                    if (isa<CStyleCastExpr>(innerParent))
//                                        castExpr = dyn_cast<CStyleCastExpr>(innerParent);
//                                    if (castExpr) {
//                                        castExpr->setSubExpr(CreateDeclRefExprForVar(
//                                                dyn_cast<VarDecl>(declStmt->getSingleDecl())).getAs<DeclRefExpr>());
//                                    } else {
                                            varDecl->setInit(CreateDeclRefExprForVar(
                                                    dyn_cast<VarDecl>(declStmt->getSingleDecl())).getAs<DeclRefExpr>());

                                        }
                                        break;
                                    }
                                } else
                                    binaryOperator = this->createBinaryOperator(declStmt, unaryOperator->getSubExpr());
                            }
                        }
                        if (!binaryOperator)
                            binaryOperator = this->createBinaryOperator(declStmt, unaryOperator->getSubExpr());
                    }
                }
            } else
                binaryOperator = this->createBinaryOperator(declStmt, unaryOperator->getSubExpr());
        } else if (isa<BinaryOperator>(init)) {/// deal with/// deal with for(e=E->row;e->a==10;)
            auto lhs = dyn_cast<BinaryOperator>(init)->getLHS()->IgnoreCasts();
            auto rhsExpr = dyn_cast<BinaryOperator>(init)->getRHS()->IgnoreCasts();
            if (isa<DeclRefExpr>(lhs)) {
                auto declRefExpr = dyn_cast_or_null<DeclRefExpr>(
                        unaryOperator->getSubExpr()->IgnoreCasts()->IgnoreParens());
                if (!declRefExpr)
                    return unaryOperator;
                if (declRefExpr) {
                    auto lhsDeclExpr = dyn_cast<DeclRefExpr>(lhs);
                    if (lhsDeclExpr) {
                        if (lhsDeclExpr->getNameInfo().getAsString() == declRefExpr->getNameInfo().getAsString()) {
                            if (isa<CompoundAssignOperator>(init)) {
                                auto compoundAssignOperator = dyn_cast<CompoundAssignOperator>(init);
                                /// cast compoundAssign operator to binary operator
                                unsigned opCode = static_cast<BinaryOperatorKind>(compoundAssignOperator->getOpcode() -
                                                                                  20);
                                auto binaryOperator_rhs = this->createBinaryOperator(compoundAssignOperator->getLHS(),
                                                                                     compoundAssignOperator->getRHS(),
                                                                                     static_cast<BinaryOperatorKind>(opCode),
                                                                                     Ctx.VoidTy);
                                binaryOperator = this->createBinaryOperator(declStmt, binaryOperator_rhs);
                            } else if (
                                    dyn_cast<BinaryOperator>(
                                            init)->getRHS()->IgnoreCasts()->getType().getAsString().find(
                                            '*') != string::npos) {
                                auto initExpr = rhsExpr;
                                binaryOperator = this->createBinaryOperator(declStmt, initExpr);
                                if (isa<CallExpr>(initExpr)) {
//                                auto innerParent = const_cast<Stmt *>(asContext.getParents(*initExpr)[0].get<Stmt>());
//                                if (isa<CStyleCastExpr>(innerParent))
//                                    castExpr = dyn_cast<CStyleCastExpr>(innerParent);
//                                if (castExpr) {
//                                    castExpr->setSubExpr(CreateDeclRefExprForVar(
//                                            dyn_cast<VarDecl>(declStmt->getSingleDecl())).getAs<DeclRefExpr>());
//                                } else {
                                    dyn_cast<BinaryOperator>(init)->setRHS(CreateDeclRefExprForVar(
                                            dyn_cast<VarDecl>(declStmt->getSingleDecl())).getAs<DeclRefExpr>());
                                }
                            } else
                                binaryOperator = this->createBinaryOperator(declStmt, unaryOperator->getSubExpr());
                        } else
                            binaryOperator = this->createBinaryOperator(declStmt, unaryOperator->getSubExpr());
                    }
                } else
                    binaryOperator = this->createBinaryOperator(declStmt, unaryOperator->getSubExpr());
            } else
                binaryOperator = this->createBinaryOperator(declStmt, unaryOperator->getSubExpr());
        } else
            binaryOperator = this->createBinaryOperator(declStmt, unaryOperator->getSubExpr());
        if (!binaryOperator)
            binaryOperator = this->createBinaryOperator(declStmt, unaryOperator->getSubExpr());
        binaryOperators.push_back(binaryOperator);
        binaryOperator = this->createBinaryOperator(declStmt, unaryOperator->getSubExpr());
        binaryOperatorForLoop.push_back(binaryOperator);
    } else {
        if (!binaryOperator)
            binaryOperator = this->createBinaryOperator(declStmt, targetExpr);
        binaryOperators.push_back(binaryOperator);
        if (isInsertToLoop)
            binaryOperatorForLoop.push_back(binaryOperator);
    }

    declStmts.push_back(declStmt);
    /// handle TARGET in deref pointer
    for (auto orPointcut: jp.getPoincut().getOrPointcuts()) {
        auto basePointcuts = orPointcut.getBasePointcuts();
        for (auto base: basePointcuts) {
            if (base.getPointcutType() == TARGET) {
                auto idList = base.getIdentifier();
                auto declVarName = jp.getAdvice().getCorreParam(idList[0]).paramToString() + varIndex;
                auto pointeree_declStmt = CreateDeclStmt(declVarName, unaryOperator->getSubExpr()->IgnoreCasts(),
                                                         unaryOperator->getSubExpr()->IgnoreCasts()->getType().getUnqualifiedType()).getAs<DeclStmt>();

                auto pointeree_binaryOperator = this->createBinaryOperator(pointeree_declStmt,
                                                                           unaryOperator->getSubExpr()->IgnoreCasts());
                binaryOperators.push_back(pointeree_binaryOperator);
                if (isInsertToLoop)
                    binaryOperatorForLoop.push_back(pointeree_binaryOperator);
                declStmts.push_back(pointeree_declStmt);
            } else if (base.getPointcutType() == HOLDLOCK) {
                string mutexName = base.getIdentifier()[0];
                VarDecl *varDecl = this->getMutexDecl(mutexName);
                if(varDecl) {
                    auto additionExpr = CreateDeclRefExprForVar(varDecl).getAs<DeclRefExpr>();
                    auto unoperatorExpr = CreateUnaryOperatorExpr(additionExpr,
                                                                  clang::UnaryOperatorKind::UO_AddrOf).getAs<Expr>();
                    auto declContext = this->getDeclContext(unaryOperator);
                    string varName = "hd_mutex";
                    DeclStmt *declStmt = this->CreateDeclStmt(varName + this->env.getVarIndex(), unoperatorExpr,
                                                              Ctx.getPointerType(additionExpr->getType()),
                                                              declContext, true).getAs<DeclStmt>();
                    declStmts.push_back(declStmt);
                }
            }
        }
    }

    callExpr = CreateCallExpr(declStmts, funcDecl, additionalArgs, unaryOperator);
    if (isa<DeclStmt>(parentStmt)) {
        VarDecl *varDecl;
        auto expr = this->getDeclRefFromMemberOrArray(unaryOperator);
        if (expr) {
            DeclRefExpr *_declRefExpr = nullptr;
            if (isa<DeclRefExpr>(expr))
                _declRefExpr = dyn_cast_or_null<DeclRefExpr>(expr);
            if (_declRefExpr) {
                auto parentDeclStmt = dyn_cast<DeclStmt>(parentStmt);
                if (parentDeclStmt->isSingleDecl()) {
                    varDecl = dyn_cast<VarDecl>(parentDeclStmt->getSingleDecl());
                    if (varDecl->getNameAsString() == _declRefExpr->getNameInfo().getAsString()) {
                        forceInsertAfter = true;
                    }
                } else {
                    for (auto decl = parentDeclStmt->decl_begin(); decl != parentDeclStmt->decl_end(); decl++) {
                        if (isa<VarDecl>(*decl)) {
                            varDecl = dyn_cast<VarDecl>(*decl);
                            if (varDecl->getNameAsString() == _declRefExpr->getNameInfo().getAsString()) {
                                forceInsertAfter = true;
                                break;
                            }
                        }
                    }
                }
            }
        }
    }
    std::vector<DeclStmt *> localDeclStmts;
    for (auto it = declStmts.begin(); it != declStmts.end(); it++) {
        if (dyn_cast_or_null<VarDecl>((*it)->getSingleDecl())->isLocalVarDecl()) {
            localDeclStmts.push_back(*it);
        }
    }
    if (this->isInsertLoopOnly) {
        vector<Stmt *> sts;
        for (auto _declStmt: localDeclStmts)
            sts.push_back(_declStmt);
        for (auto binary: binaryOperators)
            sts.push_back(binary);
        auto flag = this->setBodyInCond(parentStmt, sts, callExpr);
        assert(flag && "Wrong happens in pointcut in forStmt inc or cond in doStmt!\n");
        binaryOperators.clear();
        callExpr = nullptr;
        this->isInsertLoopOnly = false;
        return unaryOperator;
    }
    if (jp.getAdvice().getAdviceType() == AROUND)
        insertOrignSt = false;
    clang::CompoundStmt *newCompound = InsertToBody(declRefExprParent, localDeclStmts, binaryOperators, callExpr,
                                                    parentStmt,
                                                    jp.getAdvice().getAdviceType(), insertOrignSt, forceInsertAfter,
                                                    forceInsertBefore);

    if (!this->setCompoundStmt(parentStmt, declRefExprParent, newCompound))
        llvm::errs() << "modify Compound failed!" << "\n";
    this->isInCond = false;
    if (this->isInsertToLoop) {
        vector<Stmt *> sts;
//        for (auto _declStmt: declStmts)
//            sts.push_back(_declStmt);
        for (auto binary: binaryOperatorForLoop)
            sts.push_back(binary);
        auto flag = this->setBodyInCond(parentStmt, sts, callExpr);
        assert(flag && "Wrong happens in pointcut in loop cond !\n");
        this->isInsertToLoop = false;

    }
    return unaryOperator;
}

ExprResult
CXXAstTransform::TransforArrayExpr(clang::ArraySubscriptExpr *arraySubscriptExpr, BasePointcut &base, JointPoint &jp) {
    this->isInCond = false;
    this->isInsertToLoop = false;
    this->isInsertLoopOnly = false;
    auto arraySubscriptExprParent = this->getCompoundParent(arraySubscriptExpr);
    if (arraySubscriptExprParent == nullptr)
        return arraySubscriptExpr;
    Stmt *parentStmt = this->getParentStmt(arraySubscriptExpr);
    /// deal with deref pointcut in return stmt
    if (isa<ReturnStmt>(arraySubscriptExprParent)) {
        parentStmt = arraySubscriptExprParent;
        arraySubscriptExprParent = const_cast<Stmt *>( asContext.getParents(*arraySubscriptExprParent)[0].get<Stmt>());
    }
    std::vector<clang::Stmt *> stmts;
    string declVarName;
    string varIndex;
    DeclStmt *declStmt = nullptr;
    CallExpr *callExpr = nullptr;
    CStyleCastExpr *castExpr = nullptr;
    BinaryOperator *binaryOperator = nullptr;
    bool insertOrignSt = true;
    bool forceInsertAfter = false;
    bool forceInsertBefore = false;
    string calleeName = jp.getCallRVCName();
    /// get the ast node of *RVC.h file

    auto *funcDecl = getOrCreateFuncDecl(calleeName, jp.getAdvice().getParam());
    vector<DeclStmt *> declStmts;
    vector<BinaryOperator *> binaryOperators;
    vector<Expr *> additionalArgs;
    varIndex = this->env.getVarIndex();
    declVarName = jp.getAdvice().getParam().at(0).paramToString() + varIndex;
    if (isa<CallExpr>(arraySubscriptExpr->getBase()->IgnoreCasts()->IgnoreParens()) ||
        isa<UnaryOperator>((arraySubscriptExpr->getBase()->IgnoreCasts()->IgnoreParens()))
        || isa<VAArgExpr>(arraySubscriptExpr->getBase()->IgnoreCasts()->IgnoreParens()) ||
        isa<CXXNewExpr>(arraySubscriptExpr->getBase()->IgnoreCasts()->IgnoreParens()))
        return arraySubscriptExpr;

    auto typeString = arraySubscriptExpr->getBase()->getType().getUnqualifiedType().getAsString();
    if (typeString.find("(") != string::npos)
        return arraySubscriptExpr;
    declStmt = CreateDeclStmt(declVarName, arraySubscriptExpr->getBase(),
                              arraySubscriptExpr->getBase()->getType().getUnqualifiedType()).getAs<DeclStmt>();

    vector<BinaryOperator *> binaryOperatorForLoop;

    if (this->isInsertToLoop && isa<ForStmt>(parentStmt)) {
        auto forStmt = dyn_cast<ForStmt>(parentStmt);
        auto init = forStmt->getInit();
        if (init == nullptr) {///deal with for(;e->a==10;) give up instrumentation
            binaryOperator = this->createBinaryOperator(declStmt, arraySubscriptExpr->getBase());
        } else if (isa<DeclStmt>(init)) {/// deal with for(pointer *e=E->row;e->a==10;)
            forceInsertBefore = true;
            VarDecl *varDecl;
            auto expr = this->getDeclRefFromMemberOrArray(arraySubscriptExpr);
            if (expr) {
                DeclRefExpr *_declRefExpr = nullptr;
                if (isa<DeclRefExpr>(expr))
                    _declRefExpr = dyn_cast_or_null<DeclRefExpr>(expr);
                if (_declRefExpr) {
                    if (dyn_cast<DeclStmt>(init)->isSingleDecl()) {
                        varDecl = dyn_cast<VarDecl>(dyn_cast<DeclStmt>(init)->getSingleDecl());
                        if (_declRefExpr->getNameInfo().getAsString() == varDecl->getNameAsString() &&
                            varDecl->hasInit()) {
                            auto initExpr = varDecl->getInit();
                            binaryOperator = this->createBinaryOperator(declStmt, initExpr);
                            if (isa<CallExpr>(initExpr->IgnoreCasts())) {
//                            auto innerParent = const_cast<Stmt *>(asContext.getParents(*initExpr)[0].get<Stmt>());
//                            if (isa<CStyleCastExpr>(innerParent))
//                                castExpr = dyn_cast<CStyleCastExpr>(innerParent);
//                            if (castExpr) {
//                                castExpr->setSubExpr(CreateDeclRefExprForVar(
//                                        dyn_cast<VarDecl>(declStmt->getSingleDecl())).getAs<DeclRefExpr>());
//                            } else {
                                varDecl->setInit(CreateDeclRefExprForVar(
                                        dyn_cast<VarDecl>(declStmt->getSingleDecl())).getAs<DeclRefExpr>());
                            }
                        } else
                            binaryOperator = this->createBinaryOperator(declStmt,
                                                                        arraySubscriptExpr->getBase());
                    } else {
                        for (auto decl = declStmt->decl_begin(); decl != declStmt->decl_end(); decl++) {
                            if (isa<VarDecl>(*decl)) {
                                varDecl = dyn_cast<VarDecl>(*decl);
                                if (_declRefExpr->getNameInfo().getAsString() == varDecl->getNameAsString() &&
                                    varDecl->hasInit()) {
                                    auto initExpr = varDecl->getInit();
                                    binaryOperator = this->createBinaryOperator(declStmt, initExpr);
                                    if (isa<CallExpr>(initExpr->IgnoreCasts())) {
//                                    auto innerParent = const_cast<Stmt *>(asContext.getParents(
//                                            *initExpr)[0].get<Stmt>());
//                                    if (isa<CStyleCastExpr>(innerParent))
//                                        castExpr = dyn_cast<CStyleCastExpr>(innerParent);
//                                    if (castExpr) {
//                                        castExpr->setSubExpr(CreateDeclRefExprForVar(
//                                                dyn_cast<VarDecl>(declStmt->getSingleDecl())).getAs<DeclRefExpr>());
//                                    } else {
                                        varDecl->setInit(CreateDeclRefExprForVar(
                                                dyn_cast<VarDecl>(declStmt->getSingleDecl())).getAs<DeclRefExpr>());
                                    }
                                    break;
                                }
                            }
                        }
                    }
                    if (!binaryOperator)
                        binaryOperator = this->createBinaryOperator(declStmt,
                                                                    arraySubscriptExpr->getBase());
                } else {
                    binaryOperator = this->createBinaryOperator(declStmt,
                                                                arraySubscriptExpr->getBase());
                }
            } else
                binaryOperator = this->createBinaryOperator(declStmt, arraySubscriptExpr->getBase());
        } else if (isa<BinaryOperator>(init)) {/// deal with/// deal with for(e=E->row;e->a==10;)
            auto lhs = dyn_cast<BinaryOperator>(init)->getLHS()->IgnoreCasts();
            if (isa<DeclRefExpr>(lhs)) {
                auto declRefExpr = dyn_cast_or_null<DeclRefExpr>(
                        arraySubscriptExpr->getBase()->IgnoreCasts()->IgnoreParens());

                auto lhsDeclRefExpr = dyn_cast<DeclRefExpr>(lhs);
                if (declRefExpr) {
                    if (declRefExpr->getNameInfo().getAsString() == lhsDeclRefExpr->getNameInfo().getAsString()) {
                        if (isa<CompoundAssignOperator>(init)) {
                            auto compoundAssignOperator = dyn_cast<CompoundAssignOperator>(init);
                            /// cast compoundAssign operator to binary operator
                            unsigned opCode = static_cast<BinaryOperatorKind>(compoundAssignOperator->getOpcode() - 20);
                            auto binaryOperator_rhs = this->createBinaryOperator(compoundAssignOperator->getLHS(),
                                                                                 compoundAssignOperator->getRHS(),
                                                                                 static_cast<BinaryOperatorKind>(opCode),
                                                                                 Ctx.VoidTy);
                            binaryOperator = this->createBinaryOperator(declStmt, binaryOperator_rhs);
                        } else if (
                                dyn_cast<BinaryOperator>(init)->getRHS()->IgnoreCasts()->getType().getAsString().find(
                                        '*') != string::npos) {
                            auto initExpr = dyn_cast<BinaryOperator>(init)->getRHS();
                            binaryOperator = this->createBinaryOperator(declStmt, initExpr);
                            if (isa<CallExpr>(initExpr->IgnoreCasts())) {
//                                auto innerParent = const_cast<Stmt *>(asContext.getParents(*initExpr)[0].get<Stmt>());
//                                if (isa<CStyleCastExpr>(innerParent))
//                                    castExpr = dyn_cast<CStyleCastExpr>(innerParent);
//                                if (castExpr) {
//                                    castExpr->setSubExpr(CreateDeclRefExprForVar(
//                                            dyn_cast<VarDecl>(declStmt->getSingleDecl())).getAs<DeclRefExpr>());
//                                } else {
                                dyn_cast<BinaryOperator>(init)->setRHS(CreateDeclRefExprForVar(
                                        dyn_cast<VarDecl>(declStmt->getSingleDecl())).getAs<DeclRefExpr>());
                            }
                        } else
                            binaryOperator = this->createBinaryOperator(declStmt,
                                                                        arraySubscriptExpr->getBase());
                    } else
                        binaryOperator = this->createBinaryOperator(declStmt,
                                                                    arraySubscriptExpr->getBase());
                } else
                    binaryOperator = this->createBinaryOperator(declStmt,
                                                                arraySubscriptExpr->getBase());
            } else
                binaryOperator = this->createBinaryOperator(declStmt, arraySubscriptExpr->getBase());
        } else
            binaryOperator = this->createBinaryOperator(declStmt, arraySubscriptExpr->getBase());
        binaryOperators.push_back(binaryOperator);
        binaryOperator = this->createBinaryOperator(declStmt, arraySubscriptExpr->getBase());
        binaryOperatorForLoop.push_back(binaryOperator);
    } else {
        if (!binaryOperator)
            binaryOperator = this->createBinaryOperator(declStmt, arraySubscriptExpr->getBase());
        binaryOperators.push_back(binaryOperator);
        if (isInsertToLoop)
            binaryOperatorForLoop.push_back(binaryOperator);
    }
    declStmts.push_back(declStmt);

    /// handle TARGET in deref pointer
    for (auto orPointcut: jp.getPoincut().getOrPointcuts()) {
        auto basePointcuts = orPointcut.getBasePointcuts();
        for (auto base: basePointcuts) {
            if (base.getPointcutType() == TARGET) {
                auto idList = base.getIdentifier();
                auto declVarName = jp.getAdvice().getCorreParam(idList[0]).paramToString() + varIndex;

                auto pointeree_type = getDeclStmtType(arraySubscriptExpr->getType().getUnqualifiedType(), jp, base);
                Expr *pointeree_expr = arraySubscriptExpr->IgnoreCasts();
                if (pointeree_type->isPointerType() != arraySubscriptExpr->getType()->isPointerType()) {
                    if (!pointeree_type->isPointerType() && arraySubscriptExpr->getType()->isPointerType())
                        pointeree_expr = CreateUnaryOperatorExpr(arraySubscriptExpr,
                                                                 clang::UnaryOperatorKind::UO_Deref).getAs<Expr>();
                    else
                        pointeree_expr = CreateUnaryOperatorExpr(arraySubscriptExpr,
                                                                 clang::UnaryOperatorKind::UO_AddrOf).getAs<Expr>();
                }
                auto declContext = getDeclContext(arraySubscriptExpr);

                auto pointeree_declStmt = CreateDeclStmt(declVarName, pointeree_expr,
                                                         pointeree_type, declContext).getAs<DeclStmt>();
                auto pointeree_binaryOperator = this->createBinaryOperator(pointeree_declStmt,
                                                                           pointeree_expr);
                binaryOperators.push_back(pointeree_binaryOperator);
                if (isInsertToLoop)
                    binaryOperatorForLoop.push_back(pointeree_binaryOperator);
                declStmts.push_back(pointeree_declStmt);
            } else if (base.getPointcutType() == HOLDLOCK) {
                string mutexName = base.getIdentifier()[0];
                VarDecl *varDecl = this->getMutexDecl(mutexName);
                if(varDecl) {
                    auto additionExpr = CreateDeclRefExprForVar(varDecl).getAs<DeclRefExpr>();
                    auto unoperatorExpr = CreateUnaryOperatorExpr(additionExpr,
                                                                  clang::UnaryOperatorKind::UO_AddrOf).getAs<Expr>();
                    auto declContext = this->getDeclContext(arraySubscriptExpr);
                    string varName = "hd_mutex";
                    DeclStmt *declStmt = this->CreateDeclStmt(varName + this->env.getVarIndex(), unoperatorExpr,
                                                              Ctx.getPointerType(additionExpr->getType()),
                                                              declContext, true).getAs<DeclStmt>();
                    declStmts.push_back(declStmt);
                }
            }
        }
    }
    callExpr = CreateCallExpr(declStmts, funcDecl, additionalArgs, arraySubscriptExpr);

    if (isa<DeclStmt>(parentStmt)) {
        VarDecl *varDecl;
        auto expr = this->getDeclRefFromMemberOrArray(arraySubscriptExpr);
        if (expr) {
            DeclRefExpr *_declRefExpr = nullptr;
            if (isa<DeclRefExpr>(expr))
                _declRefExpr = dyn_cast_or_null<DeclRefExpr>(expr);
            if (_declRefExpr) {
                auto parentDeclStmt = dyn_cast<DeclStmt>(parentStmt);
                if (_declRefExpr) {
                    if (parentDeclStmt->isSingleDecl()) {
                        varDecl = dyn_cast<VarDecl>(parentDeclStmt->getSingleDecl());
                        if (varDecl->getNameAsString() == _declRefExpr->getNameInfo().getAsString()) {
                            forceInsertAfter = true;
                        }
                    } else {
                        for (auto decl = parentDeclStmt->decl_begin(); decl != parentDeclStmt->decl_end(); decl++) {
                            if (isa<VarDecl>(*decl)) {
                                varDecl = dyn_cast<VarDecl>(*decl);
                                if (varDecl->getNameAsString() == _declRefExpr->getNameInfo().getAsString()) {
                                    forceInsertAfter = true;
                                    break;
                                }
                            }
                        }
                    }
                }
            }
        }
    }
    std::vector<DeclStmt *> localDeclStmts;
    for (auto it = declStmts.begin(); it != declStmts.end(); it++) {
        if (dyn_cast_or_null<VarDecl>((*it)->getSingleDecl())->isLocalVarDecl()) {
            localDeclStmts.push_back(*it);
        }
    }
    if (this->isInsertLoopOnly) {
        vector<Stmt *> sts;
        for (auto _declStmt: localDeclStmts)
            sts.push_back(_declStmt);
        for (auto binary: binaryOperators)
            sts.push_back(binary);
        auto flag = this->setBodyInCond(parentStmt, sts, callExpr);
//        arraySubscriptExprParent->dump();
//        parentStmt->dump();
        assert(flag && "Wrong happens in pointcut in forStmt inc and end!\n");
        binaryOperators.clear();
        callExpr = nullptr;
        this->isInsertLoopOnly = false;
        return arraySubscriptExpr;
    }
    if (jp.getAdvice().getAdviceType() == AROUND)
        insertOrignSt = false;

    clang::CompoundStmt *newCompound = InsertToBody(arraySubscriptExprParent, localDeclStmts, binaryOperators,
                                                    callExpr, parentStmt,
                                                    jp.getAdvice().getAdviceType(), insertOrignSt, forceInsertAfter,
                                                    forceInsertBefore);
    if (!this->setCompoundStmt(parentStmt, arraySubscriptExprParent, newCompound))
        llvm::errs() << "modify Compound failed!" << "\n";
    this->isInCond = false;
    if (this->isInsertToLoop) {
        vector<Stmt *> sts;
//        for (auto _declStmt: declStmts)
//            sts.push_back(_declStmt);
        for (auto binary: binaryOperatorForLoop)
            sts.push_back(binary);
        auto flag = this->setBodyInCond(parentStmt, sts, callExpr);

        assert(flag && "Wrong happens in pointcut in loop cond !\n");
        this->isInsertToLoop = false;

    }
    return arraySubscriptExpr;
}

/// set the newCompound be the body of targetStmt for different type
bool CXXAstTransform::setCompoundStmt(Stmt *sourceStmt, Stmt *targetStmt, CompoundStmt *newCompound) {
    // Null guard: getCompoundParent can legitimately return nullptr (TU-level
    // or detached statements); isa<> on a null pointer aborts the frontend
    // (seen on sqlite's amalgamation TU).
    if (!targetStmt || !newCompound)
        return false;
    // Wrap-case guard: InsertToBody may have spliced targetStmt itself into
    // newCompound ("insert before/after the whole statement"). Installing that
    // newCompound as targetStmt's own child (setThen/setBody/...) would create
    // a parent cycle, and every later full-AST traversal (parent-map rebuild)
    // then never terminates — the "compile hangs forever on array-dense files"
    // bug (e.g. zopfli lz77.c, brace-less `if (c) a[i]--;`). Structural check:
    // the cached parent map does not know the freshly built nodes.
    if (targetStmt && newCompound) {
        std::function<bool(Stmt *)> Contains = [&](Stmt *R) -> bool {
            if (!R) return false;
            if (R == targetStmt) return true;
            for (Stmt *C : R->children())
                if (Contains(C)) return true;
            return false;
        };
        if (Contains(newCompound)) {
            // newCompound wraps targetStmt: re-attach it in targetStmt's place
            // in targetStmt's own parent instead.
            auto PList = asContext.getParents(*targetStmt);
            if (PList.empty()) {
                llvm::errs() << "ConcurrentRV: wrapped-insert has no parent to "
                                "reattach to; statement left uninstrumented\n";
                return false;
            }
            if (auto *FD = const_cast<FunctionDecl *>(PList[0].get<FunctionDecl>())) {
                FD->setBody(newCompound);
            } else if (auto *PC = const_cast<CompoundStmt *>(
                           PList[0].get<CompoundStmt>())) {
                // CompoundStmt bodies are immutable: rebuild PC with
                // newCompound in place of targetStmt, then swap the rebuilt
                // compound into PC's own parent (replaceCompoundStmt handles
                // every parent kind).
                std::vector<Stmt *> Body(PC->body_begin(), PC->body_end());
                for (auto &S : Body)
                    if (S == targetStmt) {
                        S = newCompound;
                        break;
                    }
                auto *Rebuilt = CompoundStmt_Create(
                    Ctx, llvm::ArrayRef<Stmt *>(Body), *new clang::FPOptionsOverride(),
                    PC->getBeginLoc(), PC->getEndLoc());
                if (!replaceCompoundStmt(PC, Rebuilt)) {
                    llvm::errs() << "ConcurrentRV: wrapped-insert reattach "
                                    "failed; statement left uninstrumented\n";
                    return false;
                }
            } else if (auto *PS = const_cast<Stmt *>(PList[0].get<Stmt>())) {
                if (auto *IS = dyn_cast<IfStmt>(PS)) {
                    if (IS->getThen() == targetStmt) IS->setThen(newCompound);
                    else if (IS->getElse() == targetStmt) IS->setElse(newCompound);
                    else return false;
                } else if (auto *WS = dyn_cast<WhileStmt>(PS)) {
                    if (WS->getBody() != targetStmt) return false;
                    WS->setBody(newCompound);
                } else if (auto *FS = dyn_cast<ForStmt>(PS)) {
                    if (FS->getBody() != targetStmt) return false;
                    FS->setBody(newCompound);
                } else if (auto *DS = dyn_cast<DoStmt>(PS)) {
                    if (DS->getBody() != targetStmt) return false;
                    DS->setBody(newCompound);
                } else if (auto *SS = dyn_cast<SwitchStmt>(PS)) {
                    if (SS->getBody() != targetStmt) return false;
                    SS->setBody(newCompound);
                } else if (auto *LS = dyn_cast<LabelStmt>(PS)) {
                    if (LS->getSubStmt() != targetStmt) return false;
                    LS->setSubStmt(newCompound);
                } else {
                    return false;
                }
            } else {
                return false;
            }
            asContext.updateParentMap(newCompound, PList[0]);
            Ctx.getParentMapContext().clear();
            asContext.traverseDecl();
            return true;
        }
    }

    if (isa<CompoundStmt>(targetStmt)) {
        return this->replaceCompoundStmt(dyn_cast<CompoundStmt>(targetStmt), newCompound);
    } else {
        if (isa<IfStmt>(targetStmt)) {
            auto ifStmt = dyn_cast<IfStmt>(targetStmt);
            if (ifStmt->hasElseStorage()) {
                if (this->isAncestor(sourceStmt, ifStmt->getElse())) {
                    ifStmt->setElse(newCompound);
                } else {
                    ifStmt->setThen(newCompound);
                }
            } else {
                ifStmt->setThen(newCompound);
            }
        } else if (isa<CaseStmt>(targetStmt)) {
            auto caseStmt = dyn_cast<CaseStmt>(targetStmt);
            caseStmt->setSubStmt(newCompound);
        } else if (isa<DefaultStmt>(targetStmt)) {
            auto defaultStmt = dyn_cast<DefaultStmt>(targetStmt);
            defaultStmt->setSubStmt(newCompound);
        } else if (isa<WhileStmt>(targetStmt)) {
            auto whileStmt = dyn_cast<WhileStmt>(targetStmt);
            whileStmt->setBody(newCompound);
        } else if (isa<ForStmt>(targetStmt)) {
            auto forStmt = dyn_cast<ForStmt>(targetStmt);
            forStmt->setBody(newCompound);
        } else if (isa<DoStmt>(targetStmt)) {
            auto doStmt = dyn_cast<DoStmt>(targetStmt);
            doStmt->setBody(newCompound);
        } else if (isa<LabelStmt>(targetStmt)) {
            auto labelStmt = dyn_cast<LabelStmt>(targetStmt);
            labelStmt->setSubStmt(newCompound);
        } else if (isa<CXXForRangeStmt>(targetStmt)) {
            auto forRangeStmt = dyn_cast<CXXForRangeStmt>(targetStmt);
            forRangeStmt->setBody(newCompound);
        }
        asContext.updateParentMap(newCompound, DynTypedNode::create(*targetStmt));
        /* The compound was replaced: every statement's cached parent entry now
         * points into the OLD (orphaned) compound. Walking up from later match
         * results hits orphaned nodes, getCompoundParent/getParentStmt bail out
         * with nullptr, and the access is SILENTLY left uninstrumented (seen:
         * `pool->curr` in a watcher thread of lock-free-object-pool lost its
         * read event while an isolated probe of the same shape was
         * instrumented). Clear the map so the next getParents() recomputes
         * from the mutated AST. */
        Ctx.getParentMapContext().clear();
        /* Same staleness applies to the plugin's own AspectMapContext parent
         * map: incremental updateParentMap() entries plus orphaned subtrees
         * leave it inconsistent, and repeated rewrites on array-dense files
         * degrade its DenseMap until a lookup probes forever (compile "hang"
         * on zopfli lz77.c). Rebuilding from the mutated AST is cheap (the
         * map only serves this plugin) and always consistent. */
        asContext.traverseDecl();
        return true;
    }
}

/// get the parent stmt of a chid in ast
/// if the parent stmt is compundStmt or caseStmt or DefaultStmt or
/// ReturnStmt or LableStmt then return
/// or not in condition and (IfStmt || DoStmt || WhileStmt || ForStmt)
Stmt *CXXAstTransform::getParentStmt(Stmt *child) {
    auto parents = asContext.getParents(*child);
    if (parents.empty()) return nullptr;   // detached/stale node: bail out gracefully
    Stmt *st = const_cast<Stmt *>(parents[0].get<Stmt>());
    Stmt *preSt = child;
    while (!parents.empty()) {
        Decl *decl = const_cast<Decl *>(parents[0].get<Decl>());
        if (decl) {
            parents = asContext.getParents(*decl);
            if(isa<TranslationUnitDecl>(decl))
                return nullptr;
            /* When the walk crosses a Decl (e.g. CallExpr -> VarDecl for
             * `int *q = get_value(2);`), st is still null because the parent
             * is not a Stmt. Adopt the Decl's own parent if it is a Stmt
             * (typically the enclosing DeclStmt) so the loop keeps climbing
             * instead of breaking on `!st` at the bottom — that early break
             * returned null and silently dropped result() weaving at
             * declaration-init call sites. */
            if (!st && !parents.empty())
                st = const_cast<Stmt *>(parents[0].get<Stmt>());
        }
        else {
            if (isa<CompoundStmt>(st) || isa<CaseStmt>(st) || isa<DefaultStmt>(st) || isa<ReturnStmt>(st) ||
                isa<LabelStmt>(st))
                return preSt;
            else if ((isa<IfStmt>(st) || isa<DoStmt>(st) || isa<WhileStmt>(st) || isa<ForStmt>(st) ||
                      isa<CXXForRangeStmt>(st)) && !isInCond)
                return preSt;
            else if ((isa<IfStmt>(st) || isa<DoStmt>(st) || isa<WhileStmt>(st) || isa<ForStmt>(st) ||
                      isa<SwitchStmt>(st) || isa<CXXForRangeStmt>(st)) && isInCond) {
                // isInCond = false;
//                if (isInsertLoopOnly)
//                    return preSt;
                return st;
            }
            parents = asContext.getParents(*st);
        }
        preSt = st;
        if (parents.empty() || !st) break;   // refetched list empty (orphaned node): stop before [0]
        st = const_cast<Stmt *>(parents[0].get<Stmt>());
    }
    return st;
}

Stmt *CXXAstTransform::getParentStmt2(Stmt *child) {
    auto parents = asContext.getParents(*child);
    if (parents.empty()) return nullptr;   // detached/stale node: bail out gracefully
    Stmt *st = const_cast<Stmt *>(parents[0].get<Stmt>());
    Stmt *preSt = child;
    while (!parents.empty()) {
        Decl *decl = const_cast<Decl *>(parents[0].get<Decl>());
        if (decl) {
            parents = asContext.getParents(*decl);
            if(isa<TranslationUnitDecl>(decl))
                return nullptr;
            /* Same Decl-crossing fix as getParentStmt: adopt the Decl's Stmt
             * parent (the enclosing DeclStmt) instead of breaking on !st. */
            if (!st && !parents.empty())
                st = const_cast<Stmt *>(parents[0].get<Stmt>());
        }
        else {
            if (isa<CompoundStmt>(st) || isa<CaseStmt>(st) || isa<DefaultStmt>(st) || isa<ReturnStmt>(st) ||
                isa<LabelStmt>(st))
                return preSt;
            else if ((isa<IfStmt>(st) || isa<DoStmt>(st) || isa<WhileStmt>(st) || isa<ForStmt>(st) ||
                      isa<CXXForRangeStmt>(st)) && !isInCond)
                return preSt;
            else if ((isa<IfStmt>(st) || isa<DoStmt>(st) || isa<WhileStmt>(st) || isa<ForStmt>(st) ||
                      isa<SwitchStmt>(st) || isa<CXXForRangeStmt>(st)) && isInCond) {
                // isInCond = false;
//                if (isInsertLoopOnly)
//                    return preSt;
                return st;
            }
            parents = asContext.getParents(*st);
        }
        preSt = st;
        if (parents.empty() || !st) break;   // orphaned node: stop before [0]
        st = const_cast<Stmt *>(parents[0].get<Stmt>());
    }
    return st;
}

/// replace the old compound to new compound
bool CXXAstTransform::replaceCompoundStmt(CompoundStmt *oldCompound, CompoundStmt *newCompound) {
    auto ParentList = asContext.getParents(*oldCompound);
    if (ParentList.empty()) {
        // oldCompound is detached (e.g. a previous rewrite already replaced it).
        // Indexing an empty list reads garbage and setBody() through it corrupts
        // the heap — bail out instead.
        return false;
    }
    auto declOrStmtOfCompound = ParentList[0];
    //auto declOrStmtOfCompound2 = Ctx.getParents(*oldCompound)[0];
    auto declOfCompound = const_cast<FunctionDecl *>(declOrStmtOfCompound.get<FunctionDecl>());
    auto stmtOfCompound = const_cast<Stmt *>(declOrStmtOfCompound.get<Stmt>());
   // auto declOfCompound2 = const_cast<FunctionDecl *>(declOrStmtOfCompound2.get<FunctionDecl>());
    //auto stmtOfCompound2 = const_cast<Stmt *>(declOrStmtOfCompound2.get<Stmt>());
    if (declOfCompound) {
        declOfCompound->setBody(newCompound);
        asContext.updateParentMap(newCompound, declOrStmtOfCompound);
        return true;
    } else if (stmtOfCompound) {
        if (isa<IfStmt>(stmtOfCompound)) {
            auto ifStmt = dyn_cast<IfStmt>(stmtOfCompound);
            if (ifStmt->hasElseStorage()) {
                if (ifStmt->getElse() == oldCompound)
                    ifStmt->setElse(newCompound);
                else
                    ifStmt->setThen(newCompound);
            } else {
                ifStmt->setThen(newCompound);
            }
        } else if (isa<WhileStmt>(stmtOfCompound)) {
            auto whileStmt = dyn_cast<WhileStmt>(stmtOfCompound);
            whileStmt->setBody(newCompound);
        } else if (isa<ForStmt>(stmtOfCompound)) {
            auto forStmt = dyn_cast<ForStmt>(stmtOfCompound);
            forStmt->setBody(newCompound);
        } else if (isa<CXXForRangeStmt>(stmtOfCompound)) {
            auto forRangeStmt = dyn_cast<CXXForRangeStmt>(stmtOfCompound);
            forRangeStmt->setBody(newCompound);
        } else if (isa<DoStmt>(stmtOfCompound)) {
            auto doStmt = dyn_cast<DoStmt>(stmtOfCompound);
            doStmt->setBody(newCompound);
        } else if (isa<CaseStmt>(stmtOfCompound)) {
            auto caseStmt = dyn_cast<CaseStmt>(stmtOfCompound);
            caseStmt->setSubStmt(newCompound);
        } else if (isa<DefaultStmt>(stmtOfCompound)) {
            auto defaultStmt = dyn_cast<DefaultStmt>(stmtOfCompound);
            defaultStmt->setSubStmt(newCompound);
        } else if (isa<SwitchStmt>(stmtOfCompound)) {
            auto defaultStmt = dyn_cast<SwitchStmt>(stmtOfCompound);
            defaultStmt->setBody(newCompound);
        } else if (isa<CompoundStmt>(stmtOfCompound)) {
           /* if (isa<CompoundStmt>(declOrStmtOfCompound.get<Stmt>())) {
                auto parentCompoundStmt = const_cast<CompoundStmt *>(declOrStmtOfCompound.get<CompoundStmt>());
                if (oldCompound == parentCompoundStmt) {
                    llvm::errs() << "Equals" << "\n";
                }
            }*/
            auto oldCompoundStmt = const_cast<CompoundStmt *>(declOrStmtOfCompound.get<CompoundStmt>());
               // auto oldCompoundStmt = dyn_cast<CompoundStmt>(stmtOfCompound);
            std::vector<clang::Stmt *> stmts;
            for (auto it = oldCompoundStmt->body_begin(); it != oldCompoundStmt->body_end(); it++) {
                if (*it != oldCompound)
                    stmts.push_back(*it);
                else
                    stmts.push_back(newCompound);
            }
            ArrayRef<clang::Stmt *> fd(stmts);
            clang::CompoundStmt *newCompoundParent = CompoundStmt_Create(Ctx, fd,*new FPOptionsOverride(),
                                                                                 clang::SourceLocation(),
                                                                                 clang::SourceLocation());
            asContext.updateParentMap(newCompound, declOrStmtOfCompound);
            replaceCompoundStmt(oldCompoundStmt, newCompoundParent);
            return true;
        }
        asContext.updateParentMap(newCompound, declOrStmtOfCompound);
        return true;
    }
    asContext.updateParentMap(newCompound, declOrStmtOfCompound);
    return false;
}

///create a new DeclStmt for Assignment
static clang::CastKind pickImplicitCastKind(const clang::QualType &FromType,
                                            const clang::QualType &ToType);

StmtResult CXXAstTransform::CreateDeclStmt(const std::string &varName, clang::Stmt *expr, QualType declType,
                                           DeclContext *declContext, bool isInit) {
    if (!declContext)
        declContext = getDeclContext(expr);
    // Woven locals are fresh copies; getDeclStmtType() may hand out a
    // reference type (lvalue-binding for call args). Declaring them as
    // references binds to cast rvalues — `int &len = (size_t)n;` — which
    // CodeGen rejects ("cannot compile this unexpected cast lvalue yet",
    // e.g. bzip2.c p=malloc((size_t)n)). Always capture by value.
    if (declType->isReferenceType())
        declType = declType.getNonReferenceType();

    clang::Decl *varDecl = clang::VarDecl::Create(
            Ctx,
            declContext,
            clang::SourceLocation(),
            clang::SourceLocation(),
            &IdTable.get(varName),
            declType,
            nullptr,
            clang::SC_None
    );
    if (declContext->isTranslationUnit()) {
        Ctx.getTranslationUnitDecl()->addDecl(varDecl);
    }

    if (isInit) {
        auto tmp = dyn_cast<clang::VarDecl>(varDecl);
        if(expr) {
            if (auto *exprf = llvm::dyn_cast<clang::Expr>(expr)) {
                // The init expr can carry a wider type than declType (e.g. a
                // reused call argument that Sema already cast to size_t while
                // the woven local is declared int). CodeGen then stores 8
                // bytes into a 4-byte stack slot and clobbers the neighbouring
                // local (repro: int*a=malloc(40) with a malloc-registration
                // event). Match Sema: convert the initializer to the var type.
                if (exprf->getType()->isArrayType())
                    exprf = ImplicitCastExpr_Create(
                            Ctx, Ctx.getArrayDecayedType(exprf->getType()),
                            clang::CK_ArrayToPointerDecay, exprf, nullptr,
                            RVALUE, *new FPOptionsOverride());
                if (exprf->getType().getAsString() != declType.getAsString() &&
                    !declType->isReferenceType()) {
                    exprf = ImplicitCastExpr_Create(
                            Ctx, declType,
                            pickImplicitCastKind(exprf->getType(), declType),
                            exprf, nullptr, RVALUE,
                            *new FPOptionsOverride());
                }
                tmp->setInit(exprf);
            }
        }
        //tmp->setInit(expr);
    }
    auto declStmt = new(Ctx) clang::DeclStmt(
            clang::DeclGroupRef::Create(
                    Ctx,
                    &varDecl,
                    1
            ),
            clang::SourceLocation(),
            clang::SourceLocation()
    );

    return declStmt;
}
///create a new DeclStmt
StmtResult CXXAstTransform::CreateDeclStmt(const std::string &varName, clang::Expr *expr, QualType declType,
                                           DeclContext *declContext, bool isInit) {

    if (!declContext)
        declContext = getDeclContext(expr);
    // See the Stmt* overload: woven locals capture by value, never by
    // reference (reference binding to cast rvalues breaks CodeGen).
    if (declType->isReferenceType())
        declType = declType.getNonReferenceType();

    clang::Decl *varDecl = clang::VarDecl::Create(
            Ctx,
            declContext,
            clang::SourceLocation(),
            clang::SourceLocation(),
            &IdTable.get(varName),
            declType,
            nullptr,
            clang::SC_None
    );
    if (declContext->isTranslationUnit()) {
        Ctx.getTranslationUnitDecl()->addDecl(varDecl);
    }

    if (isInit) {
        auto tmp = dyn_cast<clang::VarDecl>(varDecl);
        // Same conversion as above: see the note in the Stmt* overload.
        if (expr && expr->getType()->isArrayType())
            expr = ImplicitCastExpr_Create(
                    Ctx, Ctx.getArrayDecayedType(expr->getType()),
                    clang::CK_ArrayToPointerDecay, expr, nullptr,
                    RVALUE, *new FPOptionsOverride());
        if (expr && expr->getType().getAsString() != declType.getAsString() &&
            !declType->isReferenceType()) {
            expr = ImplicitCastExpr_Create(
                    Ctx, declType,
                    pickImplicitCastKind(expr->getType(), declType),
                    expr, nullptr, RVALUE,
                    *new FPOptionsOverride());
        }
        tmp->setInit(expr);
    }
    auto declStmt = new(Ctx) clang::DeclStmt(
            clang::DeclGroupRef::Create(
                    Ctx,
                    &varDecl,
                    1
            ),
            clang::SourceLocation(),
            clang::SourceLocation()
    );

    return declStmt;
}
/*StmtResult CXXAstTransform::CreateDeclStmt(const std::string &varName, clang::Expr *expr, QualType declType,
                                           DeclContext *declContext, bool isInit) {
    if (!declContext)
        declContext = getDeclContext(expr);

    // 将 declType 强制改为 void* 类型
    QualType voidPtrType = Ctx.getPointerType(Ctx.VoidTy);  // 创建 void* 类型

    clang::Decl *varDecl = clang::VarDecl::Create(
            Ctx,
            declContext,
            clang::SourceLocation(),
            clang::SourceLocation(),
            &IdTable.get(varName),
            voidPtrType,  // 将类型设为 void*
            nullptr,
            clang::SC_None
    );

    if (declContext->isTranslationUnit()) {
        Ctx.getTranslationUnitDecl()->addDecl(varDecl);
    }

    if (isInit) {
        auto tmp = dyn_cast<clang::VarDecl>(varDecl);
        tmp->setInit(expr);
    }

    auto declStmt = new(Ctx) clang::DeclStmt(
            clang::DeclGroupRef::Create(
                    Ctx,
                    &varDecl,
                    1
            ),
            clang::SourceLocation(),
            clang::SourceLocation()
    );

    return declStmt;
}*/





/// create a DeclRefExpr node for func
ExprResult CXXAstTransform::CreateDeclRefExprForFunc(clang::FunctionDecl *func) {
    clang::Expr *declRefExprForFunc = new(Ctx) clang::DeclRefExpr(
            Ctx,
            dyn_cast<clang::ValueDecl>(func),
            false,
            func->getType().getNonReferenceType(),
            clang::ExprValueKind::VK_LValue,
            clang::SourceLocation()
    );
    return declRefExprForFunc;
}

/// create a DeclRefExpr for var
ExprResult CXXAstTransform::CreateDeclRefExprForVar(clang::VarDecl *var) {
    clang::Expr *declRefExprForVar = new(Ctx) clang::DeclRefExpr(
            Ctx,
            dyn_cast<clang::ValueDecl>(var),
            false,
            var->getType().getNonReferenceType(),
            clang::ExprValueKind::VK_LValue,
            clang::SourceLocation()
    );
    return declRefExprForVar;
}

/// read ast info from *RVC.h header file
void CXXAstTransform::setAspectUnit() {
    //auto astPath = headerPath.substr(0, headerPath.find_last_of('.')) + ".ast";
    //astPath = "/home/xyc/CLionProjects/aspectc/aspectcc/test/cxx/Unit-test/MF/__RVC_MF_Monitor.ast";
//    clang::CompilerInstance CI;
//    CI.createDiagnostics();
//    std::shared_ptr<clang::TargetOptions> TO = std::make_shared<clang::TargetOptions>();
//    TO->Triple = this->CI.getTargetOpts().Triple;
//    CI.setTarget(clang::TargetInfo::CreateTargetInfo(CI.getDiagnostics(), TO));
//    aspectUnit = ASTUnit::LoadFromASTFile(astPath,
//                                          CI.getPCHContainerReader(),
//                                          ASTUnit::LoadEverything,
//                                          &CI.getDiagnostics(),
//                                          CI.getFileSystemOpts());
    //for (auto decl: aspectUnit->getASTContext().getTranslationUnitDecl()->decls());

    this->importAspect();

}

bool CXXAstTransform::importAspect() {
    auto *ToUn = Ctx.getTranslationUnitDecl();
    //auto *FromUn = aspectUnit->getASTContext().getTranslationUnitDecl();
    auto MatcherFunc = ast_matchers::functionDecl();
    auto ToFDeclRes = ast_matchers::match(MatcherFunc.bind("ToFDecl"), Ctx);
    if (ToFDeclRes.size() < 1)
        return false;
    FunctionDecl *funcDecl;
    for (int i = 0; i < ToFDeclRes.size(); i++) {
        funcDecl = const_cast<FunctionDecl *>(ToFDeclRes[i].getNodeAs<FunctionDecl>("ToFDecl"));
        importFunctions.push_back(funcDecl);
    }

    return true;
}

bool CXXAstTransform::setImportFunctions(vector<string> funcNames) {
    FunctionDecl *funcDecl;
    for (auto funcName: funcNames) {
        auto MatcherFunc = ast_matchers::functionDecl(hasName(funcName));
        auto ToFDeclRes = ast_matchers::match(MatcherFunc.bind("ToFDecl"), Ctx);
        if (ToFDeclRes.size() < 1)
            return false;
        funcDecl = const_cast<FunctionDecl *>(ToFDeclRes[0].getNodeAs<FunctionDecl>("ToFDecl"));
        importFunctions.push_back(funcDecl);
    }
    return true;
}

/// get the match funcDecl in aspectUnit
template<typename Node, typename Matcher>
Node *CXXAstTransform::getFuncDecl(Matcher M, std::unique_ptr<ASTUnit> &Unit) {
    auto MB = M.bind("funcDecl"); // Bind the to-be-matched node to a string key.
    auto MatchRes = ast_matchers::match(MB, Unit->getASTContext());
    // We should have at least one match.
    assert(MatchRes.size() >= 1);
    // Get the first matched and bound node.
    Node *Result =
            const_cast<Node *>(MatchRes[0].template getNodeAs<Node>("funcDecl"));
    assert(Result);
    return Result;
}

/// get the match funcDecl in aspectUnit
template<typename Node, typename Matcher>
Node *CXXAstTransform::getFuncDecl(Matcher M, ASTContext &Ctx) {
    auto MB = M.bind("funcDecl"); // Bind the to-be-matched node to a string key.
    auto MatchRes = ast_matchers::match(MB, Ctx);
    // We should have at least one match.
    assert(MatchRes.size() >= 1);
    // Get the first matched and bound node.
    Node *Result =
            const_cast<Node *>(MatchRes[0].template getNodeAs<Node>("funcDecl"));
    assert(Result);
    return Result;
}
/// get the compoundParent of stmt st
/// return stmt is compoundStmt or
/// CaseStmt|| parentStmt||ReturnStmt ||LabelStmt
Stmt *CXXAstTransform::getCompoundParent(Stmt *st) {
    auto parents = asContext.getParents(*st);
    if (parents.empty()) {
        st->dump();
        llvm::errs() << "The parent of upon stmt is empty !";
        llvm::errs() << st->getBeginLoc().printToString(Ctx.getSourceManager()) << "\n";
        return nullptr;   // detached/stale node: bail out instead of indexing [0]
    }
    auto parent = parents[0];
    auto parentStmt = parent.get<Stmt>();
    /// may be a DeclStmt
    auto parentDecl = parent.get<Decl>();
    auto child = st;
    if (parentDecl) {
        auto grandparents = asContext.getParents(*parentDecl);
        if (grandparents.empty()) return nullptr;   // stale map: bail out gracefully
        parent = grandparents[0];
        parentStmt = parent.get<Stmt>();
        parentDecl = parent.get<Decl>();
    }
    if (parentDecl)
        if (isa<TranslationUnitDecl>(parentDecl)) {
            this->isRetain=true;
            return nullptr;
        }
    if (!parentStmt)
        return nullptr;
    while (!isa<CompoundStmt>(parentStmt)) {
        if (isa<CaseStmt>(parentStmt) || isa<DefaultStmt>(parentStmt) || isa<ReturnStmt>(parentStmt) ||
            isa<LabelStmt>(parentStmt)) {
            return const_cast<Stmt *>(parentStmt);
        } else if (isa<IfStmt>(parentStmt) || isa<WhileStmt>(parentStmt) || isa<SwitchStmt>(parentStmt) ||
                   isa<ForStmt>(parentStmt) || isa<DoStmt>(parentStmt) || isa<CXXForRangeStmt>(parentStmt)) {
            if (auto ifStmt = dyn_cast_or_null<IfStmt>(parentStmt)) {

                if (ifStmt->getCond() == child || ifStmt->getConditionVariableDeclStmt() == child) {//如果是IF语句内的条件
                    //this->isInsertLoopOnly = true;//插入if的then and else
                    this->isInCond = true;
                    child = const_cast<Stmt *>(parentStmt);
                    parent = asContext.getParents(*child)[0];
                    parentStmt = parent.get<Stmt>();
                    continue;
                } else if (ifStmt->hasElseStorage()) {
                    if (ifStmt->getElse() == child && isa<IfStmt>(child)) {//？ else if
                        this->isInsertLoopOnly = true;
                        return const_cast<Stmt *>(child);

                    } else
                        break;
                } else {
                    break;
                }
            } else if (auto whileStmt = dyn_cast_or_null<WhileStmt>(parentStmt)) {
                if (whileStmt->getCond() == child) {
                    this->isInCond = true;
                    this->isInsertToLoop = true;//插入循环内部
                    child = const_cast<Stmt *>(parentStmt);
                    parent = asContext.getParents(*child)[0];
                    parentStmt = parent.get<Stmt>();
                    continue;
                } else {
                    break;
                }
            } else if (auto switchStmt = dyn_cast_or_null<SwitchStmt>(parentStmt)) {
                if (switchStmt->getCond() == child) {
                    this->isInCond = true;
                    child = const_cast<Stmt *>(parentStmt);
                    parent = asContext.getParents(*child)[0];
                    parentStmt = parent.get<Stmt>();
                    continue;
                } else {
                    break;
                }
            } else if (auto forStmt = dyn_cast_or_null<ForStmt>(parentStmt)) {
                if (forStmt->getCond() == child || forStmt->getInit() == child || forStmt->getInc() == child) {
                    if (forStmt->getInc() == child) {
                        this->isInsertLoopOnly = true;//保证只插入for循环内部
                    } else if (forStmt->getCond() == child) {
                        this->isInsertToLoop = true;//插入循环内部
                    }
                    else if(forStmt->getInit()==child){
                        this->isIninit = true;
                    }
                    this->isInCond = true;//保证插入循环外
                    child = const_cast<Stmt *>(parentStmt);
                    parent = asContext.getParents(*child)[0];
                    parentStmt = parent.get<Stmt>();
                    continue;
                } else {
                    break;
                }
            } else if (auto doStmt = dyn_cast_or_null<DoStmt>(parentStmt)) {
                if (doStmt->getCond() == child) {
                    this->isInsertLoopOnly = true;//保证只插入for循环内部
                    this->isInCond = true;
                    child = const_cast<Stmt *>(parentStmt);
                    parent = asContext.getParents(*child)[0];
                    parentStmt = parent.get<Stmt>();
                    continue;
                } else {
                    break;
                }
            } else if (auto forRangeStmt = dyn_cast_or_null<CXXForRangeStmt>(parentStmt)) {
                if (forRangeStmt->getBody() == child) {
                    break;
//                    this->isInCond = true;
//                    child = const_cast<Stmt *>(parentStmt);
//                    parent = asContext.getParents(*child)[0];
//                    parentStmt = parent.get<Stmt>();
//                    continue;
                } else {
                    return nullptr;
                }
            }
        }
        child = const_cast<Stmt *>(parentStmt);
        parent = asContext.getParents(*child)[0];
        parentDecl = parent.get<Decl>();
        if (parentDecl) {
            if (isa<StaticAssertDecl>(parentDecl))
                return nullptr;
            if (isa<TranslationUnitDecl>(parentDecl))
                return nullptr;
            auto parentsTmp = asContext.getParents(*parentDecl);
            if(parentsTmp.size()>0)
                parent=parentsTmp[0];
            else
                return nullptr;
            parentStmt = parent.get<Stmt>();
            if (!parentStmt)
                return nullptr;
        } else {
            parentStmt = parent.get<Stmt>();
            if (!parentStmt)
                return nullptr;
        }
    }
    return const_cast<Stmt *>(parentStmt);
}

/// get the decl context of st
DeclContext *CXXAstTransform::getDeclContext(Stmt *st) {
    auto initial = asContext.getParents(*st);
    if (initial.empty()) return nullptr;   // freshly created node not in the parent map yet
    auto parent = initial[0];
    auto parentDecl = parent.get<Decl>();
    while (!parentDecl) {
        auto child = parent;
        auto up = asContext.getParents(child);
        if (up.empty()) return nullptr;    // detached node: bail out gracefully
        parent = up[0];
        parentDecl = parent.get<Decl>();
    }
    Decl *decl = const_cast<Decl *>(parentDecl);
    if (isa<FunctionDecl>(decl) || isa<NamespaceDecl>(decl) || isa<FunctionTemplateDecl>(decl)) {
        if (isa<FunctionDecl>(decl)) {
            auto funcDecl = dyn_cast<FunctionDecl>(decl);
            return funcDecl->getPrimaryContext();
        } else if (isa<FunctionTemplateDecl>(decl)) {
            auto funcDecl = dyn_cast<FunctionTemplateDecl>(decl);
            return funcDecl->getTemplatedDecl()->getPrimaryContext();
        } else {//
            auto namespaceDecl = dyn_cast<NamespaceDecl>(decl);
            return namespaceDecl->getPrimaryContext();
        };

//            Ctx.setTraversalScope({Ctx.getTranslationUnitDecl()});
//            auto declMatcher = varDecl(hasAncestor(functionDecl(hasName(funcDecl->getName()), hasReturnTypeLoc(
//                    loc(asString(funcDecl->getReturnType().getAsString()))))));
    }
    return decl->getDeclContext();
}

ExprResult CXXAstTransform::CreateOpCallExpr(Expr *lhs, Expr *rhs, FunctionDecl *funcDecl, OverloadedOperatorKind op) {
    vector<clang::Expr *> argsVec;
    argsVec.push_back(lhs);
    argsVec.push_back(rhs);
    clang::Expr *declRefExprForFunc = new(Ctx) clang::DeclRefExpr(
            Ctx,
            dyn_cast<clang::ValueDecl>(funcDecl),
            false,
            funcDecl->getType().getNonReferenceType(),
            clang::ExprValueKind::RVALUE,
            clang::SourceLocation()
    );
    auto implicitCastExpr = ImplicitCastExpr_Create(
            Ctx,
            Ctx.getPointerType(funcDecl->getType()),
            clang::CastKind::CK_FunctionToPointerDecay,
            const_cast<Expr *>(declRefExprForFunc),
            nullptr,
            clang::ExprValueKind::RVALUE,
            *new FPOptionsOverride()
    );
    llvm::ArrayRef<clang::Expr *> args(argsVec);
    clang::CXXOperatorCallExpr *callExpr = clang::CXXOperatorCallExpr::Create(
            Ctx,
            op,
            implicitCastExpr,
            args,
            lhs->getType().getNonReferenceType(),
            clang::ExprValueKind::RVALUE,
            clang::SourceLocation(),
            *new clang::FPOptionsOverride()
    );
    return callExpr;

}

CallExpr *CXXAstTransform::getMutexCall(int lock) {
    FunctionDecl *funcDecl = getMutexFunction(lock);
    vector<clang::Expr *> argsVec;
    clang::Expr *declRefExprForFunc = new(Ctx) clang::DeclRefExpr(
            Ctx,
            dyn_cast<clang::ValueDecl>(funcDecl),
            false,
            funcDecl->getType().getNonReferenceType(),
            clang::ExprValueKind::RVALUE,
            clang::SourceLocation()
    );
    auto implicitCastExpr = ImplicitCastExpr_Create(
            Ctx,
            Ctx.getPointerType(funcDecl->getType()),
            clang::CastKind::CK_FunctionToPointerDecay,
            const_cast<Expr *>(declRefExprForFunc),
            nullptr,
            clang::ExprValueKind::RVALUE,
            *new clang::FPOptionsOverride()
    );
    llvm::ArrayRef<clang::Expr *> args(argsVec);
    clang::CallExpr *callExpr = CallExpr_Create(
            Ctx,
            implicitCastExpr,
            args,
            Ctx.VoidTy,
            clang::ExprValueKind::RVALUE,
            clang::SourceLocation(),
            *new clang::FPOptionsOverride()
    );
    return callExpr;
}



/// create a new CallExpr
/// Pick a semantically valid implicit CastKind for converting an expression of
/// FromType into ToType in woven call arguments. The historical code used
/// CK_BitCast unconditionally, which asserts in IR generation whenever the
/// pair is not pointer-to-pointer — e.g. an int-typed woven local passed to a
/// size_t parameter of a malloc-registration event ("Invalid cast!",
/// Instructions.cpp:3187, repro: int*a=malloc(40); int*b=malloc(20);).
static clang::CastKind pickImplicitCastKind(const clang::QualType &FromType,
                                            const clang::QualType &ToType) {
    bool FromPtr = FromType->isPointerType();
    bool ToPtr = ToType->isPointerType();
    if (FromPtr && ToPtr)
        return clang::CK_BitCast;
    if (FromPtr && ToType->isIntegerType())
        return clang::CK_PointerToIntegral;
    if (ToPtr && FromType->isIntegerType())
        return clang::CK_IntegralToPointer;
    if (FromType->isIntegerType() && ToType->isIntegerType())
        return clang::CK_IntegralCast;
    if (FromType->isFloatingType() && ToType->isFloatingType())
        return clang::CK_FloatingCast;
    if (FromType->isIntegerType() && ToType->isFloatingType())
        return clang::CK_IntegralToFloating;
    if (FromType->isFloatingType() && ToType->isIntegerType())
        return clang::CK_FloatingToIntegral;
    return clang::CK_BitCast;  // previous behavior as fallback
}

CallExpr *CXXAstTransform::CreateCallExpr(const vector<DeclStmt *> &declStmts, FunctionDecl *funcDecl,
                                          const vector<Expr *> additionExprs, Stmt *st, Decl *ogDecl) {
    vector<clang::Expr *> argsVec;
    bool insertPath= false;
    // Inject pthread_self() as the first arg for __RVC_* event functions whose
    // declared first parameter is a pthread_t. Whether such a wrapper has a
    // leading pthread_t depends on how it was generated, NOT on concurrent
    // mode: CPattern (pattern: mops) always emits (pthread_t tid, void* addr,
    // char* loc); other logic shells emit (void* key, char* loc). Gating on the
    // actual param type (rather than on concurrentMode) makes non-concurrent
    // pattern: mops work — previously the tid was omitted and CodeGen crashed
    // with "type mismatch in call argument!" (CGCall.cpp:4188).
    bool injectedTid = false;
    if (funcDecl) {
        std::string fname = funcDecl->getNameAsString();
        if (fname.find("__RVC_") == 0 &&
            fname.find("_reset") == std::string::npos &&
            fname.find("update") == std::string::npos &&
            fname.find("_mutex_") == std::string::npos &&
            funcDecl->param_size() >= 1 &&
            funcDecl->getParamDecl(0)->getType().getAsString().find("pthread_t") != std::string::npos) {
            // CPattern (pattern: mops) emits __RVC_* wrappers as
            // (pthread_t tid, void* addr, char* loc) ALWAYS — even in
            // non-concurrent mode — because it unconditionally generates the
            // SPD/RaceHB machinery. Other logic shells (ere/fsm/...) emit
            // (void* key, char* loc) with NO tid. Inject pthread_self() as the
            // first arg iff the wrapper's first param is a pthread_t. This is
            // mode-independent (in concurrent mode patchRVSignatures also adds
            // a leading pthread_t) and fixes non-concurrent pattern: mops
            // (e.g. uaf.mop), which previously omitted the tid the wrapper
            // requires and crashed CodeGen: "type mismatch in call argument!"
            // (CGCall.cpp:4188).
            Expr *tidExpr = CreatePthreadSelfCall();
            if (tidExpr) { argsVec.push_back(tidExpr); injectedTid = true; }
        }
    }
    if(funcDecl) {
        for (auto param: funcDecl->parameters()) {
            if (param->getNameAsString().find("loc") != std::string::npos) {
                insertPath = true;
                break;
            }
        }
        if ((funcDecl->param_size() != 1 || !insertPath) && funcDecl->param_size() > 0) {
            // If tid was injected, skip the first param (tid) in matching
            int paramOffset = injectedTid ? 1 : 0;
            int argCount = std::min((int)declStmts.size(), (int)funcDecl->param_size() - paramOffset);
            for (int i = 0; i < argCount; i++) {
                auto decl = declStmts[i];
                auto varDecl = decl->getSingleDecl();
                auto type = dyn_cast<VarDecl>(varDecl)->getType().getNonReferenceType();
                auto argType = funcDecl->getParamDecl(i + paramOffset)->getType();
                clang::Expr *declRefExprForArg = new(Ctx) clang::DeclRefExpr(
                        Ctx,
                        dyn_cast<clang::ValueDecl>(varDecl),
                        false,
                        type,
                        clang::ExprValueKind::VK_LValue,
                        clang::SourceLocation()
                );
                if (!argType->isReferenceType()) {
                    clang::QualType RValueType = type;
                    clang::CastKind RValueCK = clang::CK_LValueToRValue;
                    if (type->isArrayType()) {
                        RValueType = Ctx.getArrayDecayedType(type);
                        RValueCK = clang::CK_ArrayToPointerDecay;
                    }
                    clang::Expr *implicitCastExpr = ImplicitCastExpr_Create(
                            Ctx,
                            RValueType,
                    /* CastKind=*/RValueCK,
                    /* Expr=*/const_cast<Expr *>(declRefExprForArg),
                    /* CXXCastPath=*/nullptr,
                    /* ExprValueKind=*/RVALUE,
                            *new FPOptionsOverride());
                    if (argType.getAsString() != RValueType.getAsString()) {
                        implicitCastExpr = ImplicitCastExpr_Create(
                                Ctx,
                                argType,
                        /* CastKind=*/pickImplicitCastKind(RValueType, argType),
                        /* Expr=*/implicitCastExpr,
                        /* CXXCastPath=*/nullptr,
                        /* ExprValueKind=*/RVALUE,
                                *new FPOptionsOverride());
                    }
                    argsVec.push_back(implicitCastExpr);
                } else {
                    argsVec.push_back(declRefExprForArg);
                }
            }
        }
    }
    for (auto expr: additionExprs)
        argsVec.push_back(expr);

    if(insertPath) {//loc
        std::string str;
        if (st)
            str = st->getBeginLoc().printToString(Ctx.getSourceManager());
        if (ogDecl)
            str = ogDecl->getBeginLoc().printToString(Ctx.getSourceManager());

        QualType type = Ctx.getConstantArrayType(Ctx.CharTy, llvm::APInt(32, str.size() + 1), nullptr,
                                                 clang::ArrayType::ArraySizeModifier::Normal, 0);
        /* auto pathExpr = clang::StringLiteral::Create(Ctx, str, clang::StringLiteral::StringKind::UTF8, false, type,
                                                      SourceLocation());*/
        //for llvm11
        /*auto pathExpr = clang::StringLiteral::Create(Ctx, str, clang::StringLiteral::StringKind::Ascii, false, type,
                                                     SourceLocation());*/
        //for llvm15
        auto pathExpr = clang::StringLiteral::Create(Ctx, str, clang::StringLiteral::StringKind::Ordinary, false, type,
                                                     SourceLocation());


        auto pathImplicit = ImplicitCastExpr_Create(
                Ctx,
                Ctx.getPointerType(Ctx.CharTy),
                clang::CastKind::CK_ArrayToPointerDecay,
                pathExpr,
                nullptr,
                clang::ExprValueKind::RVALUE,
                *new FPOptionsOverride()
        );
        argsVec.push_back(pathImplicit);
    }
    clang::Expr *declRefExprForFunc = new(Ctx) clang::DeclRefExpr(
            Ctx,
            dyn_cast<clang::ValueDecl>(funcDecl),
            false,
            funcDecl->getType().getNonReferenceType(),
            clang::ExprValueKind::RVALUE,
            clang::SourceLocation()
    );
    auto implicitCastExpr = ImplicitCastExpr_Create(
            Ctx,
            Ctx.getPointerType(funcDecl->getType()),
            clang::CastKind::CK_FunctionToPointerDecay,
            const_cast<Expr *>(declRefExprForFunc),
            nullptr,
            clang::ExprValueKind::RVALUE,
            *new FPOptionsOverride()
    );
    llvm::ArrayRef<clang::Expr *> args(argsVec);
    clang::CallExpr *callExpr = CallExpr_Create(
            Ctx,
            implicitCastExpr,
            args,
            Ctx.VoidTy,
            clang::ExprValueKind::RVALUE,
            clang::SourceLocation(),
            *new FPOptionsOverride()
    );


//    if(Ctx.getCanonicalType(funcDecl->getParamDecl(0)->getType().getNonReferenceType()).getTypePtr() ==
//    Ctx.getCanonicalType(((callExpr->getArg(0)))->getType()).getTypePtr())
//    {
//        llvm::errs()<<"equal1!"<<"\n";
//    }
    return callExpr;
}

/// judge the relationship of two node is ancestor or not
bool CXXAstTransform::isAncestor(Stmt *child, Stmt *Ancestor) {
    if (child == Ancestor)
        return true;
    auto parent = asContext.getParents(*child);
    while (!parent.empty()) {
        auto tmp = parent[0];
        auto parentStmt = tmp.get<Stmt>();
        if (!parentStmt)
            return false;
        if (Ancestor == parentStmt)
            return true;
        else
            parent = asContext.getParents(tmp);
    }
    return false;
}

/// set the condition of st
bool CXXAstTransform::setCondition(clang::Stmt *st, clang::Expr *cond) {
    if (isa<IfStmt>(st)) {
        auto ifStmt = dyn_cast_or_null<IfStmt>(st);
        ifStmt->setCond(cond);
    } else if (isa<WhileStmt>(st)) {
        auto whileStmt = dyn_cast_or_null<WhileStmt>(st);
        whileStmt->setCond(cond);
    } else if (isa<DoStmt>(st)) {
        auto doStmt = dyn_cast_or_null<DoStmt>(st);
        doStmt->setCond(cond);
    } else if (isa<SwitchStmt>(st)) {
        auto switchStmt = dyn_cast_or_null<SwitchStmt>(st);
        switchStmt->setCond(cond);
    }
    return true;
}

/// handle with the body in cond
bool CXXAstTransform::setBodyInCond(clang::Stmt *base, const vector<Stmt *> &stmts, clang::CallExpr *callExpr) {
    CompoundStmt *oldCompound;
    CompoundStmt *newCompound;
    if (isa<WhileStmt>(base)) {
        auto baseStmt = dyn_cast_or_null<WhileStmt>(base);
        newCompound = this->InsertToBody(baseStmt->getBody(), stmts, callExpr, AFTER);
        baseStmt->setBody(newCompound);
    } else if (isa<DoStmt>(base)) {
        auto baseStmt = dyn_cast_or_null<DoStmt>(base);
        newCompound = this->InsertToBody(baseStmt->getBody(), stmts, callExpr, AFTER);
        baseStmt->setBody(newCompound);
    } else if (isa<SwitchStmt>(base)) {
        auto baseStmt = dyn_cast_or_null<SwitchStmt>(base);
        newCompound = this->InsertToBody(baseStmt->getBody(), stmts, callExpr, BEFORE);
        baseStmt->setBody(newCompound);
    } else if (isa<ForStmt>(base)) {
        auto baseStmt = dyn_cast_or_null<ForStmt>(base);
        newCompound = this->InsertToBody(baseStmt->getBody(), stmts, callExpr, AFTER);
        baseStmt->setBody(newCompound);
    } else if (isa<IfStmt>(base)) {
        auto baseStmt = dyn_cast_or_null<IfStmt>(base);
        newCompound = this->InsertToBody(baseStmt->getThen(), stmts, callExpr, BEFORE);
        baseStmt->setThen(newCompound);
        // Do NOT also insert `stmts`/`callExpr` into the else branch. They are a
        // single shared DeclStmt (single VarDecl); placing it in BOTH then and
        // else makes CodeGen emit that VarDecl twice and assert
        // "Decl already exists in LocalDeclMap" (observed on cJSON_Minify-style
        // `if(p[1]=='x'){}else{}` with a deref in the condition). The deref
        // callback now fires only on the then path (minor precision loss; no
        // soundness impact). The fully-correct fix is to hoist the decl to the
        // scope enclosing the if, which is a larger change.
    } else {
        return false;
    }
    asContext.updateParentMap(newCompound, DynTypedNode::create(*base));
    return true;
}

/// insert the declStmts and callExpr to oldCompound
CompoundStmt *
CXXAstTransform::InsertToBody(clang::Stmt *oldBody, const vector<Stmt *> &declStmts,
                              clang::CallExpr *callExpr, AdviceType adType) {
    std::vector<clang::Stmt *> stmts;

    if (adType == BEFORE) {
        if (syncModel) {
            stmts.push_back(getMutexCall(1));
        }
        for (auto declStmt: declStmts)
            stmts.push_back(declStmt);
        if (callExpr)
            stmts.push_back(callExpr);
        if (syncModel) {
            stmts.push_back(getMutexCall(0));
        }
    }

    if (isa<CompoundStmt>(oldBody)) {
        auto oldCompound = dyn_cast<CompoundStmt>(oldBody);
        for (auto it = oldCompound->body_begin(); it != oldCompound->body_end(); it++) {
            stmts.push_back(*it);
        }
    } else {
        stmts.push_back(oldBody);
    }
    if (adType == AFTER) {
        if (syncModel) {
            stmts.push_back(getMutexCall(1));
        }
        for (auto declStmt: declStmts)
            stmts.push_back(declStmt);
        if (callExpr)
            stmts.push_back(callExpr);
        if (syncModel) {
            stmts.push_back(getMutexCall(0));
        }
    }
    ArrayRef<clang::Stmt *> fd(stmts);
    clang::CompoundStmt *newCompound =  CompoundStmt_Create(Ctx, fd,*new clang::FPOptionsOverride(),
                                                                     clang::SourceLocation(),
                                                                     clang::SourceLocation());
    return newCompound;
}

Expr *CXXAstTransform::getDeclRefFromMemberOrArray(clang::Expr *expr) {
    Expr *base;
    MemberExpr *memberExpr;
    UnaryOperator *unaryOperator;
    ArraySubscriptExpr *arrayExpr;
    if (isa<MemberExpr>(expr)) {
        memberExpr = dyn_cast<MemberExpr>(expr);
        base = memberExpr->getBase()->IgnoreCasts()->IgnoreParens();

    } else if (isa<ArraySubscriptExpr>(expr)) {
        arrayExpr = dyn_cast<ArraySubscriptExpr>(expr);
        base = arrayExpr->getBase()->IgnoreCasts()->IgnoreParens();
    } else if (isa<UnaryOperator>(expr)) {
        unaryOperator = dyn_cast<UnaryOperator>(expr);
        base = unaryOperator->getSubExpr()->IgnoreCasts()->IgnoreParens();
    } else
        return nullptr;
    while (isa<MemberExpr>(base) || isa<ArraySubscriptExpr>(base) || isa<UnaryOperator>(base)) {
        if (isa<MemberExpr>(base)) {
            memberExpr = dyn_cast<MemberExpr>(base);
            base = memberExpr->getBase()->IgnoreCasts()->IgnoreParens();
            if (isa<CXXThisExpr>(base))
                return memberExpr;
        } else if (isa<UnaryOperator>(base)) {
            unaryOperator = dyn_cast<UnaryOperator>(base);
            base = unaryOperator->getSubExpr()->IgnoreCasts()->IgnoreParens();
            if (isa<CXXThisExpr>(base))
                return unaryOperator;
        } else {
            arrayExpr = dyn_cast<ArraySubscriptExpr>(base);
            base = arrayExpr->getBase()->IgnoreCasts()->IgnoreParens();
        }
    }
    if (isa<BinaryOperator>(base)) {
        auto binaryOperator = dyn_cast<BinaryOperator>(base);
        if (isa<DeclRefExpr>(binaryOperator->getLHS()->IgnoreCasts()) &&
            binaryOperator->getLHS()->getType()->isPointerType())
            return dyn_cast<DeclRefExpr>(binaryOperator->getLHS()->IgnoreCasts());
        else if (isa<DeclRefExpr>(binaryOperator->getRHS()->IgnoreCasts()) &&
                 binaryOperator->getRHS()->getType()->isPointerType())
            return dyn_cast<DeclRefExpr>(binaryOperator->getRHS()->IgnoreCasts());
    }
    if (isa<DeclRefExpr>(base))
        return dyn_cast<DeclRefExpr>(base);
    else
        return nullptr;
}

/// insert the declStmts 、binaryOperator and callExpr to the front of oldCompound
CompoundStmt *
CXXAstTransform::InsertToBody(clang::Stmt *oldBody, const vector<DeclStmt *> &declStmts,
                              const vector<BinaryOperator *> &binaryOperators, clang::CallExpr *callExpr) {
    std::vector<clang::Stmt *> stmts;
    for (auto declStmt: declStmts)
        stmts.push_back(declStmt);
    for (auto binary: binaryOperators)
        stmts.push_back(binary);
    stmts.push_back(callExpr);
    if (isa<CompoundStmt>(oldBody)) {
        auto oldCompound = dyn_cast<CompoundStmt>(oldBody);
        for (auto it = oldCompound->body_begin(); it != oldCompound->body_end(); it++) {
            stmts.push_back(*it);
        }
    } else {
        stmts.push_back(oldBody);
    }
    ArrayRef<clang::Stmt *> fd(stmts);
    clang::CompoundStmt *newCompound =  CompoundStmt_Create(Ctx, fd,*new clang::FPOptionsOverride(),
                                                                     clang::SourceLocation(),
                                                                     clang::SourceLocation());
    return newCompound;
}

/// create a new assign binaryOperator for Assignment
BinaryOperator *CXXAstTransform::createBinaryOperator(DeclStmt *declStmt, Stmt *expr) {
    auto declRefExpr = CreateDeclRefExprForVar(
            dyn_cast<VarDecl>(declStmt->getSingleDecl())).getAs<DeclRefExpr>();
    DeclStmt* declStmt1;
    declStmt1 = dyn_cast<DeclStmt>(expr);
            auto RefExpr = CreateDeclRefExprForVar(
                dyn_cast<VarDecl>(declStmt1->getSingleDecl())).getAs<DeclRefExpr>();

    // 获取 declRefExpr 的类型和 expr 的类型
    QualType lhsType = declRefExpr->getType();

    QualType rhsType = RefExpr->getType();
    Expr* rhs ;

    if (lhsType != rhsType) {

        ///&expr
        if(lhsType==Ctx.getPointerType(rhsType)){
            rhs = UnaryOperator::Create(
                    Ctx,
                    RefExpr,
                    UO_AddrOf,
                    lhsType,
                    VK_PRValue,
                    OK_Ordinary,
                    expr->getBeginLoc(),
                    false,
                    FPOptionsOverride()
            );
        }
            /// *expr
        else if(rhsType==Ctx.getPointerType(lhsType)){
            rhs = UnaryOperator::Create(
                    Ctx,
                    RefExpr,
                    UO_Deref,
                    lhsType,
                    VK_PRValue,
                    OK_Ordinary,
                    expr->getBeginLoc(),
                    false,
                    FPOptionsOverride()
            );
        }
        else {
            // 如果类型不一致，尝试将 expr 转换为 declRefExpr 的类型 llvm11
//        expr = ImplicitCastExpr::Create(Ctx, lhsType, CastKind::CK_BitCast, expr, nullptr, ExprValueKind::VK_RValue);

            //llvm 15
            CXXCastPath BasePath;  // 默认创建一个空的路径
            clang::Expr *RefForCast = RefExpr;
            if (RefForCast->getType()->isArrayType())
                RefForCast = ImplicitCastExpr_Create(
                        Ctx, Ctx.getArrayDecayedType(RefForCast->getType()),
                        clang::CK_ArrayToPointerDecay, RefForCast, nullptr,
                        RVALUE, *new FPOptionsOverride());
            rhs = ImplicitCastExpr::Create(Ctx, lhsType, pickImplicitCastKind(RefForCast->getType(), lhsType), RefForCast, &BasePath, clang::VK_XValue,
                                           FPOptionsOverride());
        }

    }

    auto *fpOptionsOverride = new clang::FPOptionsOverride();

    auto binaryOperator = clang::BinaryOperator::Create(Ctx,
                                                        declRefExpr,
                                                        rhs,
                                                        clang::BinaryOperatorKind::BO_Assign,
                                                        declRefExpr->getType(),
                                                        clang::ExprValueKind::RVALUE,
                                                        clang::ExprObjectKind::OK_Ordinary,
                                                        SourceLocation(),
                                                        FPOptionsOverride());

    return binaryOperator;
}

/// create a new assign binaryOperator
BinaryOperator *CXXAstTransform::createBinaryOperator(DeclStmt *declStmt, Expr *expr) {
    auto declRefExpr = CreateDeclRefExprForVar(
            dyn_cast<VarDecl>(declStmt->getSingleDecl())).getAs<DeclRefExpr>();

    // 获取 declRefExpr 的类型和 expr 的类型
    QualType lhsType = declRefExpr->getType();
    QualType rhsType = expr->getType();
    auto* rhs = expr;

    if (lhsType != rhsType) {

        ///&expr
        if(lhsType==Ctx.getPointerType(rhsType)){
            rhs = UnaryOperator::Create(
                    Ctx,
                    expr,
                    UO_AddrOf,
                    lhsType,
                    VK_PRValue,
                    OK_Ordinary,
                    expr->getBeginLoc(),
                    false,
                    FPOptionsOverride()
            );
        }
        /// *expr
        else if(rhsType==Ctx.getPointerType(lhsType)){
            rhs = UnaryOperator::Create(
                    Ctx,
                    expr,
                    UO_Deref,
                    lhsType,
                    VK_PRValue,
                    OK_Ordinary,
                    expr->getBeginLoc(),
                    false,
                    FPOptionsOverride()
            );
        }
        else {
            // 如果类型不一致，尝试将 expr 转换为 declRefExpr 的类型 llvm11
//        expr = ImplicitCastExpr::Create(Ctx, lhsType, CastKind::CK_BitCast, expr, nullptr, ExprValueKind::VK_RValue);

            //llvm 15
            CXXCastPath BasePath;  // 默认创建一个空的路径
            if (expr->getType()->isArrayType())
                expr = ImplicitCastExpr_Create(
                        Ctx, Ctx.getArrayDecayedType(expr->getType()),
                        clang::CK_ArrayToPointerDecay, expr, nullptr,
                        RVALUE, *new FPOptionsOverride());
            rhs = ImplicitCastExpr::Create(Ctx, lhsType, pickImplicitCastKind(expr->getType(), lhsType), expr, &BasePath, clang::VK_XValue,
                                           FPOptionsOverride());
        }

    }

    auto *fpOptionsOverride = new clang::FPOptionsOverride();

    auto binaryOperator = clang::BinaryOperator::Create(Ctx,
                                                        declRefExpr,
                                                        rhs,
                                                        clang::BinaryOperatorKind::BO_Assign,
                                                        declRefExpr->getType(),
                                                        clang::ExprValueKind::RVALUE,
                                                        clang::ExprObjectKind::OK_Ordinary,
                                                        SourceLocation(),
                                                        FPOptionsOverride());

    return binaryOperator;
}

/// create a new operator binaryOperator
BinaryOperator *
CXXAstTransform::createBinaryOperator(Expr *rhs, Expr *lhs, clang::BinaryOperatorKind operatorKind, QualType resTy) {
    auto *fpOptionsOverride = new clang::FPOptionsOverride();
    auto binaryOperator = clang::BinaryOperator::Create(Ctx,
                                                        rhs,
                                                        lhs,
                                                        operatorKind,
                                                        resTy,
                                                        clang::ExprValueKind::VK_XValue,
                                                        clang::ExprObjectKind::OK_Ordinary,
                                                        SourceLocation(),
                                                        *fpOptionsOverride);
    return binaryOperator;
}

ConditionalOperator *
CXXAstTransform::CreateConditionalOperator(clang::ConditionalOperator *oldConditionalExpr, clang::Expr *cond,
                                           clang::Expr *lhs, clang::Expr *rhs) {
    auto conditionalOperator = new(Ctx) clang::ConditionalOperator(cond, oldConditionalExpr->getQuestionLoc(), lhs,
                                                                   oldConditionalExpr->getColonLoc(), rhs,
                                                                   oldConditionalExpr->getType(),
                                                                   oldConditionalExpr->getValueKind(),
                                                                   oldConditionalExpr->getObjectKind());
    return conditionalOperator;
}

/// insert node to oldBody before or after matchSt
CompoundStmt *CXXAstTransform::InsertToBody(clang::Stmt *oldBody, const vector<DeclStmt *> &declStmts,
                                            const vector<BinaryOperator *> &binaryOperators,
                                            clang::CallExpr *callExpr,
                                            Stmt *matchSt, AdviceType adType, bool insertOriginSt = true,
                                            bool forceInsertAfter = false, bool forceInsertBefore = false) {
    if (!oldBody)
        return nullptr;  // detached/statement without compound parent: skip
    std::vector<clang::Stmt *> stmts;
    ///add the new node to compound
    if (isa<CompoundStmt>(oldBody)) {
        auto oldCompound = dyn_cast<CompoundStmt>(oldBody);
        for (auto it = oldCompound->body_begin(); it != oldCompound->body_end(); it++) {
            if (*it != matchSt) {
                stmts.push_back(*it);
            } else {
                if (syncModel && callExpr->getDirectCallee()->getNameAsString().find("__RVC_update")==string::npos) {
                    stmts.push_back(getMutexCall(1));
                }
                if ((adType == BEFORE && !forceInsertAfter) || forceInsertBefore) {
                    for (auto declStmt: declStmts)
                        stmts.push_back(declStmt);
//                    if (this->isInsertToLoop && isa<ForStmt>(matchSt))
//                        for (auto binary: binaryOperatorForLoop)
//                            stmts.push_back(binary);
//                    else
                    for (auto binary: binaryOperators)
                        stmts.push_back(binary);
                    if (callExpr)
                        stmts.push_back(callExpr);
                    if (insertOriginSt)
                        stmts.push_back(*it);
                } else {
                    if (forceInsertAfter) {
                        if (insertOriginSt)
                            stmts.push_back(*it);
                        for (auto declStmt: declStmts)
                            stmts.push_back(declStmt);
                        for (auto binary: binaryOperators)
                            stmts.push_back(binary);
                    } else {//after
                        if (insertOriginSt)
                            stmts.push_back(*it);
                        for (auto declStmt: declStmts)
                            stmts.push_back(declStmt);
                        for (auto binary: binaryOperators)
                            stmts.push_back(binary);
                        /*if (insertOriginSt)
                            stmts.push_back(*it);*/
                    }
//                    if (this->isInsertToLoop && isa<ForStmt>(matchSt))
//                        for (auto binary: binaryOperatorForLoop)
//                            stmts.push_back(binary);
//                    else

                    if (callExpr)
                        stmts.push_back(callExpr);
                }
                if (syncModel && callExpr->getDirectCallee()->getNameAsString().find("__RVC_update")==string::npos) {
                    stmts.push_back(getMutexCall(0));
                }
            }
        }
    }
    else {
        if (syncModel && callExpr->getDirectCallee()->getNameAsString().find("__RVC_update")==string::npos) {
            stmts.push_back(getMutexCall(1));
        }
        if ((adType == BEFORE && !forceInsertAfter) || forceInsertBefore) {
            for (auto declStmt: declStmts)
                stmts.push_back(declStmt);
//            if (this->isInsertToLoop && isa<ForStmt>(matchSt))
//                for (auto binary: binaryOperatorForLoop)
//                    stmts.push_back(binary);
//            else
            for (auto binary: binaryOperators)
                stmts.push_back(binary);
            if (callExpr)
                stmts.push_back(callExpr);
            if (insertOriginSt)
                stmts.push_back(matchSt);
        } else {
            if (forceInsertAfter) {
                if (insertOriginSt)
                    stmts.push_back(matchSt);
                for (auto declStmt: declStmts)
                    stmts.push_back(declStmt);
                for (auto binary: binaryOperators)
                    stmts.push_back(binary);
            } else {
                for (auto declStmt: declStmts)
                    stmts.push_back(declStmt);
                for (auto binary: binaryOperators)
                    stmts.push_back(binary);
                if (insertOriginSt)
                    stmts.push_back(matchSt);
            }
//            if (this->isInsertToLoop && isa<ForStmt>(matchSt))
//                for (auto binary: binaryOperatorForLoop)
//                    stmts.push_back(binary);
//            else

            if (callExpr)
                stmts.push_back(callExpr);
        }
        if (syncModel && callExpr->getDirectCallee()->getNameAsString().find("__RVC_update")==string::npos) {
            stmts.push_back(getMutexCall(0));
        }
    }
    ArrayRef<clang::Stmt *> fd(stmts);
    return CompoundStmt_Create(Ctx, fd,*new clang::FPOptionsOverride(),
                              clang::SourceLocation(),
                              clang::SourceLocation());
}

/// insert node to oldBody before and after matchSt
CompoundStmt *CXXAstTransform::InsertMutexCallToBody(clang::Stmt *oldBody, clang::CallExpr *callExprBefore,
                                                     clang::CallExpr *callExprAfter,DeclStmt* declStmt,
                                                     Stmt *matchSt, DeclStmt *rvcStmt) {
    std::vector<clang::Stmt *> stmts;
    ///add the new node to compound
    if (isa<CompoundStmt>(oldBody)) {
        auto oldCompound = dyn_cast<CompoundStmt>(oldBody);
        for (auto it = oldCompound->body_begin(); it != oldCompound->body_end(); it++) {
            if (*it != matchSt) {
                stmts.push_back(*it);
            } else {
                if(declStmt)
                    stmts.push_back(declStmt);
                if (callExprBefore)
                    stmts.push_back(callExprBefore);
                stmts.push_back(*it);
                if (callExprAfter)
                    stmts.push_back(callExprAfter);
                if (rvcStmt)
                    stmts.push_back(rvcStmt);
            }
        }
    } else {
        if(declStmt)
            stmts.push_back(declStmt);
        if (callExprBefore)
            stmts.push_back(callExprBefore);
        stmts.push_back(matchSt);
        if (callExprAfter)
            stmts.push_back(callExprAfter);
        if (rvcStmt)
            stmts.push_back(rvcStmt);
    }

    ArrayRef<clang::Stmt *> fd(stmts);
    return CompoundStmt_Create(Ctx, fd,*new clang::FPOptionsOverride(),
                                       clang::SourceLocation(),
                                       clang::SourceLocation());
}

int CXXAstTransform::getCallArgIndex(Expr *expr, Expr *arg) {
    int index = 0;
    if (isa<CallExpr>(expr)) {
        auto callExpr = dyn_cast<CallExpr>(expr);
        for (int i = 0; i < callExpr->getNumArgs(); i++) {
            if (callExpr->getArg(i) == arg) {
                index = i;
                break;
            }
        }
    } else {
        auto constructExpr = dyn_cast<CXXConstructExpr>(expr);
        for (int i = 0; i < constructExpr->getNumArgs(); i++) {
            if (constructExpr->getArg(i) == arg) {
                index = i;
                break;
            }
        }
    }
    return index;
}

StmtResult CXXAstTransform::getImplicitExpr(Expr *expr, clang::CastKind kind, QualType type) {
    return ImplicitCastExpr_Create(
            Ctx,
            type,
            /* CastKind=*/kind,
            /* Expr=*/const_cast<Expr *>(expr),
            /* CXXCastPath=*/nullptr,
            /* ExprValueKind=*/RVALUE,
            *new FPOptionsOverride());
}

Expr *CXXAstTransform::getTargetExpr(CallExpr *callExpr) {
    if (isa<CXXMemberCallExpr>(callExpr)) {
        auto memberCallExpr = dyn_cast<CXXMemberCallExpr>(callExpr);
        return memberCallExpr->getImplicitObjectArgument();
    } else if (isa<CXXOperatorCallExpr>(callExpr)) {
        auto operatorCallExpr = dyn_cast<CXXOperatorCallExpr>(callExpr);
        return operatorCallExpr->getArg(0);
    }
    return nullptr;
}

QualType CXXAstTransform::getDeclStmtType(QualType declType, JointPoint &jp, BasePointcut &base) {
    string pointer = jp.getAdvice().getCorreParam(base.getIdentifier()[0]).getVarType().getPointer();
    if (pointer != "") {
        if (!declType->isPointerType())
            for (int i = 0; i < pointer.size(); i++) {
                declType = Ctx.getPointerType(declType);//将declPointerType 转换为指针类型
            }

    } else {
        if (declType->isPointerType()) {

            declType = declType->getPointeeType();//获取指针所指向内存变量的类型
        }
        declType = Ctx.getLValueReferenceType(declType);//
    }
    return declType;
}

StmtResult CXXAstTransform::getMostRecentExpr(Expr *parentExpr, Expr *childExpr) {
    Expr *res = childExpr;
    if (res == parentExpr)
        return res;
    while (asContext.getParents(*res)[0].get<Expr>() != parentExpr) {
        auto parents = asContext.getParents(*res);
        if (parents.empty())
            break;
        else
            res = const_cast<Expr *>(parents[0].get<Expr>());
    }
    return res;
}

string CXXAstTransform::ridTypePrefix(string originString) {
    if (originString.find("class ") != string::npos || originString.find("struct ") != string::npos) {
        auto index = originString.find("class ");
        if (index == string::npos) {
            index = originString.find("struct ");
            originString = originString.substr(index + 7);
        } else
            originString = originString.substr(index + 6);
    }
    return originString;
}

ExprResult CXXAstTransform::CreateUnaryOperatorExpr(clang::Expr *expr, clang::UnaryOperator::Opcode op) {
    /* [FIX deref-of-array crash] `pthread_t tid[1]` 惯用法: pthread_create 的
     * Arg0 是数组成员(axel conn.h setup_thread[1]), deref 一个数组类型让
     * CodeGen EmitUnaryOpLValue 拿不到 pointee → CGExpr.cpp:2980 "Illegal
     * type" 断言。先做 ArrayToPointerDecay, 再以元素类型解引用。 */
    if (op == clang::UnaryOperatorKind::UO_Deref && expr->getType()->isArrayType()) {
        QualType elemTy = Ctx.getBaseElementType(expr->getType());
        QualType ptrTy = Ctx.getPointerType(elemTy);
        auto *decay = ImplicitCastExpr_Create(Ctx, ptrTy,
            clang::CastKind::CK_ArrayToPointerDecay,
            expr, nullptr, RVALUE, *new clang::FPOptionsOverride());
        return UnaryOperator::Create(Ctx, decay, op, elemTy,
            clang::ExprValueKind::VK_LValue, clang::OK_Ordinary,
            expr->getExprLoc(), false, *new clang::FPOptionsOverride());
    }
    if (op == clang::UnaryOperatorKind::UO_Deref && expr->getValueKind() != RVALUE)
        expr = getImplicitExpr(expr, clang::CastKind::CK_LValueToRValue, expr->getType()).getAs<Expr>();
    return UnaryOperator::Create(Ctx,
                                 expr,
                                 op,
                                 expr->getType(),
                                 clang::ExprValueKind::RVALUE,
                                 expr->getObjectKind(),
                                 expr->getExprLoc(),
                                 false,
                                 *new clang::FPOptionsOverride()
    );

}

clang::ParenExpr* CXXAstTransform::CreateParenExpr(clang::Expr *subExpr) {
    return new (Ctx) clang::ParenExpr(clang::SourceLocation(), clang::SourceLocation(), subExpr);
}

bool CXXAstTransform::replaceExprInParent(clang::Stmt *parent, clang::Expr *oldExpr, clang::Expr *newExpr) {
    if (!parent || !oldExpr || !newExpr) return false;
    if (auto *B = dyn_cast<clang::BinaryOperator>(parent)) {
        if (B->getLHS() == oldExpr) { B->setLHS(newExpr); return true; }
        if (B->getRHS() == oldExpr) { B->setRHS(newExpr); return true; }
    } else if (auto *U = dyn_cast<clang::UnaryOperator>(parent)) {
        if (U->getSubExpr() == oldExpr) { U->setSubExpr(newExpr); return true; }
    } else if (auto *P = dyn_cast<clang::ParenExpr>(parent)) {
        if (P->getSubExpr() == oldExpr) { P->setSubExpr(newExpr); return true; }
    } else if (auto *C = dyn_cast<clang::CastExpr>(parent)) {
        // ImplicitCastExpr / ExplicitCastExpr: replace the operand, keep the cast.
        // (comma expression's type == CAS type, so the cast still type-checks)
        if (C->getSubExpr() == oldExpr) { C->setSubExpr(newExpr); return true; }
    } else if (auto *W = dyn_cast<clang::WhileStmt>(parent)) {
        if (W->getCond() == oldExpr) { W->setCond(newExpr); return true; }
    } else if (auto *D = dyn_cast<clang::DoStmt>(parent)) {
        if (D->getCond() == oldExpr) { D->setCond(newExpr); return true; }
    } else if (auto *F = dyn_cast<clang::ForStmt>(parent)) {
        if (F->getCond() == oldExpr) { F->setCond(newExpr); return true; }
    } else if (auto *I = dyn_cast<clang::IfStmt>(parent)) {
        if (I->getCond() == oldExpr) { I->setCond(newExpr); return true; }
    } else if (auto *Call = dyn_cast<clang::CallExpr>(parent)) {
        for (unsigned i = 0; i < Call->getNumArgs(); ++i)
            if (Call->getArg(i) == oldExpr) { Call->setArg(i, newExpr); return true; }
    } else if (auto *AS = dyn_cast<clang::ArraySubscriptExpr>(parent)) {
        // base = LHS, index = RHS
        if (AS->getLHS() == oldExpr) { AS->setLHS(newExpr); return true; }
        if (AS->getRHS() == oldExpr) { AS->setRHS(newExpr); return true; }
    } else if (auto *ME = dyn_cast<clang::MemberExpr>(parent)) {
        if (ME->getBase() == oldExpr) { ME->setBase(newExpr); return true; }
    } else if (auto *R = dyn_cast<clang::ReturnStmt>(parent)) {
        if (R->getRetValue() == oldExpr) { R->setRetValue(newExpr); return true; }
    } else if (auto *IL = dyn_cast<clang::InitListExpr>(parent)) {
        for (unsigned i = 0; i < IL->getNumInits(); ++i)
            if (IL->getInit(i) == oldExpr) { IL->setInit(i, newExpr); return true; }
    } else if (auto *CS = dyn_cast<clang::CompoundStmt>(parent)) {
        // CAS used as a standalone expression statement: its parent is the
        // enclosing compound; replace the slot in the body array.
        for (unsigned i = 0; i < CS->size(); ++i) {
            if (CS->body_begin()[i] == oldExpr) {
                CS->body_begin()[i] = newExpr;
                return true;
            }
        }
    }
    return false;
}

FunctionDecl *CXXAstTransform::getImportFunction(string funcName) {
    for (auto func: this->importFunctions) {
        if (func->getNameAsString()==funcName) {
            return func;
        }
    }
    return nullptr;
}

void CXXAstTransform::setMutexsyncDecl(CXXConstructorDecl *decl) {
    this->mutexRdDecl = decl;
}

void CXXAstTransform::setMUtexsyncClass(CXXRecordDecl *recordDecl) {
    this->cxxRecordDecl = recordDecl;
}

FunctionDecl *CXXAstTransform::getMutexFunction(int lock) {
    const std::string lock_func = "__RVC_mutex_lock";
    const std::string unlock_func = "__RVC_mutex_unlock";
    if (lock == 1)
        return getImportFunction(lock_func);
    else
        return getImportFunction(unlock_func);
}

/// create a new DeclStmt from old DeclStmt with a newName
/// for pointcut in Loop condition
StmtResult CXXAstTransform::TransformDeclStmt(std::string newName, DeclStmt *declStmt, DeclContext *declContext) {
    auto oldVarDecl = dyn_cast<VarDecl>(declStmt->getSingleDecl());
    auto declType = oldVarDecl->getType();
    auto oldInit = oldVarDecl->getInit();
    if (!declContext)
        declContext = oldVarDecl->getDeclContext();
    clang::Decl *varDecl = clang::VarDecl::Create(
            Ctx,
            declContext,
            clang::SourceLocation(),
            clang::SourceLocation(),
            &IdTable.get(newName),
            declType,
            nullptr,
            clang::SC_None
    );
    if (declContext->isTranslationUnit()) {
        Ctx.getTranslationUnitDecl()->addDecl(varDecl);
    }
    auto newVarDecl = dyn_cast<clang::VarDecl>(varDecl);
    newVarDecl->setInit(oldInit);

    auto newDeclStmt = new(Ctx) clang::DeclStmt(
            clang::DeclGroupRef::Create(
                    Ctx,
                    &varDecl,
                    1
            ),
            clang::SourceLocation(),
            clang::SourceLocation()
    );

    return newDeclStmt;
}

Expr *CXXAstTransform::getOpCallExpr(Expr *lhs, Expr *rhs, CXXRecordDecl *recordDecl, OverloadedOperatorKind op) {
    if (!recordDecl)
        return nullptr;
    CXXMethodDecl *copyAssignDecl = nullptr;
    for (auto *methodDecl: recordDecl->methods()) {
        if (methodDecl->getOverloadedOperator() == op) {
            // This is a copy assignment operator.
            copyAssignDecl = methodDecl->getCanonicalDecl();
            break;
        }
    }
    if (!copyAssignDecl)
        return nullptr;
    auto opCallExpr = CreateOpCallExpr(lhs, rhs, copyAssignDecl, OO_Equal).getAs<CXXOperatorCallExpr>();
    return opCallExpr;
}

/// Decay an array argument type to a pointer to its element type,
/// matching C/C++ function-call semantics: int[4] -> int*.
/// A pointer-to-array (int(*)[4], e.g. produced by getDeclStmtType) decays the same way.
/// Non-array types are returned unchanged.
QualType
CXXAstTransform::decayArrayType(QualType declType) {
    const clang::Type *elemType = nullptr;
    if (const auto *arrType = llvm::dyn_cast_or_null<clang::ArrayType>(declType.getTypePtr()))
        elemType = arrType->getElementType().getTypePtr();
    else if (const auto *ptrType = llvm::dyn_cast_or_null<clang::PointerType>(declType.getTypePtr()))
        if (const auto *innerArr = llvm::dyn_cast_or_null<clang::ArrayType>(ptrType->getPointeeType().getTypePtr()))
            elemType = innerArr->getElementType().getTypePtr();
    if (elemType)
        return Ctx.getPointerType(QualType(elemType, 0));
    return declType;
}

bool
CXXAstTransform::checkType(QualType declType, FunctionDecl *funcDecl) {/// todo :more test with pointer and other type
    declType = decayArrayType(declType.getNonReferenceType());
    if (!(declType->isStructureOrClassType() || declType->isPointerType()))
        return true;

    auto typeString = subreplace(declType.getAsString(), "std::string", "std::basic_string<char>");
    typeString = subreplace(typeString, "std::__cxx11::basic_string<char, struct std::char_traits<char>, class std::allocator<char> >", "std::basic_string<char>");
    typeString = subreplace(typeString, "class", "");
    typeString = subreplace(typeString, "struct", "");
    typeString = subreplace(typeString, "const", "");
    typeString.erase(std::remove_if(typeString.begin(), typeString.end(), [](char c) {
        return (c == ' ');
    }), typeString.end());

    for (int i = 0; i < funcDecl->getNumParams(); i++) {
        auto paramType = funcDecl->getParamDecl(i)->getType().getUnqualifiedType();
        string paramTypeString;
        paramTypeString = subreplace(paramType.getNonReferenceType().getAsString(), "std::string",
                                     "std::basic_string<char>");
        paramTypeString = subreplace(paramTypeString, "class", "");
        paramTypeString = subreplace(paramTypeString, "struct", "");
        paramTypeString.erase(std::remove_if(paramTypeString.begin(), paramTypeString.end(), [](char c) {
            return (c == ' ');
        }), paramTypeString.end());
        //outs()<<typeString<<"=="<<paramTypeString<<"\n";
        StringRef param(paramTypeString);
        StringRef arg(typeString);
        if (paramTypeString == typeString||param.endswith(arg)||arg.endswith(param))
            return true;
        if (paramType->isPointerType()) {
            if (paramType->isVoidPointerType() && declType->isPointerType())
                return true;
        }
//        outs()<<i<<":"<<paramTypeString<<"\n";
    }
    return false;
}

void CXXAstTransform::traverseDecl() {
    asContext.traverseDecl();
}
void CXXAstTransform::addRetainStmts(vector<clang::Stmt*> stmts)
{
    for(auto stmt:stmts)
    {
        this->retainStmts.push_back(stmt);
    }
}

/// Convert VarType (from pointcut.h) to Clang QualType
QualType CXXAstTransform::getQualType(VarType varType) {
    QualType baseType;
    switch (varType.getParamType()) {
        case VOID:  baseType = Ctx.VoidTy; break;
        case INT:   baseType = Ctx.IntTy; break;
        case FLOAT: baseType = Ctx.FloatTy; break;
        case DOUBLE:baseType = Ctx.DoubleTy; break;
        case CHAR:  baseType = Ctx.CharTy; break;
        case SHORT: baseType = Ctx.ShortTy; break;
        case ANY:   baseType = Ctx.VoidPtrTy; break;
        default:    baseType = Ctx.VoidPtrTy; break;
    }
    string pointer = varType.getPointer();
    if (!pointer.empty()) {
        for (int i = 0; i < pointer.size(); i++) {
            if (pointer[i] == '*') {
                baseType = Ctx.getPointerType(baseType);
            }
        }
    }
    return baseType;
}

/// Look up function in AST; if not found, create a forward declaration.
/// This enables calling user-defined assertion functions that aren't in the RVC header.
FunctionDecl* CXXAstTransform::getOrCreateFuncDecl(const string &funcName, vector<Param> params) {
    // First, check importFunctions (RVC functions imported from __RVC_*.h)
    FunctionDecl *found = getImportFunction(funcName);
    if (found) return found;

    // Also try to find in the main AST context
    auto matcher = ast_matchers::functionDecl(ast_matchers::hasName(funcName));
    auto MatchRes = ast_matchers::match(matcher.bind("funcDecl"), Ctx);
    if (!MatchRes.empty()) {
        auto *funcDecl = const_cast<FunctionDecl *>(
            MatchRes[0].getNodeAs<FunctionDecl>("funcDecl"));
        if (funcDecl) return funcDecl;
    }

    // Not found — create a forward declaration with the advice parameter types
    SmallVector<QualType, 4> paramTypes;
    for (auto &param : params) {
        paramTypes.push_back(getQualType(param.getVarType()));
    }

    QualType returnType = Ctx.VoidTy;
    FunctionProtoType::ExtProtoInfo EPI;
    QualType funcType = Ctx.getFunctionType(returnType, paramTypes, EPI);

    FunctionDecl *funcDecl = FunctionDecl::Create(
        Ctx,
        Ctx.getTranslationUnitDecl(),
        SourceLocation(),
        SourceLocation(),
        DeclarationName(&IdTable.get(funcName)),
        funcType,
        nullptr,
        SC_Extern);

    SmallVector<ParmVarDecl*, 4> paramDecls;
    for (unsigned i = 0; i < params.size(); i++) {
        ParmVarDecl *paramDecl = ParmVarDecl::Create(
            Ctx,
            funcDecl,
            SourceLocation(),
            SourceLocation(),
            &IdTable.get(params[i].paramToString()),
            paramTypes[i],
            Ctx.getTrivialTypeSourceInfo(paramTypes[i]),
            SC_None,
            nullptr);
        paramDecls.push_back(paramDecl);
    }
    funcDecl->setParams(paramDecls);

    Ctx.getTranslationUnitDecl()->addDecl(funcDecl);
    importFunctions.push_back(funcDecl);
    return funcDecl;
}
