//
// Created by sd on 2022/7/29.
//


#include "c/AstTransform.h"
#include "llvm/Support/FileSystem.h"

void AstTransform::setEnv(const Env &pEnv) {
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
StmtResult AstTransform::TransformReturnStmt(ReturnStmt *S, BasePointcut &base, JointPoint &jp, Expr *originExpr) {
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
    auto compoundParent = this->getCompoundParent(S);
    if (compoundParent == nullptr)
        return S;
    if (isa<CallExpr>(oldRtValue)) {
        auto oldRtValueCallExpr = dyn_cast_or_null<CallExpr>(oldRtValue);
        if (oldRtValueCallExpr != nullptr) {
            /// deal with endProg in main func
            if (base.getPointcutType() == END_PROGRAM) {
                varIndex = this->env.getVarIndex();
                declVarName = "RVC_rt" + varIndex;
                declType = Ctx.IntTy;

            } else if (!jp.getAdvice().getParam().empty()) {
                varIndex = this->env.getVarIndex();
                declVarName = jp.getAdvice().getParam().at(0).paramToString() + varIndex;
                declType = getQualType(jp.getAdvice().getParam().at(0).getVarType());
            }
            declStmt = CreateDeclStmt(declVarName, oldRtValueCallExpr, declType).getAs<DeclStmt>();
            binaryOperator = this->createBinaryOperator(declStmt, oldRtValueCallExpr);
            declStmts.push_back(declStmt);
            binaryOperators.push_back(binaryOperator);
            S->setRetValue(
                    CreateDeclRefExprForVar(dyn_cast<VarDecl>(declStmt->getSingleDecl())).getAs<DeclRefExpr>());
        }
    } else if (isa<DeclRefExpr>(oldRtValue)) {
        auto oldRtValueDeclRefExpr = dyn_cast_or_null<DeclRefExpr>(oldRtValue);
        if (oldRtValueDeclRefExpr != nullptr) {
            if (!jp.getAdvice().getParam().empty()) {
                varIndex = this->env.getVarIndex();
                declVarName = jp.getAdvice().getParam().at(0).paramToString() + varIndex;
                declStmt = CreateDeclStmt(declVarName, oldRtValueDeclRefExpr, getQualType(jp.getAdvice().getParam().at(0).getVarType())).getAs<DeclStmt>();
                binaryOperator = this->createBinaryOperator(declStmt, oldRtValueDeclRefExpr);
                binaryOperators.push_back(binaryOperator);
                declStmts.push_back(declStmt);
            }
        }
    } else if (isa<ConditionalOperator>(oldRtValue)) {
        auto oldRtValueConditionalOperator = const_cast<ConditionalOperator *>(dyn_cast_or_null<ConditionalOperator>(
                oldRtValue));
        if (oldRtValueConditionalOperator != nullptr) {
            /// deal with x>1?malloc(sizeof (int)*2):calloc(sizeof (int),2); in return
            auto lhsExpr = oldRtValueConditionalOperator->getLHS()->IgnoreCasts();
            auto rhsExpr = oldRtValueConditionalOperator->getRHS()->IgnoreCasts();
            if (originExpr != nullptr) {
                if (!jp.getAdvice().getParam().empty()) {
                    varIndex = this->env.getVarIndex();
                    declVarName = jp.getAdvice().getParam().at(0).paramToString() + varIndex;
                    if (lhsExpr == originExpr) {
                        declStmt = CreateDeclStmt(declVarName,
                                                  oldRtValueConditionalOperator->getLHS(),
                                                  getQualType(jp.getAdvice().getParam().at(0).getVarType())).getAs<DeclStmt>();
                        binaryOperator = this->createBinaryOperator(declStmt,
                                                                    oldRtValueConditionalOperator->getLHS());
                        declStmts.push_back(declStmt);
                        binaryOperators.push_back(binaryOperator);
                        S->setRetValue(
                                CreateConditionalOperator(oldRtValueConditionalOperator,
                                                          oldRtValueConditionalOperator->getCond(),
                                                          CreateDeclRefExprForVar(dyn_cast<VarDecl>(
                                                                  declStmt->getSingleDecl())).getAs<DeclRefExpr>(),
                                                          oldRtValueConditionalOperator->getRHS())
                        );
                    } else if (rhsExpr == originExpr) {
                        declStmt = CreateDeclStmt(declVarName,
                                                  oldRtValueConditionalOperator->getRHS(),
                                                  getQualType(jp.getAdvice().getParam().at(0).getVarType())).getAs<DeclStmt>();
                        binaryOperator = this->createBinaryOperator(declStmt,
                                                                    oldRtValueConditionalOperator->getRHS());
                        declStmts.push_back(declStmt);
                        binaryOperators.push_back(binaryOperator);
                        S->setRetValue(
                                CreateConditionalOperator(oldRtValueConditionalOperator,
                                                          oldRtValueConditionalOperator->getCond(),
                                                          oldRtValueConditionalOperator->getLHS(),
                                                          CreateDeclRefExprForVar(
                                                                  dyn_cast<VarDecl>(
                                                                          declStmt->getSingleDecl())).getAs<DeclRefExpr>())
                        );

                    }
                }
            } else
                return originExpr;
        }
    } else// deal with return const like: return 1;
    { ;
//        varIndex = this->env.getVarIndex();
//        if (!jp.getAdvice().getParam().empty())
//            declVarName = jp.getAdvice().getParam().at(0).paramToString() + varIndex;
//        else
//            declVarName = "key" + varIndex;
//        declStmt = CreateDeclStmt(declVarName, oldRtValue, Ctx.VoidPtrTy).getAs<DeclStmt>();
//        binaryOperator = this->createBinaryOperator(declStmt, oldRtValue);
//        binaryOperators.push_back(binaryOperator);
//        declStmts.push_back(declStmt);
    }
    string calleeName = jp.getCallRVCName();
    /// get the ast node of *RVC.h file or create forward declaration for user functions
    auto adviceParams = jp.getAdvice().getParam();
    auto *funcDecl = getOrCreateFuncDecl(calleeName, adviceParams);
    bool isUserFunc = !isRVCFunction(calleeName);
    auto callExpr = CreateCallExpr(declStmts, funcDecl,S,nullptr,isUserFunc).getAs<CallExpr>();
    std::vector<DeclStmt *> localDeclStmts;
    for (auto it = declStmts.begin(); it != declStmts.end(); it++) {
        if (dyn_cast_or_null<VarDecl>((*it)->getSingleDecl())->isLocalVarDecl()) {
            localDeclStmts.push_back(*it);
        }
    }

    ///add the new node to compound
    clang::CompoundStmt *newCompound = InsertToBody(compoundParent, localDeclStmts, binaryOperators,
                                                    binaryOperatorForLoop,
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
ExprResult AstTransform::TransformCallExpr(CallExpr *E, BasePointcut &base, JointPoint &jp) {
    auto callExprParent = this->getCompoundParent(E);
    if (callExprParent == nullptr)
        return E;
    Stmt *parentStmt = this->getParentStmt(E);
    /// if the parent of callExpr is a returnStmt
    /// call TransformReturnStmt
    if (isa<ReturnStmt>(callExprParent)) {
        this->TransformReturnStmt(dyn_cast<ReturnStmt>(callExprParent), base, jp, E);
        return E;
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
    string calleeName = jp.getCallRVCName();
    /// get the ast node of *RVC.h file or create forward declaration for user functions
    auto adviceParams = jp.getAdvice().getParam();
    auto *funcDecl = getOrCreateFuncDecl(calleeName, adviceParams);
    bool isUserFunc = !isRVCFunction(calleeName);

    vector<DeclStmt *> declStmts;
    vector<BinaryOperator *> binaryOperators;
    vector<BinaryOperator *> binaryOperatorForLoop;
    /// deal with the pointcut type is args
    if (base.getPointcutType() == ARGS) {
        auto idList = base.getIdentifier();
        for (int i = 0; i < idList.size(); i++) {
            assert(i <= argCount && "id index in ARGS out of range of CallExpr.");
            if (idList[i] == "none")
                continue;
            auto argExpr = E->getArg(i)->IgnoreCasts();
            varIndex = this->env.getVarIndex();
            declVarName = jp.getAdvice().getCorreParam(idList[i]).paramToString() + varIndex;
            QualType declType = getQualType(jp.getAdvice().getCorreParam(idList[i]).getVarType());
            declStmt = CreateDeclStmt(declVarName, argExpr, declType).getAs<DeclStmt>();
            binaryOperator = this->createBinaryOperator(declStmt, argExpr);
            declStmts.push_back(declStmt);
            binaryOperators.push_back(binaryOperator);
        }
        callExpr = CreateCallExpr(declStmts, funcDecl,E,nullptr,isUserFunc).getAs<CallExpr>();
        /// deal with the pointcut type is result
    } else if (base.getPointcutType() == RESULT) {
        QualType resultDeclType = getQualType(jp.getAdvice().getParam().at(0).getVarType());
        auto parents = asContext.getParents(*E);
        auto st = parents[0].get<Stmt>();
        auto decl = parents[0].get<Decl>();
        CStyleCastExpr *castExpr = nullptr;
        /// get the ancestor of callExpr until the ancestor is a stmt or decl
        /// decl  happen in on case : void *t=malloc(1);
        /// this is a DeclStmt
        /// and deal with for different type of the find ancestor
        Expr *preSt = E;
        while (st || decl) {
            if (st) {
                /// parse s=((void *)malloc(11)) like this.
                if (isa<ImplicitCastExpr>(st) || isa<CStyleCastExpr>(st) || isa<ParenExpr>(st) ||
                    isa<ConditionalOperator>(st)) {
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
            if (isa<BinaryOperator>(st)) {
                auto binarySt = const_cast<BinaryOperator *>(dyn_cast_or_null<BinaryOperator>(st));
                auto lhs = binarySt->getLHS()->IgnoreCasts();
                varIndex = this->env.getVarIndex();
                declVarName = jp.getAdvice().getParam().at(0).paramToString() + varIndex;
                if (binarySt->isAssignmentOp()) {
                    declStmt = CreateDeclStmt(declVarName, E, resultDeclType).getAs<DeclStmt>();

//                    binarySt->setRHS(CreateDeclRefExprForVar(
//                            dyn_cast<VarDecl>(declStmt->getSingleDecl())).getAs<DeclRefExpr>());
                    if (!isInCond) {
                        forceInsertAfter = true;
                        binaryOperator = this->createBinaryOperator(declStmt, binarySt->getLHS());
                    } else {/// handle with pointcut appear in for init with declStmt
                        Expr *declRefExpr = CreateDeclRefExprForVar(
                                dyn_cast<VarDecl>(declStmt->getSingleDecl())).getAs<DeclRefExpr>();
                        clang::Expr *implicitCastExpr = getImplicitExpr(declRefExpr, clang::CastKind::CK_LValueToRValue,
                                                                        dyn_cast<VarDecl>(
                                                                                declStmt->getSingleDecl())->getType()).getAs<Expr>();
                        if (castExpr) {
                            castExpr->setSubExpr(implicitCastExpr);
                        } else {
                            binarySt->setRHS(implicitCastExpr);
                        }
                        binaryOperator = this->createBinaryOperator(declStmt, E);
                        forceInsertBefore = true;
                    }
                    declStmts.push_back(declStmt);
                    binaryOperators.push_back(binaryOperator);
                    callExpr = CreateCallExpr(declStmts, funcDecl,E,nullptr,isUserFunc).getAs<CallExpr>();

                } else {
                    declStmt = CreateDeclStmt(declVarName, E, resultDeclType).getAs<DeclStmt>();
                    binaryOperator = this->createBinaryOperator(declStmt, preSt);
                    declStmts.push_back(declStmt);
                    binaryOperators.push_back(binaryOperator);
                    callExpr = CreateCallExpr(declStmts, funcDecl,E,nullptr,isUserFunc).getAs<CallExpr>();
                    if (castExpr) {
                        castExpr->setSubExpr(CreateDeclRefExprForVar(
                                dyn_cast<VarDecl>(declStmt->getSingleDecl())).getAs<DeclRefExpr>());
                    } else {
                        if (lhs == E)
                            binarySt->setLHS(CreateDeclRefExprForVar(
                                    dyn_cast<VarDecl>(declStmt->getSingleDecl())).getAs<DeclRefExpr>());
                        else
                            binarySt->setRHS(CreateDeclRefExprForVar(
                                    dyn_cast<VarDecl>(declStmt->getSingleDecl())).getAs<DeclRefExpr>());
                    }
                    if (isInsertToLoop && isa<ForStmt>(parentStmt)) {
                        binaryOperatorForLoop.push_back(binaryOperator);
                    }
                    forceInsertBefore = true;
                }
            } else if (isa<CallExpr>(st)) {
                auto callParent = const_cast<CallExpr *>(dyn_cast_or_null<CallExpr>(st));
                varIndex = this->env.getVarIndex();
                declVarName = jp.getAdvice().getParam().at(0).paramToString() + varIndex;
                declStmt = CreateDeclStmt(declVarName, callParent, resultDeclType).getAs<DeclStmt>();//void* key;
                binaryOperator = this->createBinaryOperator(declStmt, E);//key=t;
                declStmts.push_back(declStmt);
                binaryOperators.push_back(binaryOperator);
                callExpr = CreateCallExpr(declStmts, funcDecl,E,nullptr,isUserFunc).getAs<CallExpr>();
                int argIndex = getCallArgIndex(callParent, preSt);
                Expr *declRefExpr = CreateDeclRefExprForVar(
                        dyn_cast<VarDecl>(declStmt->getSingleDecl())).getAs<DeclRefExpr>();
                clang::Expr *implicitCastExpr = getImplicitExpr(declRefExpr, clang::CastKind::CK_LValueToRValue,
                                                                dyn_cast<VarDecl>(
                                                                        declStmt->getSingleDecl())->getType()).getAs<Expr>();
                forceInsertBefore = true;
                callParent->setArg(argIndex, implicitCastExpr);
            } else {
                varIndex = this->env.getVarIndex();
                declVarName = jp.getAdvice().getParam().at(0).paramToString() + varIndex;
                declStmt = CreateDeclStmt(declVarName, E, resultDeclType).getAs<DeclStmt>();
                binaryOperator = this->createBinaryOperator(declStmt, E);
                declStmts.push_back(declStmt);
                //binaryOperators.push_back(binaryOperator);
                callExpr = CreateCallExpr(declStmts, funcDecl,E,nullptr,isUserFunc).getAs<CallExpr>();
                if (!isInCond) {
                    insertOrignSt = false;
                    binaryOperators.push_back(binaryOperator);

                } else {
//                    auto declRefExpr = this->CreateDeclRefExprForVar(
//                            dyn_cast<VarDecl>(declStmt->getSingleDecl())).getAs<DeclRefExpr>();
                    this->setCondition(parentStmt, binaryOperator);
                    isInCond = false;
                }

            }
        } else if (decl) {
            auto varDecl = const_cast<VarDecl *>(dyn_cast_or_null<VarDecl>(decl));

            varIndex = this->env.getVarIndex();
            declVarName = jp.getAdvice().getParam().at(0).paramToString() + varIndex;
            declStmt = CreateDeclStmt(declVarName, CreateDeclRefExprForVar(varDecl).getAs<DeclRefExpr>(),
                                      resultDeclType, varDecl->getDeclContext()).getAs<DeclStmt>();
            declStmts.push_back(declStmt);
            callExpr = CreateCallExpr(declStmts, funcDecl,E,nullptr,isUserFunc).getAs<CallExpr>();
            if (!isInCond) {
                forceInsertAfter = true;
                binaryOperator = this->createBinaryOperator(declStmt,
                                                            CreateDeclRefExprForVar(varDecl).getAs<DeclRefExpr>());
            } else {/// handle with pointcut appear in for init with declStmt
                Expr *declRefExpr = CreateDeclRefExprForVar(
                        dyn_cast<VarDecl>(declStmt->getSingleDecl())).getAs<DeclRefExpr>();
                clang::Expr *implicitCastExpr = getImplicitExpr(declRefExpr, clang::CastKind::CK_LValueToRValue,
                                                                dyn_cast<VarDecl>(
                                                                        declStmt->getSingleDecl())->getType()).getAs<Expr>();
                if (castExpr) {
                    castExpr->setSubExpr(implicitCastExpr);
                } else {
                    varDecl->setInit(implicitCastExpr);
                }
                binaryOperator = this->createBinaryOperator(declStmt, E);
                forceInsertBefore = true;
            }
            binaryOperators.push_back(binaryOperator);
        }
        /// dealWith the callExpr in Cond
//        if (isInCond) {
//            BinaryOperator *binaryOperator_1 = this->createBinaryOperator(declStmt, E);
//            vector<Stmt *> sts;
//            sts.push_back(binaryOperator_1);
//            bool flag = this->setBodyInCond(parentStmt, sts, callExpr);
//            assert(flag && "Wrong happens pointcut in ifStmt cond!\n");
//            this->isInCond = false;
//        }
    } else {
        callExpr = CreateCallExpr(declStmts, funcDecl,E,nullptr,isUserFunc).getAs<CallExpr>();
    }
    std::vector<DeclStmt *> localDeclStmts;
    for (auto it = declStmts.begin(); it != declStmts.end(); it++) {
        if (dyn_cast_or_null<VarDecl>((*it)->getSingleDecl())->isLocalVarDecl()) {
            localDeclStmts.push_back(*it);
        }
    }


    if (this->isInsertLoopOnly) {
        vector<Stmt *> sts;
//        for (auto _declStmt: localDeclStmts)
//            sts.push_back(_declStmt);
        for (auto binary: binaryOperators)
            sts.push_back(binary);
        auto flag = this->setBodyInCond(parentStmt, sts, callExpr);
        assert(flag && "Wrong happens in pointcut in forStmt inc or cond in doStmt!\n");
        binaryOperators.clear();
        callExpr = nullptr;
        this->isInsertLoopOnly = false;
        //return E;
    }
    clang::CompoundStmt *newCompound = InsertToBody(callExprParent, localDeclStmts, binaryOperators,
                                                    binaryOperatorForLoop,
                                                    callExpr, parentStmt,
                                                    jp.getAdvice().getAdviceType(), insertOrignSt, forceInsertAfter,
                                                    forceInsertBefore);

    if (!this->setCompoundStmt(parentStmt, callExprParent, newCompound))
        llvm::errs() << "modify Compound failed!" << "\n";
    this->isInCond = false;
    if (this->isInsertToLoop) {
        vector<Stmt *> sts;
//        for (auto _declStmt: declStmts)
//            sts.push_back(_declStmt);
        for (auto binary: binaryOperators)
            sts.push_back(binary);
        auto flag = this->setBodyInCond(parentStmt, sts, callExpr);
        assert(flag && "Wrong happens in pointcut in loop cond !\n");
        this->isInsertToLoop = false;
    }
    return E;
}

///  transform a FuncDecl
/// in this method we need to build a new declStmt 、binaryStmt and callExpr
/// and we need to add the new nodes to compoundParent
/// deal with funcDecl for two pointcut type : Args or Result
DeclResult AstTransform::TransformFuncDecl(FunctionDecl *funcDecl, BasePointcut &base, JointPoint &jp) {
    std::vector<clang::Stmt *> stmts;
    auto argCount = funcDecl->getNumParams();
    string declVarName;
    string varIndex;
    DeclStmt *declStmt;
    CallExpr *callExpr;
    BinaryOperator *binaryOperator;
    DeclRefExpr *declRefExpr;
    string calleeName = jp.getCallRVCName();
    auto adviceParams = jp.getAdvice().getParam();
    auto *insertFuncDecl = getOrCreateFuncDecl(calleeName, adviceParams);
    bool isUserFunc = !isRVCFunction(calleeName);
    vector<DeclStmt *> declStmts;
    vector<BinaryOperator *> binaryOperators;
    /// deal with pointcut type is args
    /// ARGS before:add code to the front of func
    /// ARGS after:?
    /// RESULT before:add code to before the return
    /// RESULT after: replace all original code by RVC code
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
            declStmt = CreateDeclStmt(declVarName, declRefExpr, getQualType(jp.getAdvice().getCorreParam(idList[i]).getVarType()),
                                      paramDecl->getDeclContext()).getAs<DeclStmt>();
            binaryOperator = this->createBinaryOperator(declStmt, declRefExpr);
            declStmts.push_back(declStmt);
            binaryOperators.push_back(binaryOperator);
        }
        callExpr = CreateCallExpr(declStmts, insertFuncDecl, nullptr,funcDecl,isUserFunc).getAs<CallExpr>();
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
            clang::CompoundStmt *newCompound = CompoundStmt_Create(Ctx, fd,*new clang::FPOptionsOverride(),
                                                                           clang::SourceLocation(),
                                                                           clang::SourceLocation());
            funcDecl->setBody(newCompound);
            asContext.updateParentMap(newCompound, DynTypedNode::create(*funcDecl));
        }

    } else {/// deal with pointcut type is result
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
                    declStmt = CreateDeclStmt(declVarName, rtStmt->getRetValue(), getQualType(jp.getAdvice().getParam().at(0).getVarType())).getAs<DeclStmt>();
                    binaryOperator = this->createBinaryOperator(declStmt, rtStmt->getRetValue());
                    declStmts.push_back(declStmt);
                    callExpr = CreateCallExpr(declStmts, funcDecl,nullptr,nullptr,isUserFunc).getAs<CallExpr>();
                    rtStmt->setRetValue(this->CreateDeclRefExprForVar(
                            dyn_cast<VarDecl>(declStmt->getSingleDecl())).getAs<DeclRefExpr>());
                    if (dyn_cast<VarDecl>(declStmt->getSingleDecl())->isLocalVarDecl())
                        stmts.push_back(declStmt);
                    stmts.push_back(binaryOperator);
                    stmts.push_back(callExpr);
                    stmts.push_back(rtStmt);
                    ArrayRef<clang::Stmt *> fd(stmts);
                    clang::CompoundStmt *newCompound = CompoundStmt_Create(Ctx, fd,
                                                                                   *new clang::FPOptionsOverride(),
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

ExprResult AstTransform::TransformMemberExpr(MemberExpr *memberExpr, BasePointcut &base, JointPoint &jp) {
    auto memberExprParent = this->getCompoundParent(memberExpr);
    if (memberExprParent == nullptr)
        return memberExpr;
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
    /// get the ast node of *RVC.h file or create forward declaration for user functions
    auto adviceParams = jp.getAdvice().getParam();
    auto *funcDecl = getOrCreateFuncDecl(calleeName, adviceParams);
    bool isUserFunc = !isRVCFunction(calleeName);
    vector<DeclStmt *> declStmts;
    vector<BinaryOperator *> binaryOperators;
    varIndex = this->env.getVarIndex();
    declVarName = jp.getAdvice().getParam().at(0).paramToString() + varIndex;
    Expr *member = memberExpr->getBase()->IgnoreCasts();
    QualType memberDeclType = getQualType(jp.getAdvice().getParam().at(0).getVarType());
    declStmt = CreateDeclStmt(declVarName, member, memberDeclType).getAs<DeclStmt>();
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
                auto _declRefExpr = getDeclRefFromMemberOrArray(memberExpr);
                if (_declRefExpr) {
                    if (_declRefExpr->getNameInfo().getAsString() == varDecl->getNameAsString() &&
                        varDecl->hasInit()) {
                        auto initExpr = varDecl->getInit()->IgnoreCasts();
                        binaryOperator = this->createBinaryOperator(declStmt, initExpr);
                        if (isa<CallExpr>(initExpr)) {
                            auto innerParent = const_cast<Stmt *>(asContext.getParents(*initExpr)[0].get<Stmt>());
                            if (isa<CStyleCastExpr>(innerParent))
                                castExpr = dyn_cast<CStyleCastExpr>(innerParent);
                            if (castExpr) {
                                castExpr->setSubExpr(CreateDeclRefExprForVar(
                                        dyn_cast<VarDecl>(declStmt->getSingleDecl())).getAs<DeclRefExpr>());
                            } else {
                                varDecl->setInit(CreateDeclRefExprForVar(
                                        dyn_cast<VarDecl>(declStmt->getSingleDecl())).getAs<DeclRefExpr>());
                            }
                        }
                    } else
                        binaryOperator = this->createBinaryOperator(declStmt, member);
                } else {
                    binaryOperator = this->createBinaryOperator(declStmt, member);
                }

            } else {
                auto declRefExpr = dyn_cast_or_null<DeclRefExpr>(
                        memberExpr->getBase()->IgnoreCasts()->IgnoreParens());
                for (auto decl = declStmt->decl_begin(); decl != declStmt->decl_end(); decl++) {
                    if (isa<VarDecl>(*decl)) {
                        varDecl = dyn_cast<VarDecl>(*decl);
                        if (declRefExpr) {
                            if (declRefExpr->getNameInfo().getAsString() == varDecl->getNameAsString() &&
                                varDecl->hasInit()) {
                                auto initExpr = varDecl->getInit()->IgnoreCasts();
                                binaryOperator = this->createBinaryOperator(declStmt, initExpr);
                                if (isa<CallExpr>(initExpr)) {
                                    auto innerParent = const_cast<Stmt *>(asContext.getParents(
                                            *initExpr)[0].get<Stmt>());
                                    if (isa<CStyleCastExpr>(innerParent))
                                        castExpr = dyn_cast<CStyleCastExpr>(innerParent);
                                    if (castExpr) {
                                        castExpr->setSubExpr(CreateDeclRefExprForVar(
                                                dyn_cast<VarDecl>(declStmt->getSingleDecl())).getAs<DeclRefExpr>());
                                    } else {
                                        varDecl->setInit(CreateDeclRefExprForVar(
                                                dyn_cast<VarDecl>(declStmt->getSingleDecl())).getAs<DeclRefExpr>());
                                    }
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
                                                                                 static_cast<BinaryOperatorKind>(opCode));
                            binaryOperator = this->createBinaryOperator(declStmt, binaryOperator_rhs);
                        } else if (
                                dyn_cast<BinaryOperator>(init)->getRHS()->IgnoreCasts()->getType().getAsString().find(
                                        '*') != string::npos) {

                            auto initExpr = dyn_cast<BinaryOperator>(init)->getRHS()->IgnoreCasts();
                            binaryOperator = this->createBinaryOperator(declStmt, initExpr);
                            if (isa<CallExpr>(initExpr)) {
                                auto innerParent = const_cast<Stmt *>(asContext.getParents(*initExpr)[0].get<Stmt>());
                                if (isa<CStyleCastExpr>(innerParent))
                                    castExpr = dyn_cast<CStyleCastExpr>(innerParent);
                                if (castExpr) {
                                    castExpr->setSubExpr(CreateDeclRefExprForVar(
                                            dyn_cast<VarDecl>(declStmt->getSingleDecl())).getAs<DeclRefExpr>());
                                } else {
                                    dyn_cast<BinaryOperator>(init)->setRHS(CreateDeclRefExprForVar(
                                            dyn_cast<VarDecl>(declStmt->getSingleDecl())).getAs<DeclRefExpr>());
                                }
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
        binaryOperatorForLoop.push_back(binaryOperator);
    }
    if (!binaryOperator)
        binaryOperator = this->createBinaryOperator(declStmt, member);
    declStmts.push_back(declStmt);
    binaryOperators.push_back(binaryOperator);
    callExpr = CreateCallExpr(declStmts, funcDecl,memberExpr,nullptr,isUserFunc).getAs<CallExpr>();
    if (isa<DeclStmt>(parentStmt)) {
        VarDecl *varDecl;
        DeclRefExpr *_declRefExpr = getDeclRefFromMemberOrArray(memberExpr);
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
    std::vector<DeclStmt *> localDeclStmts;
    for (auto it = declStmts.begin(); it != declStmts.end(); it++) {
        if (dyn_cast_or_null<VarDecl>((*it)->getSingleDecl())->isLocalVarDecl()) {
            localDeclStmts.push_back(*it);
        }
    }
    if (this->isInsertLoopOnly) {
        vector<Stmt *> sts;
//        for (auto _declStmt: localDeclStmts)
//            sts.push_back(_declStmt);
        for (auto binary: binaryOperators)
            sts.push_back(binary);
        auto flag = this->setBodyInCond(parentStmt, sts, callExpr);
        assert(flag && "Wrong happens in pointcut in forStmt inc !\n");
        binaryOperators.clear();
        callExpr = nullptr;
        this->isInsertLoopOnly = false;
//        return memberExpr;
    }

    clang::CompoundStmt *newCompound = InsertToBody(memberExprParent, localDeclStmts, binaryOperators,
                                                    binaryOperatorForLoop,
                                                    callExpr, parentStmt,
                                                    jp.getAdvice().getAdviceType(), insertOrignSt, forceInsertAfter,
                                                    forceInsertBefore);

    if (!this->setCompoundStmt(parentStmt, memberExprParent, newCompound))
        llvm::errs() << "modify Compound failed!" << "\n";
    this->isInCond = false;
    if (this->isInsertToLoop) {
        vector<Stmt *> sts;
//        for (auto _declStmt: declStmts)
//            sts.push_back(_declStmt);
        for (auto binary: binaryOperators)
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
ExprResult AstTransform::TransformDeclRefExpr(DeclRefExpr *declRefExpr, BasePointcut &base, JointPoint &jp,
                                              clang::UnaryOperator *unaryOperator) {

    auto declRefExprParent = this->getCompoundParent(declRefExpr);
    if (declRefExprParent == nullptr)
        return declRefExpr;
    Stmt *parentStmt = this->getParentStmt(declRefExpr);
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
    bool insertOrignSt = true;
    bool forceInsertAfter = false;
    bool forceInsertBefore = false;
    string calleeName = jp.getCallRVCName();
    /// get the ast node of *RVC.h file or create forward declaration for user functions
    auto adviceParams = jp.getAdvice().getParam();
    auto *funcDecl = getOrCreateFuncDecl(calleeName, adviceParams);
    bool isUserFunc = !isRVCFunction(calleeName);
    vector<DeclStmt *> declStmts;
    vector<BinaryOperator *> binaryOperators;
    varIndex = this->env.getVarIndex();
    declVarName = jp.getAdvice().getParam().at(0).paramToString() + varIndex;

    QualType derefDeclType = getQualType(jp.getAdvice().getParam().at(0).getVarType());
    declStmt = CreateDeclStmt(declVarName, declRefExpr, derefDeclType).getAs<DeclStmt>();
    vector<BinaryOperator *> binaryOperatorForLoop;
    if (this->isInsertToLoop && isa<ForStmt>(parentStmt)) {
        auto forStmt = dyn_cast<ForStmt>(parentStmt);
        auto init = forStmt->getInit();

        if (init == nullptr) {///deal with for(;e->a==10;) give up instrumentation
            binaryOperator = this->createBinaryOperator(declStmt, declRefExpr);
        } else if (isa<DeclStmt>(init)) {/// deal with for(pointer *e=E->row;e->a==10;)
            forceInsertBefore = true;
            VarDecl *varDecl;
            if (dyn_cast<DeclStmt>(init)->isSingleDecl()) {
                varDecl = dyn_cast<VarDecl>(dyn_cast<DeclStmt>(init)->getSingleDecl());
                if (declRefExpr->getNameInfo().getAsString() == varDecl->getNameAsString() && varDecl->hasInit()) {
                    auto initExpr = varDecl->getInit()->IgnoreCasts();
                    binaryOperator = this->createBinaryOperator(declStmt, initExpr);
                    if (isa<CallExpr>(initExpr)) {
                        auto innerParent = const_cast<Stmt *>(asContext.getParents(*initExpr)[0].get<Stmt>());
                        if (isa<CStyleCastExpr>(innerParent))
                            castExpr = dyn_cast<CStyleCastExpr>(innerParent);
                        if (castExpr) {
                            castExpr->setSubExpr(CreateDeclRefExprForVar(
                                    dyn_cast<VarDecl>(declStmt->getSingleDecl())).getAs<DeclRefExpr>());
                        } else {
                            varDecl->setInit(CreateDeclRefExprForVar(
                                    dyn_cast<VarDecl>(declStmt->getSingleDecl())).getAs<DeclRefExpr>());
                        }
                    }
                } else
                    binaryOperator = this->createBinaryOperator(declStmt, declRefExpr);
            } else {
                for (auto decl = declStmt->decl_begin(); decl != declStmt->decl_end(); decl++) {
                    if (isa<VarDecl>(*decl)) {
                        varDecl = dyn_cast<VarDecl>(*decl);
                        if (declRefExpr) {
                            if (declRefExpr->getNameInfo().getAsString() == varDecl->getNameAsString() &&
                                varDecl->hasInit()) {
                                auto initExpr = varDecl->getInit()->IgnoreCasts();
                                binaryOperator = this->createBinaryOperator(declStmt, initExpr);
                                if (isa<CallExpr>(initExpr)) {
                                    auto innerParent = const_cast<Stmt *>(asContext.getParents(
                                            *initExpr)[0].get<Stmt>());
                                    if (isa<CStyleCastExpr>(innerParent))
                                        castExpr = dyn_cast<CStyleCastExpr>(innerParent);
                                    if (castExpr) {
                                        castExpr->setSubExpr(CreateDeclRefExprForVar(
                                                dyn_cast<VarDecl>(declStmt->getSingleDecl())).getAs<DeclRefExpr>());
                                    } else {
                                        varDecl->setInit(CreateDeclRefExprForVar(
                                                dyn_cast<VarDecl>(declStmt->getSingleDecl())).getAs<DeclRefExpr>());
                                    }
                                }
                                break;
                            }
                        } else
                            binaryOperator = this->createBinaryOperator(declStmt, declRefExpr);
                    }
                }
                if (!binaryOperator)
                    binaryOperator = this->createBinaryOperator(declStmt, declRefExpr);
            }
        } else if (isa<BinaryOperator>(init)) {/// deal with/// deal with for(e=E->row;e->a==10;)
            auto lhs = dyn_cast<BinaryOperator>(init)->getLHS()->IgnoreCasts();
            auto rhsExpr = dyn_cast<BinaryOperator>(init)->getRHS()->IgnoreCasts();
            if (isa<DeclRefExpr>(lhs)) {
                auto lhsDeclExpr = dyn_cast<DeclRefExpr>(lhs);
                if (lhsDeclExpr) {
                    if (lhsDeclExpr->getNameInfo().getAsString() == declRefExpr->getNameInfo().getAsString()) {
                        if (isa<CompoundAssignOperator>(init)) {
                            auto compoundAssignOperator = dyn_cast<CompoundAssignOperator>(init);
                            /// cast compoundAssign operator to binary operator
                            unsigned opCode = static_cast<BinaryOperatorKind>(compoundAssignOperator->getOpcode() - 20);
                            auto binaryOperator_rhs = this->createBinaryOperator(compoundAssignOperator->getLHS(),
                                                                                 compoundAssignOperator->getRHS(),
                                                                                 static_cast<BinaryOperatorKind>(opCode));
                            binaryOperator = this->createBinaryOperator(declStmt, binaryOperator_rhs);
                        } else if (
                                dyn_cast<BinaryOperator>(init)->getRHS()->IgnoreCasts()->getType().getAsString().find(
                                        '*') != string::npos) {
                            auto initExpr = rhsExpr;
                            binaryOperator = this->createBinaryOperator(declStmt, initExpr);
                            if (isa<CallExpr>(initExpr)) {
                                auto innerParent = const_cast<Stmt *>(asContext.getParents(*initExpr)[0].get<Stmt>());
                                if (isa<CStyleCastExpr>(innerParent))
                                    castExpr = dyn_cast<CStyleCastExpr>(innerParent);
                                if (castExpr) {
                                    castExpr->setSubExpr(CreateDeclRefExprForVar(
                                            dyn_cast<VarDecl>(declStmt->getSingleDecl())).getAs<DeclRefExpr>());
                                } else {
                                    dyn_cast<BinaryOperator>(init)->setRHS(CreateDeclRefExprForVar(
                                            dyn_cast<VarDecl>(declStmt->getSingleDecl())).getAs<DeclRefExpr>());
                                }
                            }
                        } else
                            binaryOperator = this->createBinaryOperator(declStmt, declRefExpr);
                    } else
                        binaryOperator = this->createBinaryOperator(declStmt, declRefExpr);
                } else
                    binaryOperator = this->createBinaryOperator(declStmt, declRefExpr);
            } else
                binaryOperator = this->createBinaryOperator(declStmt, declRefExpr);
        } else
            binaryOperator = this->createBinaryOperator(declStmt, declRefExpr);
        binaryOperatorForLoop.push_back(binaryOperator);
    }
    if (!binaryOperator)
        binaryOperator = this->createBinaryOperator(declStmt, declRefExpr);
    declStmts.push_back(declStmt);
    binaryOperators.push_back(binaryOperator);
    callExpr = CreateCallExpr(declStmts, funcDecl,declRefExpr,nullptr,isUserFunc).getAs<CallExpr>();
    if (isa<DeclStmt>(parentStmt)) {
        VarDecl *varDecl;
        auto parentDeclStmt = dyn_cast<DeclStmt>(parentStmt);
        if (parentDeclStmt->isSingleDecl()) {
            varDecl = dyn_cast<VarDecl>(parentDeclStmt->getSingleDecl());
            if (varDecl->getNameAsString() == declRefExpr->getNameInfo().getAsString()) {
                forceInsertAfter = true;
            }
        } else {
            for (auto decl = parentDeclStmt->decl_begin(); decl != parentDeclStmt->decl_end(); decl++) {
                if (isa<VarDecl>(*decl)) {
                    varDecl = dyn_cast<VarDecl>(*decl);
                    if (varDecl->getNameAsString() == declRefExpr->getNameInfo().getAsString()) {
                        forceInsertAfter = true;
                        break;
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
//        for (auto _declStmt: localDeclStmts)
//            sts.push_back(_declStmt);
        for (auto binary: binaryOperators)
            sts.push_back(binary);
        auto flag = this->setBodyInCond(parentStmt, sts, callExpr);
        assert(flag && "Wrong happens in pointcut in forStmt inc or cond in doStmt!\n");
        binaryOperators.clear();
        callExpr = nullptr;
        this->isInsertLoopOnly = false;
//        return declRefExpr;
    }

    clang::CompoundStmt *newCompound = InsertToBody(declRefExprParent, localDeclStmts, binaryOperators,
                                                    binaryOperatorForLoop, callExpr, parentStmt,
                                                    jp.getAdvice().getAdviceType(), insertOrignSt, forceInsertAfter,
                                                    forceInsertBefore);

    if (!this->setCompoundStmt(parentStmt, declRefExprParent, newCompound))
        llvm::errs() << "modify Compound failed!" << "\n";
    this->isInCond = false;
    if (this->isInsertToLoop) {
        vector<Stmt *> sts;
//        for (auto _declStmt: declStmts)
//            sts.push_back(_declStmt);
        for (auto binary: binaryOperators)
            sts.push_back(binary);
        auto flag = this->setBodyInCond(parentStmt, sts, callExpr);
        assert(flag && "Wrong happens in pointcut in loop cond !\n");
        this->isInsertToLoop = false;

    }
    return declRefExpr;
}

ExprResult
AstTransform::TransforArrayExpr(clang::ArraySubscriptExpr *arraySubscriptExpr, BasePointcut &base, JointPoint &jp) {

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
    /// get the ast node of *RVC.h file or create forward declaration for user functions
    auto adviceParams = jp.getAdvice().getParam();
    auto *funcDecl = getOrCreateFuncDecl(calleeName, adviceParams);
    bool isUserFunc = !isRVCFunction(calleeName);
    vector<DeclStmt *> declStmts;
    vector<BinaryOperator *> binaryOperators;
    varIndex = this->env.getVarIndex();
    declVarName = jp.getAdvice().getParam().at(0).paramToString() + varIndex;
    QualType arrayDeclType = getQualType(jp.getAdvice().getParam().at(0).getVarType());
    declStmt = CreateDeclStmt(declVarName, arraySubscriptExpr->getBase()->IgnoreCasts(),
                              arrayDeclType).getAs<DeclStmt>();
    vector<BinaryOperator *> binaryOperatorForLoop;
    if (isa<DeclStmt>(parentStmt)) {
        VarDecl *varDecl;
        DeclRefExpr *_declRefExpr = getDeclRefFromMemberOrArray(arraySubscriptExpr);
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
    if (this->isInsertToLoop && isa<ForStmt>(parentStmt)) {
        auto forStmt = dyn_cast<ForStmt>(parentStmt);
        auto init = forStmt->getInit();
        if (init == nullptr) {///deal with for(;e->a==10;) give up instrumentation
            binaryOperator = this->createBinaryOperator(declStmt, arraySubscriptExpr->getBase()->IgnoreCasts());
        } else if (isa<DeclStmt>(init)) {/// deal with for(pointer *e=E->row;e->a==10;)
            forceInsertBefore = true;
            VarDecl *varDecl;
            DeclRefExpr *_declRefExpr = getDeclRefFromMemberOrArray(arraySubscriptExpr);
            if (_declRefExpr) {
                if (dyn_cast<DeclStmt>(init)->isSingleDecl()) {
                    varDecl = dyn_cast<VarDecl>(dyn_cast<DeclStmt>(init)->getSingleDecl());
                    if (_declRefExpr->getNameInfo().getAsString() == varDecl->getNameAsString() &&
                        varDecl->hasInit()) {
                        auto initExpr = varDecl->getInit()->IgnoreCasts();
                        binaryOperator = this->createBinaryOperator(declStmt, initExpr);
                        if (isa<CallExpr>(initExpr)) {
                            auto innerParent = const_cast<Stmt *>(asContext.getParents(*initExpr)[0].get<Stmt>());
                            if (isa<CStyleCastExpr>(innerParent))
                                castExpr = dyn_cast<CStyleCastExpr>(innerParent);
                            if (castExpr) {
                                castExpr->setSubExpr(CreateDeclRefExprForVar(
                                        dyn_cast<VarDecl>(declStmt->getSingleDecl())).getAs<DeclRefExpr>());
                            } else {
                                varDecl->setInit(CreateDeclRefExprForVar(
                                        dyn_cast<VarDecl>(declStmt->getSingleDecl())).getAs<DeclRefExpr>());
                            }
                        }
                    } else
                        binaryOperator = this->createBinaryOperator(declStmt,
                                                                    arraySubscriptExpr->getBase()->IgnoreCasts());
                } else {
                    for (auto decl = declStmt->decl_begin(); decl != declStmt->decl_end(); decl++) {
                        if (isa<VarDecl>(*decl)) {
                            varDecl = dyn_cast<VarDecl>(*decl);
                            if (_declRefExpr->getNameInfo().getAsString() == varDecl->getNameAsString() &&
                                varDecl->hasInit()) {
                                auto initExpr = varDecl->getInit()->IgnoreCasts();
                                binaryOperator = this->createBinaryOperator(declStmt, initExpr);
                                if (isa<CallExpr>(initExpr)) {
                                    auto innerParent = const_cast<Stmt *>(asContext.getParents(
                                            *initExpr)[0].get<Stmt>());
                                    if (isa<CStyleCastExpr>(innerParent))
                                        castExpr = dyn_cast<CStyleCastExpr>(innerParent);
                                    if (castExpr) {
                                        castExpr->setSubExpr(CreateDeclRefExprForVar(
                                                dyn_cast<VarDecl>(declStmt->getSingleDecl())).getAs<DeclRefExpr>());
                                    } else {
                                        varDecl->setInit(CreateDeclRefExprForVar(
                                                dyn_cast<VarDecl>(declStmt->getSingleDecl())).getAs<DeclRefExpr>());
                                    }
                                }
                                break;
                            }
                        }
                    }
                }
                if (!binaryOperator)
                    binaryOperator = this->createBinaryOperator(declStmt,
                                                                arraySubscriptExpr->getBase()->IgnoreCasts());
            } else {
                binaryOperator = this->createBinaryOperator(declStmt,
                                                            arraySubscriptExpr->getBase()->IgnoreCasts());
            }
        } else if (isa<BinaryOperator>(init)) {/// deal with/// deal with for(e=E->row;e->a==10;)
            auto lhs = dyn_cast<BinaryOperator>(init)->getLHS()->IgnoreCasts();
            if (isa<DeclRefExpr>(lhs)) {
                auto declRefExpr = dyn_cast_or_null<DeclRefExpr>(arraySubscriptExpr->getBase()->IgnoreCasts());
                auto lhsDeclRefExpr = dyn_cast<DeclRefExpr>(lhs);
                if (declRefExpr) {
                    if (declRefExpr->getNameInfo().getAsString() == lhsDeclRefExpr->getNameInfo().getAsString()) {
                        if (isa<CompoundAssignOperator>(init)) {
                            auto compoundAssignOperator = dyn_cast<CompoundAssignOperator>(init);
                            /// cast compoundAssign operator to binary operator
                            unsigned opCode = static_cast<BinaryOperatorKind>(compoundAssignOperator->getOpcode() - 20);
                            auto binaryOperator_rhs = this->createBinaryOperator(compoundAssignOperator->getLHS(),
                                                                                 compoundAssignOperator->getRHS(),
                                                                                 static_cast<BinaryOperatorKind>(opCode));
                            binaryOperator = this->createBinaryOperator(declStmt, binaryOperator_rhs);
                        } else if (
                                dyn_cast<BinaryOperator>(init)->getRHS()->IgnoreCasts()->getType().getAsString().find(
                                        '*') != string::npos) {
                            auto initExpr = dyn_cast<BinaryOperator>(init)->getRHS()->IgnoreCasts();
                            binaryOperator = this->createBinaryOperator(declStmt, initExpr);
                            if (isa<CallExpr>(initExpr)) {
                                auto innerParent = const_cast<Stmt *>(asContext.getParents(*initExpr)[0].get<Stmt>());
                                if (isa<CStyleCastExpr>(innerParent))
                                    castExpr = dyn_cast<CStyleCastExpr>(innerParent);
                                if (castExpr) {
                                    castExpr->setSubExpr(CreateDeclRefExprForVar(
                                            dyn_cast<VarDecl>(declStmt->getSingleDecl())).getAs<DeclRefExpr>());
                                } else {
                                    dyn_cast<BinaryOperator>(init)->setRHS(CreateDeclRefExprForVar(
                                            dyn_cast<VarDecl>(declStmt->getSingleDecl())).getAs<DeclRefExpr>());
                                }
                            }
                        } else
                            binaryOperator = this->createBinaryOperator(declStmt,
                                                                        arraySubscriptExpr->getBase()->IgnoreCasts());
                    } else
                        binaryOperator = this->createBinaryOperator(declStmt,
                                                                    arraySubscriptExpr->getBase()->IgnoreCasts());
                } else
                    binaryOperator = this->createBinaryOperator(declStmt,
                                                                arraySubscriptExpr->getBase()->IgnoreCasts());
            } else
                binaryOperator = this->createBinaryOperator(declStmt, arraySubscriptExpr->getBase()->IgnoreCasts());
        } else
            binaryOperator = this->createBinaryOperator(declStmt, arraySubscriptExpr->getBase()->IgnoreCasts());
        binaryOperatorForLoop.push_back(binaryOperator);
    }
    if (!binaryOperator)
        binaryOperator = this->createBinaryOperator(declStmt, arraySubscriptExpr->getBase()->IgnoreCasts());
    declStmts.push_back(declStmt);
    binaryOperators.push_back(binaryOperator);
    callExpr = CreateCallExpr(declStmts, funcDecl,arraySubscriptExpr,nullptr,isUserFunc).getAs<CallExpr>();
    std::vector<DeclStmt *> localDeclStmts;
    for (auto it = declStmts.begin(); it != declStmts.end(); it++) {
        if (dyn_cast_or_null<VarDecl>((*it)->getSingleDecl())->isLocalVarDecl()) {
            localDeclStmts.push_back(*it);
        }
    }
    if (this->isInsertLoopOnly) {
        vector<Stmt *> sts;
//        for (auto _declStmt: localDeclStmts)
//            sts.push_back(_declStmt);
        for (auto binary: binaryOperators)
            sts.push_back(binary);
        auto flag = this->setBodyInCond(arraySubscriptExprParent, sts, callExpr);
        assert(flag && "Wrong happens in pointcut in forStmt inc and end!\n");
        binaryOperators.clear();
        callExpr = nullptr;
        this->isInsertLoopOnly = false;
//        return arraySubscriptExpr;
    }

    clang::CompoundStmt *newCompound = InsertToBody(arraySubscriptExprParent, localDeclStmts, binaryOperators,
                                                    binaryOperatorForLoop, callExpr, parentStmt,
                                                    jp.getAdvice().getAdviceType(), insertOrignSt, forceInsertAfter,
                                                    forceInsertBefore);

    if (!this->setCompoundStmt(parentStmt, arraySubscriptExprParent, newCompound))
        llvm::errs() << "modify Compound failed!" << "\n";
    this->isInCond = false;
    if (this->isInsertToLoop) {
        vector<Stmt *> sts;
//        for (auto _declStmt: declStmts)
//            sts.push_back(_declStmt);
        for (auto binary: binaryOperators)
            sts.push_back(binary);
        auto flag = this->setBodyInCond(parentStmt, sts, callExpr);
        assert(flag && "Wrong happens in pointcut in loop cond !\n");
        this->isInsertToLoop = false;

    }
    return arraySubscriptExpr;
}

/// set the newCompound be the body of targetStmt for different type
bool AstTransform::setCompoundStmt(Stmt *sourceStmt, Stmt *targetStmt, CompoundStmt *newCompound) {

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
        }
        asContext.updateParentMap(newCompound, DynTypedNode::create(*targetStmt));
        return true;
    }
}

/// get the parent stmt of a chid in ast
/// if the parent stmt is compundStmt or caseStmt or DefaultStmt or
/// ReturnStmt or LableStmt then return
/// or not in condition and (IfStmt || DoStmt || WhileStmt || ForStmt)
Stmt *AstTransform::getParentStmt(Expr *child) {
    auto parents = asContext.getParents(*child);
    Stmt *st = const_cast<Stmt *>(parents[0].get<Stmt>());
    Stmt *preSt = child;
    while (!parents.empty()) {
        Decl *decl = const_cast<Decl *>(parents[0].get<Decl>());
        if (decl)
            parents = asContext.getParents(*decl);
        else {
            if (isa<CompoundStmt>(st) || isa<CaseStmt>(st) || isa<DefaultStmt>(st) || isa<ReturnStmt>(st) ||
                isa<LabelStmt>(st))
                return preSt;
            else if ((isa<IfStmt>(st) || isa<DoStmt>(st) || isa<WhileStmt>(st) || isa<ForStmt>(st)) && !isInCond)
                return preSt;
            else if ((isa<IfStmt>(st) || isa<DoStmt>(st) || isa<WhileStmt>(st) || isa<ForStmt>(st) ||
                      isa<SwitchStmt>(st)) && isInCond) {
                // isInCond = false;
//                if (isInsertLoopOnly)
//                    return preSt;
                return st;
            }
            parents = asContext.getParents(*st);
        }
        preSt = st;
        st = const_cast<Stmt *>(parents[0].get<Stmt>());
    }
    return st;
}

/// replace the old compound to new compound
bool AstTransform::replaceCompoundStmt(CompoundStmt *oldCompound, CompoundStmt *newCompound) {
    auto declOrStmtOfCompound = asContext.getParents(*oldCompound)[0];
    auto declOfCompound = const_cast<FunctionDecl *>(declOrStmtOfCompound.get<FunctionDecl>());
    auto stmtOfCompound = const_cast<Stmt *>(declOrStmtOfCompound.get<Stmt>());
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
        }
        asContext.updateParentMap(newCompound, declOrStmtOfCompound);
        return true;
    }
    asContext.updateParentMap(newCompound, declOrStmtOfCompound);
    return false;
}

///create a new DeclStmt
StmtResult AstTransform::CreateDeclStmt(const std::string &varName, clang::Expr *expr, QualType declType,
                                        DeclContext *declContext) {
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
//    else
//        declContext->addDecl(varDecl);
//    for(auto decl:declContext->decls())
//    {
//        decl->dump();
//    }
//    if(!dyn_cast<VarDecl>(varDecl)->isLocalVarDecl())
//        llvm::outs()<<"not local "<<"\n";
//    auto tmp = dyn_cast<clang::VarDecl>(varDecl);
    //tmp->setInit(expr);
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

/// create a DeclRefExpr node for func
ExprResult AstTransform::CreateDeclRefExprForFunc(clang::FunctionDecl *func) {
    clang::Expr *declRefExprForFunc = new(Ctx) clang::DeclRefExpr(
            Ctx,
            dyn_cast<clang::ValueDecl>(func),
            false,
            func->getType(),
            clang::ExprValueKind::VK_LValue,
            clang::SourceLocation()
    );
    return declRefExprForFunc;
}

/// create a DeclRefExpr for var
ExprResult AstTransform::CreateDeclRefExprForVar(clang::VarDecl *var) {
    clang::Expr *declRefExprForVar = new(Ctx) clang::DeclRefExpr(
            Ctx,
            var,
            false,
            var->getType(),
            clang::ExprValueKind::VK_LValue,
            clang::SourceLocation()
    );
    return declRefExprForVar;
}

/// read ast info from *RVC.h header file
void AstTransform::setAspectUnit() {

    auto astPath = headerPath.substr(0, headerPath.find_last_of('.')) + ".ast";
    // memsafe mode has no precompiled RVC monitor AST (it links libmemsafe.a
    // for ms_* instead of importing an AST); skip the load if it is absent.
    if (!llvm::sys::fs::exists(astPath)) return;
    //astPath = "/home/xyc/CLionProjects/aspectc/aspectcc/test/MF/__RVC_UAF_Monitor.ast";
    clang::CompilerInstance CI;
    CI.createDiagnostics();
    std::shared_ptr<clang::TargetOptions> TO = std::make_shared<clang::TargetOptions>();
    TO->Triple = this->CI.getTargetOpts().Triple;
    CI.setTarget(clang::TargetInfo::CreateTargetInfo(CI.getDiagnostics(), TO));
    aspectUnit = ASTUnit::LoadFromASTFile(astPath,
                                          CI.getPCHContainerReader(),
                                          ASTUnit::LoadEverything,
                                          &CI.getDiagnostics(),
                                          CI.getFileSystemOpts());
    for (auto decl: aspectUnit->getASTContext().getTranslationUnitDecl()->decls());

    this->importAspect();
}

bool AstTransform::importAspect() {
    auto *ToUn = Ctx.getTranslationUnitDecl();
    auto *FromUn = aspectUnit->getASTContext().getTranslationUnitDecl();
    auto Matcher = ast_matchers::functionDecl(hasAncestor(namespaceDecl(hasName("RV"))));
    ASTImporter Importer(ToUn->getASTContext(), CI.getFileManager(),
                         aspectUnit->getASTContext(), aspectUnit->getFileManager(), false);
    auto MatcherSpace = ast_matchers::namespaceDecl(hasName("RV"));
    auto ToSDeclRes = ast_matchers::match(MatcherSpace.bind("ToSDecl"), aspectUnit->getASTContext());
    if (ToSDeclRes.size() < 1)
        return false;
    auto rvNamespaceDecl = const_cast<NamespaceDecl *>(ToSDeclRes[0].getNodeAs<NamespaceDecl>("ToSDecl"));
    while (true) {

        auto ToFDeclRes = ast_matchers::match(Matcher.bind("ToFDecl"), aspectUnit->getASTContext());
        if (ToFDeclRes.size() < 1)
            break;
        auto funcDecl = const_cast<FunctionDecl *>(ToFDeclRes[0].getNodeAs<FunctionDecl>("ToFDecl"));
        llvm::Expected<Decl *> ImportedOrErr = Importer.Import(funcDecl);
        if (!ImportedOrErr) {
            Error Err = ImportedOrErr.takeError();
            errs() << "Error:" << Err << "\n";
            return false;
        }
        rvNamespaceDecl->removeDecl(funcDecl);
    }
    return true;

}

/// get the match funcDecl in aspectUnit
template<typename Node, typename Matcher>
Node *AstTransform::getFuncDecl(Matcher M, std::unique_ptr<ASTUnit> &Unit) {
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
Node *AstTransform::getFuncDecl(Matcher M, ASTContext &Ctx) {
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

Stmt *AstTransform::getCompoundParent(Stmt *st) {
    auto parents = asContext.getParents(*st);
    if (parents.empty()) {
        st->dump();
        llvm::errs() << "The parent of upon stmt is empty !";
        llvm::errs() << st->getBeginLoc().printToString(Ctx.getSourceManager()) << "\n";
    }
    auto parent = parents[0];
    auto parentStmt = parent.get<Stmt>();
    /// may be a DeclStmt
    auto parentDecl = parent.get<Decl>();
    auto child = st;
    if (parentDecl) {
        parent = asContext.getParents(*parentDecl)[0];
        parentStmt = parent.get<Stmt>();
    }

    while (!isa<CompoundStmt>(parentStmt)) {

        if (isa<CaseStmt>(parentStmt) || isa<DefaultStmt>(parentStmt) || isa<ReturnStmt>(parentStmt) ||
            isa<LabelStmt>(parentStmt)) {
            return const_cast<Stmt *>(parentStmt);
        } else if (isa<IfStmt>(parentStmt) || isa<WhileStmt>(parentStmt) || isa<SwitchStmt>(parentStmt) ||
                   isa<ForStmt>(parentStmt) || isa<DoStmt>(parentStmt)) {
            if (auto ifStmt = dyn_cast_or_null<IfStmt>(parentStmt)) {
                if (ifStmt->getCond() == child) {
                    this->isInsertLoopOnly = true;//插入if的then and else
                    this->isInCond = true;
                    child = const_cast<Stmt *>(parentStmt);
                    parent = asContext.getParents(*child)[0];
                    parentStmt = parent.get<Stmt>();
                    continue;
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
                    this->isInsertToLoop = true;//保证插入循环内部
                    this->isInCond = true;
                    child = const_cast<Stmt *>(parentStmt);
                    parent = asContext.getParents(*child)[0];
                    parentStmt = parent.get<Stmt>();
                    continue;
                } else {
                    break;
                }
            }
        }
        child = const_cast<Stmt *>(parentStmt);
        parent = asContext.getParents(*child)[0];
        parentDecl = parent.get<Decl>();
        if (parentDecl) {
            if (isa<StaticAssertDecl>(parentDecl))
                return nullptr;
            parent = asContext.getParents(*parentDecl)[0];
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
DeclContext *AstTransform::getDeclContext(Stmt *st) {
    auto parent = asContext.getParents(*st)[0];
    auto parentDecl = parent.get<Decl>();
    while (!parentDecl) {
        auto child = parent;
        parent = asContext.getParents(child)[0];
        parentDecl = parent.get<Decl>();
    }
    Decl *decl = const_cast<Decl *>(parentDecl);
    if (isa<FunctionDecl>(decl) || isa<NamespaceDecl>(decl)) {
        if (isa<FunctionDecl>(decl)) {
            auto funcDecl = dyn_cast<FunctionDecl>(decl);
            return funcDecl->getPrimaryContext();
        } else {
            auto namespaceDecl = dyn_cast<NamespaceDecl>(decl);
            return namespaceDecl->getPrimaryContext();
        };

//            Ctx.setTraversalScope({Ctx.getTranslationUnitDecl()});
//            auto declMatcher = varDecl(hasAncestor(functionDecl(hasName(funcDecl->getName()), hasReturnTypeLoc(
//                    loc(asString(funcDecl->getReturnType().getAsString()))))));

    }
    return decl->getDeclContext();
}

/// create a new CallExpr
/// isUserFunc: when true, skip the source location string argument (for user-defined assertion functions)
ExprResult AstTransform::CreateCallExpr(const vector<DeclStmt *> &declStmts, FunctionDecl *funcDecl,Stmt* st,Decl *decl, bool isUserFunc) {

    vector<clang::Expr *> argsVec;
    if (funcDecl->param_size() != 0) {
        for (auto decl: declStmts) {
            auto varDecl = decl->getSingleDecl();
            auto type = dyn_cast<VarDecl>(varDecl)->getType();
            clang::Expr *declRefExprForArg = new(Ctx) clang::DeclRefExpr(
                    Ctx,
                    dyn_cast<clang::ValueDecl>(varDecl),
                    false,
                    type,
                    clang::ExprValueKind::VK_LValue,
                    clang::SourceLocation()
            );
            clang::Expr *implicitCastExpr = ImplicitCastExpr_Create(
                    Ctx,
                    type,
                    /* CastKind=*/clang::CastKind::CK_LValueToRValue,
                    /* Expr=*/const_cast<Expr *>(declRefExprForArg),
                    /*   CastPath=*/nullptr,
                    /* ExprValueKind=*/RVALUE,
                    *new clang::FPOptionsOverride());
            argsVec.push_back(implicitCastExpr);
        }
    }
    /// Only add source location string for RVC monitoring functions, not user functions
    if (!isUserFunc) {
        std::string str;
        if(st)
            str=st->getBeginLoc().printToString(Ctx.getSourceManager());
        if(decl)
            str=decl->getBeginLoc().printToString(Ctx.getSourceManager());

        QualType type = Ctx.getConstantArrayType(Ctx.CharTy, llvm::APInt(32, str.size() + 1), nullptr,
                                                 clang::ArrayType::ArraySizeModifier::Normal, 0);
        auto pathExpr=clang::StringLiteral::Create(Ctx, str, clang::StringLiteral::StringKind::UTF8, false, type, SourceLocation());

        auto pathImplicit=ImplicitCastExpr_Create(
                Ctx,
                Ctx.getPointerType(Ctx.CharTy),
                clang::CastKind::CK_ArrayToPointerDecay,
                pathExpr,
                nullptr,
                clang::ExprValueKind::RVALUE,
                *new clang::FPOptionsOverride()
        );
        argsVec.push_back(pathImplicit);
    }

    clang::Expr *declRefExprForFunc = new(Ctx) clang::DeclRefExpr(
            Ctx,
            dyn_cast<clang::ValueDecl>(funcDecl),
            false,
            funcDecl->getType(),
            clang::ExprValueKind::RVALUE,
            clang::SourceLocation()
    );
    auto implicitCastExpr =ImplicitCastExpr_Create(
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


//    if(Ctx.getCanonicalType(funcDecl->getParamDecl(0)->getType().getNonReferenceType()).getTypePtr() ==
//    Ctx.getCanonicalType(((callExpr->getArg(0)))->getType()).getTypePtr())
//    {
//        llvm::errs()<<"equal1!"<<"\n";
//    }
    return callExpr;
}

/// judge the relationship of two node is ancestor or not
bool AstTransform::isAncestor(Stmt *child, Stmt *Ancestor) {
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
bool AstTransform::setCondition(clang::Stmt *st, clang::Expr *cond) {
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
bool AstTransform::setBodyInCond(clang::Stmt *base, const vector<Stmt *> &stmts, clang::CallExpr *callExpr) {
    CompoundStmt *oldCompound;
    CompoundStmt *newCompound;
    if (isa<WhileStmt>(base)) {
        auto baseStmt = dyn_cast_or_null<WhileStmt>(base);
        newCompound = this->InsertToBody(baseStmt->getBody(), stmts, callExpr);
        baseStmt->setBody(newCompound);
    } else if (isa<DoStmt>(base)) {
        auto baseStmt = dyn_cast_or_null<DoStmt>(base);
        newCompound = this->InsertToBody(baseStmt->getBody(), stmts, callExpr);
        baseStmt->setBody(newCompound);
    } else if (isa<SwitchStmt>(base)) {
        auto baseStmt = dyn_cast_or_null<SwitchStmt>(base);
        newCompound = this->InsertToBody(baseStmt->getBody(), stmts, callExpr);
        baseStmt->setBody(newCompound);
    } else if (isa<ForStmt>(base)) {
        auto baseStmt = dyn_cast_or_null<ForStmt>(base);
        newCompound = this->InsertToBody(baseStmt->getBody(), stmts, callExpr);
        baseStmt->setBody(newCompound);
    } else if (isa<IfStmt>(base)) {
        auto baseStmt = dyn_cast_or_null<IfStmt>(base);
        newCompound = this->InsertToBody(baseStmt->getThen(), stmts, callExpr);
        baseStmt->setThen(newCompound);
        if (baseStmt->hasElseStorage()) {
            newCompound = this->InsertToBody(baseStmt->getElse(), stmts, callExpr);
            baseStmt->setElse(newCompound);
        }
    } else {
        assert(false && "Unknown type of variable newCompound.");
    }
    asContext.updateParentMap(newCompound, DynTypedNode::create(*base));
    return true;
}

/// insert the declStmts and callExpr to oldCompound
CompoundStmt *
AstTransform::InsertToBody(clang::Stmt *oldBody, const vector<Stmt *> &declStmts,
                           clang::CallExpr *callExpr) {
    std::vector<clang::Stmt *> stmts;
    for (auto declStmt: declStmts)
        stmts.push_back(declStmt);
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
    clang::CompoundStmt *newCompound = CompoundStmt_Create(Ctx, fd,*new clang::FPOptionsOverride(),
                                                                   clang::SourceLocation(),
                                                                   clang::SourceLocation());
    return newCompound;
}

DeclRefExpr *AstTransform::getDeclRefFromMemberOrArray(clang::Expr *expr) {
    Expr *base;
    MemberExpr *memberExpr;
    ArraySubscriptExpr *arrayExpr;
    if (isa<MemberExpr>(expr)) {
        memberExpr = dyn_cast<MemberExpr>(expr);
        base = memberExpr->getBase()->IgnoreCasts()->IgnoreParens();

    } else if (isa<ArraySubscriptExpr>(expr)) {
        arrayExpr = dyn_cast<ArraySubscriptExpr>(expr);
        base = arrayExpr->getBase()->IgnoreCasts()->IgnoreParens();
    } else
        return nullptr;
    while (isa<MemberExpr>(base) || isa<ArraySubscriptExpr>(base)) {
        if (isa<MemberExpr>(base)) {
            memberExpr = dyn_cast<MemberExpr>(base);
            base = memberExpr->getBase()->IgnoreCasts()->IgnoreParens();
        } else {
            arrayExpr = dyn_cast<ArraySubscriptExpr>(base);
            base = arrayExpr->getBase()->IgnoreCasts()->IgnoreParens();
        }
    }
    if (isa<DeclRefExpr>(base))
        return dyn_cast<DeclRefExpr>(base);
    else
        return nullptr;
}

/// insert the declStmts 、binaryOperator and callExpr to the front of oldCompound
CompoundStmt *
AstTransform::InsertToBody(clang::Stmt *oldBody, const vector<DeclStmt *> &declStmts,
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
    clang::CompoundStmt *newCompound = CompoundStmt_Create(Ctx, fd,*new clang::FPOptionsOverride(),
                                                                   clang::SourceLocation(),
                                                                   clang::SourceLocation());
    return newCompound;
}

/// create a new assign binaryOperator
BinaryOperator *AstTransform::createBinaryOperator(DeclStmt *declStmt, Expr *expr) {
    auto declRefExpr = CreateDeclRefExprForVar(
            dyn_cast<VarDecl>(declStmt->getSingleDecl())).getAs<DeclRefExpr>();
    auto *fpOptionsOverride = new clang::FPOptionsOverride();
    QualType resultType = dyn_cast<VarDecl>(declStmt->getSingleDecl())->getType();
    auto binaryOperator = clang::BinaryOperator::Create(Ctx,
                                                        declRefExpr,
                                                        expr,
                                                        clang::BinaryOperatorKind::BO_Assign,
                                                        resultType,
                                                        clang::ExprValueKind::VK_XValue,
                                                        clang::ExprObjectKind::OK_Ordinary,
                                                        SourceLocation(),
                                                        *fpOptionsOverride);
    return binaryOperator;
}

/// create a new operator binaryOperator
BinaryOperator *AstTransform::createBinaryOperator(Expr *rhs, Expr *lhs, clang::BinaryOperatorKind operatorKind) {
    auto *fpOptionsOverride = new clang::FPOptionsOverride();
    auto binaryOperator = clang::BinaryOperator::Create(Ctx,
                                                        rhs,
                                                        lhs,
                                                        operatorKind,
                                                        Ctx.VoidPtrTy,
                                                        clang::ExprValueKind::VK_XValue,
                                                        clang::ExprObjectKind::OK_Ordinary,
                                                        SourceLocation(),
                                                        *fpOptionsOverride);
    return binaryOperator;
}

ConditionalOperator *
AstTransform::CreateConditionalOperator(clang::ConditionalOperator *oldConditionalExpr, clang::Expr *cond,
                                        clang::Expr *lhs, clang::Expr *rhs) {
    auto conditionalOperator = new(Ctx) clang::ConditionalOperator(cond, oldConditionalExpr->getQuestionLoc(), lhs,
                                                                   oldConditionalExpr->getColonLoc(), rhs,
                                                                   oldConditionalExpr->getType(),
                                                                   oldConditionalExpr->getValueKind(),
                                                                   oldConditionalExpr->getObjectKind());
    return conditionalOperator;
}

/// insert node to oldBody before or after matchSt
CompoundStmt *AstTransform::InsertToBody(clang::Stmt *oldBody, const vector<DeclStmt *> &declStmts,
                                         const vector<BinaryOperator *> &binaryOperators,
                                         const vector<BinaryOperator *> binaryOperatorForLoop,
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
                for (auto declStmt: declStmts)
                    stmts.push_back(declStmt);
                if ((adType == BEFORE && !forceInsertAfter) || forceInsertBefore) {
                    if (this->isInsertToLoop && isa<ForStmt>(matchSt))
                        for (auto binary: binaryOperatorForLoop)
                            stmts.push_back(binary);
                    else
                        for (auto binary: binaryOperators)
                            stmts.push_back(binary);
                    if (callExpr)
                        stmts.push_back(callExpr);
                    if (insertOriginSt)
                        stmts.push_back(*it);
                } else {
                    if (insertOriginSt)
                        stmts.push_back(*it);
                    if (this->isInsertToLoop && isa<ForStmt>(matchSt))
                        for (auto binary: binaryOperatorForLoop)
                            stmts.push_back(binary);
                    else
                        for (auto binary: binaryOperators)
                            stmts.push_back(binary);
                    if (callExpr)
                        stmts.push_back(callExpr);
                }
            }
        }
    } else {
        for (auto declStmt: declStmts)
            stmts.push_back(declStmt);
        if ((adType == BEFORE && !forceInsertAfter) || forceInsertBefore) {
            if (this->isInsertToLoop && isa<ForStmt>(matchSt))
                for (auto binary: binaryOperatorForLoop)
                    stmts.push_back(binary);
            else
                for (auto binary: binaryOperators)
                    stmts.push_back(binary);
            if (callExpr)
                stmts.push_back(callExpr);
            if (insertOriginSt)
                stmts.push_back(matchSt);
        } else {
            for (auto declStmt: declStmts)
                stmts.push_back(declStmt);
            if (insertOriginSt)
                stmts.push_back(matchSt);
            if (this->isInsertToLoop && isa<ForStmt>(matchSt))
                for (auto binary: binaryOperatorForLoop)
                    stmts.push_back(binary);
            else
                for (auto binary: binaryOperators)
                    stmts.push_back(binary);
            if (callExpr)
                stmts.push_back(callExpr);
        }
    }
    ArrayRef<clang::Stmt *> fd(stmts);
    return CompoundStmt_Create(Ctx, fd,*new clang::FPOptionsOverride(),
                                       clang::SourceLocation(),
                                       clang::SourceLocation());
}

int AstTransform::getCallArgIndex(CallExpr *callExpr, Expr *arg) {
    int index = 0;
    for (int i = 0; i < callExpr->getNumArgs(); i++) {
        if (callExpr->getArg(i) == arg) {
            index = i;
            break;
        }
    }
    return index;
}

StmtResult AstTransform::getImplicitExpr(Expr *expr, clang::CastKind kind, QualType type) {
    return ImplicitCastExpr_Create(
            Ctx,
            type,
            /* CastKind=*/kind,
            /* Expr=*/const_cast<Expr *>(expr),
            /*   CastPath=*/nullptr,
            /* ExprValueKind=*/RVALUE,
            *new clang::FPOptionsOverride());
}

/// Convert VarType (from pointcut.h) to Clang QualType
QualType AstTransform::getQualType(VarType varType) {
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
        // Add pointer levels based on the pointer string (e.g., "**" → two levels)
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
FunctionDecl* AstTransform::getOrCreateFuncDecl(const string &funcName, vector<Param> params) {
    // First, try to find the function in the main AST context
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
    return funcDecl;
}

// ============================================================================
// Dedicated memsafe instrumentation (no Env/.ah/antlr).
// Fixed join points injected directly, each with an explicit source-location
// argument built here (bypasses CreateCallExpr's loc branch).
// ============================================================================
static int ms_memsafeCounter = 0;

Expr* AstTransform::buildLocArg(const std::string& loc) {
    QualType arrTy = Ctx.getConstantArrayType(Ctx.CharTy,
            llvm::APInt(32, loc.size() + 1), nullptr,
            clang::ArrayType::ArraySizeModifier::Normal, 0);
    auto* lit = clang::StringLiteral::Create(Ctx, loc,
            clang::StringLiteral::StringKind::UTF8, false, arrTy, SourceLocation());
    return ImplicitCastExpr_Create(Ctx, Ctx.getPointerType(Ctx.CharTy),
            clang::CastKind::CK_ArrayToPointerDecay, lit, nullptr,
            RVALUE, *new clang::FPOptionsOverride());
}

clang::CallExpr* AstTransform::buildMsCall(const std::string& funcName,
                                           const std::vector<Param>& paramTypes,
                                           std::vector<clang::Expr*>& args) {
    FunctionDecl* fd = getOrCreateFuncDecl(funcName, paramTypes);
    Expr* funcRef = CreateDeclRefExprForFunc(fd).getAs<Expr>();
    Expr* funcPtr = ImplicitCastExpr_Create(Ctx, Ctx.getPointerType(fd->getType()),
            clang::CastKind::CK_FunctionToPointerDecay, funcRef, nullptr,
            RVALUE, *new clang::FPOptionsOverride());
    llvm::ArrayRef<clang::Expr*> argArr(args);
    return CallExpr_Create(Ctx, funcPtr, argArr, Ctx.VoidTy, RVALUE,
                           SourceLocation(), *new clang::FPOptionsOverride());
}

// Inject ms_free(arg0, "<loc>") before a free(p) call.
void AstTransform::memsafeFree(clang::CallExpr* freeCall) {
    if (freeCall->getNumArgs() < 1) return;
    Expr* arg0 = freeCall->getArg(0)->IgnoreParenImpCasts();
    Stmt* compound = getCompoundParent(freeCall);
    if (!compound) return;
    DeclContext* dc = getDeclContext(freeCall);
    std::string idx = std::to_string(++ms_memsafeCounter);
    DeclStmt* pDecl = CreateDeclStmt("ms_p" + idx, arg0, Ctx.VoidPtrTy, dc).getAs<DeclStmt>();
    BinaryOperator* pAssign = createBinaryOperator(pDecl, arg0);
    VarDecl* pVar = dyn_cast<VarDecl>(pDecl->getSingleDecl());
    Expr* pRef = CreateDeclRefExprForVar(pVar).getAs<Expr>();
    Expr* pArg = ImplicitCastExpr_Create(Ctx, Ctx.VoidPtrTy,
            clang::CastKind::CK_LValueToRValue, pRef, nullptr,
            RVALUE, *new clang::FPOptionsOverride());
    std::string loc = freeCall->getBeginLoc().printToString(Ctx.getSourceManager());
    Expr* locArg = buildLocArg(loc);
    std::vector<Param> params = { Param(VarType("void*", true), "p"),
                                  Param(VarType("char*", true), "loc") };
    std::vector<clang::Expr*> args = { pArg, locArg };
    clang::CallExpr* call = buildMsCall("ms_free", params, args);
    std::vector<DeclStmt*> declStmts = { pDecl };
    std::vector<BinaryOperator*> binops = { pAssign };
    CompoundStmt* newCompound = InsertToBody(compound, declStmts, binops, {}, call,
                                             freeCall, BEFORE, true, false, false);
    if (auto* oldC = dyn_cast<CompoundStmt>(compound))
        replaceCompoundStmt(oldC, newCompound);
}

// Inject ms_alloc(base, size, "<loc>") after a p = malloc(n) assignment.
void AstTransform::memsafeMalloc(clang::CallExpr* mallocCall) {
    Stmt* compound = getCompoundParent(mallocCall);
    DeclContext* dc = getDeclContext(mallocCall);
    // Climb the parent chain to find (a) the base pointer expression and (b) the
    // statement that is a direct child of the enclosing compound (the DeclStmt of
    // `T q = ...malloc(...)` or the BinaryOperator of `q = malloc(...)`), which
    // InsertToBody needs as the positioned anchor.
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
                baseExpr = CreateDeclRefExprForVar(const_cast<clang::VarDecl*>(vd)).getAs<Expr>();
        cur = p;
    }
    Expr* sizeExpr = mallocCall->getArg(0)->IgnoreParenImpCasts();
    std::string idx = std::to_string(++ms_memsafeCounter);
    Expr* baseArg = ImplicitCastExpr_Create(Ctx, Ctx.VoidPtrTy,
            clang::CastKind::CK_LValueToRValue, baseExpr, nullptr,
            RVALUE, *new clang::FPOptionsOverride());
    DeclStmt* szDecl = CreateDeclStmt("ms_sz" + idx, sizeExpr, Ctx.UnsignedLongTy, dc).getAs<DeclStmt>();
    BinaryOperator* szAssign = createBinaryOperator(szDecl, sizeExpr);
    VarDecl* szVar = dyn_cast<VarDecl>(szDecl->getSingleDecl());
    Expr* szRef = CreateDeclRefExprForVar(szVar).getAs<Expr>();
    Expr* sizeArg = ImplicitCastExpr_Create(Ctx, Ctx.UnsignedLongTy,
            clang::CastKind::CK_LValueToRValue, szRef, nullptr,
            RVALUE, *new clang::FPOptionsOverride());
    std::string loc = mallocCall->getBeginLoc().printToString(Ctx.getSourceManager());
    Expr* locArg = buildLocArg(loc);
    std::vector<Param> params = { Param(VarType("void*", true), "base"),
                                  Param(VarType("unsigned long", false), "size"),
                                  Param(VarType("char*", true), "loc") };
    std::vector<clang::Expr*> args = { baseArg, sizeArg, locArg };
    clang::CallExpr* call = buildMsCall("ms_alloc", params, args);
    std::vector<DeclStmt*> declStmts = { szDecl };
    std::vector<BinaryOperator*> binops = { szAssign };
    CompoundStmt* newCompound = InsertToBody(compound, declStmts, binops, {}, call,
                                             matchSt, AFTER, true, false, false);
    if (auto* oldC = dyn_cast<CompoundStmt>(compound))
        replaceCompoundStmt(oldC, newCompound);
}

