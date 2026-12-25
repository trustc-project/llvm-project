//
// Created by sd on 2022/7/30.
//




#include "cxx/CXXCodeRefactorMatcher.h"
#include "clang/Lex/HeaderSearchOptions.h"

using namespace llvm;
using namespace clang;
using namespace ast_matchers;


//-----------------------------------------------------------------------------
// CXXCodeRefactorMatcher - implementation
//-----------------------------------------------------------------------------
/// this method is call when a ast node is matched
///
/// get the matched node and call transform method
void CXXCodeRefactorMatcher::run(const MatchFinder::MatchResult &Result) {
    if (!this->getInitializedFLag()) {
        this->initializeTransForm();
        //Ctx.getTranslationUnitDecl()->dump();
    }

    const string exeString = "execution";
    const string callString = "call";
    const string rtString = "rtstmt";
    const string opString="operator";
    const string exprString="expr";
    const string derefUnaryString = "unary-deref";
    const string derefMemberString = "member-deref";
    const string derefArrayString = "array-deref";
    const string exitStmtString = "exit-endProgram";
    const string originRtString = "originRt-endProgram";
    const string callRtString = "calRt-endProgram";
    const string mutexLKString="mutex-LK";
    const string mutexGuardOrUnique="mutex-Guard-Unique";
    const string waitLKString="wait-LK";
    const string pthreadMutexString="pthread-mutex";
    const string mainFunc="main-Func";
    const string dumpExit="exit-dump-before";
    const string dumpRT="calRt-dump-before";
    const string assignstmt="assign-stmt";
    const string assigndecl="decl-init";
    /*auto *mstmt = Result.Nodes.getNodeAs<clang::BinaryOperator>("m");
    if(this->SeenNodes.insert(mstmt).second)
    mstmt->dump();


    auto *pExpr = Result.Nodes.getNodeAs<clang::CallExpr>("f");
    if(this->SeenNodes.insert(pExpr).second)
    pExpr->dump();*/
    JointPoint jp;
    vector<string>::iterator it;
    for (it = bindList.begin(); it != bindList.end(); it++) {
        auto bindStr = (*it);
        // Dedicated memsafe instrumentation: fixed join points, no Env/JointPoint.
        if (bindStr == "memsafe-deref") {
            auto *pUnary = const_cast<clang::UnaryOperator *>(Result.Nodes.getNodeAs<clang::UnaryOperator>(bindStr));
            if (pUnary) {
                this->isModified = true;
                this->astTransform->memsafeDeref(pUnary);
            }
            continue;
        }
        if (bindStr == "memsafe-subscript") {
            auto *pSub = const_cast<clang::ArraySubscriptExpr *>(Result.Nodes.getNodeAs<clang::ArraySubscriptExpr>(bindStr));
            if (pSub) {
                this->isModified = true;
                this->astTransform->memsafeSubscript(pSub);
            }
            continue;
        }
        if (bindStr == "memsafe-exit") {
            auto *pRet = const_cast<clang::ReturnStmt *>(Result.Nodes.getNodeAs<clang::ReturnStmt>(bindStr));
            if (pRet) {
                this->isModified = true;
                this->astTransform->memsafeExit(pRet);
            }
            continue;
        }
        if (bindStr == "memsafe-stack-array") {
            auto *pVD = const_cast<clang::VarDecl *>(Result.Nodes.getNodeAs<clang::VarDecl>(bindStr));
            if (pVD) {
                this->isModified = true;
                this->astTransform->memsafeStackArray(pVD);
            }
            continue;
        }
        if (bindStr == "memsafe-member-arrow") {
            auto *pME = const_cast<clang::MemberExpr *>(Result.Nodes.getNodeAs<clang::MemberExpr>(bindStr));
            if (pME) {
                this->isModified = true;
                this->astTransform->memsafeMemberArrow(pME);
            }
            continue;
        }
        if (bindStr == "memsafe-assign") {
            auto *pBO = const_cast<clang::BinaryOperator *>(Result.Nodes.getNodeAs<clang::BinaryOperator>(bindStr));
            if (pBO) {
                this->isModified = true;
                this->astTransform->memsafeAssign(pBO);
            }
            continue;
        }
        if (bindStr == "memsafe-addr-of") {
            auto *pUO = const_cast<clang::UnaryOperator *>(Result.Nodes.getNodeAs<clang::UnaryOperator>(bindStr));
            if (pUO) {
                this->isModified = true;
                this->astTransform->memsafeAddrOf(pUO);
            }
            continue;
        }
        if (bindStr == "memsafe-decl-init") {
            auto *pVD = const_cast<clang::VarDecl *>(Result.Nodes.getNodeAs<clang::VarDecl>(bindStr));
            if (pVD) {
                this->isModified = true;
                this->astTransform->memsafeDeclInit(pVD);
            }
            continue;
        }
        if (bindStr == "memsafe-free-call" || bindStr == "memsafe-malloc-call"
                || bindStr == "memsafe-alloca-call" || bindStr == "memsafe-realloc-call"
                || bindStr == "memsafe-safe-malloc-call" || bindStr == "memsafe-safe-free-call"
                || bindStr == "memsafe-forget-call" || bindStr == "memsafe-safe-printf-call"
                || bindStr == "memsafe-safe-swap-call"
                || bindStr == "memsafe-memfn-call" || bindStr == "memsafe-strfn-call") {
            auto *pCallExpr = const_cast<clang::CallExpr *>(Result.Nodes.getNodeAs<clang::CallExpr>(bindStr));
            if (pCallExpr) {
                this->isModified = true;
                if (bindStr == "memsafe-free-call" || bindStr == "memsafe-safe-free-call")
                    this->astTransform->memsafeFree(pCallExpr);
                else if (bindStr == "memsafe-alloca-call")
                    this->astTransform->memsafeMalloc(pCallExpr, true);
                else if (bindStr == "memsafe-realloc-call")
                    this->astTransform->memsafeRealloc(pCallExpr);
                else if (bindStr == "memsafe-safe-malloc-call")
                    this->astTransform->memsafeSafeMalloc(pCallExpr);
                else if (bindStr == "memsafe-forget-call")
                    this->astTransform->memsafeForget(pCallExpr);
                else if (bindStr == "memsafe-safe-printf-call")
                    this->astTransform->memsafeSafePrintf(pCallExpr);
                else if (bindStr == "memsafe-safe-swap-call")
                    this->astTransform->memsafeSafeSwap(pCallExpr);
                else if (bindStr == "memsafe-memfn-call")
                    this->astTransform->memsafeMemFn(pCallExpr);
                else if (bindStr == "memsafe-strfn-call")
                    this->astTransform->memsafeStrFn(pCallExpr);
                else
                    this->astTransform->memsafeMalloc(pCallExpr);
            }
            continue;
        }
        jp = this->env.getJpForBind(bindStr);
        if(bindStr.find(assignstmt) != string::npos){
            auto *passignstmt = const_cast<clang::BinaryOperator *>(Result.Nodes.getNodeAs<clang::BinaryOperator>(
                    bindStr));
            if (passignstmt) {
                //opCallExpr->dump();
                this->isModified = true;
                handleAssignStmt(*passignstmt, jp);
            }
        }
        if(bindStr.find(assigndecl) != string::npos){
            auto *passigndecl = const_cast<clang::VarDecl *>(Result.Nodes.getNodeAs<clang::VarDecl>(
                    bindStr));
            if (passigndecl) {
                //opCallExpr->dump();
                this->isModified = true;
                handleAssignDecl(*passigndecl, jp);
            }
        }
        if (bindStr.find(exeString) != string::npos) {
            if (bindStr.find(rtString) != string::npos && jp.getAdvice().getAdviceType() == AFTER) {
                auto *pReturnstmt = const_cast<clang::ReturnStmt *> (Result.Nodes.getNodeAs<clang::ReturnStmt>(
                        bindStr));
                if (pReturnstmt) {
                    this->isModified = true;
                    handleReturnStmt(*pReturnstmt, jp);
                }
            } else if (bindStr.find(exeString) != string::npos && jp.getAdvice().getAdviceType() != AFTER) {
                auto *pFuncdecl = const_cast<clang::FunctionDecl *>(Result.Nodes.getNodeAs<clang::FunctionDecl>(
                        bindStr));
                if (pFuncdecl) {
                    this->isModified = true;
                    handleFuncDecl(*pFuncdecl, jp);
                }
            }
        } else if (bindStr.find(callString) != string::npos) {
            auto *pCallExpr = const_cast<clang::CallExpr *>(Result.Nodes.getNodeAs<clang::CallExpr>(bindStr));
            if (pCallExpr) {
                this->isModified = true;
                //pCallExpr->dump();
                handleCallExpr(*pCallExpr, jp);
            }
        } else if (bindStr.find(opString) != string::npos) {
            auto *opCallExpr = const_cast<clang::CXXOperatorCallExpr *>(Result.Nodes.getNodeAs<clang::CXXOperatorCallExpr>(
                    bindStr));
            if (opCallExpr) {
                //opCallExpr->dump();
                this->isModified = true;
                handleOperatorCallExpr(*opCallExpr, jp);
            }
        } else if (bindStr.find(exprString) != string::npos) {
            auto *expr = const_cast<clang::Expr *>(Result.Nodes.getNodeAs<clang::Expr>(bindStr));
            if (expr) {
                this->isModified = true;
                handleCXXExpr(*expr, jp);
            }
        } else if (bindStr.find(derefUnaryString) != string::npos) {
            auto pUnary = const_cast<clang::UnaryOperator *>(Result.Nodes.getNodeAs<clang::UnaryOperator>(bindStr));
            if (pUnary) {
//                llvm::errs()<<"1: "<<pUnary->getBeginLoc().printToString(Ctx.getSourceManager())<<"\n";
//                pUnary->dump();
                this->isModified = true;
                this->handleDeclRefExpr(pUnary, jp);
            }
        } else if (bindStr.find(derefMemberString) != string::npos) {
            auto *pMemberExpr = const_cast<clang::MemberExpr *>(Result.Nodes.getNodeAs<clang::MemberExpr>(bindStr));
            if (pMemberExpr) {
                this->isModified = true;
//                llvm::errs()<<"2: "<<pMemberExpr->getBeginLoc().printToString(Ctx.getSourceManager())<<"\n";
//                pMemberExpr->dump();
                this->handleMemberExpr(*pMemberExpr, jp);
            }
        } else if (bindStr.find(derefArrayString) != string::npos) {
            auto *pArrayExpr = const_cast<clang::ArraySubscriptExpr *>(Result.Nodes.getNodeAs<clang::ArraySubscriptExpr>(
                    bindStr));
            if (pArrayExpr) {
//                llvm::errs()<<"3: "<<pArrayExpr->getBeginLoc().printToString(Ctx.getSourceManager())<<"\n";
//                pArrayExpr->dump();
                this->isModified = true;
                this->handleArrayExpr(*pArrayExpr, jp);
            }
        } else if (bindStr.find(exitStmtString) != string::npos) {
            auto *pCallExpr = const_cast<clang::CallExpr *>(Result.Nodes.getNodeAs<clang::CallExpr>(bindStr));
            //pCallExpr->dump();
            if (pCallExpr) {
                this->isModified = true;
                this->handleCallExpr(*pCallExpr, jp);
            }
        } else if (bindStr.find(originRtString) != string::npos) {
            auto *pReturnStmt = const_cast<clang::ReturnStmt *>(Result.Nodes.getNodeAs<clang::ReturnStmt>(bindStr));
            //pReturnStmt->dump();
            if (pReturnStmt) {
                this->isModified = true;
                handleReturnStmt(*pReturnStmt, jp);
            }
        } else if (bindStr.find(callRtString) != string::npos) {
            auto *pReturnstmt = const_cast<clang::ReturnStmt *> (Result.Nodes.getNodeAs<clang::ReturnStmt>(
                    bindStr));
            //pReturnstmt->dump();

            if (pReturnstmt) {
                this->isModified = true;
                this->handleReturnStmt(*pReturnstmt, jp);
            }
        } else if (bindStr.find(mutexLKString) != string::npos) {
            auto *pCallExpr = const_cast<clang::CallExpr *>(Result.Nodes.getNodeAs<clang::CallExpr>(bindStr));
            if (pCallExpr) {
                this->isModified = true;
                this->handleMutexCallExpr(*pCallExpr, jp);
            }
        } else if (bindStr.find(mutexGuardOrUnique) != string::npos) {
            auto *pVarDecl = const_cast<clang::VarDecl *>(Result.Nodes.getNodeAs<clang::VarDecl>(bindStr));
            if (pVarDecl) {
                this->isModified = true;
                this->handleMutexGuardDecl(*pVarDecl,jp);
            }
        } else if (bindStr.find(waitLKString) != string::npos) {
            auto *pCallExpr = const_cast<clang::CallExpr *>(Result.Nodes.getNodeAs<clang::CallExpr>(bindStr));
            if (pCallExpr) {
                this->isModified = true;
                this->handleMutexWaitCallExpr(*pCallExpr, jp);
            }
        } else if (bindStr.find(pthreadMutexString) != string::npos) {
            auto *pCallExpr = const_cast<clang::CallExpr *>(Result.Nodes.getNodeAs<clang::CallExpr>(bindStr));
            if (pCallExpr) {
                this->isModified = true;
                this->handlePthreadMutexCallExpr(*pCallExpr, jp);
            }

        }else if(bindStr.find(mainFunc)!=string::npos)
        {
            auto *pFuncdecl = const_cast<clang::FunctionDecl *>(Result.Nodes.getNodeAs<clang::FunctionDecl>(
                    bindStr));
            if (pFuncdecl) {
                this->isModified = true;
                this->handleMain(*pFuncdecl, jp);
            }
        }else if(bindStr.find(dumpExit)!=string::npos)
        {
            auto *pCallExpr = const_cast<clang::CallExpr *>(Result.Nodes.getNodeAs<clang::CallExpr>(bindStr));
            if (pCallExpr) {
                this->isModified = true;
                this->handleDumpExit(*pCallExpr);
                //this->handlePthreadMutexCallExpr(*pCallExpr, jp);
            }
        }else if(bindStr.find(dumpRT)!=string::npos)
        {
            auto *pReturnstmt = const_cast<clang::ReturnStmt *> (Result.Nodes.getNodeAs<clang::ReturnStmt>(
                    bindStr));
            //pReturnstmt->dump();
            if (pReturnstmt) {
                this->isModified = true;
                this->handleDumpRt(*pReturnstmt);
                //this->handleReturnStmt(*pReturnstmt, jp);
            }
        }
    }
    //this->onEndOfTranslationUnit();
    /*ASTNodeKind Kind = Result.Nodes.getNodeKind("m");
    llvm::errs() << "Matched kind: " << Kind.asStringRef() << "\n"*/;

     int num = this->getCount();
     for(int i = 0; i<num; i++){
         string udkey = "udkey"+ to_string(i);
         auto udfunc = this->udkeyfunc.find(udkey);
         if(udfunc!=this->udkeyfunc.end())
         jp = this->env.getJpforUDkey(udfunc->second);
         auto *pExpr1 = Result.Nodes.getNodeAs<Stmt>(udkey);
         if(pExpr1) {
             if(this->SeenNodes.insert(pExpr1).second) {
                 //pExpr1->dump();
                 this->handleUDStmt(const_cast<Stmt &>(*pExpr1),jp);
             }
         }

         auto *pExpr2 = Result.Nodes.getNodeAs<Decl>(udkey);
         if(pExpr2) {
             if(this->SeenNodes.insert(pExpr2).second) {
                 //pExpr2->dump();
                 this->handleUDDecl(const_cast<Decl &>(*pExpr2),jp);
             }
         }
     }



  /*  auto *pExpr1 = Result.Nodes.getNodeAs<Stmt>("f");
    //if(this->SeenNodes.insert(pExpr1).second)
        pExpr1->dump();

    auto *pExpr2 = Result.Nodes.getNodeAs<Stmt>("m");
    //if(this->SeenNodes.insert(pExpr2).second)
        pExpr2->dump();

    auto *pExpr3 = Result.Nodes.getNodeAs<Decl>("f");
    //if(this->SeenNodes.insert(pExpr3).second)
    if(pExpr3)
        pExpr3->dump();

    auto *pExpr4 = Result.Nodes.getNodeAs<Decl>("m");
    //if(this->SeenNodes.insert(pExpr4).second)
    if(pExpr4)
        pExpr4->dump();*/

}

