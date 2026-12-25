

#include "cxx/CXXAstTransform.h"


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



void CXXAstTransform::setEnv(const Env &pEnv) {
    this->env = pEnv;
}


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
            callExprParent = asContext.getParents(*callExprParent).empty() ? nullptr : const_cast<Stmt *>(asContext.getParents(*callExprParent)[0].get<Stmt>());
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
                    auto argExpr = E->getArg(i)->IgnoreCasts();
                    declVarName = jp.getAdvice().getCorreParam(idList[i]).paramToString() + varIndex;
                    /// TODO:no test
                    if (isa<DeclRefExpr>(argExpr))
                        declType = getDeclStmtType(argExpr->getType().getUnqualifiedType(), jp, base);
                    else
                        declType = argExpr->getType();

                    if (!checkType(declType, funcDecl))
                        return E;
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
    auto oldBody= dyn_cast<CompoundStmt>(func->getBody());
    auto newCompound=this->InsertToBody(oldBody,this->retainStmts, nullptr,BEFORE);
    if (!this->replaceCompoundStmt(oldBody,newCompound))
        llvm::errs() << "modify Compound failed!" << "\n";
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
            constructExprParent = asContext.getParents(*constructExprParent).empty() ? nullptr : const_cast<Stmt *>(asContext.getParents(*constructExprParent)[0].get<Stmt>());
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

                    auto argExpr = E->getArg(i)->IgnoreCasts();
                    declVarName = jp.getAdvice().getCorreParam(idList[i]).paramToString() + varIndex;
                    /// TODO:no test
                    if (isa<DeclRefExpr>(argExpr))
                        declType = getDeclStmtType(argExpr->getType().getUnqualifiedType(), jp, base);
                    else
                        declType = argExpr->getType().getUnqualifiedType();
                    if (!checkType(declType, funcDecl))
                        return E;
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

    clang::ast_matchers::dynamic::Parser::Sema* sema = nullptr;
    llvm::StringRef matcherCodeRef(matcherCode);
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
        deleteExprParent = asContext.getParents(*deleteExprParent).empty() ? nullptr : const_cast<Stmt *>(asContext.getParents(*deleteExprParent)[0].get<Stmt>());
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
    bool forceInsertAfter = false;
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

    declStmt = CreateDeclStmt(declVarName, lhs,
                              declType).getAs<DeclStmt>();
    
    binaryOperator = this->createBinaryOperator(declStmt, lhs);
    binaryOperators.push_back(binaryOperator);
    declStmts.push_back(declStmt);
    callExpr = CreateCallExpr(declStmts, funcDecl, additionalArgs,lhs);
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
        deleteExprParent = asContext.getParents(*deleteExprParent).empty() ? nullptr : const_cast<Stmt *>(asContext.getParents(*deleteExprParent)[0].get<Stmt>());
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
    auto constructExprParent = this->getCompoundParent(E);
    if (constructExprParent == nullptr&&!this->isRetain)
        return E;
    Stmt *parentStmt = this->getParentStmt(E);
    if(constructExprParent) {
        if (isa<ReturnStmt>(constructExprParent)) {
            parentStmt = constructExprParent;
            constructExprParent = asContext.getParents(*constructExprParent).empty() ? nullptr : const_cast<Stmt *>(asContext.getParents(*constructExprParent)[0].get<Stmt>());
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
        deleteExprParent = asContext.getParents(*deleteExprParent).empty() ? nullptr : const_cast<Stmt *>(asContext.getParents(*deleteExprParent)[0].get<Stmt>());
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

ExprResult CXXAstTransform::TransformMemberExpr(MemberExpr *memberExpr, BasePointcut &base, JointPoint &jp) {
    this->isInCond = false;
    this->isInsertToLoop = false;
    this->isInsertLoopOnly = false;
    auto memberExprParent = this->getCompoundParent(memberExpr);
    if (memberExprParent == nullptr)
        return memberExpr;
    Stmt *parentStmt = this->getParentStmt(memberExpr);
    /// deal with deref pointcut in return stmt
    if (isa<ReturnStmt>(memberExprParent)) {
        parentStmt = memberExprParent;
        memberExprParent = asContext.getParents(*memberExprParent).empty() ? nullptr : const_cast<Stmt *>(asContext.getParents(*memberExprParent)[0].get<Stmt>());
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
        for (auto binary: binaryOperatorForLoop)
            sts.push_back(binary);
        auto flag = this->setBodyInCond(parentStmt, sts, callExpr);
        assert(flag && "Wrong happens in pointcut in loop cond !\n");
        this->isInsertToLoop = false;
    }
    return memberExpr;
}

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
        declRefExprParent = asContext.getParents(*declRefExprParent).empty() ? nullptr : const_cast<Stmt *>(asContext.getParents(*declRefExprParent)[0].get<Stmt>());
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
        arraySubscriptExprParent = asContext.getParents(*arraySubscriptExprParent).empty() ? nullptr : const_cast<Stmt *>(asContext.getParents(*arraySubscriptExprParent)[0].get<Stmt>());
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
        for (auto binary: binaryOperatorForLoop)
            sts.push_back(binary);
        auto flag = this->setBodyInCond(parentStmt, sts, callExpr);

        assert(flag && "Wrong happens in pointcut in loop cond !\n");
        this->isInsertToLoop = false;

    }
    return arraySubscriptExpr;
}

bool CXXAstTransform::setCompoundStmt(Stmt *sourceStmt, Stmt *targetStmt, CompoundStmt *newCompound) {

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
        return true;
    }
}

Stmt *CXXAstTransform::getParentStmt(Stmt *child) {
    auto parents = asContext.getParents(*child);
    Stmt *st = const_cast<Stmt *>(parents[0].get<Stmt>());
    Stmt *preSt = child;
    while (!parents.empty()) {
        Decl *decl = const_cast<Decl *>(parents[0].get<Decl>());
        if (decl) {
            parents = asContext.getParents(*decl);
            if(isa<TranslationUnitDecl>(decl))
                return nullptr;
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
                return st;
            }
            parents = asContext.getParents(*st);
        }
        preSt = st;
        st = const_cast<Stmt *>(parents[0].get<Stmt>());
    }
    return st;
}

Stmt *CXXAstTransform::getParentStmt2(Stmt *child) {
    auto parents = asContext.getParents(*child);
    Stmt *st = const_cast<Stmt *>(parents[0].get<Stmt>());
    Stmt *preSt = child;
    while (!parents.empty()) {
        Decl *decl = const_cast<Decl *>(parents[0].get<Decl>());
        if (decl) {
            parents = asContext.getParents(*decl);
            if(isa<TranslationUnitDecl>(decl))
                return nullptr;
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
                return st;
            }
            parents = asContext.getParents(*st);
        }
        preSt = st;
        st = const_cast<Stmt *>(parents[0].get<Stmt>());
    }
    return st;
}