/// initialize the astTransform
void CXXCodeRefactorMatcher::initializeTransForm() {
    if(!isInitialized) {
        this->astTransform = new CXXAstTransform(CI.getSema(), rvcheaderPath, Ctx, CI,this->syncModel);
        this->astTransform->setEnv(this->env);
        this->isInitialized = true;
    }

}
bool CXXCodeRefactorMatcher::importFunc(Decl *decl)
{
    if(isa<CXXRecordDecl>(decl))
    {
        auto recordDecl=dyn_cast<CXXRecordDecl>(decl);
        auto name=recordDecl->getNameAsString();
        if(name.find("__RVC")==string::npos)
        {
            return false;
        }
        this->astTransform->setMUtexsyncClass(recordDecl);
        for(auto subDecl:recordDecl->getDefinition()->decls())
        {
            if(isa<CXXConstructorDecl>(subDecl)) {
                this->astTransform->setMutexsyncDecl(dyn_cast<CXXConstructorDecl>(subDecl));
                break;
            }
        }
    }

    if(isa<FunctionDecl>(decl))
    {
        auto func= dyn_cast<FunctionDecl>(decl);
        auto name=func->getNameAsString();
        if(name.find("__RV")!=string::npos||name.find("RV")!=string::npos)
        {
            this->astTransform->importFunctions.push_back(func);
            //func->dump();
            return true;
        }
    }else if(isa<LinkageSpecDecl>(decl))
    {
        for(auto funcDecl: dyn_cast<LinkageSpecDecl>(decl)->decls())
        {
            if(isa<FunctionDecl>(funcDecl))
            {
                auto func= dyn_cast<FunctionDecl>(funcDecl);
                auto name=func->getNameAsString();
                if(name.find("__RV")!=string::npos||name.find("RV")!=string::npos)
                {
                    this->astTransform->importFunctions.push_back(func);
                   // func->dump();
                }
            }
        }
    }
    if(this->astTransform->importFunctions.size()>1)
        this->isImport=true;
    return false;
}
bool CXXCodeRefactorMatcher::getisImported()
{
    return this->isImport;
}
//void CXXCodeRefactorMatcher::setInsertHeadersFlag() {
//    this->isInsertHeaders = true;
//}

///// output the header info from ah file
//void CXXCodeRefactorMatcher::insertHeaders() {
//    std::vector<std::string> headers = env.getHeaders();
//    auto entries = CI.getPreprocessor().getHeaderSearchInfo().getHeaderSearchOpts().UserEntries;
//    for (auto &header: headers) {
//        if (header[0] == '"') {
//            string tmp = "#include " + header + "\n";
//            headerList.push_back(tmp);
//        }
//    }
//    this->setInsertHeadersFlag();
//}

/// handle with  matched FuncDecl
void CXXCodeRefactorMatcher::handleFuncDecl(clang::FunctionDecl &funcDecl, JointPoint &jp) {
    auto parent=astTransform->asContext.getParents(funcDecl);
    if(parent.size()>1)
    {
        auto parentDecl=parent[0].get<Decl>();
        if(parentDecl)
            if(isa<FunctionTemplateDecl>(parentDecl))
                return;
    }
    /// get the being handled basePointcut
    BasePointcut basePointcut= getBaseFromJp(jp);
    /// transform FuncDecl
    this->astTransform->TransformFuncDecl(&funcDecl, basePointcut, jp);
}

/// handle with  matched CallExpr
void
CXXCodeRefactorMatcher::handleCallExpr(clang::CallExpr &callExpr, JointPoint &jp) {
    //callExpr.dump();
    if(isInTemplate(&callExpr))
        return;
    /// get the being handled basePointcut
    BasePointcut basePointcut= getBaseFromJp(jp);
    ///transform CallExpr

    auto name=callExpr.getDirectCallee()->getQualifiedNameAsString();
    if(!checkFunc(callExpr.getDirectCallee(),jp))//只进行基本的函数检查，检查函数部分名称、返回类型和参数是否匹配
        return ;
    //callExpr.dump();
    this->astTransform->TransformCallExpr(&callExpr, basePointcut, jp);
}

void CXXCodeRefactorMatcher::handleOperatorCallExpr(clang::CallExpr &callExpr, JointPoint &jp)
{
    if(isInTemplate(&callExpr))
        return;
    BasePointcut basePointcut= getBaseFromJp(jp);
    if(isa<CXXOperatorCallExpr>(callExpr)) {
        if(!checkOpScope(callExpr.getDirectCallee(),jp))
            return ;
//        callExpr.dump();
    this->astTransform->TransformCallExpr(&callExpr, basePointcut, jp);
    }
}

///handle with  matched Assignstmt x = x*2
void CXXCodeRefactorMatcher::handleAssignStmt(clang::BinaryOperator &assignStmt,JointPoint &jp){
    BasePointcut basePointcut= getBaseFromJp(jp);
    this->astTransform->TransformAssignStmt(&assignStmt, basePointcut, jp);
}

///handle with  matched Assignstmt int x = 10
void CXXCodeRefactorMatcher::handleAssignDecl(clang::VarDecl &assignDecl,JointPoint &jp){
    BasePointcut basePointcut= getBaseFromJp(jp);
    this->astTransform->TransformAssignDecl(&assignDecl, basePointcut, jp);
}

void CXXCodeRefactorMatcher::handleCXXExpr(clang::Expr &expr,JointPoint& jp)
{
    if(isInTemplate(&expr))
        return;
    BasePointcut basePointcut= getBaseFromJp(jp);
    if(isa<CXXConstructExpr>(expr)&&!isa<CXXTemporaryObjectExpr>(expr))
    {

        if(!checkConsturctExpr(expr,jp))
            return;
        auto cxxExpr=dyn_cast<CXXConstructExpr>(&expr);
        this->astTransform->TransformConstructExpr(cxxExpr,basePointcut,jp);
    }
    else if(isa<CXXNewExpr>(expr))
    {
        auto cxxExpr=dyn_cast<CXXNewExpr>(&expr);
       //cxxExpr->dump();
        CXXConstructExpr *constructExpr= const_cast<CXXConstructExpr *>(cxxExpr->getConstructExpr());
        if(constructExpr) {//检查new对应的构造函数
            if (!checkConsturctExpr(*constructExpr, jp))
                return;
        }
        else
        {
            if(!checkNewDelete(cxxExpr,jp))
                return;
        }
        this->astTransform->TransformNewExpr(cxxExpr,basePointcut,jp);
    }else if(isa<CXXDeleteExpr>(expr))
    {
        auto cxxExpr=dyn_cast<CXXDeleteExpr>(&expr);
        if(!checkNewDelete(cxxExpr,jp))
            return;
        this->astTransform->TransformDeleteExpr(cxxExpr,basePointcut,jp);
    }
}