bool CXXAstTransform::replaceCompoundStmt(CompoundStmt *oldCompound, CompoundStmt *newCompound) {
    auto declOrStmtOfCompound = (asContext.getParents(*oldCompound).empty() ? clang::DynTypedNode() : asContext.getParents(*oldCompound)[0]);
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

StmtResult CXXAstTransform::CreateDeclStmt(const std::string &varName, clang::Stmt *expr, QualType declType,
                                           DeclContext *declContext, bool isInit) {
    if (!declContext)
        declContext = getDeclContext(expr);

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
StmtResult CXXAstTransform::CreateDeclStmt(const std::string &varName, clang::Expr *expr, QualType declType,
                                           DeclContext *declContext, bool isInit) {

    if (!declContext)
        declContext = getDeclContext(expr);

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

void CXXAstTransform::setAspectUnit() {
    //auto astPath = headerPath.substr(0, headerPath.find_last_of('.')) + ".ast";
    //astPath = "/home/xyc/CLionProjects/aspectc/aspectcc/test/cxx/Unit-test/MF/__RVC_MF_Monitor.ast";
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
Stmt *CXXAstTransform::getCompoundParent(Stmt *st) {
    auto parents = asContext.getParents(*st);
    if (parents.empty()) {
        return nullptr;   // no parent — can't find compound
    }
    auto parent = parents[0];
    auto parentStmt = parent.get<Stmt>();
    /// may be a DeclStmt
    auto parentDecl = parent.get<Decl>();
    auto child = st;
    if (parentDecl) {
        auto declParents = asContext.getParents(*parentDecl);
        if (declParents.empty()) return nullptr;
        parent = declParents[0];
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
    while (parentStmt && !isa<CompoundStmt>(parentStmt)) {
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
                    { auto _pl = asContext.getParents(*child); if (_pl.empty()) return nullptr; parent = _pl[0]; }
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
                    { auto _pl = asContext.getParents(*child); if (_pl.empty()) return nullptr; parent = _pl[0]; }
                    parentStmt = parent.get<Stmt>();
                    continue;
                } else {
                    break;
                }
            } else if (auto switchStmt = dyn_cast_or_null<SwitchStmt>(parentStmt)) {
                if (switchStmt->getCond() == child) {
                    this->isInCond = true;
                    child = const_cast<Stmt *>(parentStmt);
                    { auto _pl = asContext.getParents(*child); if (_pl.empty()) return nullptr; parent = _pl[0]; }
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
                    { auto _pl = asContext.getParents(*child); if (_pl.empty()) return nullptr; parent = _pl[0]; }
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
                    { auto _pl = asContext.getParents(*child); if (_pl.empty()) return nullptr; parent = _pl[0]; }
                    parentStmt = parent.get<Stmt>();
                    continue;
                } else {
                    break;
                }
            } else if (auto forRangeStmt = dyn_cast_or_null<CXXForRangeStmt>(parentStmt)) {
                if (forRangeStmt->getBody() == child) {
                    break;
                } else {
                    return nullptr;
                }
            }
        }
        child = const_cast<Stmt *>(parentStmt);
        { auto _pl = asContext.getParents(*child); if (_pl.empty()) return nullptr; parent = _pl[0]; }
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

DeclContext *CXXAstTransform::getDeclContext(Stmt *st) {
    auto parent = (asContext.getParents(*st).empty() ? clang::DynTypedNode() : asContext.getParents(*st)[0]);
    auto parentDecl = parent.get<Decl>();
    while (!parentDecl) {
        auto child = parent;
        parent = asContext.getParents(child)[0];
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



CallExpr *CXXAstTransform::CreateCallExpr(const vector<DeclStmt *> &declStmts, FunctionDecl *funcDecl,
                                          const vector<Expr *> additionExprs, Stmt *st, Decl *ogDecl) {
    vector<clang::Expr *> argsVec;
    bool insertPath= false;
    if(funcDecl) {
        for (auto param: funcDecl->parameters()) {
            if (param->getNameAsString().find("loc") != std::string::npos) {
                insertPath = true;
                break;
            }
        }
        if ((funcDecl->param_size() != 1 || !insertPath) && funcDecl->param_size() > 0) {
            int argCount = std::min((int)declStmts.size(), (int)funcDecl->param_size());
            for (int i = 0; i < argCount; i++) {
                auto decl = declStmts[i];
                auto varDecl = decl->getSingleDecl();
                auto type = dyn_cast<VarDecl>(varDecl)->getType().getNonReferenceType();
                auto argType = funcDecl->getParamDecl(i)->getType();
                clang::Expr *declRefExprForArg = new(Ctx) clang::DeclRefExpr(
                        Ctx,
                        dyn_cast<clang::ValueDecl>(varDecl),
                        false,
                        type,
                        clang::ExprValueKind::VK_LValue,
                        clang::SourceLocation()
                );
                if (!argType->isReferenceType()) {
                    clang::Expr *implicitCastExpr = ImplicitCastExpr_Create(
                            Ctx,
                            type,
                    /* CastKind=*/clang::CastKind::CK_LValueToRValue,
                    /* Expr=*/const_cast<Expr *>(declRefExprForArg),
                    /* CXXCastPath=*/nullptr,
                    /* ExprValueKind=*/RVALUE,
                            *new FPOptionsOverride());
                    if (argType.getAsString() != type.getAsString()) {
                        implicitCastExpr = ImplicitCastExpr_Create(
                                Ctx,
                                argType,
                        /* CastKind=*/clang::CastKind::CK_BitCast,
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


    return callExpr;
}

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
        if (baseStmt->hasElseStorage()) {
            newCompound = this->InsertToBody(baseStmt->getElse(), stmts, callExpr, BEFORE);
            baseStmt->setElse(newCompound);
        }
    } else {
        return false;
    }
    asContext.updateParentMap(newCompound, DynTypedNode::create(*base));
    return true;
}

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

            //llvm 15
            CXXCastPath BasePath;  // 默认创建一个空的路径
            rhs = ImplicitCastExpr::Create(Ctx, lhsType, CastKind::CK_BitCast, RefExpr, &BasePath, clang::VK_XValue,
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

            //llvm 15
            CXXCastPath BasePath;  // 默认创建一个空的路径
            rhs = ImplicitCastExpr::Create(Ctx, lhsType, CastKind::CK_BitCast, expr, &BasePath, clang::VK_XValue,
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

BinaryOperator *
CXXAstTransform::createBinaryOperator(Expr *rhs, Expr *lhs, clang::BinaryOperatorKind operatorKind, QualType resTy) {
    auto *fpOptionsOverride = new clang::FPOptionsOverride();
    auto binaryOperator = clang::BinaryOperator::Create(Ctx,
                                                        rhs,
                                                        lhs,
                                                        operatorKind,
                                                        resTy,
                                                        RVALUE,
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

CompoundStmt *CXXAstTransform::InsertToBody(clang::Stmt *oldBody, const vector<DeclStmt *> &declStmts,
                                            const vector<BinaryOperator *> &binaryOperators,
                                            clang::CallExpr *callExpr,
                                            Stmt *matchSt, AdviceType adType, bool insertOriginSt = true,
                                            bool forceInsertAfter = false, bool forceInsertBefore = false) {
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
    while (true) {
        auto parents = asContext.getParents(*res);
        if (parents.empty()) break;
        auto parentExprNode = parents[0].get<Expr>();
        if (parentExprNode == parentExpr) break;
        res = const_cast<Expr *>(parentExprNode);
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

bool
CXXAstTransform::checkType(QualType declType, FunctionDecl *funcDecl) {/// todo :more test with pointer and other type
    declType = declType.getNonReferenceType();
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
        case ULONG: baseType = Ctx.UnsignedLongTy; break;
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

Expr* CXXAstTransform::buildLocArg(const std::string& loc) {
    // char[N] -> char*  (matches ms_* "..., char* loc)" params, like __RVC_*)
    QualType arrTy = Ctx.getConstantArrayType(Ctx.CharTy,
            llvm::APInt(32, loc.size() + 1), nullptr,
            clang::ArrayType::ArraySizeModifier::Normal, 0);
    auto* lit = clang::StringLiteral::Create(Ctx, loc,
            clang::StringLiteral::StringKind::UTF8, false, arrTy, SourceLocation());
    return ImplicitCastExpr_Create(Ctx, Ctx.getPointerType(Ctx.CharTy),
            clang::CastKind::CK_ArrayToPointerDecay, lit, nullptr,
            RVALUE, *new clang::FPOptionsOverride());
}

clang::CallExpr* CXXAstTransform::buildMsCall(const std::string& funcName,
                                              const std::vector<Param>& paramTypes,
                                              std::vector<clang::Expr*>& args) {
    FunctionDecl* fd = getOrCreateFuncDecl(funcName, paramTypes);
    // Cast each arg to the FunctionDecl's ACTUAL param type so the call args
    // match canonically (getOrCreateFuncDecl may return the real decl from
    // memsafe_api.h with const-qualified params, or a created one — either way
    // this guarantees a match and avoids the CGCall "type mismatch" assertion).
    for (size_t i = 0; i < args.size() && i < fd->param_size(); i++) {
        QualType pt = fd->getParamDecl(i)->getType();
        Expr* a = args[i];
        if (a->getType().getCanonicalType() != pt.getCanonicalType()) {
            if (a->isGLValue())
                a = ImplicitCastExpr_Create(Ctx, a->getType(),
                        clang::CastKind::CK_LValueToRValue, a, nullptr,
                        RVALUE, *new clang::FPOptionsOverride());
            clang::CastKind ck = pt->isPointerType() ? clang::CastKind::CK_BitCast
                                                     : clang::CastKind::CK_IntegralCast;
            a = ImplicitCastExpr_Create(Ctx, pt, ck, a, nullptr,
                    RVALUE, *new clang::FPOptionsOverride());
            args[i] = a;
        }
    }
    Expr* funcRef = CreateDeclRefExprForFunc(fd).getAs<Expr>();
    Expr* funcPtr = ImplicitCastExpr_Create(Ctx, Ctx.getPointerType(fd->getType()),
            clang::CastKind::CK_FunctionToPointerDecay, funcRef, nullptr,
            RVALUE, *new clang::FPOptionsOverride());
    llvm::ArrayRef<clang::Expr*> argArr(args);
    return CallExpr_Create(Ctx, funcPtr, argArr, Ctx.VoidTy, RVALUE,
                           SourceLocation(), *new clang::FPOptionsOverride());
}

void CXXAstTransform::memsafeFree(clang::CallExpr* freeCall) {
    if (freeCall->getNumArgs() < 1) return;
    Stmt* compound = getCompoundParent(freeCall);
    if (!compound) return;
    Expr* arg0 = freeCall->getArg(0)->IgnoreParenImpCasts();
    // load arg0 (if lvalue) then cast to void* for ms_free. Pick the cast kind
    // by source type: a bare integer literal like free(0) / realloc(0, n) must
    // use IntToPtr — a BitCast from int to pointer is invalid IR and trips a
    // "Invalid constantexpr cast" assertion in codegen.
    Expr* pArg = arg0;
    if (pArg->isGLValue())
        pArg = ImplicitCastExpr_Create(Ctx, pArg->getType(),
                clang::CastKind::CK_LValueToRValue, pArg, nullptr,
                RVALUE, *new clang::FPOptionsOverride());
    if (pArg->getType() != Ctx.VoidPtrTy) {
        clang::CastKind ck = pArg->getType()->isPointerType()
                ? clang::CastKind::CK_BitCast
                : clang::CastKind::CK_IntegralToPointer;
        pArg = ImplicitCastExpr_Create(Ctx, Ctx.VoidPtrTy,
                ck, pArg, nullptr,
                RVALUE, *new clang::FPOptionsOverride());
    }
    std::string loc = freeCall->getBeginLoc().printToString(Ctx.getSourceManager());
    Expr* locArg = buildLocArg(loc);
    std::vector<Param> params = { Param(VarType("void*", true), "p"),
                                  Param(VarType("char*", true), "loc") };
    std::vector<clang::Expr*> args = { pArg, locArg };
    clang::CallExpr* call = buildMsCall("ms_free", params, args);
    std::vector<DeclStmt*> ds;
    std::vector<BinaryOperator*> bo;
    CompoundStmt* newCompound = InsertToBody(compound, ds, bo, call,
                                             freeCall, BEFORE, true, false, false);
    if (auto* oldC = dyn_cast<CompoundStmt>(compound))
        replaceCompoundStmt(oldC, newCompound);
}

void CXXAstTransform::memsafeDeref(clang::UnaryOperator* derefOp) {
    // short-circuit guard (`if (p && *p)`, `p ? *p : 0`): the check runs
    // unconditionally before the statement and would dereference-check p
    // exactly when the original code skips it
    if (inShortCircuitPath(derefOp)) return;
    Expr* operand = derefOp->getSubExpr()->IgnoreParenImpCasts();
    Stmt* compound = getCompoundParent(derefOp);
    if (!compound) return;
    // deref inside return/case/label: getCompoundParent hands back the
    // WRAPPING statement itself — climb one more level so the anchor lands
    // on it inside the real enclosing compound (otherwise the insertion is
    // silently dropped and the access goes unchecked)
    if (!isa<clang::CompoundStmt>(compound)) {
        Stmt* outer = getCompoundParent(compound);
        if (!outer) return;
        compound = outer;
    }
    const auto* ptrTy = operand->getType()->getAs<clang::PointerType>();
    if (!ptrTy) return;   // only object pointers
    int longWidth = Ctx.getTargetInfo().getLongWidth();

    // `*p++`: strip the ++/-- wrapper — the injected check must NOT re-run
    // the side effect; the pre-increment value of p IS the accessed address.
    if (auto* uo = dyn_cast<clang::UnaryOperator>(operand))
        if (uo->isIncrementDecrementOp())
            operand = uo->getSubExpr()->IgnoreParenImpCasts();

    // If operand is pointer arithmetic (p+n or n+p), extract base pointer and offset
    // so the shadow lookup finds metadata at the BASE address, not at p+n.
    Expr* baseForLookup = operand;
    Expr* idxExpr = nullptr;  // integer index if pointer arithmetic found
    if (auto* bo = dyn_cast<clang::BinaryOperator>(operand)) {
        if (bo->isAdditiveOp()) {
            Expr* lhs = bo->getLHS()->IgnoreParenImpCasts();
            Expr* rhs = bo->getRHS()->IgnoreParenImpCasts();
            if (lhs->getType()->isPointerType()) {
                baseForLookup = lhs;
                idxExpr = rhs;
            } else if (rhs->getType()->isPointerType()) {
                baseForLookup = rhs;
                idxExpr = lhs;
            }
        }
    }
    // `*(p + i++)`: the offset expression cannot be re-evaluated by the
    // check — skip this access point entirely (semantics over coverage)
    if (idxExpr && exprHasSideEffects(idxExpr)) return;

    // basePtr: baseForLookup -> void*
    Expr* baseArg = baseForLookup;
    if (baseArg->isGLValue())
        baseArg = ImplicitCastExpr_Create(Ctx, baseArg->getType(),
                clang::CastKind::CK_LValueToRValue, baseArg, nullptr,
                RVALUE, *new clang::FPOptionsOverride());
    if (baseArg->getType() != Ctx.VoidPtrTy)
        baseArg = ImplicitCastExpr_Create(Ctx, Ctx.VoidPtrTy,
                clang::CastKind::CK_BitCast, baseArg, nullptr,
                RVALUE, *new clang::FPOptionsOverride());

    // off: 0 if simple *p, or idx*sizeof(T) if *(p+idx)
    QualType pointeeTy = ptrTy->getPointeeType();
    uint64_t elemSz = Ctx.getTypeSizeInChars(pointeeTy).getQuantity();
    if (elemSz == 0) elemSz = 1;
    Expr* offArg;
    if (idxExpr) {
        // off = idx * elemSz (long)
        Expr* idxLong = idxExpr;
        if (idxLong->isGLValue())
            idxLong = ImplicitCastExpr_Create(Ctx, idxLong->getType(),
                    clang::CastKind::CK_LValueToRValue, idxLong, nullptr,
                    RVALUE, *new clang::FPOptionsOverride());
        idxLong = ImplicitCastExpr_Create(Ctx, Ctx.LongTy,
                clang::CastKind::CK_IntegralCast, idxLong, nullptr,
                RVALUE, *new clang::FPOptionsOverride());
        Expr* szLit = clang::IntegerLiteral::Create(Ctx,
                llvm::APInt(longWidth, elemSz), Ctx.LongTy, SourceLocation());
        offArg = createBinaryOperator(idxLong, szLit,
                clang::BinaryOperatorKind::BO_Mul, Ctx.LongTy);
    } else {
        offArg = clang::IntegerLiteral::Create(Ctx,
                llvm::APInt(longWidth, 0), Ctx.LongTy, SourceLocation());
    }

    // accessSz = sizeof(pointee)
    Expr* szArg = clang::IntegerLiteral::Create(Ctx,
            llvm::APInt(longWidth, elemSz), Ctx.UnsignedLongTy, SourceLocation());
    std::string loc = derefOp->getBeginLoc().printToString(Ctx.getSourceManager());
    Expr* locArg = buildLocArg(loc);
    std::vector<Param> params = { Param(VarType("void*", true), "basePtr"),
                                  Param(VarType("long", false), "off"),
                                  Param(VarType("unsigned long", false), "accessSz"),
                                  Param(VarType("char*", true), "loc") };
    std::vector<clang::Expr*> args = { baseArg, offArg, szArg, locArg };
    clang::CallExpr* call = buildMsCall("ms_load", params, args);
    // Climb to the statement that is a direct child of the enclosing compound
    // (the stmt containing `*p`) — InsertToBody anchors on it.
    Stmt* matchSt = derefOp;
    // Resolve the direct-child statement FIRST, then inject ms_check_uninit
    // anchored on it. Passing the raw derefOp (for `*p = 1` the direct child
    // is the assignment, not the deref) makes InsertToBody miss its anchor and
    // silently drop ms_check_uninit.
    auto cur = DynTypedNode::create(*static_cast<clang::Stmt*>(derefOp));
    for (int depth = 0; depth < 10; depth++) {
        auto parents = asContext.getParents(cur);
        if (parents.begin() == parents.end()) break;
        auto parent = *parents.begin();
        if (auto* cs = parent.get<clang::CompoundStmt>())
            if (cs == dyn_cast<clang::CompoundStmt>(compound)) break;   // cur is the direct child
        if (auto* s = parent.get<clang::Stmt>()) matchSt = const_cast<clang::Stmt*>(s);
        else if (auto* vdParent = parent.get<clang::VarDecl>()) {
            // deref used as a declaration initializer (`int v = *p;`): the
            // anchor is the enclosing DeclStmt — the raw deref is not a direct
            // child of the compound, so InsertToBody would drop it silently
            auto vdParents = asContext.getParents(*vdParent);
            if (vdParents.empty()) break;
            if (auto* dsNode = vdParents[0].get<clang::DeclStmt>())
                matchSt = const_cast<clang::DeclStmt*>(dsNode);
            else break;
            cur = vdParents[0];
            continue;
        }
        else break;
        cur = parent;
    }
    // Inject ms_check_uninit(&baseVar, loc) BEFORE ms_load, anchored on the
    // resolved direct-child statement so InsertToBody actually inserts it.
    // When the anchor DeclStmt declares the base variable itself
    // (`int *p=&a, b=*p;`), a BEFORE insertion references p before its
    // declaration (LocalDeclMap crash) — inject AFTER instead: p is declared
    // by then, and `int *p, b=*p;` is still correctly flagged as uninit.
    int safety = anchorVarSafety(matchSt, baseForLookup);
    if (idxExpr)
        safety = std::max(safety, anchorVarSafety(matchSt, idxExpr));
    if (safety == 2) return;   // for-init/cond variable: no sound insertion point
    bool deferToAfter = safety == 1;
    // in the defer case the check runs after the DeclStmt: a variable WITH an
    // initializer is necessarily initialized by then (the AFTER check could
    // also land before the injected ms_mark_init — order is not guaranteed);
    // only a variable declared WITHOUT an initializer is a real uninit use
    bool skipUninitCheck = deferToAfter;
    if (skipUninitCheck)
        if (auto* rvd = getRootVarDecl(baseForLookup))
            skipUninitCheck = rvd->getInit() != nullptr;
    if (!skipUninitCheck)
        compound = injectCheckUninit(dyn_cast<clang::CompoundStmt>(compound),
                baseForLookup, loc, matchSt, !deferToAfter);
    if (!compound) return;
    std::vector<DeclStmt*> ds;
    std::vector<BinaryOperator*> bo;
    CompoundStmt* newCompound = InsertToBody(compound, ds, bo, call,
                                             matchSt, deferToAfter ? AFTER : BEFORE,
                                             true, false, false);
    if (auto* oldC = dyn_cast<CompoundStmt>(compound))
        replaceCompoundStmt(oldC, newCompound);
}

void CXXAstTransform::memsafeMalloc(clang::CallExpr* mallocCall, bool isStack,
                                    clang::Expr* sizeOverride) {
    Stmt* compound = getCompoundParent(mallocCall);
    if (!compound) return;
    // Climb to the base var (LHS of `q = malloc()` or VarDecl of `T q = malloc()`)
    // and the direct-child statement that InsertToBody anchors on.
    Expr* baseExpr = nullptr;
    Stmt* matchSt = nullptr;
    auto cur = DynTypedNode::create(*mallocCall);
    for (int depth = 0; depth < 8; depth++) {
        auto parents = asContext.getParents(cur);
        if (parents.begin() == parents.end()) break;
        auto p = *parents.begin();
        if (auto* bo = p.get<clang::BinaryOperator>()) {
            if (bo->isAssignmentOp() && !baseExpr)
                baseExpr = const_cast<Expr*>(bo->getLHS()->IgnoreParenImpCasts());
            matchSt = const_cast<clang::BinaryOperator*>(bo);
            break;
        }
        if (auto* ds = p.get<clang::DeclStmt>()) {
            matchSt = const_cast<clang::DeclStmt*>(ds);
            if (!baseExpr && ds->isSingleDecl())
                if (const auto* vd = dyn_cast<VarDecl>(ds->getSingleDecl()))
                    baseExpr = CreateDeclRefExprForVar(const_cast<VarDecl*>(vd)).getAs<Expr>();
            break;
        }
        if (!baseExpr)
            if (auto* vd = p.get<clang::VarDecl>())
                baseExpr = CreateDeclRefExprForVar(const_cast<VarDecl*>(vd)).getAs<Expr>();
        cur = p;
    }
    if (baseExpr && !baseExpr->getType()->isPointerType()) {
        // Receiver is an aggregate var: `struct S s = { .a = malloc(n) }`.
        // Recover the member path (s.a) so the block registers on the field;
        // without it the old code BitCast the whole struct to void* and
        // tripped an "Invalid cast!" assertion in codegen.
        baseExpr = findInitListMemberReceiver(mallocCall);
    }
    if (!baseExpr || !baseExpr->getType()->isPointerType()) return;   // no pointer receiver -> skip
    if (!matchSt) return;
    if (!sizeOverride && mallocCall->getNumArgs() < 1) return;
    // base (pointer) -> void*
    Expr* baseArg = baseExpr;
    if (baseArg->isGLValue())
        baseArg = ImplicitCastExpr_Create(Ctx, baseArg->getType(),
                clang::CastKind::CK_LValueToRValue, baseArg, nullptr,
                RVALUE, *new clang::FPOptionsOverride());
    if (baseArg->getType() != Ctx.VoidPtrTy)
        baseArg = ImplicitCastExpr_Create(Ctx, Ctx.VoidPtrTy,
                clang::CastKind::CK_BitCast, baseArg, nullptr,
                RVALUE, *new clang::FPOptionsOverride());
    // size (integer) -> unsigned long; safe_malloc passes a compile-time
    // sizeof(T) literal via sizeOverride (evaluating arg0 would re-run the call)
    Expr* sizeExpr = sizeOverride ? sizeOverride
                                  : mallocCall->getArg(0)->IgnoreParenImpCasts();
    // `malloc(n++)`: the size expression cannot be re-evaluated by the
    // injected registration — register with an "unknown size" sentinel
    // (SIZE_MAX: bounds never trip, free/UAF/leak tracking all work)
    if (exprHasSideEffects(sizeExpr))
        sizeExpr = clang::IntegerLiteral::Create(Ctx,
                llvm::APInt::getAllOnes(Ctx.getTargetInfo().getLongWidth()),
                Ctx.UnsignedLongTy, SourceLocation());
    Expr* sizeArg = sizeExpr;
    if (sizeArg->isGLValue())
        sizeArg = ImplicitCastExpr_Create(Ctx, sizeArg->getType(),
                clang::CastKind::CK_LValueToRValue, sizeArg, nullptr,
                RVALUE, *new clang::FPOptionsOverride());
    if (sizeArg->getType() != Ctx.UnsignedLongTy)
        sizeArg = ImplicitCastExpr_Create(Ctx, Ctx.UnsignedLongTy,
                clang::CastKind::CK_IntegralCast, sizeArg, nullptr,
                RVALUE, *new clang::FPOptionsOverride());
    std::string loc = mallocCall->getBeginLoc().printToString(Ctx.getSourceManager());
    Expr* locArg = buildLocArg(loc);
    std::vector<Param> params = { Param(VarType("void*", true), "base"),
                                  Param(VarType("unsigned long", false), "size"),
                                  Param(VarType("char*", true), "loc") };
    std::vector<clang::Expr*> args = { baseArg, sizeArg, locArg };
    clang::CallExpr* call = buildMsCall(isStack ? "ms_alloc_stack" : "ms_alloc", params, args);
    std::vector<DeclStmt*> ds;
    std::vector<BinaryOperator*> bo;
    CompoundStmt* newCompound = InsertToBody(compound, ds, bo, call,
                                             matchSt, AFTER, true, false, false);
    if (auto* oldC = dyn_cast<CompoundStmt>(compound))
        replaceCompoundStmt(oldC, newCompound);
    // mark the result variable as initialized (variable-level init tracking)
    injectMarkInit(newCompound, baseExpr, matchSt);
}

void CXXAstTransform::memsafeSafeMalloc(clang::CallExpr* safeMallocCall) {
    // safe_malloc<T>(T t) allocates sizeof(T) and stores t: the block size is
    // the size of the VALUE argument's type — a compile-time constant, so no
    // runtime re-evaluation of the call (unlike plain malloc's size argument).
    if (safeMallocCall->getNumArgs() < 1) return;
    QualType tTy = safeMallocCall->getArg(0)->getType();
    if (tTy.isNull() || tTy->isIncompleteType()) return;
    uint64_t sz = Ctx.getTypeSizeInChars(tTy).getQuantity();
    if (sz == 0) sz = 1;
    int longWidth = Ctx.getTargetInfo().getLongWidth();
    Expr* sizeOverride = clang::IntegerLiteral::Create(Ctx,
            llvm::APInt(longWidth, sz), Ctx.UnsignedLongTy, SourceLocation());
    memsafeMalloc(safeMallocCall, /*isStack*/false, sizeOverride);
}

// `struct S s = { .a = malloc(n), ... }` — the climb in memsafeMalloc lands on
// the aggregate var `s`; recover the field the call initializes so the block
// registers on `s.a` (the actual pointer). Depth-1 designated/positional struct
// inits only; nested aggregates return null (block stays unregistered).
clang::Expr* CXXAstTransform::findInitListMemberReceiver(clang::CallExpr* call) {
    // walk up from the call to the nearest InitListExpr, remembering the child
    // we came from (that initializer belongs to the field we want). The call
    // itself may BE that child when its type matches the field exactly.
    clang::Expr* init = call;
    auto cur = DynTypedNode::create(*static_cast<clang::Stmt*>(call));
    for (int depth = 0; depth < 8; depth++) {
        auto parents = asContext.getParents(cur);
        if (parents.begin() == parents.end()) { return nullptr; }
        auto p = *parents.begin();
        if (auto* il = p.get<clang::InitListExpr>()) {
            // init must be a DIRECT child of the list; a nested InitListExpr
            // (e.g. `= { .inner = { .a = malloc(..) } }`) is out of scope
            bool direct = false;
            for (unsigned i = 0; i < il->getNumInits(); i++)
                if (il->getInit(i) == init) { direct = true; break; }
            if (!direct) return nullptr;
            // the InitListExpr must belong to a local VarDecl of record type
            auto ilParents = asContext.getParents(*il);
            if (ilParents.empty()) { return nullptr; }
            auto* vd = const_cast<clang::VarDecl*>(ilParents[0].get<clang::VarDecl>());
            if (!vd) { return nullptr; }
            const auto* recTy = vd->getType()->getAs<clang::RecordType>();
            if (!recTy) { return nullptr; }
            clang::RecordDecl* rec = recTy->getDecl();
            // in a semantic InitListExpr, init i corresponds to the i-th field
            // in declaration order (designated inits are resolved by Sema)
            clang::FieldDecl* field = nullptr;
            unsigned idx = 0;
            for (clang::FieldDecl* f : rec->fields()) {
                if (idx >= il->getNumInits()) break;
                if (il->getInit(idx) != init) { idx++; continue; }
                field = f;
                break;
            }
            if (!field || !field->getType()->isPointerType()) { return nullptr; }
            Expr* base = CreateDeclRefExprForVar(vd).getAs<Expr>();
            if (!base) { return nullptr; }
            return clang::MemberExpr::CreateImplicit(Ctx, base, /*IsArrow*/false,
                    field, field->getType(), clang::VK_LValue, clang::OK_Ordinary);
        }
        if (auto* e = p.get<clang::Expr>()) {
            // skip designated-init wrappers: `{ .a = call() }` chains as
            // call -> ICE -> DesignatedInitExpr -> InitListExpr, while
            // getInit(i) returns the semantic child (the ICE) — record that
            if (!isa<clang::DesignatedInitExpr>(e))
                init = const_cast<clang::Expr*>(e);
        }
        else return nullptr;   // only expressions live inside an initializer
        cur = p;
    }
    return nullptr;
}

// Climb from `node` to the statement that is a direct child of `compound`
// (the anchor InsertToBody needs). Passes through VarDecl -> DeclStmt so
// expressions used in declaration initializers (`int v = *p;`) anchor on the
// DeclStmt instead of being silently dropped.
clang::Stmt* CXXAstTransform::resolveDirectChildAnchor(clang::Stmt* node, clang::Stmt* compound) {
    Stmt* matchSt = node;
    auto cur = DynTypedNode::create(*node);
    for (int depth = 0; depth < 10; depth++) {
        auto parents = asContext.getParents(cur);
        if (parents.begin() == parents.end()) break;
        auto parent = *parents.begin();
        if (auto* cs = parent.get<clang::CompoundStmt>())
            if (cs == dyn_cast<clang::CompoundStmt>(compound)) break;   // cur is the direct child
        if (auto* s = parent.get<clang::Stmt>()) matchSt = const_cast<clang::Stmt*>(s);
        else if (auto* vdParent = parent.get<clang::VarDecl>()) {
            auto vdParents = asContext.getParents(*vdParent);
            if (vdParents.empty()) break;
            if (auto* dsNode = vdParents[0].get<clang::DeclStmt>())
                matchSt = const_cast<clang::DeclStmt*>(dsNode);
            else break;
            cur = vdParents[0];
            continue;
        }
        else break;
        cur = parent;
    }
    return matchSt;
}

// trustc_safety.th forget<T>(t): ownership deliberately abandoned without
// freeing. Mark the abandoned block(s) so the exit leak scan stays quiet —
// the TC static layer likewise accepts forget as legal consumption. UAF /
// double-free tracking on the block is unaffected.
// A pointer arg abandons its own block; a record arg abandons the blocks of
// its (depth-1) owned pointer fields.
void CXXAstTransform::memsafeForget(clang::CallExpr* forgetCall) {
    if (forgetCall->getNumArgs() < 1) return;
    // short-circuit path: the injected call would run unconditionally and
    // change semantics — keep the original evaluation conditions
    if (inShortCircuitPath(forgetCall)) return;
    Expr* arg0 = forgetCall->getArg(0)->IgnoreParenImpCasts();
    // the injected call re-evaluates the argument: side-effect-free only
    if (exprHasSideEffects(arg0)) return;
    Stmt* compound = getCompoundParent(forgetCall);
    if (!compound) return;
    std::vector<clang::Expr*> forgetArgs;
    if (arg0->getType()->isPointerType()) {
        forgetArgs.push_back(arg0);
    } else if (arg0->getType()->isRecordType()) {
        auto* dre = dyn_cast<clang::DeclRefExpr>(arg0);
        if (!dre) return;   // field paths need a named aggregate receiver
        auto* vd = dyn_cast<clang::VarDecl>(dre->getDecl());
        if (!vd) return;
        const auto* recTy = vd->getType()->getAs<clang::RecordType>();
        if (!recTy) return;
        Expr* base = CreateDeclRefExprForVar(vd).getAs<Expr>();
        if (!base) return;
        for (clang::FieldDecl* f : recTy->getDecl()->fields())
            if (f->getType()->isPointerType())
                forgetArgs.push_back(clang::MemberExpr::CreateImplicit(Ctx, base,
                        /*IsArrow*/false, f, f->getType(),
                        clang::VK_LValue, clang::OK_Ordinary));
    } else return;
    if (forgetArgs.empty()) return;
    Stmt* matchSt = resolveDirectChildAnchor(forgetCall, compound);
    if (!matchSt) return;
    CompoundStmt* curCompound = dyn_cast<clang::CompoundStmt>(compound);
    for (clang::Expr* fa : forgetArgs) {
        Expr* arg = fa;
        if (arg->isGLValue())
            arg = ImplicitCastExpr_Create(Ctx, arg->getType(),
                    clang::CastKind::CK_LValueToRValue, arg, nullptr,
                    RVALUE, *new clang::FPOptionsOverride());
        if (arg->getType() != Ctx.VoidPtrTy)
            arg = ImplicitCastExpr_Create(Ctx, Ctx.VoidPtrTy,
                    clang::CastKind::CK_BitCast, arg, nullptr,
                    RVALUE, *new clang::FPOptionsOverride());
        std::vector<Param> params = { Param(VarType("void*", true), "p") };
        std::vector<clang::Expr*> args = { arg };
        clang::CallExpr* call = buildMsCall("ms_forget", params, args);
        std::vector<DeclStmt*> ds; std::vector<BinaryOperator*> bo;
        CompoundStmt* nc = InsertToBody(curCompound, ds, bo, call,
                matchSt, AFTER, true, false, false);
        if (auto* oldC = dyn_cast<CompoundStmt>(curCompound))
            replaceCompoundStmt(oldC, nc);
        curCompound = nc;
    }
}

// trustc_safety.th safe_printf(fmt, ...): the wrapper vprintf's fmt inside
// its _Unsafe body (header — uninstrumented). Mirror that deref at the call
// site with ms_load(fmt, 0, 1) so null / uninit / UAF / OOB on fmt is caught.
void CXXAstTransform::memsafeSafePrintf(clang::CallExpr* printfCall) {
    if (printfCall->getNumArgs() < 1) return;
    // short-circuit path (`p && safe_printf((const char*_Borrow)p)`): the
    // injected check would run unconditionally and null-check p exactly when
    // p is null — keep the original evaluation conditions, skip the check
    if (inShortCircuitPath(printfCall)) return;
    Expr* fmt = printfCall->getArg(0)->IgnoreParenImpCasts();
    // an injected check re-evaluates the argument expression: only
    // side-effect-free expressions may be copied (`buf + i++` must run once)
    if (exprHasSideEffects(fmt)) return;
    Stmt* compound = getCompoundParent(printfCall);
    if (!compound) return;
    int longWidth = Ctx.getTargetInfo().getLongWidth();
    // fmt -> void* (string literals decay from char[N] first)
    Expr* fmtArg = fmt;
    if (fmtArg->getType()->isArrayType()) {
        QualType decTy = Ctx.getDecayedType(fmtArg->getType());
        fmtArg = ImplicitCastExpr_Create(Ctx, decTy,
                clang::CastKind::CK_ArrayToPointerDecay, fmtArg, nullptr,
                RVALUE, *new clang::FPOptionsOverride());
    }
    if (fmtArg->isGLValue())
        fmtArg = ImplicitCastExpr_Create(Ctx, fmtArg->getType(),
                clang::CastKind::CK_LValueToRValue, fmtArg, nullptr,
                RVALUE, *new clang::FPOptionsOverride());
    if (fmtArg->getType() != Ctx.VoidPtrTy)
        fmtArg = ImplicitCastExpr_Create(Ctx, Ctx.VoidPtrTy,
                clang::CastKind::CK_BitCast, fmtArg, nullptr,
                RVALUE, *new clang::FPOptionsOverride());
    Expr* offArg = clang::IntegerLiteral::Create(Ctx,
            llvm::APInt(longWidth, 0), Ctx.LongTy, SourceLocation());
    Expr* szArg = clang::IntegerLiteral::Create(Ctx,
            llvm::APInt(longWidth, 1), Ctx.UnsignedLongTy, SourceLocation());
    std::string loc = printfCall->getBeginLoc().printToString(Ctx.getSourceManager());
    std::vector<Param> params = { Param(VarType("void*", true), "basePtr"),
                                  Param(VarType("long", false), "off"),
                                  Param(VarType("unsigned long", false), "accessSz"),
                                  Param(VarType("char*", true), "loc") };
    std::vector<clang::Expr*> args = { fmtArg, offArg, szArg, buildLocArg(loc) };
    clang::CallExpr* call = buildMsCall("ms_load", params, args);
    Stmt* matchSt = resolveDirectChildAnchor(printfCall, compound);
    if (!matchSt) return;
    // fmt declared by the anchor DeclStmt -> inject AFTER (BEFORE would
    // reference it before its declaration point)
    int safety = anchorVarSafety(matchSt, fmt);
    if (safety == 2) return;   // loop/cond-header variable: no sound spot
    bool deferToAfter = safety == 1;
    // same-decl initializer guarantees initialization; only check when the
    // variable is declared WITHOUT an initializer (real uninit use)
    bool skipUninitCheck = false;
    if (deferToAfter)
        if (auto* rvd = getRootVarDecl(fmt))
            skipUninitCheck = rvd->getInit() != nullptr;
    // uninit check first (only fires for named local pointer variables)
    CompoundStmt* cur = skipUninitCheck
            ? dyn_cast<clang::CompoundStmt>(compound)
            : injectCheckUninit(dyn_cast<clang::CompoundStmt>(compound),
                    fmt, loc, matchSt, !deferToAfter);
    if (!cur) return;
    std::vector<DeclStmt*> ds;
    std::vector<BinaryOperator*> bo;
    CompoundStmt* newCompound = InsertToBody(cur, ds, bo, call,
            matchSt, deferToAfter ? AFTER : BEFORE, true, false, false);
    if (auto* oldC = dyn_cast<CompoundStmt>(cur))
        replaceCompoundStmt(oldC, newCompound);
}

// trustc_safety.th safe_swap<T>(left, right): the wrapper dereferences BOTH
// borrow arguments inside its _Unsafe body (header — uninstrumented). Mirror
// with ms_load(arg, 0, sizeof(T)) per arg so null / uninit / UAF / OOB on the
// swapped objects is caught at the call site.
void CXXAstTransform::memsafeSafeSwap(clang::CallExpr* swapCall) {
    if (swapCall->getNumArgs() < 2) return;
    // short-circuit path: injected checks would run unconditionally and
    // change semantics — keep the original evaluation conditions
    if (inShortCircuitPath(swapCall)) return;
    Stmt* compound = getCompoundParent(swapCall);
    if (!compound) return;
    int longWidth = Ctx.getTargetInfo().getLongWidth();
    std::string loc = swapCall->getBeginLoc().printToString(Ctx.getSourceManager());
    Stmt* matchSt = resolveDirectChildAnchor(swapCall, compound);
    if (!matchSt) return;
    CompoundStmt* cur = dyn_cast<clang::CompoundStmt>(compound);
    for (unsigned i = 0; i < 2; i++) {
        Expr* arg = swapCall->getArg(i)->IgnoreParenImpCasts();
        if (!arg->getType()->isPointerType()) continue;
        // injected checks re-evaluate the argument: side-effect-free only
        if (exprHasSideEffects(arg)) continue;
        const auto* ptrTy = arg->getType()->getAs<clang::PointerType>();
        if (!ptrTy) continue;
        uint64_t elemSz = Ctx.getTypeSizeInChars(ptrTy->getPointeeType()).getQuantity();
        if (elemSz == 0) elemSz = 1;
        Expr* baseArg = arg;
        if (baseArg->isGLValue())
            baseArg = ImplicitCastExpr_Create(Ctx, baseArg->getType(),
                    clang::CastKind::CK_LValueToRValue, baseArg, nullptr,
                    RVALUE, *new clang::FPOptionsOverride());
        if (baseArg->getType() != Ctx.VoidPtrTy)
            baseArg = ImplicitCastExpr_Create(Ctx, Ctx.VoidPtrTy,
                    clang::CastKind::CK_BitCast, baseArg, nullptr,
                    RVALUE, *new clang::FPOptionsOverride());
        Expr* offArg = clang::IntegerLiteral::Create(Ctx,
                llvm::APInt(longWidth, 0), Ctx.LongTy, SourceLocation());
        Expr* szArg = clang::IntegerLiteral::Create(Ctx,
                llvm::APInt(longWidth, elemSz), Ctx.UnsignedLongTy, SourceLocation());
        std::vector<Param> params = { Param(VarType("void*", true), "basePtr"),
                                      Param(VarType("long", false), "off"),
                                      Param(VarType("unsigned long", false), "accessSz"),
                                      Param(VarType("char*", true), "loc") };
        std::vector<clang::Expr*> args = { baseArg, offArg, szArg, buildLocArg(loc) };
        clang::CallExpr* call = buildMsCall("ms_load", params, args);
        // arg declared by the anchor DeclStmt -> inject AFTER (BEFORE would
        // reference it before its declaration point)
        int safety = anchorVarSafety(matchSt, arg);
        if (safety == 2) continue;   // loop/cond-header variable: no sound spot
        bool deferToAfter = safety == 1;
        bool skipUninitCheck = false;
        if (deferToAfter)
            if (auto* rvd = getRootVarDecl(arg))
                skipUninitCheck = rvd->getInit() != nullptr;
        if (!skipUninitCheck)
            cur = injectCheckUninit(cur, arg, loc, matchSt, !deferToAfter);
        if (!cur) return;
        std::vector<DeclStmt*> ds;
        std::vector<BinaryOperator*> bo;
        CompoundStmt* newCompound = InsertToBody(cur, ds, bo, call,
                matchSt, deferToAfter ? AFTER : BEFORE, true, false, false);
        if (auto* oldC = dyn_cast<CompoundStmt>(cur))
            replaceCompoundStmt(oldC, newCompound);
        cur = newCompound;
    }
}

void CXXAstTransform::memsafeExit(clang::ReturnStmt* retStmt) {
    Stmt* compound = getCompoundParent(retStmt);
    if (!compound) return;
    std::vector<Param> params;
    std::vector<clang::Expr*> args;
    clang::CallExpr* call = buildMsCall("ms_finalize", params, args);
    std::vector<DeclStmt*> ds;
    std::vector<BinaryOperator*> bo;
    CompoundStmt* newCompound = InsertToBody(compound, ds, bo, call,
                                             retStmt, BEFORE, true, false, false);
    if (auto* oldC = dyn_cast<CompoundStmt>(compound))
        replaceCompoundStmt(oldC, newCompound);
}

void CXXAstTransform::memsafeStackArray(clang::VarDecl* vd) {
    auto* arrTy = dyn_cast<clang::ConstantArrayType>(vd->getType());
    if (!arrTy) return;
    uint64_t numElems = arrTy->getSize().getZExtValue();
    uint64_t elemSz = Ctx.getTypeSizeInChars(arrTy->getElementType()).getQuantity();
    if (elemSz == 0) elemSz = 1;
    uint64_t totalSz = numElems * elemSz;
    int longWidth = Ctx.getTargetInfo().getLongWidth();
    // find the DeclStmt wrapping this VarDecl (exists for stack arrays; null for globals)
    clang::DeclStmt* declStmt = nullptr;
    {
        auto cur = DynTypedNode::create(*vd);
        for (int depth = 0; depth < 4; depth++) {
            auto parents = asContext.getParents(cur);
            if (parents.begin() == parents.end()) break;
            auto p = *parents.begin();
            if (auto* ds = p.get<clang::DeclStmt>()) { declStmt = const_cast<clang::DeclStmt*>(ds); break; }
            cur = p;
        }
    }
    Stmt* compound = declStmt ? getCompoundParent(declStmt) : nullptr;
    // base: DeclRefExpr(vd) -> ArrayToPointerDecay -> BitCast -> void*
    Expr* baseRef = CreateDeclRefExprForVar(vd).getAs<Expr>();
    QualType decayedTy = Ctx.getDecayedType(vd->getType());
    Expr* baseArg = ImplicitCastExpr_Create(Ctx, decayedTy,
            clang::CastKind::CK_ArrayToPointerDecay, baseRef, nullptr,
            RVALUE, *new clang::FPOptionsOverride());
    if (baseArg->getType() != Ctx.VoidPtrTy)
        baseArg = ImplicitCastExpr_Create(Ctx, Ctx.VoidPtrTy,
                clang::CastKind::CK_BitCast, baseArg, nullptr,
                RVALUE, *new clang::FPOptionsOverride());
    // size
    Expr* sizeArg = clang::IntegerLiteral::Create(Ctx,
            llvm::APInt(longWidth, totalSz), Ctx.UnsignedLongTy, SourceLocation());
    // loc
    std::string loc = vd->getBeginLoc().printToString(Ctx.getSourceManager());
    Expr* locArg = buildLocArg(loc);
    // build ms_alloc_stack(base, size, loc)
    std::vector<Param> params = { Param(VarType("void*", true), "base"),
                                  Param(VarType("unsigned long", false), "size"),
                                  Param(VarType("char*", true), "loc") };
    std::vector<clang::Expr*> args = { baseArg, sizeArg, locArg };
    clang::CallExpr* call = buildMsCall("ms_alloc_stack", params, args);
    std::vector<DeclStmt*> ds;
    std::vector<BinaryOperator*> bo;
    if (compound && declStmt) {
        // stack array inside a function: insert after the DeclStmt
        CompoundStmt* newCompound = InsertToBody(compound, ds, bo, call,
                                                 declStmt, AFTER, true, false, false);
        if (auto* oldC = dyn_cast<CompoundStmt>(compound))
            replaceCompoundStmt(oldC, newCompound);
    } else {
        // global/file-scope array: prepend ms_alloc_stack to main's body
        auto mainResults = ast_matchers::match(
                ast_matchers::functionDecl(ast_matchers::hasName("main")).bind("mainFD"), Ctx);
        if (mainResults.empty()) return;
        auto* mainFD = const_cast<FunctionDecl*>(
                mainResults[0].getNodeAs<FunctionDecl>("mainFD"));
        if (!mainFD || !mainFD->getBody()) return;
        auto* mainBody = dyn_cast<CompoundStmt>(mainFD->getBody());
        if (!mainBody || mainBody->body_empty()) return;
        Stmt* firstStmt = mainBody->body_front();
        CompoundStmt* newBody = InsertToBody(mainBody, ds, bo, call,
                                             firstStmt, BEFORE, true, false, false);
        mainFD->setBody(newBody);
        asContext.updateParentMap(newBody, DynTypedNode::create(*mainFD));
    }
}

void CXXAstTransform::memsafeMemberArrow(clang::MemberExpr* me) {
    // short-circuit guard (`p && p->f`): keep the original evaluation conditions
    if (inShortCircuitPath(me)) return;
    Expr* objExpr = me->getBase()->IgnoreParenImpCasts();
    Stmt* compound = getCompoundParent(me);
    if (!compound) return;
    // member access inside return/case/label: see memsafeDeref — climb one
    // more level or the insertion is silently dropped
    if (!isa<clang::CompoundStmt>(compound)) {
        Stmt* outer = getCompoundParent(compound);
        if (!outer) return;
        compound = outer;
    }
    const auto* ptrTy = objExpr->getType()->getAs<clang::PointerType>();
    if (!ptrTy) return;
    int longWidth = Ctx.getTargetInfo().getLongWidth();
    // basePtr: objExpr -> void*
    Expr* baseArg = objExpr;
    if (baseArg->isGLValue())
        baseArg = ImplicitCastExpr_Create(Ctx, baseArg->getType(),
                clang::CastKind::CK_LValueToRValue, baseArg, nullptr,
                RVALUE, *new clang::FPOptionsOverride());
    if (baseArg->getType() != Ctx.VoidPtrTy)
        baseArg = ImplicitCastExpr_Create(Ctx, Ctx.VoidPtrTy,
                clang::CastKind::CK_BitCast, baseArg, nullptr,
                RVALUE, *new clang::FPOptionsOverride());
    Expr* offArg = clang::IntegerLiteral::Create(Ctx,
            llvm::APInt(longWidth, 0), Ctx.LongTy, SourceLocation());
    QualType pointeeTy = ptrTy->getPointeeType();
    uint64_t sz = Ctx.getTypeSizeInChars(pointeeTy).getQuantity();
    if (sz == 0) sz = 1;
    Expr* szArg = clang::IntegerLiteral::Create(Ctx,
            llvm::APInt(longWidth, sz), Ctx.UnsignedLongTy, SourceLocation());
    std::string loc = me->getBeginLoc().printToString(Ctx.getSourceManager());
    Expr* locArg = buildLocArg(loc);
    std::vector<Param> params = { Param(VarType("void*", true), "basePtr"),
                                  Param(VarType("long", false), "off"),
                                  Param(VarType("unsigned long", false), "accessSz"),
                                  Param(VarType("char*", true), "loc") };
    std::vector<clang::Expr*> args = { baseArg, offArg, szArg, locArg };
    clang::CallExpr* call = buildMsCall("ms_load", params, args);
    // Resolve the direct-child statement of the compound FIRST, then inject
    // ms_check_uninit anchored on it. Passing the raw `me` here makes
    // InsertToBody miss its anchor and silently drop ms_check_uninit.
    Stmt* matchSt = me;
    auto cur = DynTypedNode::create(*static_cast<clang::Stmt*>(me));
    for (int depth = 0; depth < 10; depth++) {
        auto parents = asContext.getParents(cur);
        if (parents.begin() == parents.end()) break;
        auto parent = *parents.begin();
        if (auto* cs = parent.get<clang::CompoundStmt>())
            if (cs == dyn_cast<clang::CompoundStmt>(compound)) break;
        // Climb through both Stmt AND Decl parents: a call whose result is used
        // sits under a VarDecl (e.g. `size_t l = strlen(s)`) — breaking on the
        // Decl would leave matchSt as the nested call itself, which InsertToBody
        // can't anchor on, silently dropping the check.
        if (auto* s = parent.get<clang::Stmt>()) matchSt = const_cast<clang::Stmt*>(s);
        cur = parent;
    }
    // Inject ms_check_uninit(&objExpr, loc) BEFORE ms_load, anchored on the
    // resolved direct-child statement so InsertToBody actually inserts it.
    // Same-statement declaration (`struct S *q=&s, b=q->f;`) -> inject AFTER
    // (a BEFORE insertion would reference q before its declaration); a
    // variable WITH an initializer needs no uninit check in the defer case.
    int safety = anchorVarSafety(matchSt, objExpr);
    if (safety == 2) return;   // loop/cond-header variable: no sound spot
    bool deferToAfter = safety == 1;
    bool skipUninitCheck = false;
    if (deferToAfter)
        if (auto* rvd = getRootVarDecl(objExpr))
            skipUninitCheck = rvd->getInit() != nullptr;
    if (!skipUninitCheck)
        compound = injectCheckUninit(dyn_cast<clang::CompoundStmt>(compound),
                me->getBase(), loc, matchSt, !deferToAfter);
    if (!compound) return;
    std::vector<DeclStmt*> ds;
    std::vector<BinaryOperator*> bo;
    CompoundStmt* newCompound = InsertToBody(compound, ds, bo, call,
                                             matchSt, deferToAfter ? AFTER : BEFORE,
                                             true, false, false);
    if (auto* oldC = dyn_cast<CompoundStmt>(compound))
        replaceCompoundStmt(oldC, newCompound);
}

void CXXAstTransform::memsafeAddrOf(clang::UnaryOperator* addrOfOp) {
    Expr* subExpr = addrOfOp->getSubExpr()->IgnoreParenImpCasts();
    // Only register simple variable address-of (skip &arr[i], &struct.field, etc.)
    if (!isa<clang::DeclRefExpr>(subExpr)) return;
    auto* dre = dyn_cast<clang::DeclRefExpr>(subExpr);
    auto* vd = dyn_cast<clang::VarDecl>(dre->getDecl());
    if (!vd) return;
    if (vd->getType()->isArrayType()) return;
    if (vd->getType()->isFunctionType()) return;
    int longWidth = Ctx.getTargetInfo().getLongWidth();

    // Climb the full parent chain (through Decls, Casts, Stmts) to find the
    // DeclStmt (the direct child of compound) and the CompoundStmt.
    clang::Stmt* matchSt = nullptr;
    clang::CompoundStmt* compound = nullptr;
    {
        auto cur = DynTypedNode::create(*addrOfOp);
        for (int depth = 0; depth < 12; depth++) {
            auto parents = asContext.getParents(cur);
            if (parents.begin() == parents.end()) break;
            auto p = *parents.begin();
            if (auto* ds = p.get<clang::DeclStmt>()) {
                matchSt = const_cast<clang::DeclStmt*>(ds);
                // keep climbing to find the CompoundStmt
            }
            if (auto* bo = p.get<clang::BinaryOperator>()) {
                matchSt = const_cast<clang::BinaryOperator*>(bo);
            }
            if (auto* cs = p.get<clang::CompoundStmt>()) {
                compound = const_cast<clang::CompoundStmt*>(cs);
                break;
            }
            cur = p;
        }
    }
    if (!matchSt || !compound) return;
    if (!isa<CompoundStmt>(compound)) return;

    // base = addrOfOp itself (the &var expression), cast to void*
    Expr* baseArg = addrOfOp;
    if (baseArg->isGLValue())
        baseArg = ImplicitCastExpr_Create(Ctx, baseArg->getType(),
                clang::CastKind::CK_LValueToRValue, baseArg, nullptr,
                RVALUE, *new clang::FPOptionsOverride());
    if (baseArg->getType() != Ctx.VoidPtrTy)
        baseArg = ImplicitCastExpr_Create(Ctx, Ctx.VoidPtrTy,
                clang::CastKind::CK_BitCast, baseArg, nullptr,
                RVALUE, *new clang::FPOptionsOverride());

    uint64_t sz = Ctx.getTypeSizeInChars(subExpr->getType()).getQuantity();
    if (sz == 0) sz = 1;
    Expr* sizeArg = clang::IntegerLiteral::Create(Ctx,
            llvm::APInt(longWidth, sz), Ctx.UnsignedLongTy, SourceLocation());
    std::string loc = addrOfOp->getBeginLoc().printToString(Ctx.getSourceManager());
    Expr* locArg = buildLocArg(loc);
    std::vector<Param> params = { Param(VarType("void*", true), "base"),
                                  Param(VarType("unsigned long", false), "size"),
                                  Param(VarType("char*", true), "loc") };
    std::vector<clang::Expr*> args = { baseArg, sizeArg, locArg };
    clang::CallExpr* call = buildMsCall("ms_alloc_stack", params, args);

    std::vector<DeclStmt*> ds;
    std::vector<BinaryOperator*> bo;
    CompoundStmt* newCompound = InsertToBody(compound, ds, bo, call,
            matchSt, AFTER, true, false, false);
    if (newCompound)
        replaceCompoundStmt(compound, newCompound);
}


clang::Expr* CXXAstTransform::buildVarAddrArg(clang::Expr* varExpr) {
    varExpr = varExpr->IgnoreParenImpCasts();
    auto* dre = dyn_cast<clang::DeclRefExpr>(varExpr);
    if (!dre) return nullptr;
    // Only local automatic variables can be genuinely "uninitialized", so only
    // those get a mark/check address. Parameters are caller-initialized; globals
    // and static locals are zero-initialized (deterministically NULL, caught as
    // null-deref if misused). Building a check for them would false-positive on
    // every legitimate pointer-param deref or global access.
    auto* vd = dyn_cast<clang::VarDecl>(dre->getDecl());
    if (!vd || isa<clang::ParmVarDecl>(vd) || vd->hasGlobalStorage())
        return nullptr;
    auto addrOf = CreateUnaryOperatorExpr(varExpr,
            clang::UnaryOperator::Opcode::UO_AddrOf).getAs<Expr>();
    if (!addrOf) return nullptr;
    return ImplicitCastExpr_Create(Ctx, Ctx.VoidPtrTy,
            clang::CastKind::CK_BitCast, addrOf, nullptr,
            RVALUE, *new clang::FPOptionsOverride());
}

clang::CompoundStmt* CXXAstTransform::injectMarkInit(
        clang::CompoundStmt* compound, clang::Expr* varExpr, clang::Stmt* matchSt) {
    if (!compound) return compound;
    clang::Expr* addr = buildVarAddrArg(varExpr);
    if (!addr) return compound;
    if (!addr) return compound;
    std::vector<Param> params = { Param(VarType("void*", true), "varAddr") };
    std::vector<clang::Expr*> args = { addr };
    clang::CallExpr* call = buildMsCall("ms_mark_init", params, args);
    std::vector<DeclStmt*> ds; std::vector<BinaryOperator*> bo;
    auto* nc = InsertToBody(compound, ds, bo, call, matchSt, AFTER, true, false, false);
    if (auto* oldC = dyn_cast<CompoundStmt>(compound))
        replaceCompoundStmt(oldC, nc);
    return nc;
}

clang::CompoundStmt* CXXAstTransform::injectCheckUninit(
        clang::CompoundStmt* compound, clang::Expr* varExpr,
        const std::string& loc, clang::Stmt* matchSt, bool before) {
    if (!compound) return compound;
    clang::Expr* addr = buildVarAddrArg(varExpr);
    if (!addr) return compound;
    if (!addr) return compound;
    std::vector<Param> params = { Param(VarType("void*", true), "varAddr"),
                                  Param(VarType("char*", true), "loc") };
    std::vector<clang::Expr*> args = { addr, buildLocArg(loc) };
    clang::CallExpr* call = buildMsCall("ms_check_uninit", params, args);
    std::vector<DeclStmt*> ds; std::vector<BinaryOperator*> bo;
    auto* nc = InsertToBody(compound, ds, bo, call, matchSt,
            before ? BEFORE : AFTER, true, false, false);
    if (auto* oldC = dyn_cast<CompoundStmt>(compound))
        replaceCompoundStmt(oldC, nc);
    return nc;
}

// ---- shared injection-safety helpers (regression guards) ----

// Root variable of an access expression: DeclRef p, or the base variable of a
// member chain s.a / p->a. Null when the expression is not var-rooted.
clang::VarDecl* CXXAstTransform::getRootVarDecl(clang::Expr* e) {
    if (!e) return nullptr;
    e = e->IgnoreParenImpCasts();
    if (auto* dre = dyn_cast<clang::DeclRefExpr>(e)) {
        auto* vd = dyn_cast<clang::VarDecl>(dre->getDecl());
        if (vd) return vd;
        return nullptr;
    }
    if (auto* me = dyn_cast<clang::MemberExpr>(e))
        return getRootVarDecl(me->getBase());
    if (auto* ase = dyn_cast<clang::ArraySubscriptExpr>(e))
        return getRootVarDecl(ase->getBase());
    return nullptr;
}

// Safety of injecting a check that references `expr` at anchor `matchSt`:
//   0 = safe — the referenced variable is declared elsewhere (BEFORE works)
//   1 = declared BY the anchor DeclStmt (`int *p=&a, b=*p;`) — BEFORE would
//       reference it before its declaration point (LocalDeclMap crash);
//       AFTER works (the variable is declared by then)
//   2 = declared in the anchor loop/condition header
//       (`for (int i=0; i<n; i++) p[i]=i;` — i lives in the for-init) —
//       BEFORE precedes the declaration, AFTER leaves the scope: the only
//       sound option is to skip the check entirely
int CXXAstTransform::anchorVarSafety(clang::Stmt* matchSt, clang::Expr* expr) {
    clang::VarDecl* vd = getRootVarDecl(expr);
    if (!vd) return 0;
    auto parents = asContext.getParents(*vd);
    if (parents.empty()) return 0;
    auto* declDs = const_cast<clang::DeclStmt*>(parents[0].get<clang::DeclStmt>());
    if (!declDs) return 0;
    if (declDs == dyn_cast<clang::DeclStmt>(matchSt)) return 1;
    if (auto* fs = dyn_cast<clang::ForStmt>(matchSt)) {
        if (declDs == dyn_cast_or_null<clang::DeclStmt>(fs->getInit())
                || fs->getConditionVariableDeclStmt() == declDs
                || declDs == dyn_cast_or_null<clang::DeclStmt>(fs->getInc()))
            return 2;
    } else if (auto* is = dyn_cast<clang::IfStmt>(matchSt)) {
        if (is->getConditionVariableDeclStmt() == declDs) return 2;
    } else if (auto* ws = dyn_cast<clang::WhileStmt>(matchSt)) {
        if (ws->getConditionVariableDeclStmt() == declDs) return 2;
    }
    return 0;
}

// True when the node sits on a short-circuit path: the RHS of && / ||, or a
// branch of ?:. The injected check statement executes UNCONDITIONALLY before
// the enclosing statement, which would break the guard — e.g.
// `p && safe_printf(p)` or `if (p && *p)` would dereference-check p exactly
// when p is null. Skip instrumentation there and keep the original
// evaluation conditions. (The LHS of && / || and the cond of ?: are always
// evaluated and stay instrumented.)
bool CXXAstTransform::inShortCircuitPath(clang::Stmt* node) {
    const clang::Expr* child = dyn_cast<clang::Expr>(node);
    auto cur = DynTypedNode::create(*node);
    for (int depth = 0; depth < 32; depth++) {
        auto parents = asContext.getParents(cur);
        if (parents.begin() == parents.end()) break;
        auto p = *parents.begin();
        if (auto* bo = p.get<clang::BinaryOperator>()) {
            if ((bo->getOpcode() == clang::BO_LAnd || bo->getOpcode() == clang::BO_LOr)
                    && bo->getRHS() == child)
                return true;
        } else if (auto* co = p.get<clang::ConditionalOperator>()) {
            if (co->getCond() != child)
                return true;   // in the then/else branch
        } else if (auto* e = p.get<clang::Expr>()) {
            child = e;         // keep climbing through plain expressions
        } else {
            break;             // reached a statement/declaration: always evaluated
        }
        cur = p;
    }
    return false;
}

// True when evaluating the expression a second time (which an injected check
// does by copying it) is not equivalent to once: assignments, ++/--, calls.
// Such arguments must be evaluated exactly once — skip the check entirely.
bool CXXAstTransform::exprHasSideEffects(clang::Expr* e) {
    if (!e) return false;
    if (auto* uo = dyn_cast<clang::UnaryOperator>(e)) {
        if (uo->isIncrementDecrementOp()) return true;
    } else if (auto* bo = dyn_cast<clang::BinaryOperator>(e)) {
        if (bo->isAssignmentOp()) return true;
    } else if (isa<clang::CallExpr>(e) || isa<clang::CXXNewExpr>(e)
            || isa<clang::CXXDeleteExpr>(e)) {
        return true;
    }
    for (auto* ch : e->children())
        if (auto* ce = dyn_cast<clang::Expr>(ch))
            if (exprHasSideEffects(ce)) return true;
    return false;
}


void CXXAstTransform::memsafeRealloc(clang::CallExpr* reallocCall) {
    if (reallocCall->getNumArgs() < 2) return;
    Stmt* compound = getCompoundParent(reallocCall);
    if (!compound) return;
    int longWidth = Ctx.getTargetInfo().getLongWidth();
    Expr* oldPtr = reallocCall->getArg(0)->IgnoreParenImpCasts();
    Expr* sizeExpr = reallocCall->getArg(1)->IgnoreParenImpCasts();
    // `realloc(p, n++)`: size must be evaluated exactly once — register with
    // an "unknown size" sentinel instead of re-evaluating the expression
    if (exprHasSideEffects(sizeExpr))
        sizeExpr = clang::IntegerLiteral::Create(Ctx,
                llvm::APInt::getAllOnes(longWidth), Ctx.UnsignedLongTy,
                SourceLocation());

    // climb to the base var + direct-child statement (same as memsafeMalloc)
    Expr* baseExpr = nullptr;
    Stmt* matchSt = nullptr;
    {
        auto cur = DynTypedNode::create(*reallocCall);
        for (int depth = 0; depth < 8; depth++) {
            auto parents = asContext.getParents(cur);
            if (parents.begin() == parents.end()) break;
            auto p = *parents.begin();
            if (auto* bo = p.get<clang::BinaryOperator>()) {
                if (bo->isAssignmentOp() && !baseExpr)
                    baseExpr = const_cast<Expr*>(bo->getLHS()->IgnoreParenImpCasts());
                matchSt = const_cast<clang::BinaryOperator*>(bo);
                break;
            }
            if (auto* ds = p.get<clang::DeclStmt>()) {
                matchSt = const_cast<clang::DeclStmt*>(ds);
                if (!baseExpr && ds->isSingleDecl())
                    if (const auto* vd = dyn_cast<VarDecl>(ds->getSingleDecl()))
                        baseExpr = CreateDeclRefExprForVar(const_cast<VarDecl*>(vd)).getAs<Expr>();
                break;
            }
            if (!baseExpr)
                if (auto* vd = p.get<clang::VarDecl>())
                    baseExpr = CreateDeclRefExprForVar(const_cast<VarDecl*>(vd)).getAs<Expr>();
            cur = p;
        }
    }
    if (!baseExpr || !matchSt) return;

    // --- ms_free(oldPtr, loc) BEFORE matchSt ---
    Expr* freeArg = oldPtr;
    if (freeArg->isGLValue())
        freeArg = ImplicitCastExpr_Create(Ctx, freeArg->getType(),
                clang::CastKind::CK_LValueToRValue, freeArg, nullptr,
                RVALUE, *new clang::FPOptionsOverride());
    if (freeArg->getType() != Ctx.VoidPtrTy) {
        // realloc(0, n) passes an integer first arg: use IntToPtr, not BitCast
        // (a BitCast from int to pointer is invalid IR — see memsafeFree).
        clang::CastKind ck = freeArg->getType()->isPointerType()
                ? clang::CastKind::CK_BitCast
                : clang::CastKind::CK_IntegralToPointer;
        freeArg = ImplicitCastExpr_Create(Ctx, Ctx.VoidPtrTy,
                ck, freeArg, nullptr,
                RVALUE, *new clang::FPOptionsOverride());
    }
    std::string loc = reallocCall->getBeginLoc().printToString(Ctx.getSourceManager());
    {
        std::vector<Param> fParams = {Param(VarType("void*",true),"p"), Param(VarType("char*",true),"loc")};
        std::vector<clang::Expr*> fArgs = {freeArg, buildLocArg(loc)};
        clang::CallExpr* freeCall = buildMsCall("ms_free", fParams, fArgs);
        std::vector<DeclStmt*> ds; std::vector<BinaryOperator*> bo;
        CompoundStmt* nc = InsertToBody(compound, ds, bo, freeCall, matchSt, BEFORE, true, false, false);
        if (auto* oldC = dyn_cast<CompoundStmt>(compound)) { replaceCompoundStmt(oldC, nc); compound = nc; }
    }

    // --- ms_alloc(baseExpr, newSize, loc) AFTER matchSt ---
    Expr* baseArg = baseExpr;
    if (baseArg->isGLValue())
        baseArg = ImplicitCastExpr_Create(Ctx, baseArg->getType(),
                clang::CastKind::CK_LValueToRValue, baseArg, nullptr,
                RVALUE, *new clang::FPOptionsOverride());
    if (baseArg->getType() != Ctx.VoidPtrTy)
        baseArg = ImplicitCastExpr_Create(Ctx, Ctx.VoidPtrTy,
                clang::CastKind::CK_BitCast, baseArg, nullptr,
                RVALUE, *new clang::FPOptionsOverride());
    Expr* sizeArg = sizeExpr;
    if (sizeArg->isGLValue())
        sizeArg = ImplicitCastExpr_Create(Ctx, sizeArg->getType(),
                clang::CastKind::CK_LValueToRValue, sizeArg, nullptr,
                RVALUE, *new clang::FPOptionsOverride());
    sizeArg = ImplicitCastExpr_Create(Ctx, Ctx.UnsignedLongTy,
            clang::CastKind::CK_IntegralCast, sizeArg, nullptr,
            RVALUE, *new clang::FPOptionsOverride());
    {
        std::vector<Param> aParams = {Param(VarType("void*",true),"base"),
                                      Param(VarType("unsigned long",false),"size"),
                                      Param(VarType("char*",true),"loc")};
        std::vector<clang::Expr*> aArgs = {baseArg, sizeArg, buildLocArg(loc)};
        clang::CallExpr* allocCall = buildMsCall("ms_alloc", aParams, aArgs);
        std::vector<DeclStmt*> ds; std::vector<BinaryOperator*> bo;
        CompoundStmt* nc = InsertToBody(compound, ds, bo, allocCall, matchSt, AFTER, true, false, false);
        if (auto* oldC = dyn_cast<CompoundStmt>(compound)) replaceCompoundStmt(oldC, nc);
        // Mark the LHS as initialized (mirrors memsafeMalloc), so a later deref
        // of a realloc'd pointer isn't misreported as uninit.
        injectMarkInit(nc, baseExpr, matchSt);
    }
}

void CXXAstTransform::memsafeMemFn(clang::CallExpr* call) {
    // Bounded libc memory functions carry an explicit size, so we can check the
    // source (read) and destination (write) extents up front via ms_load/ms_store
    // — otherwise OOB through these calls is invisible to the spatial module.
    // Per-function: which arg is the write buffer, the read buffer, and the size
    // (writeIdx/readIdx = -1 if absent; sizeProduct => size = arg[sizeIdx]*arg[sizeIdx+1]).
    const clang::FunctionDecl* fd = call->getDirectCallee();
    if (!fd) return;
    std::string name = fd->getNameAsString();
    int writeIdx = -1, readIdx = -1, sizeIdx = -1;
    bool sizeProduct = false;
    if (name == "memcpy" || name == "memmove" || name == "strncpy") { writeIdx = 0; readIdx = 1; sizeIdx = 2; }
    else if (name == "memset") { writeIdx = 0; sizeIdx = 2; }
    else if (name == "memccpy") { writeIdx = 0; readIdx = 1; sizeIdx = 3; }
    else if (name == "memchr") { readIdx = 0; sizeIdx = 2; }
    else if (name == "bzero") { writeIdx = 0; sizeIdx = 1; }
    else if (name == "bcopy") { writeIdx = 1; readIdx = 0; sizeIdx = 2; }   // note: bcopy(src,dst,n)
    else if (name == "snprintf" || name == "vsnprintf" || name == "fgets") { writeIdx = 0; sizeIdx = 1; }
    else if (name == "fread") { writeIdx = 0; sizeIdx = 1; sizeProduct = true; }
    else if (name == "read") { writeIdx = 1; sizeIdx = 2; }
    else return;

    int maxArg = writeIdx > readIdx ? writeIdx : readIdx;
    int sizeLast = sizeProduct ? sizeIdx + 1 : sizeIdx;
    int need = maxArg > sizeLast ? maxArg : sizeLast;
    if ((int)call->getNumArgs() <= need) return;
    Stmt* compound = getCompoundParent(call);
    if (!compound) return;

    int longWidth = Ctx.getTargetInfo().getLongWidth();
    std::string loc = call->getBeginLoc().printToString(Ctx.getSourceManager());

    // Climb to the direct-child statement of the enclosing compound.
    Stmt* matchSt = call;
    auto cur = DynTypedNode::create(*static_cast<clang::Stmt*>(call));
    for (int depth = 0; depth < 10; depth++) {
        auto parents = asContext.getParents(cur);
        if (parents.begin() == parents.end()) break;
        auto parent = *parents.begin();
        if (auto* cs = parent.get<clang::CompoundStmt>())
            if (cs == dyn_cast<clang::CompoundStmt>(compound)) break;
        // Climb through both Stmt AND Decl parents: a call whose result is used
        // sits under a VarDecl (e.g. `size_t l = strlen(s)`) — breaking on the
        // Decl would leave matchSt as the nested call itself, which InsertToBody
        // can't anchor on, silently dropping the check.
        if (auto* s = parent.get<clang::Stmt>()) matchSt = const_cast<clang::Stmt*>(s);
        cur = parent;
    }

    // Fresh argument nodes per injected call (don't share AST nodes across calls).
    auto offZero = [&]() -> Expr* {
        return clang::IntegerLiteral::Create(Ctx, llvm::APInt(longWidth, 0),
                Ctx.LongTy, clang::SourceLocation());
    };
    auto toUlong = [&](int idx) -> Expr* {
        Expr* e = call->getArg(idx)->IgnoreParens();
        if (e->isGLValue())
            e = ImplicitCastExpr_Create(Ctx, e->getType(),
                    clang::CastKind::CK_LValueToRValue, e, nullptr,
                    RVALUE, *new clang::FPOptionsOverride());
        return ImplicitCastExpr_Create(Ctx, Ctx.UnsignedLongTy,
                clang::CastKind::CK_IntegralCast, e, nullptr,
                RVALUE, *new clang::FPOptionsOverride());
    };
    auto toVoidPtr = [&](int idx) -> Expr* {
        Expr* e = call->getArg(idx)->IgnoreParens();
        if (e->isGLValue())
            e = ImplicitCastExpr_Create(Ctx, e->getType(),
                    clang::CastKind::CK_LValueToRValue, e, nullptr,
                    RVALUE, *new clang::FPOptionsOverride());
        if (e->getType() != Ctx.VoidPtrTy) {
            // A bare integer (e.g. memcpy(0,..)) needs IntToPtr, not BitCast
            // (BitCast int->ptr is invalid IR — see memsafeFree).
            clang::CastKind ck = e->getType()->isPointerType()
                    ? clang::CastKind::CK_BitCast
                    : clang::CastKind::CK_IntegralToPointer;
            e = ImplicitCastExpr_Create(Ctx, Ctx.VoidPtrTy, ck, e, nullptr,
                    RVALUE, *new clang::FPOptionsOverride());
        }
        return e;
    };
    auto sizeExpr = [&]() -> Expr* {
        if (sizeProduct)
            return createBinaryOperator(toUlong(sizeIdx), toUlong(sizeIdx + 1),
                    clang::BinaryOperatorKind::BO_Mul, Ctx.UnsignedLongTy);
        return toUlong(sizeIdx);
    };

    std::vector<Param> params = { Param(VarType("void*", true), "basePtr"),
                                  Param(VarType("long", false), "off"),
                                  Param(VarType("unsigned long", false), "accessSz"),
                                  Param(VarType("char*", true), "loc") };
    std::vector<DeclStmt*> ds; std::vector<BinaryOperator*> bo;

    if (readIdx >= 0) {
        std::vector<clang::Expr*> sArgs = { toVoidPtr(readIdx), offZero(), sizeExpr(), buildLocArg(loc) };
        clang::CallExpr* loadCall = buildMsCall("ms_load", params, sArgs);
        CompoundStmt* nc = InsertToBody(compound, ds, bo, loadCall, matchSt, BEFORE, true, false, false);
        if (auto* oldC = dyn_cast<CompoundStmt>(compound)) { replaceCompoundStmt(oldC, nc); compound = nc; }
    }
    if (writeIdx >= 0) {
        std::vector<clang::Expr*> dArgs = { toVoidPtr(writeIdx), offZero(), sizeExpr(), buildLocArg(loc) };
        clang::CallExpr* storeCall = buildMsCall("ms_store", params, dArgs);
        CompoundStmt* nc = InsertToBody(compound, ds, bo, storeCall, matchSt, BEFORE, true, false, false);
        if (auto* oldC = dyn_cast<CompoundStmt>(compound)) replaceCompoundStmt(oldC, nc);
    }
}

void CXXAstTransform::memsafeStrFn(clang::CallExpr* call) {
    // Unbounded libc string functions read/write until a NUL, so the extent is
    // known only at runtime. Inject runtime helpers that bound-check using the
    // shadow metadata (ms_check_str/strcpy/strcat walk only within registered
    // extents, so the checkers themselves never read out of bounds).
    const clang::FunctionDecl* fd = call->getDirectCallee();
    if (!fd) return;
    std::string name = fd->getNameAsString();

    const char* capFn = nullptr;          // strcpy/strcat: dst-capacity check
    std::vector<int> strArgs;             // arg indices to check as NUL-terminated reads
    if (name == "strcpy") capFn = "ms_check_strcpy";
    else if (name == "strcat") capFn = "ms_check_strcat";
    else if (name == "strlen" || name == "strchr" || name == "strrchr") strArgs = {0};
    else if (name == "strcmp" || name == "strstr") strArgs = {0, 1};
    else return;

    Stmt* compound = getCompoundParent(call);
    if (!compound) return;
    std::string loc = call->getBeginLoc().printToString(Ctx.getSourceManager());

    // Climb to the direct-child statement of the enclosing compound.
    Stmt* matchSt = call;
    auto cur = DynTypedNode::create(*static_cast<clang::Stmt*>(call));
    for (int depth = 0; depth < 10; depth++) {
        auto parents = asContext.getParents(cur);
        if (parents.begin() == parents.end()) break;
        auto parent = *parents.begin();
        if (auto* cs = parent.get<clang::CompoundStmt>())
            if (cs == dyn_cast<clang::CompoundStmt>(compound)) break;
        // Climb through both Stmt AND Decl parents: a call whose result is used
        // sits under a VarDecl (e.g. `size_t l = strlen(s)`) — breaking on the
        // Decl would leave matchSt as the nested call itself, which InsertToBody
        // can't anchor on, silently dropping the check.
        if (auto* s = parent.get<clang::Stmt>()) matchSt = const_cast<clang::Stmt*>(s);
        cur = parent;
    }

    std::vector<DeclStmt*> ds; std::vector<BinaryOperator*> bo;

    if (capFn) {
        if (call->getNumArgs() < 2) return;
        std::vector<Param> params = { Param(VarType("char*", true), "dst"),
                                      Param(VarType("char*", true), "src"),
                                      Param(VarType("char*", true), "loc") };
        std::vector<clang::Expr*> args = { call->getArg(0), call->getArg(1), buildLocArg(loc) };
        clang::CallExpr* c = buildMsCall(capFn, params, args);
        CompoundStmt* nc = InsertToBody(compound, ds, bo, c, matchSt, BEFORE, true, false, false);
        if (auto* oldC = dyn_cast<CompoundStmt>(compound)) { replaceCompoundStmt(oldC, nc); compound = nc; }
    } else {
        std::vector<Param> params = { Param(VarType("char*", true), "s"),
                                      Param(VarType("char*", true), "loc") };
        for (int idx : strArgs) {
            if ((int)call->getNumArgs() <= idx) continue;
            std::vector<clang::Expr*> args = { call->getArg(idx), buildLocArg(loc) };
            clang::CallExpr* c = buildMsCall("ms_check_str", params, args);
            CompoundStmt* nc = InsertToBody(compound, ds, bo, c, matchSt, BEFORE, true, false, false);
            if (auto* oldC = dyn_cast<CompoundStmt>(compound)) { replaceCompoundStmt(oldC, nc); compound = nc; }
        }
    }
}

void CXXAstTransform::memsafeAssign(clang::BinaryOperator* assignOp) {
    Expr* lhs = assignOp->getLHS()->IgnoreParenImpCasts();
    Expr* rhs = assignOp->getRHS()->IgnoreParenImpCasts();
    // an array RHS (`p = arr`) decays to a pointer: accept it too, or p would
    // never be marked initialized and later read checks false-positive
    if (!rhs->getType()->isPointerType() && !rhs->getType()->isArrayType()) return;
    // Call RHS (malloc family, safe_malloc, or any function returning a
    // pointer): ms_arith would re-evaluate the call at runtime (spurious
    // allocation overwriting correct metadata), so metadata propagation is
    // left to the dedicated allocator matchers — but the variable IS defined
    // by the call, so it must still be marked initialized. Otherwise a later
    // deref reports a bogus uninit-pointer-use.
    if (isa<clang::CallExpr>(rhs->IgnoreCasts())) {
        // unwrap TC ownership-transfer builtins (they forward the pointer
        // value unchanged); if what remains is still a call, mark-init only.
        // Explicit casts are kept — IgnoreCasts on `NULL` leaves a non-pointer
        // literal that BitCast can't codegen.
        Expr* base = rhs;
        while (auto* ce = dyn_cast<clang::CallExpr>(base->IgnoreCasts())) {
            const clang::FunctionDecl* fd = ce->getDirectCallee();
            if (!fd || ce->getNumArgs() != 1) break;
            llvm::StringRef n = fd->getName();
            if (n != "__move_to_raw" && n != "__take_from_raw") break;
            base = ce->getArg(0)->IgnoreParenImpCasts();
        }
        if (isa<clang::CallExpr>(base->IgnoreCasts()) || !base->getType()->isPointerType()) {
            Stmt* compound = getCompoundParent(assignOp);
            if (!compound) return;
            injectMarkInit(dyn_cast<clang::CompoundStmt>(compound), lhs, assignOp);
            return;
        }
        rhs = base;   // propagate metadata from the unwrapped expression
    }
    // extract the base pointer from RHS (p in q=p or q=p+n)
    Expr* basePtr = nullptr;
    if (auto* bo = dyn_cast<clang::BinaryOperator>(rhs)) {
        if (bo->getLHS()->IgnoreParenImpCasts()->getType()->isPointerType())
            basePtr = bo->getLHS()->IgnoreParenImpCasts();
        else if (bo->getRHS()->IgnoreParenImpCasts()->getType()->isPointerType())
            basePtr = bo->getRHS()->IgnoreParenImpCasts();
    } else {
        basePtr = rhs;
    }
    if (!basePtr) return;
    Stmt* compound = getCompoundParent(assignOp);
    if (!compound) return;
    int longWidth = Ctx.getTargetInfo().getLongWidth();
    // res = lhs -> void*
    Expr* resArg = lhs;
    if (resArg->isGLValue())
        resArg = ImplicitCastExpr_Create(Ctx, resArg->getType(),
                clang::CastKind::CK_LValueToRValue, resArg, nullptr,
                RVALUE, *new clang::FPOptionsOverride());
    if (resArg->getType() != Ctx.VoidPtrTy)
        resArg = ImplicitCastExpr_Create(Ctx, Ctx.VoidPtrTy,
                clang::CastKind::CK_BitCast, resArg, nullptr,
                RVALUE, *new clang::FPOptionsOverride());
    // basePtr -> void* (an array base `p = arr` decays to element pointer first)
    if (basePtr->getType()->isArrayType())
        basePtr = ImplicitCastExpr_Create(Ctx, Ctx.getDecayedType(basePtr->getType()),
                clang::CastKind::CK_ArrayToPointerDecay, basePtr, nullptr,
                RVALUE, *new clang::FPOptionsOverride());
    Expr* baseArg = basePtr;
    if (baseArg->isGLValue())
        baseArg = ImplicitCastExpr_Create(Ctx, baseArg->getType(),
                clang::CastKind::CK_LValueToRValue, baseArg, nullptr,
                RVALUE, *new clang::FPOptionsOverride());
    if (baseArg->getType() != Ctx.VoidPtrTy)
        baseArg = ImplicitCastExpr_Create(Ctx, Ctx.VoidPtrTy,
                clang::CastKind::CK_BitCast, baseArg, nullptr,
                RVALUE, *new clang::FPOptionsOverride());
    Expr* offArg = clang::IntegerLiteral::Create(Ctx,
            llvm::APInt(longWidth, 0), Ctx.LongTy, SourceLocation());
    std::string loc = assignOp->getBeginLoc().printToString(Ctx.getSourceManager());
    Expr* locArg = buildLocArg(loc);
    std::vector<Param> params = { Param(VarType("void*", true), "res"),
                                  Param(VarType("void*", true), "basePtr"),
                                  Param(VarType("long", false), "off"),
                                  Param(VarType("char*", true), "loc") };
    std::vector<clang::Expr*> args = { resArg, baseArg, offArg, locArg };
    clang::CallExpr* call = buildMsCall("ms_arith", params, args);
    std::vector<DeclStmt*> ds;
    std::vector<BinaryOperator*> bo;
    CompoundStmt* newCompound = InsertToBody(compound, ds, bo, call,
                                             assignOp, AFTER, true, false, false);
    if (auto* oldC = dyn_cast<CompoundStmt>(compound))
        replaceCompoundStmt(oldC, newCompound);
    // mark lhs variable as initialized
    injectMarkInit(newCompound, lhs, assignOp);
}

void CXXAstTransform::memsafeDeclInit(clang::VarDecl* vd) {
    if (!vd->getType()->isPointerType()) return;
    if (!vd->getInit()) return;
    Expr* init = vd->getInit()->IgnoreParenImpCasts();
    // an array initializer (`int *p = arr`) decays to a pointer: accept it
    // too, or p would never be marked initialized and later reads
    // false-positive as uninit
    if (!init->getType()->isPointerType() && !init->getType()->isArrayType()) return;
    // find the DeclStmt wrapping this VarDecl (needed for every path below)
    clang::DeclStmt* declStmt = nullptr;
    auto cur = DynTypedNode::create(*vd);
    for (int depth = 0; depth < 4; depth++) {
        auto parents = asContext.getParents(cur);
        if (parents.begin() == parents.end()) break;
        auto p = *parents.begin();
        if (auto* ds = p.get<clang::DeclStmt>()) { declStmt = const_cast<clang::DeclStmt*>(ds); break; }
        cur = p;
    }
    if (!declStmt) return;
    Stmt* compound = getCompoundParent(declStmt);
    if (!compound) return;
    // Call initializer (malloc family, safe_malloc, or any function returning
    // a pointer): injecting ms_arith would re-evaluate the call at runtime
    // (spurious allocation overwriting correct metadata), so metadata
    // propagation is left to the dedicated allocator matchers — but the
    // variable IS defined by the call, so it must still be marked initialized.
    // Otherwise a later deref reports a bogus uninit-pointer-use.
    // TC ownership-transfer builtins (__move_to_raw/__take_from_raw) just
    // forward the pointer value, so unwrap them and propagate from the
    // underlying expression instead. Explicit casts are kept (IgnoreCasts on
    // `NULL`/`(void*)0` would leave a non-pointer literal that BitCast can't
    // codegen).
    Expr* base = init;
    while (auto* ce = dyn_cast<clang::CallExpr>(base->IgnoreCasts())) {
        const clang::FunctionDecl* fd = ce->getDirectCallee();
        if (!fd || ce->getNumArgs() != 1) break;
        llvm::StringRef n = fd->getName();
        if (n != "__move_to_raw" && n != "__take_from_raw") break;
        base = ce->getArg(0)->IgnoreParenImpCasts();
    }
    if (isa<clang::CallExpr>(base->IgnoreCasts())) {
        injectMarkInit(dyn_cast<clang::CompoundStmt>(compound),
                CreateDeclRefExprForVar(vd).getAs<Expr>(), declStmt);
        return;
    }
    Expr* basePtr = nullptr;
    if (auto* bo = dyn_cast<clang::BinaryOperator>(base)) {
        if (bo->getLHS()->IgnoreParenImpCasts()->getType()->isPointerType())
            basePtr = bo->getLHS()->IgnoreParenImpCasts();
        else if (bo->getRHS()->IgnoreParenImpCasts()->getType()->isPointerType())
            basePtr = bo->getRHS()->IgnoreParenImpCasts();
    } else {
        basePtr = base;
    }
    // array bases (`int *p = arr`) decay to pointers — accept them, or p
    // never gets marked initialized and later reads false-positive
    if (!basePtr ||
        (!basePtr->getType()->isPointerType() && !basePtr->getType()->isArrayType()))
        return;
    int longWidth = Ctx.getTargetInfo().getLongWidth();
    // res = DeclRefExpr(vd) -> void*
    Expr* resArg = CreateDeclRefExprForVar(vd).getAs<Expr>();
    if (resArg->isGLValue())
        resArg = ImplicitCastExpr_Create(Ctx, resArg->getType(),
                clang::CastKind::CK_LValueToRValue, resArg, nullptr,
                RVALUE, *new clang::FPOptionsOverride());
    if (resArg->getType() != Ctx.VoidPtrTy)
        resArg = ImplicitCastExpr_Create(Ctx, Ctx.VoidPtrTy,
                clang::CastKind::CK_BitCast, resArg, nullptr,
                RVALUE, *new clang::FPOptionsOverride());
    // basePtr -> void* (an array base `p = arr` decays to element pointer first)
    if (basePtr->getType()->isArrayType())
        basePtr = ImplicitCastExpr_Create(Ctx, Ctx.getDecayedType(basePtr->getType()),
                clang::CastKind::CK_ArrayToPointerDecay, basePtr, nullptr,
                RVALUE, *new clang::FPOptionsOverride());
    Expr* baseArg = basePtr;
    if (baseArg->isGLValue())
        baseArg = ImplicitCastExpr_Create(Ctx, baseArg->getType(),
                clang::CastKind::CK_LValueToRValue, baseArg, nullptr,
                RVALUE, *new clang::FPOptionsOverride());
    if (baseArg->getType() != Ctx.VoidPtrTy)
        baseArg = ImplicitCastExpr_Create(Ctx, Ctx.VoidPtrTy,
                clang::CastKind::CK_BitCast, baseArg, nullptr,
                RVALUE, *new clang::FPOptionsOverride());
    Expr* offArg = clang::IntegerLiteral::Create(Ctx,
            llvm::APInt(longWidth, 0), Ctx.LongTy, SourceLocation());
    std::string loc = vd->getBeginLoc().printToString(Ctx.getSourceManager());
    Expr* locArg = buildLocArg(loc);
    std::vector<Param> params = { Param(VarType("void*", true), "res"),
                                  Param(VarType("void*", true), "basePtr"),
                                  Param(VarType("long", false), "off"),
                                  Param(VarType("char*", true), "loc") };
    std::vector<clang::Expr*> args = { resArg, baseArg, offArg, locArg };
    clang::CallExpr* call = buildMsCall("ms_arith", params, args);
    std::vector<DeclStmt*> ds;
    std::vector<BinaryOperator*> bo;
    CompoundStmt* newCompound = InsertToBody(compound, ds, bo, call,
                                             declStmt, AFTER, true, false, false);
    if (auto* oldC = dyn_cast<CompoundStmt>(compound))
        replaceCompoundStmt(oldC, newCompound);
    // mark variable as initialized
    injectMarkInit(newCompound, CreateDeclRefExprForVar(vd).getAs<Expr>(), declStmt);
}

void CXXAstTransform::memsafeSubscript(clang::ArraySubscriptExpr* subExpr) {
    // short-circuit guard (`p && p[0]`): keep the original evaluation conditions
    if (inShortCircuitPath(subExpr)) return;
    Stmt* compound = getCompoundParent(subExpr);
    if (!compound) return;
    // subscript inside return/case/label: see memsafeDeref — climb one more
    // level or the insertion is silently dropped
    if (!isa<clang::CompoundStmt>(compound)) {
        Stmt* outer = getCompoundParent(compound);
        if (!outer) return;
        compound = outer;
    }
    int longWidth = Ctx.getTargetInfo().getLongWidth();
    // If the base is an array type (e.g. global or stack array used via subscript),
    // register it on first access — this catches globals that can't be registered
    // at main entry due to parent-map propagation limits.
    Expr* rawBase = subExpr->getBase()->IgnoreParenImpCasts();
    if (rawBase->getType()->isArrayType()) {
        auto* cat = dyn_cast<clang::ConstantArrayType>(rawBase->getType());
        if (cat) {
            uint64_t totalArrSz = cat->getSize().getZExtValue() *
                    (Ctx.getTypeSizeInChars(cat->getElementType()).getQuantity());
            if (totalArrSz == 0) totalArrSz = 1;
            QualType decTy = Ctx.getDecayedType(rawBase->getType());
            Expr* arrBase = ImplicitCastExpr_Create(Ctx, decTy,
                    clang::CastKind::CK_ArrayToPointerDecay, rawBase, nullptr,
                    RVALUE, *new clang::FPOptionsOverride());
            if (arrBase->getType() != Ctx.VoidPtrTy)
                arrBase = ImplicitCastExpr_Create(Ctx, Ctx.VoidPtrTy,
                        clang::CastKind::CK_BitCast, arrBase, nullptr,
                        RVALUE, *new clang::FPOptionsOverride());
            Expr* arrSzArg = clang::IntegerLiteral::Create(Ctx,
                    llvm::APInt(longWidth, totalArrSz), Ctx.UnsignedLongTy, SourceLocation());
            std::string arrLoc = rawBase->getBeginLoc().printToString(Ctx.getSourceManager());
            Expr* arrLocArg = buildLocArg(arrLoc);
            std::vector<Param> arrParams = { Param(VarType("void*", true), "base"),
                                             Param(VarType("unsigned long", false), "size"),
                                             Param(VarType("char*", true), "loc") };
            std::vector<clang::Expr*> arrArgs = { arrBase, arrSzArg, arrLocArg };
            clang::CallExpr* regCall = buildMsCall("ms_alloc_stack", arrParams, arrArgs);
            // climb to the direct-child statement first (subExpr is nested, not direct)
            Stmt* regMatchSt = subExpr;
            {
                auto cur2 = DynTypedNode::create(*static_cast<clang::Stmt*>(subExpr));
                for (int d2 = 0; d2 < 10; d2++) {
                    auto parents2 = asContext.getParents(cur2);
                    if (parents2.begin() == parents2.end()) break;
                    auto par2 = *parents2.begin();
                    if (auto* cs2 = par2.get<clang::CompoundStmt>())
                        if (cs2 == dyn_cast<clang::CompoundStmt>(compound)) break;
                    if (auto* s2 = par2.get<clang::Stmt>()) regMatchSt = const_cast<clang::Stmt*>(s2);
                    else if (auto* vd2 = par2.get<clang::VarDecl>()) {
                        // subscript used as a declaration initializer (`int v = a[i];`)
                        auto vdParents2 = asContext.getParents(*vd2);
                        if (vdParents2.empty()) break;
                        if (auto* ds2 = vdParents2[0].get<clang::DeclStmt>())
                            regMatchSt = const_cast<clang::DeclStmt*>(ds2);
                        else break;
                        cur2 = vdParents2[0];
                        continue;
                    }
                    else break;
                    cur2 = par2;
                }
            }
            std::vector<DeclStmt*> rds; std::vector<BinaryOperator*> rbo;
            // array declared in the same DeclStmt (`int a[3], b=a[0];`) ->
            // register AFTER; declared in a loop header -> no sound spot
            int regSafety = anchorVarSafety(regMatchSt, rawBase);
            if (regSafety != 2) {
                CompoundStmt* regCompound = InsertToBody(compound, rds, rbo, regCall,
                        regMatchSt, regSafety == 1 ? AFTER : BEFORE, true, false, false);
                if (auto* oldC = dyn_cast<CompoundStmt>(compound)) {
                    replaceCompoundStmt(oldC, regCompound);
                    compound = regCompound;
                }
            }
        }
    }
    // idx with side effects (`a[i++]`): the offset expression cannot be
    // re-evaluated by the injected check — skip this access check (the array
    // base registration above is unaffected; semantics over coverage)
    if (exprHasSideEffects(subExpr->getIdx()->IgnoreParenImpCasts())) return;
    // element size
    QualType elemTy = subExpr->getType();
    uint64_t elemSz = Ctx.getTypeSizeInChars(elemTy).getQuantity();
    if (elemSz == 0) elemSz = 1;
    // base: getBase() keeps ImplicitCastExpr(ArrayToPointerDecay) for arrays.
    Expr* base = subExpr->getBase()->IgnoreParens();
    Expr* baseArg = base;
    if (baseArg->isGLValue())
        baseArg = ImplicitCastExpr_Create(Ctx, baseArg->getType(),
                clang::CastKind::CK_LValueToRValue, baseArg, nullptr,
                RVALUE, *new clang::FPOptionsOverride());
    if (baseArg->getType() != Ctx.VoidPtrTy)
        baseArg = ImplicitCastExpr_Create(Ctx, Ctx.VoidPtrTy,
                clang::CastKind::CK_BitCast, baseArg, nullptr,
                RVALUE, *new clang::FPOptionsOverride());
    // off = idx * elemSz (long)
    Expr* idx = subExpr->getIdx()->IgnoreParenImpCasts();
    Expr* idxLong = idx;
    if (idxLong->isGLValue())
        idxLong = ImplicitCastExpr_Create(Ctx, idxLong->getType(),
                clang::CastKind::CK_LValueToRValue, idxLong, nullptr,
                RVALUE, *new clang::FPOptionsOverride());
    idxLong = ImplicitCastExpr_Create(Ctx, Ctx.LongTy,
            clang::CastKind::CK_IntegralCast, idxLong, nullptr,
            RVALUE, *new clang::FPOptionsOverride());
    Expr* szLit = clang::IntegerLiteral::Create(Ctx,
            llvm::APInt(longWidth, elemSz), Ctx.LongTy, SourceLocation());
    Expr* offArg = createBinaryOperator(idxLong, szLit,
            clang::BinaryOperatorKind::BO_Mul, Ctx.LongTy);
    // accessSz = elemSz (unsigned long)
    Expr* accessSzArg = clang::IntegerLiteral::Create(Ctx,
            llvm::APInt(longWidth, elemSz), Ctx.UnsignedLongTy, SourceLocation());
    // loc
    std::string loc = subExpr->getBeginLoc().printToString(Ctx.getSourceManager());
    Expr* locArg = buildLocArg(loc);
    std::vector<Param> params = { Param(VarType("void*", true), "basePtr"),
                                  Param(VarType("long", false), "off"),
                                  Param(VarType("unsigned long", false), "accessSz"),
                                  Param(VarType("char*", true), "loc") };
    std::vector<clang::Expr*> args = { baseArg, offArg, accessSzArg, locArg };
    clang::CallExpr* call = buildMsCall("ms_load", params, args);
    // Resolve the direct-child statement of the compound FIRST, then inject
    // ms_check_uninit anchored on it. Passing the raw `subExpr` here makes
    // InsertToBody miss its anchor and silently drop ms_check_uninit.
    Stmt* matchSt = subExpr;
    auto cur = DynTypedNode::create(*static_cast<clang::Stmt*>(subExpr));
    for (int depth = 0; depth < 10; depth++) {
        auto parents = asContext.getParents(cur);
        if (parents.begin() == parents.end()) break;
        auto parent = *parents.begin();
        if (auto* cs = parent.get<clang::CompoundStmt>())
            if (cs == dyn_cast<clang::CompoundStmt>(compound)) break;
        // Climb through both Stmt AND Decl parents: a call whose result is used
        // sits under a VarDecl (e.g. `size_t l = strlen(s)`) — breaking on the
        // Decl would leave matchSt as the nested call itself, which InsertToBody
        // can't anchor on, silently dropping the check.
        if (auto* s = parent.get<clang::Stmt>()) matchSt = const_cast<clang::Stmt*>(s);
        cur = parent;
    }
    // Inject ms_check_uninit(&base, loc) BEFORE ms_load only when the base is
    // a pointer. An array base is a defined object (never "uninitialized") and
    // arrays are never marked via ms_mark_init, so checking them would
    // false-positive on every legitimate a[i] access.
    bool isArrayBase = false;
    if (auto* ice = dyn_cast<clang::ImplicitCastExpr>(
            subExpr->getBase()->IgnoreParens()))
        if (ice->getCastKind() == clang::CastKind::CK_ArrayToPointerDecay)
            isArrayBase = true;
    // Same-statement declaration (`int *p=..., b=p[0];`) -> inject AFTER
    // (a BEFORE insertion would reference p before its declaration); a
    // variable WITH an initializer needs no uninit check in the defer case.
    int safety = std::max(anchorVarSafety(matchSt, subExpr->getBase()),
                          anchorVarSafety(matchSt, subExpr->getIdx()));
    if (safety == 2) return;   // for-init/cond variable: no sound insertion point
    bool deferToAfter = safety == 1;
    bool skipUninitCheck = deferToAfter;
    if (skipUninitCheck)
        if (auto* rvd = getRootVarDecl(subExpr->getBase()))
            skipUninitCheck = rvd->getInit() != nullptr;
    if (!isArrayBase && !skipUninitCheck)
        compound = injectCheckUninit(dyn_cast<clang::CompoundStmt>(compound),
                subExpr->getBase(), loc, matchSt, !deferToAfter);
    if (!compound) return;
    std::vector<DeclStmt*> ds;
    std::vector<BinaryOperator*> bo;
    CompoundStmt* newCompound = InsertToBody(compound, ds, bo, call,
                                             matchSt, deferToAfter ? AFTER : BEFORE,
                                             true, false, false);
    if (auto* oldC = dyn_cast<clang::CompoundStmt>(compound))
        replaceCompoundStmt(oldC, newCompound);
}