bool CXXCodeRefactorMatcher::checkFunc(clang::FunctionDecl *funcDecl,  JointPoint &jp) {
    for (auto orPointcut: jp.getPoincut().getOrPointcuts()) {
        auto basePointcuts = orPointcut.getBasePointcuts();
        for (auto base: basePointcuts) {
            auto funcName=funcDecl->getNameAsString();
            auto scopeName=funcDecl->getQualifiedNameAsString();
            scopeName.erase(std::remove_if(scopeName.begin(), scopeName.end(), [](char c) {
                return (c == ' ');
            }), scopeName.end());
            if(base.getPointcutType()==END_PROGRAM)
                return true;
            if (base.getPointcutType() == CALL&&funcDecl->getNameAsString()==base.getFunc()->getName())
            {
                auto completeName=base.getFunc()->getName();
                auto pos=scopeName.find(completeName);
                //outs()<<scopeName<<"=="<<completeName<<"\n";
                if(pos==string::npos)
                    return false;
                auto paramList=base.getFunc()->getParamList();
                if(base.getFunc()->getRtType().getParamType()!=ANY)
                {
                    auto funcRtString=ridTypePrefix(funcDecl->getReturnType().getAsString());
                    auto baseRtString=base.getFunc()->getRtType().getParamString();
                    //outs()<<funcRtString<<"=="<<baseRtString<<"\n";
                    if(funcRtString.find(baseRtString)==string::npos) {
                        continue;
                    }
                }
                if(!paramList.empty())
                {
                    if(paramList[0].getVarType().getParamType()!=ANY)
                    {
                        if( paramList.size()!=funcDecl->getNumParams())
                            continue;
                        int i=0;
                        for( i=0;i< paramList.size();i++)
                        {

                            auto param=paramList[i];
                            auto typeString=ridTypePrefix(funcDecl->getParamDecl(i)->getOriginalType().getAsString());
                            typeString.erase(std::remove_if(typeString.begin(), typeString.end(), [](char c) {
                                return (c == ' ');
                            }), typeString.end());
                            if(typeString.find(param.getVarType().getParamString())!=string::npos)
                                break;
                        }
                        if(i==paramList.size())
                            return true;
                    } else
                        return true;
                }
                else
                     return true;
            }
        }
    }

    return false;
}
bool CXXCodeRefactorMatcher::checkConsturctExpr(clang::Expr &expr,JointPoint& jp)
{
    CXXConstructExpr *constructExpr;
    if(isa<CXXConstructExpr>(expr))
        constructExpr= dyn_cast<CXXConstructExpr>(&expr);
    else
        return false;
    auto constructDecl=constructExpr->getConstructor();
    auto name=constructDecl->getQualifiedNameAsString();
    name.erase(std::remove_if(name.begin(), name.end(), [](char c) {
        return (c == ' ');
    }), name.end());
    for (auto orPointcut: jp.getPoincut().getOrPointcuts()) {
        auto basePointcuts = orPointcut.getBasePointcuts();
        for (auto base: basePointcuts) {
            if(base.getFunc()->getName()=="*")
                return true;
            if (base.getPointcutType() == EXPR&&name.find(base.getFunc()->getName())!=string::npos)
            {
                auto completeName=base.getFunc()->getCompleteName();
                auto pos=name.find(completeName);
                if(pos==string::npos)
                    return false;
                auto paramList=base.getFunc()->getParamList();

                if(!paramList.empty())
                {
                    if(paramList[0].getVarType().getParamType()!=ANY)
                    {
                        if( paramList.size()!=constructDecl->getNumParams())
                            continue;
                        int i=0;
                        for( i=0;i< paramList.size();i++)
                        {
                            auto param=paramList[i];
                            auto typeString=ridTypePrefix(constructDecl->getParamDecl(i)->getOriginalType().getAsString());
                            typeString.erase(std::remove_if(typeString.begin(), typeString.end(), [](char c) {
                                return (c == ' ');
                            }), typeString.end());
                            if(typeString.find(param.getVarType().getParamString())!=string::npos&&typeString!=param.getVarType().getParamString())
                                break;
                        }
                        if(i==paramList.size())
                            return true;
                    } else
                        return true;
                }
                else
                    return true;
            }
        }
    }
    return false;
}
bool CXXCodeRefactorMatcher:: checkOpScope(clang::FunctionDecl *funcDecl,JointPoint& jp) {
    for (auto orPointcut: jp.getPoincut().getOrPointcuts()) {
        auto basePointcuts = orPointcut.getBasePointcuts();
        for (auto base: basePointcuts) {
            if (base.getPointcutType() == CALL) {
                if (isa<CXXMethodDecl>(funcDecl)) {
                    auto cxxMethodDecl = dyn_cast<CXXMethodDecl>(funcDecl);
                    CXXRecordDecl *cxxRecordDecl = cxxMethodDecl->getParent();
                    string typeString = cxxRecordDecl->getDefinition()->getQualifiedNameAsString();
                    typeString.erase(std::remove_if(typeString.begin(), typeString.end(), [](char c) {
                        return (c == ' ');
                    }), typeString.end());
                    string scopeString = base.getFunc()->getScopeName();

                    if (cxxRecordDecl && !scopeString.empty()) {
                        if (typeString.find(scopeString) == string::npos)
                            return false;
                    }
                }
            }
        }
    }
    return true;
}
bool CXXCodeRefactorMatcher:: checkNewDelete(clang::Expr *expr,JointPoint&jp)
{
    CXXDeleteExpr *deleteExpr= nullptr;
    CXXNewExpr *newExpr= nullptr;
    std::string typeName;
    if(isa<CXXDeleteExpr>(expr))
    {
        deleteExpr= dyn_cast<CXXDeleteExpr>(expr);
        typeName=deleteExpr->getArgument()->getType().getAsString();
        typeName=subreplace(typeName,"std::string","std::basic_string<char>");
    } else
    {
        newExpr= dyn_cast<CXXNewExpr>(expr);
        typeName=newExpr->getType().getAsString();
        typeName=subreplace(typeName,"std::string","std::basic_string<char>");
    }
    typeName.erase(std::remove_if(typeName.begin(), typeName.end(), [](char c) {
        return (c == ' ');
    }), typeName.end());
    for (auto orPointcut: jp.getPoincut().getOrPointcuts()) {
        auto basePointcuts = orPointcut.getBasePointcuts();
        for (auto base: basePointcuts) {
            if (base.getPointcutType() == EXPR) {
                if(base.getFunc()->getName()=="*")
                    return true;
                if(typeName.find(base.getFunc()->getName())==string::npos)
                    return false;
                if(typeName.find(base.getFunc()->getCompleteName())==string::npos)
                    return false;
            }
        }
    }
    return true;
}
/// handle with DeclRefExpr matched deref pointcut
void
CXXCodeRefactorMatcher::handleDeclRefExpr(clang::UnaryOperator *unaryOperator, JointPoint &jp) {
    if(isInTemplate(unaryOperator))
        return;
    auto expr=this->astTransform->getDeclRefFromMemberOrArray(unaryOperator);
    if(expr) {
        DeclRefExpr *declRefExpr = nullptr;
        if (isa<DeclRefExpr>(expr))
            declRefExpr = dyn_cast_or_null<DeclRefExpr>(expr);
        if (declRefExpr) {
            if (declRefExpr->isNonOdrUse() == NOUR_Unevaluated) {
                return;
            }
        }
    }
    BasePointcut basePointcut= getBaseFromJp(jp);
    if(this->getDerefType().empty()&&!basePointcut.getFunc()->getIsEmpty())
    {
        for(auto param:basePointcut.getFunc()->getParamList())
        {
            if(param.getVarType().getParamType()!=ANY)
            this->addType2Deref(param.getVarType().getParamString());
        }
    }
    auto typeString= ridTypePrefix(unaryOperator->getSubExpr()->getType().getAsString());
    if(!this->checkTypeInDeref(typeString))
        return ;
    this->astTransform->TransformUnaryOperator(unaryOperator, basePointcut, jp);
}

void CXXCodeRefactorMatcher::handleMemberExpr(clang::MemberExpr &memberExpr, JointPoint &jp) {
    if(isInTemplate(&memberExpr))
        return;
    if(isa<FunctionDecl>(memberExpr.getMemberDecl()))
        return ;

    if(memberExpr.isNonOdrUse()==NOUR_Unevaluated)
    {
        return;
    }
    if(isa<CXXThisExpr>(memberExpr.getBase()->IgnoreCasts()))
        return ;
    BasePointcut basePointcut= getBaseFromJp(jp);
    if(this->getDerefType().empty()&&!basePointcut.getFunc()->getIsEmpty())
    {
        for(auto param:basePointcut.getFunc()->getParamList())
        {
            this->addType2Deref(param.getVarType().getParamString());
        }
    }
    auto typeString= ridTypePrefix(memberExpr.getBase()->getType().getAsString());
    if(!this->checkTypeInDeref(typeString))
        return ;
  this->astTransform->TransformMemberExpr(&memberExpr, basePointcut, jp);
}

void CXXCodeRefactorMatcher::handleArrayExpr(ArraySubscriptExpr &arrayExpr, JointPoint &jp) {
    if(isInTemplate(&arrayExpr))
        return;
    auto expr=this->astTransform->getDeclRefFromMemberOrArray(&arrayExpr);
    if(expr) {
        DeclRefExpr *declRefExpr = nullptr;
        if (isa<DeclRefExpr>(expr))
            declRefExpr = dyn_cast_or_null<DeclRefExpr>(expr);
        if (declRefExpr) {
            if (declRefExpr->isNonOdrUse() == NOUR_Unevaluated) {
                return;
            }
        }
    }
    BasePointcut basePointcut= getBaseFromJp(jp);
    if(this->getDerefType().empty()&&!basePointcut.getFunc()->getIsEmpty())
    {
        for(auto param:basePointcut.getFunc()->getParamList())
        {
            this->addType2Deref(param.getVarType().getParamString());
        }
    }
    auto typeString= ridTypePrefix(arrayExpr.getBase()->getType().getAsString());
    if(!this->checkTypeInDeref(typeString))
        return ;
    this->astTransform->TransforArrayExpr(&arrayExpr, basePointcut, jp);
}

/// handle with matched ReturnStmt
void CXXCodeRefactorMatcher::handleReturnStmt(clang::ReturnStmt &rtStmt,JointPoint &jp) {
    if(isInTemplate(&rtStmt))
        return;
    BasePointcut basePointcut= getBaseFromJp(jp);
    astTransform->TransformReturnStmt(&rtStmt, basePointcut,jp);
}

std::string CXXCodeRefactorMatcher::getNewFileName() {
    return this->newFileName;
}
std::string CXXCodeRefactorMatcher::getNewFileName2() {
    return this->newFileName2;
}

void CXXCodeRefactorMatcher::setEnv(const Env &pEnv) {
    this->env = pEnv;
    this->setRVCHeaderPath();
}
void CXXCodeRefactorMatcher::dumpASTToFile(clang::ASTContext &Ctx, const std::string &fileName) {
    std::error_code EC;

    // 创建文件流用于输出AST
    llvm::raw_fd_ostream fileStream(fileName, EC, llvm::sys::fs::OF_Text);
    if (EC) {
        llvm::errs() << "打开文件时出错: " << EC.message() << "\n";
        return;
    }

    // 禁用颜色输出
    fileStream.enable_colors(false);

    // 将AST输出到文件
    auto translationUnit = Ctx.getTranslationUnitDecl();
    translationUnit->dump(fileStream);  // 使用 dump 方法输出到文件

    // 刷新文件流
    fileStream.flush();
}

/// this method is called when every matched node is processed
/// output the modified ast to source "C" code or
/// output the unmodified source code
void CXXCodeRefactorMatcher:: print() {
    auto translationUnit1 = Ctx.getTranslationUnitDecl();
    // dumpASTToFile(Ctx, "output");
    //translationUnit1->dump();
  /* if(!this.processEnd)
        return;
    if(!this->printSource)
        return;
    else{
        std::error_code EC;
        this->outputFile = new llvm::raw_fd_ostream(this->getNewFileName(), EC, llvm::sys::fs::CD_CreateAlways);
    }*/
    std::error_code EC;
    outputFile2 = new llvm::raw_fd_ostream(this->getNewFileName2(), EC, llvm::sys::fs::CD_CreateAlways);

    /// wirte __RVC_*.h to output
//    if(astTransform)
//    {
//        auto aspectUnit=this->astTransform->aspectUnit->getASTContext().getTranslationUnitDecl();
//        aspectUnit->print(*outputFile, *policy, 0, true);
//    }
//    Ctx.setTraversalScope({translationUnit});
//    translationUnit = Ctx.getTranslationUnitDecl();
    /// wirte pre compiled code to output
    auto policy = new PrintingPolicy(Ctx.getLangOpts());
    auto translationUnit = Ctx.getTranslationUnitDecl();
    for(auto decl:translationUnit->decls())
    {
        auto loc=decl->getBeginLoc();
         //loc.dump(Ctx.getSourceManager());
        if(loc.isInvalid()||Ctx.getSourceManager().isInSystemHeader(loc))
            continue;
        if(!Ctx.getSourceManager().isInSystemHeader(decl->getBeginLoc())) {
            decl->print(*outputFile2, *policy, 0, true);
            //printf("out\n");
            outputFile2->operator<<(";\n");
        }
    }
    //translationUnit->print(*outputFile, *policy, 0, true);
    outputFile2->flush();
}

    //筛选只保留标准库的头文件 没用绝对路径
 /*   void CXXCodeRefactorMatcher::onEndOfTranslationUnit() {
        // 获取翻译单元
        auto translationUnit = Ctx.getTranslationUnitDecl();

        // 打开输出文件
        std::error_code EC;
        this->outputFile = new llvm::raw_fd_ostream(this->getNewFileName(), EC, llvm::sys::fs::CD_CreateAlways);

        // 创建打印策略
        auto policy = new PrintingPolicy(Ctx.getLangOpts());

        // 存储已经打印的头文件路径
        std::set<std::string> printedHeaders;

        // 遍历翻译单元中的声明
        for (auto decl : translationUnit->decls()) {
            // 获取声明的位置
            auto loc = decl->getBeginLoc();
            if (loc.isInvalid())
                continue;

            // 获取声明所在文件路径
            auto fileID = Ctx.getSourceManager().getFileID(loc);
            const FileEntry *fileEntry = Ctx.getSourceManager().getFileEntryForID(fileID);

            if (!fileEntry)
                continue; // 如果找不到文件，跳过

            // 获取文件名
            std::string fileName = fileEntry->getName().str();

            // 忽略以双下划线开头的头文件或某些特定文件
            if (fileName.find("__") != std::string::npos ||
                fileName.find("struct_") != std::string::npos ||
                fileName.find("atomic_wide_counter.h") != std::string::npos) {
                continue;
            }

            // 判断是否是标准库头文件（位于 /usr/include 或者 /usr/local/include）
            if (fileName.find("/usr/include/") == 0 || fileName.find("/usr/local/include/") == 0) {
                // 提取文件名
                size_t lastSlash = fileName.find_last_of('/');
                std::string shortFileName = fileName.substr(lastSlash + 1);

                // 如果没有被打印过，打印 `#include <xxx.h>` 语句
                if (printedHeaders.find(shortFileName) == printedHeaders.end()) {
                    *outputFile << "#include <" << shortFileName << ">\n";
                    printedHeaders.insert(shortFileName);
                }
            }
        }

        // 打印用户代码部分
        for (auto decl : translationUnit->decls()) {
            auto loc = decl->getBeginLoc();
            if (loc.isInvalid() || Ctx.getSourceManager().isInSystemHeader(loc)) {
                continue; // 跳过系统头文件
            }
            decl->print(*outputFile, *policy, 0, true);
            *outputFile << ";\n";
        }

        // 刷新输出文件
        outputFile->flush();
    }*/
//只保留包含”RVC“字符的的头文件和用户代码部分
/*void CXXCodeRefactorMatcher::onEndOfTranslationUnit() {

    auto translationUnit = Ctx.getTranslationUnitDecl();

    std::error_code EC;
    this->outputFile = new llvm::raw_fd_ostream(this->getNewFileName(), EC, llvm::sys::fs::CD_CreateAlways);

    // 创建打印策略
    auto policy = new PrintingPolicy(Ctx.getLangOpts());


    std::set<std::string> printedHeaders;
    *outputFile<<"#include <stdio.h>"<<"\n";


    for (auto decl : translationUnit->decls()) {
        auto loc = decl->getBeginLoc();
        if (loc.isInvalid())
            continue;

        // 获取声明所在文件路径
        auto fileID = Ctx.getSourceManager().getFileID(loc);
        const FileEntry *fileEntry = Ctx.getSourceManager().getFileEntryForID(fileID);

        if (!fileEntry)
            continue; // 如果找不到文件，跳过

        // 获取文件的绝对路径
        std::string fileName = fileEntry->getName().str();


        if (fileName.find("RVC") != std::string::npos) {
            if (printedHeaders.find(fileName) == printedHeaders.end()) {
                *outputFile << "#include \"" << fileName << "\"\n";  // 输出绝对路径
                printedHeaders.insert(fileName);
            }
        }
    }

    // 打印用户代码部分
    for (auto decl : translationUnit->decls()) {
        auto loc = decl->getBeginLoc();
        // 只打印用户代码
        if (loc.isInvalid() || Ctx.getSourceManager().isInSystemHeader(loc)) {
            continue;
        }
        decl->print(*outputFile, *policy, 0, true);
        *outputFile << ";\n";
    }

    outputFile->flush();
}*/

//只保留用户定义的头文件和用户代码部分
void CXXCodeRefactorMatcher::onEndOfTranslationUnit() {
   /* if(!processEnd){
        return;
    }*/
    if(printSource){
        print();
    }
    if(!isrtems){
        return;
    }

   /* int i=0;
    i++;
    cout<<"Output:"<<i<<endl;*/
    // 获取翻译单元
    auto translationUnit = Ctx.getTranslationUnitDecl();
   // dumpASTToFile(Ctx, "output");

    // 打开输出文件
    std::error_code EC;
    this->outputFile = new llvm::raw_fd_ostream(this->getNewFileName(), EC, llvm::sys::fs::CD_CreateAlways);

    // 创建打印策略
    auto policy = new PrintingPolicy(Ctx.getLangOpts());

    // 存储已经打印的头文件路径
    std::set<std::string> printedHeaders;

    // 输出标准库头文件
    *outputFile << "#include <stdio.h>\n";
    *outputFile << "#include <stdlib.h>\n";
    *outputFile << "#include <errno.h>\n";
    *outputFile << "#include <bsp.h>\n";
    //*outputFile<<"#include <confdefs.h>\n";
    *outputFile<<"#include <string.h>\n";
    *outputFile<<"#include <ctype.h>\n";

    *outputFile << "#include <rtems.h>\n";
    *outputFile << "#include <rtems/rtems_bsdnet.h>\n";
    *outputFile<<"#include <sys/types.h>\n";
    *outputFile<<"#include <sys/socket.h>\n";
    *outputFile<<"#include <netinet/in.h>\n";
    *outputFile<<"#include <sys/stat.h>\n";
    *outputFile<<"#include <fcntl.h>\n";
    *outputFile<<"#include <b1553brm.h>\n";

    *outputFile<<"#include <netdb.h>\n";
    *outputFile<<"#include <sys/time.h>\n";
    *outputFile<<"#include <arpa/inet.h>\n";
    *outputFile<<"#include <ftpd.h>\n";
    *outputFile<<"#include <time.h>\n";
    *outputFile<<"#include <rtems_webserver.h>\n";
    *outputFile<<"#include <occan.h>\n";

    *outputFile<<"\n";

    if(!this->result.empty()){
        *outputFile<<this->result<<"\n";
    }


    // 遍历翻译单元中的声明，处理头文件
    for (auto decl : translationUnit->decls()) {
        auto loc = decl->getBeginLoc();
        if (loc.isInvalid())
            continue;

        // 获取声明所在文件路径
        auto fileID = Ctx.getSourceManager().getFileID(loc);
        const FileEntry *fileEntry = Ctx.getSourceManager().getFileEntryForID(fileID);

        if (!fileEntry)
            continue; // 如果找不到文件，跳过

        // 获取文件的绝对路径
        std::string fileName = fileEntry->getName().str();

        // 过滤掉 .c 文件，确保只处理头文件
        if (fileName.find(".c") != std::string::npos) {
            continue; // 跳过 .c 文件
        }

        // 如果文件路径不在系统路径中，假定它是自定义头文件
        if (fileName.find("/usr/include/") == std::string::npos &&
            fileName.find("/usr/local/include/") == std::string::npos &&
            fileName.find("/opt/rtems-4.6") == std::string::npos&&
            fileName.find("lib/clang")== std:: string::npos) {

            // 如果文件没有被打印过，打印 `#include` 语句
            if (printedHeaders.find(fileName) == printedHeaders.end()) {
                *outputFile << "#include \"" << fileName << "\"\n";  // 输出绝对路径
                printedHeaders.insert(fileName);  // 记录已经打印的文件
            }
        }
    }

    // 打印用户代码部分
    for (auto decl : translationUnit->decls()) {
        auto loc = decl->getBeginLoc();
        // 只打印用户代码，并确保声明不来自已包含的头文件
        if (loc.isInvalid() || Ctx.getSourceManager().isInSystemHeader(loc)) {
            continue;
        }

        // 获取声明所在文件路径
        auto fileID = Ctx.getSourceManager().getFileID(loc);
        const FileEntry *fileEntry = Ctx.getSourceManager().getFileEntryForID(fileID);

        if (!fileEntry)
            continue; // 如果找不到文件，跳过

        // 获取文件的绝对路径
        std::string fileName = fileEntry->getName().str();

        // 如果声明来自已包含的头文件，跳过
        if (printedHeaders.find(fileName) != printedHeaders.end()) {
            continue; // 跳过头文件中的声明
        }
        
        // 获取声明的名称
        if (const FunctionDecl *FD = dyn_cast<FunctionDecl>(decl)) {
            std::string functionName = FD->getNameAsString();

            // 特殊处理：如果声明的名称是 "isalnum"，跳过输出
            if (functionName == "isalnum") {
                continue; // 跳过isalnum函数的声明
            }
        }

        // 打印用户代码
        if (fileName.find(".c") != std::string::npos) {
            decl->print(*outputFile, *policy, 0, true);
            *outputFile << ";\n";
        }
    }


    // 刷新输出文件
    outputFile->flush();
    exit(0);
}


/*
//筛选只保留标准库的头文件 用绝对路径
void CXXCodeRefactorMatcher::onEndOfTranslationUnit() {
    // 获取翻译单元
    auto translationUnit = Ctx.getTranslationUnitDecl();

    // 打开输出文件
    std::error_code EC;
    this->outputFile = new llvm::raw_fd_ostream(this->getNewFileName(), EC, llvm::sys::fs::CD_CreateAlways);

    // 创建打印策略
    auto policy = new PrintingPolicy(Ctx.getLangOpts());

    // 存储已经打印的头文件路径
    std::set<std::string> printedHeaders;

    // 遍历翻译单元中的声明
    for (auto decl : translationUnit->decls()) {
        // 获取声明的位置
        auto loc = decl->getBeginLoc();
        if (loc.isInvalid())
            continue;

        // 获取声明所在文件路径
        auto fileID = Ctx.getSourceManager().getFileID(loc);
        const FileEntry *fileEntry = Ctx.getSourceManager().getFileEntryForID(fileID);

        if (!fileEntry)
            continue; // 如果找不到文件，跳过

        // 获取文件的绝对路径
        std::string fileName = fileEntry->getName().str();

        // 忽略以双下划线开头的头文件或某些特定文件
        if (fileName.find("__") != std::string::npos ||
            fileName.find("struct_") != std::string::npos ||
            fileName.find("atomic_wide_counter.h") != std::string::npos) {
            continue;
        }

        // 如果文件没有被打印过，打印 `#include` 语句
        if (printedHeaders.find(fileName) == printedHeaders.end()) {
            *outputFile << "#include \"" << fileName << "\"\n";  // 输出绝对路径
            printedHeaders.insert(fileName);  // 记录已经打印的文件
        }
    }

    // 打印用户代码部分
    for (auto decl : translationUnit->decls()) {
        auto loc = decl->getBeginLoc();
        if (loc.isInvalid() || Ctx.getSourceManager().isInSystemHeader(loc)) {
            continue; // 跳过系统头文件
        }
        decl->print(*outputFile, *policy, 0, true);
        *outputFile << ";\n";
    }

    // 刷新输出文件
    outputFile->flush();
}
*/



/*void CXXCodeRefactorMatcher::onEndOfTranslationUnit() {
    // 获取翻译单元
    auto translationUnit = Ctx.getTranslationUnitDecl();

    // 打开输出文件
    std::error_code EC;
    this->outputFile = new llvm::raw_fd_ostream(this->getNewFileName(), EC, llvm::sys::fs::CD_CreateAlways);

    // 创建打印策略
    auto policy = new PrintingPolicy(Ctx.getLangOpts());

    // 存储已经打印的头文件路径
    std::set<std::string> printedHeaders;

    // 遍历翻译单元中的声明
    for (auto decl : translationUnit->decls()) {
        // 获取声明的位置
        auto loc = decl->getBeginLoc();
        if (loc.isInvalid())
            continue;

        // 获取声明所在文件路径
        auto fileID = Ctx.getSourceManager().getFileID(loc);
        const FileEntry *fileEntry = Ctx.getSourceManager().getFileEntryForID(fileID);

        if (!fileEntry)
            continue; // 如果找不到文件，跳过

        // 获取文件名
        std::string fileName = fileEntry->getName().str();

        // 忽略以两个下划线开头的头文件以及某些特定文件
        if (fileName.find("__") != std::string::npos ||
            fileName.find("struct_") != std::string::npos ||
            fileName.find("atomic_wide_counter.h") != std::string::npos) {
            continue;
        }

        // 判断是否是系统头文件（位于 /usr/include 或者 /usr/local/include）
        if (fileName.find("/usr/include/") == 0 || fileName.find("/usr/local/include/") == 0) {
            // 提取标准库的文件名
            size_t lastSlash = fileName.find_last_of('/');
            std::string shortFileName = fileName.substr(lastSlash + 1);

            // 如果没有被打印过，打印 `#include <xxx.h>` 语句
            if (printedHeaders.find(shortFileName) == printedHeaders.end()) {
                *outputFile << "#include <" << shortFileName << ">\n";
                printedHeaders.insert(shortFileName);
            }
        }
            // 本地项目头文件，保留路径或者按需处理
        else if (fileName.find(".h") != std::string::npos) {
            if (printedHeaders.find(fileName) == printedHeaders.end()) {
                *outputFile << "#include \"" << fileName << "\"\n";
                printedHeaders.insert(fileName);
            }
        }

        // 打印用户代码
        if (!Ctx.getSourceManager().isInSystemHeader(loc)) {
            decl->print(*outputFile, *policy, 0, true);
            *outputFile << ";\n";
        }
    }

    // 刷新输出文件
    outputFile->flush();
}*/


/*void CXXCodeRefactorMatcher::onEndOfTranslationUnit() {
    // 获取翻译单元
    auto translationUnit = Ctx.getTranslationUnitDecl();

    // 打开输出文件
    std::error_code EC;
    this->outputFile = new llvm::raw_fd_ostream(this->getNewFileName(), EC, llvm::sys::fs::CD_CreateAlways);

    // 创建打印策略
    auto policy = new PrintingPolicy(Ctx.getLangOpts());

    // 存储已经打印的头文件路径
    std::set<std::string> printedHeaders;

    // 遍历翻译单元中的声明
    for (auto decl : translationUnit->decls()) {
        // 获取声明的位置
        auto loc = decl->getBeginLoc();
        if (loc.isInvalid())
            continue;

        // 获取声明所在文件路径
        auto fileID = Ctx.getSourceManager().getFileID(loc);
        const FileEntry *fileEntry = Ctx.getSourceManager().getFileEntryForID(fileID);

        if (!fileEntry)
            continue; // 如果找不到文件，跳过

        // 获取文件名
        std::string fileName = fileEntry->getName().str();

        // 判断是否是系统头文件（位于 /usr/include 或者 /usr/local/include）
        if (fileName.find("/usr/include/") == 0 || fileName.find("/usr/local/include/") == 0) {
            // 提取标准库的文件名
            size_t lastSlash = fileName.find_last_of('/');
            std::string shortFileName = fileName.substr(lastSlash + 1);

            // 如果没有被打印过，打印 `#include <xxx.h>` 语句
            if (printedHeaders.find(shortFileName) == printedHeaders.end()) {
                *outputFile << "#include <" << shortFileName << ">\n";
                printedHeaders.insert(shortFileName);
            }
        }
            // 本地项目头文件，保留路径或者按需处理
        else if (fileName.find(".h") != std::string::npos) {
            if (printedHeaders.find(fileName) == printedHeaders.end()) {
                *outputFile << "#include \"" << fileName << "\"\n";
                printedHeaders.insert(fileName);
            }
        }

        // 打印用户代码
        if (!Ctx.getSourceManager().isInSystemHeader(loc)) {
            decl->print(*outputFile, *policy, 0, true);
            *outputFile << ";\n";
        }
    }

    // 刷新输出文件
    outputFile->flush();
}*/


//打印原版所有头文件
/*void CXXCodeRefactorMatcher::onEndOfTranslationUnit() {
    // 获取翻译单元
    auto translationUnit = Ctx.getTranslationUnitDecl();

    // 打开输出文件
    std::error_code EC;
    this->outputFile = new llvm::raw_fd_ostream(this->getNewFileName(), EC, llvm::sys::fs::CD_CreateAlways);

    // 创建打印策略
    auto policy = new PrintingPolicy(Ctx.getLangOpts());

    // 存储已经打印的头文件路径
    std::set<std::string> printedHeaders;

    // 遍历翻译单元中的声明
    for (auto decl : translationUnit->decls()) {
        // 获取声明的位置
        auto loc = decl->getBeginLoc();
        if (loc.isInvalid())
            continue;

        // 获取声明所在文件路径
        auto fileID = Ctx.getSourceManager().getFileID(loc);
        const FileEntry *fileEntry = Ctx.getSourceManager().getFileEntryForID(fileID);

        if (!fileEntry)
            continue; // 如果找不到文件，跳过

        // 获取文件名
        std::string fileName = fileEntry->getName().str();

        // 判断是否是头文件（可以基于文件扩展名）
        if (fileName.find(".h") != std::string::npos) {
            // 如果该头文件没有被打印过
            if (printedHeaders.find(fileName) == printedHeaders.end()) {
                // 打印 `#include <xxx.h>` 语句
                *outputFile << "#include <" << fileName << ">\n";

                // 将该文件标记为已打印
                printedHeaders.insert(fileName);
            }
        }

        // 打印用户代码
        if (!Ctx.getSourceManager().isInSystemHeader(loc)) {
            decl->print(*outputFile, *policy, 0, true);
            *outputFile << ";\n";
        }
    }

    // 刷新输出文件
    outputFile->flush();
}*/
void CXXCodeRefactorMatcher::setNewFileName2(const string &fName) {
    this->newFileName2 = fName;
}

void CXXCodeRefactorMatcher::setNewFileName(const string &fName) {
    this->newFileName = fName;
}


bool CXXCodeRefactorMatcher::getInitializedFLag()const{
    return this->isInitialized;
}
/// set *_RVC.h path
void CXXCodeRefactorMatcher::setRVCHeaderPath() {
    if (aspectPath.find_last_of('/') != string::npos)
        this->rvcheaderPath =
                aspectPath.substr(0, aspectPath.find_last_of('/')) + "/__RVC_" + env.getAspect().getClassName() +
                "_Monitor.h";
    else
        this->rvcheaderPath = "__RVC_" + env.getAspect().getClassName() + "_Monitor.h";
}

BasePointcut CXXCodeRefactorMatcher::getBaseFromJp(JointPoint &jp) {
    BasePointcut basePointcut;
    for (auto orPointcut: jp.getPoincut().getOrPointcuts()) {
        auto basePointcuts = orPointcut.getBasePointcuts();
        for (auto base: basePointcuts) {
            if (base.getPointcutType() == ARGS || base.getPointcutType() == RESULT||base.getPointcutType()==END_PROGRAM||
            base.getPointcutType()==DEREF)
                basePointcut = base;
        }
    }
    return basePointcut;
}

vector<string> CXXCodeRefactorMatcher::getDerefType() {
    return this->derefTypeList;
}

void CXXCodeRefactorMatcher::addType2Deref(string type)
{
    this->derefTypeList.push_back(type);
}
bool  CXXCodeRefactorMatcher::checkTypeInDeref(string type)
{
    vector <string> ::iterator i;
    for(i=derefTypeList.begin();i!=derefTypeList.end();i++)
    {
        if(type.find(*i)!=string::npos)
            return true;
    }
    return false;

}
string CXXCodeRefactorMatcher::ridTypePrefix(string originString)
{
    if(originString.find("class ")!=string::npos||originString.find("struct ")!=string::npos)
    {
        auto index=originString.find("class ");
        if(index==string::npos)
        {
            index=originString.find("struct ");
            originString=originString.substr(index+7);
        } else
            originString=originString.substr(index+6);
    }
    return originString;
}
bool CXXCodeRefactorMatcher::getModify()
{
    return isModified;
}
string subreplace(string resource_str, string sub_str, string new_str)
{
    string::size_type pos = 0;
    while((pos = resource_str.find(sub_str)) != string::npos)   //替换所有指定子串
    {
        resource_str.replace(pos, sub_str.length(), new_str);
    }

    return resource_str;
}

void CXXCodeRefactorMatcher::traverseDecl()
{
    this->astTransform->traverseDecl();
}
bool CXXCodeRefactorMatcher::isInTemplate(Stmt *stmt)
{
    auto parents = astTransform->asContext.getParents(*stmt);
    auto parent = parents[0];
    auto parentDecl = parent.get<Decl>();
    auto parentStmt=parent.get<Stmt>();

    while (true)
    {
        if(parentDecl)
        {
            if(isa<TranslationUnitDecl>(parentDecl)||isa<NamespaceDecl>(parentDecl))
                break;
            else
            {
                if(isa<TemplateDecl>(parentDecl)||isa<ClassTemplateSpecializationDecl>(parentDecl))
                    return true;
                if(isa<FunctionDecl>(parentDecl))
                {
                    if(dyn_cast<FunctionDecl>(parentDecl)->isConstexpr())
                        return true;
                }
                if(isa<CXXMethodDecl>(parentDecl))
                 {
                if(dyn_cast<CXXMethodDecl>(parentDecl)->getParent()->getDescribedClassTemplate())
                    return true;
                }
            }
            parents=astTransform->asContext.getParents(*parentDecl);
            if(parents.size()<1)
                return false;
             parentDecl = parents[0].get<Decl>();
             parentStmt=parents[0].get<Stmt>();
        } else if(parentStmt)
        {
            parents=astTransform->asContext.getParents(*parentStmt);
            if(parents.size()<1)
                return false;
             parentDecl = parents[0].get<Decl>();
             parentStmt=parents[0].get<Stmt>();
        }else
            return false;
    }
    return false;
}


void CXXCodeRefactorMatcher::handleMutexCallExpr(clang::CallExpr &callExpr, JointPoint &jp)
{
    if(isInTemplate(&callExpr))
        return;
    const string mutexScope = "std::mutex";
    if (callExpr.getDirectCallee()->getQualifiedNameAsString().find(mutexScope) == string::npos)
        return;
    this->astTransform->TransformMutexCallExpr(&callExpr,jp);
}
void CXXCodeRefactorMatcher::handlePthreadMutexCallExpr(clang::CallExpr &callExpr, JointPoint &jp)
{
    if(isInTemplate(&callExpr))
        return;
    this->astTransform->TransformMutexCallExpr(&callExpr,jp);

}
void CXXCodeRefactorMatcher::handleMutexWaitCallExpr(clang::CallExpr &callExpr, JointPoint &jp)
{
    if(isInTemplate(&callExpr))
        return;
    const string mutexScope = "std::condition_variable";
    if (callExpr.getDirectCallee()->getQualifiedNameAsString().find(mutexScope) == string::npos)
        //check scope
        return;
    this->astTransform->TransformMutexWaitCallExpr(&callExpr,jp);
}
void CXXCodeRefactorMatcher::handleMutexGuardDecl(clang::VarDecl &varDecl, JointPoint &jp)
{
    const string mutexType="std::mutex";
    if(varDecl.getType().getAsString().find(mutexType)==string::npos)
        return;
    this->astTransform->TransformMutexVarDecl(&varDecl,jp);
}
void CXXCodeRefactorMatcher::handleMain(clang::FunctionDecl &func, JointPoint &jp)
{
    if(this->astTransform->retainStmts.empty())
        return;
    this->astTransform->TransformMainFunc(&func);
}
void CXXCodeRefactorMatcher::handleDumpExit(clang::CallExpr &callExpr)
{
    this->astTransform->TransformDumpExit(&callExpr);
}

void CXXCodeRefactorMatcher::handleDumpRt(clang::ReturnStmt &rtStmt)
{
    this->astTransform->TransformDumpRt(&rtStmt);
}

void CXXCodeRefactorMatcher::handleUDStmt(clang::Stmt &rtStmt,JointPoint &jp)
{
    BasePointcut basePointcut= getBaseFromJp(jp);
    this->astTransform->TransformUDStmt(&rtStmt,basePointcut,jp);
}

void CXXCodeRefactorMatcher::handleUDDecl(clang::Decl &decl,JointPoint &jp)
{
    BasePointcut basePointcut= getBaseFromJp(jp);
    this->astTransform->TransformUDDecl(&decl,basePointcut,jp);
}