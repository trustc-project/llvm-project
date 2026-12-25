//
// Created by sd on 2022/7/30.
//




#include "cxx/CXXCodeRefactorMatcher.h"
#include "clang/Lex/HeaderSearchOptions.h"
#include "llvm/Support/JSON.h"
#include "llvm/Support/MemoryBuffer.h"
#include "llvm/Support/Path.h"
#include "llvm/Support/FileSystem.h"
#include <map>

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
    // Concurrent monitoring bind strings
    const string concMutexStr="conc-mutex";
    const string concGuardStr="conc-guard";
    const string concCondCVStr="conc-cond-cv";
    const string concPthreadMutexStr="conc-ptm";
    const string concPthreadCondStr="conc-ptc";
    const string concPthreadThreadStr="conc-ptt";
    const string concMemDerefStr="conc-mem-deref";
    const string concMemArrayStr="conc-mem-array";
    const string concMemArrowStr="conc-mem-arrow";
    const string concMemVarStr="conc-mem-var";
    const string concAtomicStr="conc-atomic";
    const string concMemAllocStr="conc-mem-alloc";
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
                if (this->SeenNodes.insert(pUnary).second) {
                    this->isModified = true;
                    this->handleDeclRefExpr(pUnary, jp);
                }
            }
        } else if (bindStr.find(derefMemberString) != string::npos) {
            auto *pMemberExpr = const_cast<clang::MemberExpr *>(Result.Nodes.getNodeAs<clang::MemberExpr>(bindStr));
            if (pMemberExpr) {
                if (this->SeenNodes.insert(pMemberExpr).second) {
                    this->isModified = true;
                    this->handleMemberExpr(*pMemberExpr, jp);
                }
            }
        } else if (bindStr.find(derefArrayString) != string::npos) {
            auto *pArrayExpr = const_cast<clang::ArraySubscriptExpr *>(Result.Nodes.getNodeAs<clang::ArraySubscriptExpr>(
                    bindStr));
            if (pArrayExpr) {
                // A subscript matches BOTH the ud(arraySubscriptExpr()) events
                // and the deref-array event; they are different monitors and
                // must BOTH be woven. SeenNodes is shared with the ud path,
                // which claims the node first — track deref claims separately.
                if (this->SeenDerefNodes.insert(pArrayExpr).second) {
                    this->isModified = true;
                    this->handleArrayExpr(*pArrayExpr, jp);
                }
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
        // === Concurrent monitoring handlers ===
        } else if (bindStr.find(concMutexStr) != string::npos) {
            auto *pCallExpr = const_cast<clang::CallExpr *>(Result.Nodes.getNodeAs<clang::CallExpr>(bindStr));
            if (pCallExpr) {
                this->isModified = true;
                this->handleConcMutex(*pCallExpr);
            }
        } else if (bindStr.find(concGuardStr) != string::npos) {
            auto *pVarDecl = const_cast<clang::VarDecl *>(Result.Nodes.getNodeAs<clang::VarDecl>(bindStr));
            if (pVarDecl) {
                this->isModified = true;
                this->handleConcGuard(*pVarDecl);
            }
        } else if (bindStr.find(concCondCVStr) != string::npos) {
            auto *pCallExpr = const_cast<clang::CallExpr *>(Result.Nodes.getNodeAs<clang::CallExpr>(bindStr));
            if (pCallExpr) {
                this->isModified = true;
                this->handleConcCondCV(*pCallExpr);
            }
        } else if (bindStr.find(concPthreadMutexStr) != string::npos) {
            auto *pCallExpr = const_cast<clang::CallExpr *>(Result.Nodes.getNodeAs<clang::CallExpr>(bindStr));
            if (pCallExpr) {
                this->isModified = true;
                this->handleConcPthreadMutex(*pCallExpr);
            }
        } else if (bindStr.find(concPthreadCondStr) != string::npos) {
            auto *pCallExpr = const_cast<clang::CallExpr *>(Result.Nodes.getNodeAs<clang::CallExpr>(bindStr));
            if (pCallExpr) {
                this->isModified = true;
                this->handleConcPthreadCond(*pCallExpr);
            }
        } else if (bindStr.find(concPthreadThreadStr) != string::npos) {
            auto *pCallExpr = const_cast<clang::CallExpr *>(Result.Nodes.getNodeAs<clang::CallExpr>(bindStr));
            if (pCallExpr) {
                this->isModified = true;
                this->handleConcPthreadThread(*pCallExpr);
            }
        } else if (bindStr.find(concMemDerefStr) != string::npos) {
            auto *pUnaryOp = const_cast<clang::UnaryOperator *>(Result.Nodes.getNodeAs<clang::UnaryOperator>(bindStr));
            if (pUnaryOp) {
                if (this->SeenNodes.insert(pUnaryOp).second) {
                    this->isModified = true;
                    this->handleConcMemDeref(*pUnaryOp);
                }
            }
        } else if (bindStr.find(concMemArrayStr) != string::npos) {
            auto *pArrayExpr = const_cast<clang::ArraySubscriptExpr *>(Result.Nodes.getNodeAs<clang::ArraySubscriptExpr>(bindStr));
            if (pArrayExpr) {
                // Skip if this exact node has already been instrumented - prevents
                // duplicate wrapping when the same decl is re-traversed.
                if (this->SeenNodes.insert(pArrayExpr).second) {
                    this->isModified = true;
                    this->handleConcMemArray(*pArrayExpr);
                }
            }
        } else if (bindStr.find(concMemArrowStr) != string::npos) {
            auto *pMemberExpr = const_cast<clang::MemberExpr *>(Result.Nodes.getNodeAs<clang::MemberExpr>(bindStr));
            if (pMemberExpr) {
                if (this->SeenNodes.insert(pMemberExpr).second) {
                    this->isModified = true;
                    this->handleConcMemArrow(*pMemberExpr);
                }
            }
        } else if (bindStr.find(concMemVarStr) != string::npos) {
            auto *pDeclRefExpr = const_cast<clang::DeclRefExpr *>(Result.Nodes.getNodeAs<clang::DeclRefExpr>(bindStr));
            if (pDeclRefExpr) {
                if (this->SeenNodes.insert(pDeclRefExpr).second) {
                    this->isModified = true;
                    this->handleConcMemVar(*pDeclRefExpr);
                }
            }
        } else if (bindStr.find(concAtomicStr) != string::npos) {
            auto *pCall = const_cast<clang::CallExpr *>(Result.Nodes.getNodeAs<clang::CallExpr>(bindStr));
            if (pCall && pCall->getDirectCallee()) {
                std::string name = pCall->getDirectCallee()->getNameAsString();
                // __sync_* builtins are rewritten to __sync_*_N (N=sizeof(T)); strip it.
                if (name.rfind("__sync_", 0) == 0) {
                    auto pos = name.find_last_of('_');
                    if (pos != std::string::npos) {
                        std::string suffix = name.substr(pos + 1);
                        bool dig = !suffix.empty();
                        for (char c : suffix) if (c < '0' || c > '9') { dig = false; break; }
                        if (dig) name = name.substr(0, pos);
                    }
                }
                static const std::set<std::string> atomicBuiltins = {
                    "__sync_val_compare_and_swap", "__sync_bool_compare_and_swap",
                    "__sync_fetch_and_add", "__sync_fetch_and_sub", "__sync_fetch_and_or",
                    "__sync_fetch_and_and", "__sync_fetch_and_xor", "__sync_fetch_and_nand",
                    "__sync_add_and_fetch", "__sync_sub_and_fetch", "__sync_or_and_fetch",
                    "__sync_and_and_fetch", "__sync_xor_and_fetch", "__sync_nand_and_fetch",
                    "__sync_lock_test_and_set", "__sync_lock_release",
                    "__atomic_compare_exchange_n", "__atomic_compare_exchange",
                    "__atomic_exchange_n", "__atomic_exchange",
                    "__atomic_fetch_add", "__atomic_fetch_sub", "__atomic_fetch_and",
                    "__atomic_fetch_or", "__atomic_fetch_xor", "__atomic_fetch_nand",
                    "__atomic_load_n", "__atomic_load", "__atomic_store_n", "__atomic_store"
                };
                if (atomicBuiltins.count(name)) {
                    // Accept the main file and headers in the main file's directory
                    // (project .inl/.h carry spinlock builtins; system headers must
                    // stay excluded). The matcher itself no longer restricts location.
                    bool locOK = false;
                    {
                        clang::SourceManager &SM = Ctx.getSourceManager();
                        clang::FileID expFID = SM.getFileID(SM.getExpansionLoc(pCall->getBeginLoc()));
                        if (expFID == SM.getMainFileID()) {
                            locOK = true;
                        } else {
                            const auto *expFE = SM.getFileEntryForID(expFID);
                            const auto *mainFE = SM.getFileEntryForID(SM.getMainFileID());
                            if (expFE && mainFE) {
                                // Normalize both names to absolute paths first: the main
                                // file may be "wb_object_pool.c" (parent "") while the
                                // header resolves to "./wb_spin_lock.inl" (parent ".").
                                llvm::SmallString<256> expP(expFE->getName());
                                llvm::SmallString<256> mainP(mainFE->getName());
                                llvm::sys::path::remove_dots(expP, /*remove_dot_dot=*/true);
                                llvm::sys::path::remove_dots(mainP, /*remove_dot_dot=*/true);
                                if (llvm::sys::path::is_relative(expP))
                                    llvm::sys::fs::make_absolute(expP);
                                if (llvm::sys::path::is_relative(mainP))
                                    llvm::sys::fs::make_absolute(mainP);
                                llvm::StringRef expDir = llvm::sys::path::parent_path(expP);
                                llvm::StringRef mainDir = llvm::sys::path::parent_path(mainP);
                                locOK = !expDir.empty() && expDir == mainDir;
                            }
                        }
                    }
                    if (locOK && this->SeenNodes.insert(pCall).second) {
                        this->isModified = true;
                        // Spinlock primitives get lock-like modeling (H+P propagation);
                        // RMW CAS/fetch_* stay pure WCP to keep lost-update defects detectable.
                        this->handleConcAtomic(*pCall, name);
                    }
                }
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
        this->astTransform = new CXXAstTransform(CI.getSema(), rvcheaderPath, Ctx, CI,this->syncModel,this->concurrentMode,this->monitorPrefix,this->deadlockMode,this->dataraceMode);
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
    if (isInLoopHeader(unaryOperator))
        return;
    // Operand of & never dereferences: no access event belongs there
    // (and weaving there crashes CodeGen CGExpr.cpp:2894).
    if (isInAddrOf(unaryOperator))
        return;
    if (referencesOwnDeclStmt(unaryOperator))
        return;
    if (isInUnevaluatedContext(unaryOperator))
        return;
    // ERE filter check
    if (!checkFilter(jp, unaryOperator))
        return;
    // -frv-ikos: dynamic-array accesses via *p are loads/stores — exactly what
    // the buffer-overflow analysis checks. Skip derefs on proven-safe lines.
    if (isIkosSafeLine(unaryOperator))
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
    if (isInLoopHeader(&memberExpr))
        return;
    // Operand of & never dereferences: no access event belongs there.
    if (isInAddrOf(&memberExpr))
        return;
    if (referencesOwnDeclStmt(&memberExpr))
        return;
    if (isInUnevaluatedContext(&memberExpr))
        return;
    // ERE filter check
    if (!checkFilter(jp, &memberExpr))
        return;
    // -frv-ikos: skip member derefs (p->field) on lines IKOS proved in-bounds.
    if (isIkosSafeLine(&memberExpr))
        return;
    if(isa<FunctionDecl>(memberExpr.getMemberDecl()))
        return ;

    // Skip unevaluated contexts (sizeof/alignof/_Alignof/decltype/noexcept).
    // MemberExpr::isNonOdrUse() only carries the flag for static members, so
    // also check the base DeclRefExpr which Sema marks NOUR_Unevaluated
    // regardless of member kind. Reusing such a base as a DeclStmt initializer
    // trips CodeGen's assertion in EmitDeclRefLValue; semantically, the
    // expression isn't a runtime dereference anyway.
    if(memberExpr.isNonOdrUse()==NOUR_Unevaluated)
    {
        return;
    }
    if(auto *baseDRE = dyn_cast<DeclRefExpr>(memberExpr.getBase()->IgnoreCasts()))
    {
        if(baseDRE->isNonOdrUse()==NOUR_Unevaluated)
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

/// -frv-ikos: parse the IKOS JSON report emitted by the driver
/// (ikos -a=boa --format=json --status-filter=safe,error,warning) and collect
/// the (file, line) pairs whose buffer-overflow checks (kinds
/// BUFFER_OVERFLOW_GETS=21 / BUFFER_OVERFLOW=22) have status ok(0). Those are
/// the accesses IKOS PROVED in-bounds, so runtime checks there are redundant.
/// CheckKind/status numeric values mirror ikos/analyzer/python/ikos/enums.py.
void CXXCodeRefactorMatcher::loadIkosResult() {
    if (ikosResultPath.empty())
        return;  // feature off

    auto MB = MemoryBuffer::getFile(ikosResultPath);
    if (MB.getError()) {
        llvm::errs() << "ConcurrentRV: cannot read IKOS result " << ikosResultPath
                     << ", falling back to full instrumentation\n";
        return;
    }
    Expected<json::Value> Root = json::parse((*MB)->getBuffer());
    if (!Root) {
        llvm::errs() << "ConcurrentRV: failed to parse IKOS result " << ikosResultPath
                     << ", falling back to full instrumentation\n";
        return;
    }
    json::Object *Doc = Root->getAsObject();
    if (!Doc) {
        llvm::errs() << "ConcurrentRV: IKOS result is not a JSON object, "
                        "falling back to full instrumentation\n";
        return;
    }

    // file id -> UniqueID (device, inode). IKOS records absolute paths from
    // debug info; UniqueID matching makes path spelling irrelevant.
    std::map<int64_t, std::pair<uint64_t, uint64_t>> FileIDs;
    if (json::Array *Files = Doc->getArray("files")) {
        for (json::Value &F : *Files) {
            if (json::Object *Obj = F.getAsObject()) {
                auto Id = Obj->getInteger("id");
                auto Path = Obj->getString("path");
                if (!Id || !Path)
                    continue;
                llvm::sys::fs::UniqueID UID;
                std::error_code EC = llvm::sys::fs::getUniqueID(*Path, UID);
                if (EC)
                    continue;  // vanished temp file etc. — just not safe-known
                FileIDs[*Id] = {UID.getDevice(), UID.getFile()};
            }
        }
    }

    // statement id -> (file id, line)
    std::map<int64_t, std::pair<int64_t, unsigned>> Statements;
    if (json::Array *Stmts = Doc->getArray("statements")) {
        for (json::Value &S : *Stmts) {
            if (json::Object *Obj = S.getAsObject()) {
                auto Id = Obj->getInteger("id");
                auto FileId = Obj->getInteger("file_id");
                auto Line = Obj->getInteger("line");
                if (Id && FileId && Line)
                    Statements[*Id] = {*FileId, static_cast<unsigned>(*Line)};
            }
        }
    }

    if (json::Array *Reports = Doc->getArray("reports")) {
        for (json::Value &R : *Reports) {
            json::Object *Obj = R.getAsObject();
            if (!Obj)
                continue;
            auto Kind = Obj->getInteger("kind");
            auto Status = Obj->getInteger("status");
            auto StmtId = Obj->getInteger("statement_id");
            if (!Kind || !Status || !StmtId)
                continue;
            // only buffer-overflow checks (21=BUFFER_OVERFLOW_GETS, 22=BUFFER_OVERFLOW)
            // with status ok(0) count as proven safe
            if (*Kind != 21 && *Kind != 22)
                continue;
            if (*Status != 0)
                continue;
            auto It = Statements.find(*StmtId);
            if (It == Statements.end())
                continue;
            auto FileIt = FileIDs.find(It->second.first);
            if (FileIt == FileIDs.end())
                continue;
            ikosSafeFiles.insert(FileIt->second);
            ikosSafeLines.insert({FileIt->second.first, FileIt->second.second,
                                  It->second.second});
        }
    }
    llvm::errs() << "ConcurrentRV: IKOS result loaded — "
                 << ikosSafeLines.size() << " provably-safe line(s) will skip "
                 << "instrumentation\n";
}

/// -frv-ikos: does this expression sit on a line IKOS proved safe?
bool CXXCodeRefactorMatcher::isIkosSafeLine(clang::Expr *expr) {
    if (ikosResultPath.empty() || ikosSafeLines.empty())
        return false;
    clang::SourceManager &SM = Ctx.getSourceManager();
    clang::SourceLocation Begin = expr->getBeginLoc();
    // Resolve a macro-expanded location to its expansion site BEFORE the file
    // lookup. For an access that comes out of a macro, getFileID(begin) yields a
    // FileID for which getFileEntryForID() returns NULL (verified: entry=0 on
    // every macro site), so the UniqueID could never be computed and every
    // macro-expanded access was silently never pruned — on bzip2 that was 126
    // sites IKOS had proven safe and still instrumented.
    clang::FileID FID = SM.getFileID(SM.getExpansionLoc(Begin));
    if (FID.isInvalid())
        return false;
    if (const auto *Entry = SM.getFileEntryForID(FID)) {
        const llvm::sys::fs::UniqueID &UID = Entry->getUniqueID();
        // Use the PRESUMED line (where a macro is USED), not the spelling line
        // (where it is DEFINED). IKOS reads the line from DWARF and the location
        // string we hand the monitor is built with SourceLocation::printToString,
        // both reporting the expansion site — so only the presumed line matches.
        unsigned Line = SM.getPresumedLineNumber(Begin);
        return ikosSafeLines.count({UID.getDevice(), UID.getFile(), Line}) > 0;
    }
    return false;
}

void CXXCodeRefactorMatcher::handleArrayExpr(ArraySubscriptExpr &arrayExpr, JointPoint &jp) {
    if(isInTemplate(&arrayExpr))
        return;
    if (isInLoopHeader(&arrayExpr))
        return;
    if (isInUnevaluatedContext(&arrayExpr))
        return;
    if (referencesOwnDeclStmt(&arrayExpr))
        return;
    // ERE filter check
    if (!checkFilter(jp, &arrayExpr))
        return;
    // -frv-ikos: skip accesses IKOS proved in-bounds (redundant runtime check)
    if (isIkosSafeLine(&arrayExpr))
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
    // The _instrumentation.i dump below prints the whole (instrumented) TU via
    // StmtPrinter, which recurses on AST depth. On large, deeply-nested, heavily
    // instrumented functions (e.g. Phoenix MapReduceScheduler.c's reduce_worker
    // with -frv-datarace) this overflows the stack → SIGSEGV. The dump is a debug
    // artifact only (instrumentation is the in-memory AST mutation in run()).
    // Skip it unless explicitly enabled with -print.
    if (!this->printSource) return;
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
    // derefTypeList holds optional pointer-type filters for derefPointer. Two
    // real-world cases must count as "any pointer dereference" (wildcard):
    //   1. derefPointer(key) with a void* event param — the list gets filled
    //      with the binding NAME ("key") instead of a type, so the substring
    //      check below could never match a concrete "int *".
    //   2. an explicit "void *" entry — void* is the universal pointer type.
    // A concrete filter (e.g. "int *" for derefPointer(int* x)) still narrows
    // to that type. So: if no entry is a real pointer type (contains '*'),
    // treat as wildcard; otherwise void* matches all and other entries match
    // by substring.
    bool hasConcreteType = false;
    for (auto &t : derefTypeList)
        if (t.find('*') != string::npos) { hasConcreteType = true; break; }
    if (!hasConcreteType)
        return true;
    vector <string> ::iterator i;
    for(i=derefTypeList.begin();i!=derefTypeList.end();i++)
    {
        if((*i).find("void")!=string::npos)
            return true;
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
/// True if stmt is the operand of an address-of (&). Taking an address never
/// dereferences memory, so weaving a deref/access event there is semantically
/// wrong AND the rewoven temp decls split from uses across the call argument,
/// tripping "DeclRefExpr for Decl not entered in LocalDeclMap"
/// (CGExpr.cpp:2894, redis module.c `zslValueLteMax(score,&key->u.zset.rs)`).
bool CXXCodeRefactorMatcher::isInAddrOf(clang::Stmt *s) {
    if (!s) return false;
    auto parents = astTransform->asContext.getParents(*s);
    if (parents.empty()) return false;
    if (auto *UO = parents[0].get<clang::UnaryOperator>())
        if (UO->getOpcode() == clang::UO_AddrOf)
            return true;
    return false;
}

/// True if the matched access references a variable declared by the very
/// DeclStmt that contains the match — e.g. the second declarator of
/// `zskiplistNode *ln = ..., *next = ln->level[0].forward;`. Weaving places
/// the capture statements before that whole DeclStmt, so the reference
/// becomes use-before-declaration in emitted IR and CodeGen dies with
/// "DeclRefExpr for Decl not entered in LocalDeclMap" (CGExpr.cpp:2894,
/// redis module.c RM_ZsetRangeNext). Skip such matches.
bool CXXCodeRefactorMatcher::referencesOwnDeclStmt(clang::Stmt *s) {
    if (!s) return false;
    std::set<const clang::VarDecl *> Refs;
    std::function<void(clang::Stmt *)> Walk = [&](clang::Stmt *N) {
        if (!N) return;
        if (auto *DRE = llvm::dyn_cast<clang::DeclRefExpr>(N))
            if (auto *VD = llvm::dyn_cast<clang::VarDecl>(DRE->getDecl()))
                Refs.insert(VD);
        for (clang::Stmt *C : N->children()) Walk(C);
    };
    Walk(s);
    if (Refs.empty()) return false;
    // 通用向上游走：Stmt → (init 的父是 VarDecl) → DeclStmt，跨 Decl 边界。
    llvm::Optional<clang::DynTypedNode> Cur =
        clang::DynTypedNode::create(*s);
    while (Cur) {
        auto parents = astTransform->asContext.getParents(*Cur);
        if (parents.empty())
            return false;
        clang::DynTypedNode Up = parents[0];
        if (auto *DS = Up.get<clang::DeclStmt>()) {
            for (clang::Decl *D : DS->decls())
                if (auto *VD = llvm::dyn_cast<clang::VarDecl>(D))
                    if (Refs.count(VD))
                        return true;
            return false;
        }
        if (Up.get<clang::CompoundStmt>() || Up.get<clang::FunctionDecl>())
            return false;
        Cur = Up;
    }
    return false;
}

bool CXXCodeRefactorMatcher::isInLoopHeader(Stmt *s) {
    // Walk parents from s upward. If we reach a ForStmt/WhileStmt/DoStmt with
    // `child` being one of its header children (init/cond/inc — NOT the body),
    // s is in a loop header. Reaching a CompoundStmt means we are in a body.
    if (!s) return false;
    const Stmt *child = s;
    const Stmt *cur = s;
    std::set<const void *> visited;
    while (true) {
        if (!visited.insert(static_cast<const void *>(cur)).second)
            return false;  // cycle in parent map
        auto parents = astTransform->asContext.getParents(*cur);
        if (parents.empty()) return false;
        const Stmt *ps = parents[0].get<Stmt>();
        if (!ps) return false;  // hit a Decl (e.g. FunctionDecl) — not in a header
        if (auto *F = dyn_cast<ForStmt>(ps)) {
            if (child == F->getInit() || child == F->getCond() || child == F->getInc())
                return true;
            if (child == F->getBody()) return false;
        }
        if (auto *W = dyn_cast<WhileStmt>(ps)) {
            if (child == W->getCond()) return true;
            if (child == W->getBody()) return false;
        }
        if (auto *D = dyn_cast<DoStmt>(ps)) {
            if (child == D->getCond()) return true;
            if (child == D->getBody()) return false;
        }
        if (isa<CompoundStmt>(ps)) return false;  // entered a body block
        child = cur = ps;
    }
    return false;
}

bool CXXCodeRefactorMatcher::isInUnevaluatedContext(Stmt *s) {
    // Walk parents from s upward. Reaching a UnaryExprOrTypeTraitExpr
    // (sizeof/alignof/_Alignof) means s is inside its unevaluated operand;
    // reaching a CompoundStmt first means s is an ordinary evaluated statement.
    if (!s) return false;
    const Stmt *cur = s;
    std::set<const void *> visited;
    while (true) {
        if (!visited.insert(static_cast<const void *>(cur)).second)
            return false;
        auto parents = astTransform->asContext.getParents(*cur);
        if (parents.empty()) return false;
        const Stmt *ps = parents[0].get<Stmt>();
        if (!ps) return false;
        if (isa<UnaryExprOrTypeTraitExpr>(ps)) return true;
        if (isa<CompoundStmt>(ps)) return false;
        cur = ps;
    }
    return false;
}

bool CXXCodeRefactorMatcher::isInTemplate(Stmt *stmt)
{
    if (!stmt) return false;
    auto parents = astTransform->asContext.getParents(*stmt);
    if (parents.empty()) return false;
    auto parent = parents[0];
    auto parentDecl = parent.get<Decl>();
    auto parentStmt=parent.get<Stmt>();

    // Defensive guard: AST modifications (e.g. wrapping a for-body in a new
    // CompoundStmt) can leave the cached parent map in a stale/cyclic state
    // (getParents(X)[0] == X). Without this guard the walk below spins forever.
    std::set<const void *> visited;

    while (true)
    {
        const void *curNode = parentDecl ? (const void*)parentDecl : (const void*)parentStmt;
        if (curNode == nullptr) return false;
        if (!visited.insert(curNode).second) {
            // cycle detected in parent chain - bail out conservatively
            return false;
        }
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
    if(this->astTransform->retainStmts.empty() && !concurrentMode)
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
    // Loop headers (for init/cond/inc): weaving there splits the temp DeclStmt
    // from its use across the loop boundary and crashes CodeGen with
    // "DeclRefExpr for Decl not entered in LocalDeclMap" (CGExpr.cpp:2894,
    // redis server.c `for (int j = 0; c->subcommands[j].declared_name; j++)`).
    // The deref handlers already skip these; the ud() path must too.
    if (isInLoopHeader(&rtStmt))
        return;
    // Unevaluated operands (e.g. the sizeof((expr)?1:0) copy every assert()
    // macro expansion produces) are not real accesses: instrumenting them
    // reuses NOUR_Unevaluated DeclRefExprs in emitted code and trips the
    // EmitDeclRefLValue assertion in codegen (zopfli lz77.c:282 assert()).
    // handleArrayExpr already skips these; the ud() path must too.
    if (isInUnevaluatedContext(&rtStmt))
        return;
    if (referencesOwnDeclStmt(&rtStmt))
        return;
    // -frv-ikos: the ud() pointcut matches arbitrary user matchers (e.g.
    // arraySubscriptExpr() for access events). If the match is an array
    // subscript expression on a line IKOS proved in-bounds, the runtime check
    // is redundant — skip. Other Stmt kinds (calls, assignments...) are not
    // covered by the buffer-overflow analysis and always instrument.
    if (auto *ASE = dyn_cast<ArraySubscriptExpr>(&rtStmt)) {
        if (isIkosSafeLine(ASE))
            return;
    }
    BasePointcut basePointcut= getBaseFromJp(jp);
    this->astTransform->TransformUDStmt(&rtStmt,basePointcut,jp);
}

void CXXCodeRefactorMatcher::handleUDDecl(clang::Decl &decl,JointPoint &jp)
{
    BasePointcut basePointcut= getBaseFromJp(jp);
    this->astTransform->TransformUDDecl(&decl,basePointcut,jp);
}

//-----------------------------------------------------------------------------
// Concurrent monitoring handlers
//-----------------------------------------------------------------------------

static std::string getConcurrentOpName(const clang::CallExpr &CE) {
    auto *callee = CE.getDirectCallee();
    if (!callee) return "";
    std::string name = callee->getNameAsString();
    // Map function names to operation types
    if (name == "lock" || name == "pthread_mutex_lock") return "lock";
    if (name == "unlock" || name == "pthread_mutex_unlock") return "unlock";
    if (name == "try_lock" || name == "pthread_mutex_trylock") return "lock";
    if (name == "wait" || name == "pthread_cond_wait" || name == "pthread_cond_timedwait") return "wait";
    if (name == "notify_one" || name == "notify_all" ||
        name == "pthread_cond_signal" || name == "pthread_cond_broadcast") return "signal";
    return "";
}

void CXXCodeRefactorMatcher::handleConcMutex(clang::CallExpr &callExpr)
{
    if(isInTemplate(&callExpr))
        return;
    std::string opName = getConcurrentOpName(callExpr);
    if (opName.empty()) return;
    this->astTransform->TransformConcurrentSync(&callExpr, opName);
}

void CXXCodeRefactorMatcher::handleConcGuard(clang::VarDecl &varDecl)
{
    // lock_guard/unique_lock → lock event
    this->astTransform->TransformConcurrentGuardDecl(&varDecl);
}

void CXXCodeRefactorMatcher::handleConcCondCV(clang::CallExpr &callExpr)
{
    if(isInTemplate(&callExpr))
        return;
    std::string opName = getConcurrentOpName(callExpr);
    if (opName.empty()) return;
    this->astTransform->TransformConcurrentSync(&callExpr, opName);
}

void CXXCodeRefactorMatcher::handleConcPthreadMutex(clang::CallExpr &callExpr)
{
    if(isInTemplate(&callExpr))
        return;
    std::string opName = getConcurrentOpName(callExpr);
    if (opName.empty()) return;
    this->astTransform->TransformConcurrentSync(&callExpr, opName);
}

void CXXCodeRefactorMatcher::handleConcPthreadCond(clang::CallExpr &callExpr)
{
    if(isInTemplate(&callExpr))
        return;
    std::string opName = getConcurrentOpName(callExpr);
    if (opName.empty()) return;
    this->astTransform->TransformConcurrentSync(&callExpr, opName);
}

void CXXCodeRefactorMatcher::handleConcPthreadThread(clang::CallExpr &callExpr)
{
    if(isInTemplate(&callExpr))
        return;
    auto *callee = callExpr.getDirectCallee();
    if (!callee) return;
    std::string name = callee->getNameAsString();
    std::string opType;
    if (name == "pthread_create") opType = "create";
    else if (name == "pthread_join") opType = "join";
    else return;
    this->astTransform->TransformConcurrentThread(&callExpr, opType);
}


/* Recursively check if any DeclRefExpr in the subtree is marked
 * NOUR_Unevaluated (inside sizeof/alignof). Used by deref/array/arrow
 * guards to catch multi-level indirection like sizeof(**data). */
static bool subContainsUnevaluatedDRE(const clang::Expr *E) {
    if (!E) return false;
    if (const auto *dre = llvm::dyn_cast<clang::DeclRefExpr>(E))
        if (dre->isNonOdrUse() == clang::NOUR_Unevaluated) return true;
    for (const auto *Child : E->children())
        if (const auto *CE = llvm::dyn_cast_or_null<clang::Expr>(Child))
            if (subContainsUnevaluatedDRE(CE)) return true;
    return false;
}

void CXXCodeRefactorMatcher::handleConcMemDeref(clang::UnaryOperator &unaryOp)
{
    if (isArgumentOfAtomicCall(&unaryOp)) return;
    // Skip unevaluated contexts (sizeof/alignof/_Alignof/decltype/noexcept):
    // the operand DeclRefExpr is marked NOUR_Unevaluated, and reusing it as
    // the address-of expression trips CodeGen's assertion in EmitDeclRefLValue.
    // Semantically these contexts don't dereference at runtime anyway.
    if (auto *sub = unaryOp.getSubExpr()->IgnoreCasts()) {
        if (auto *dre = dyn_cast<DeclRefExpr>(sub)) {
            if (dre->isNonOdrUse() == NOUR_Unevaluated) return;
        }
        if (auto *me = dyn_cast<MemberExpr>(sub)) {
            if (auto *baseDRE = dyn_cast<DeclRefExpr>(me->getBase()->IgnoreCasts()))
                if (baseDRE->isNonOdrUse() == NOUR_Unevaluated) return;
        }
        /* [FIX sizeof(**data) crash] For double-deref `**data` inside sizeof:
         * the outer deref's sub is another UnaryOperator(Deref), not a
         * DeclRefExpr or MemberExpr — the guards above miss it. Recursively
         * search the whole sub-tree for ANY unevaluated DeclRefExpr. */
        if (subContainsUnevaluatedDRE(sub)) return;
    }
    this->astTransform->TransformConcurrentMemAccess(&unaryOp, /*generateDref=*/true);
}

void CXXCodeRefactorMatcher::handleConcMemArray(clang::ArraySubscriptExpr &arrayExpr)
{
    // -frv-ikos: skip accesses IKOS proved in-bounds (redundant runtime check)
    if (isIkosSafeLine(&arrayExpr))
        return;
    if (isArgumentOfAtomicCall(&arrayExpr)) return;
    // Skip unevaluated contexts (sizeof/alignof/...). The array's base may be
    // a MemberExpr/DeclRefExpr marked NOUR_Unevaluated; reusing it triggers
    // CodeGen's assertion. Walk down to the inner pointer expression.
    Expr *base = arrayExpr.getBase()->IgnoreCasts();
    while (base && (isa<MemberExpr>(base) || isa<ArraySubscriptExpr>(base) ||
                    isa<UnaryOperator>(base))) {
        if (auto *me = dyn_cast<MemberExpr>(base))
            base = me->getBase()->IgnoreCasts();
        else if (auto *as = dyn_cast<ArraySubscriptExpr>(base))
            base = as->getBase()->IgnoreCasts();
        else if (auto *uo = dyn_cast<UnaryOperator>(base))
            base = uo->getSubExpr()->IgnoreCasts();
    }
    if (auto *dre = dyn_cast_or_null<DeclRefExpr>(base)) {
        if (dre->isNonOdrUse() == NOUR_Unevaluated) return;
    }

    this->astTransform->TransformConcurrentMemAccess(&arrayExpr, /*generateDref=*/true);
}

void CXXCodeRefactorMatcher::handleConcMemArrow(clang::MemberExpr &memberExpr)
{
    if (isArgumentOfAtomicCall(&memberExpr)) return;
    // Skip member expressions that refer to functions (e.g. ptr->method()).
    // TransformConcurrentMemAccess takes the address of the matched expression
    // and casts it to void*; for a (virtual) member function the resulting
    // pointer-to-member-function type cannot be lowered by clang's codegen,
    // which crashes in ConvertTypeForMem. Mirrors the guard already present
    // in handleMemberExpr above.
    if (isa<FunctionDecl>(memberExpr.getMemberDecl()))
        return;
    // Skip unevaluated contexts (sizeof/alignof/_Alignof/decltype/noexcept):
    // MemberExpr::isNonOdrUse() only carries the bit for static members, so
    // also check the base DeclRefExpr which Sema marks NOUR_Unevaluated
    // regardless. The address-of inserted by TransformConcurrentMemAccess
    // reuses this DRE and would trip CodeGen's EmitDeclRefLValue assertion;
    // semantically, sizeof(u->field) is not a runtime access either.
    if (memberExpr.isNonOdrUse() == NOUR_Unevaluated)
        return;
    if (auto *baseDRE = dyn_cast<DeclRefExpr>(memberExpr.getBase()->IgnoreCasts())) {
        if (baseDRE->isNonOdrUse() == NOUR_Unevaluated)
            return;
    }
    this->astTransform->TransformConcurrentMemAccess(&memberExpr, /*generateDref=*/true);
}

void CXXCodeRefactorMatcher::handleConcMemVar(clang::DeclRefExpr &declRefExpr)
{
    if (isArgumentOfAtomicCall(&declRefExpr)) return;
    // Skip DeclRefExpr that is a direct operand of (possibly through implicit casts):
    //   - UnaryOperator(*) → already handled by conc-mem-deref
    //   - UnaryOperator(&) → taking address, not a memory access
    //   - ArraySubscriptExpr (as base) → already handled by conc-mem-array
    //   - MemberExpr(arrow) → already handled by conc-mem-arrow
    // The base of an array subscript is normally wrapped in an ImplicitCastExpr
    // (ArrayToPointerDecay), and operands may carry other implicit casts (e.g.
    // LValueToRValue). The previous code only inspected the immediate parent, so
    // for `arr[i]` the inner `arr` DeclRefExpr had an ImplicitCastExpr parent and
    // this guard failed to skip it — producing a spurious duplicate event on
    // `&arr` (== &arr[0]) on top of the correct `&arr[i]` from conc-mem-array.
    // Walk up through implicit casts to find the real semantic parent.

    // Skip unevaluated contexts (sizeof/alignof/...): the DRE is marked
    // NOUR_Unevaluated and emitting it as an address-of operand trips CodeGen.
    if (declRefExpr.isNonOdrUse() == NOUR_Unevaluated)
        return;

    auto curParents = Ctx.getParents(declRefExpr);
    while (!curParents.empty()) {
        const auto &parent = curParents[0];
        if (parent.get<clang::ImplicitCastExpr>()) {
            curParents = Ctx.getParents(parent);
            continue;
        }
        if (auto *uo = parent.get<clang::UnaryOperator>()) {
            if (uo->getOpcode() == clang::UO_Deref || uo->getOpcode() == clang::UO_AddrOf)
                return;
        }
        if (parent.get<clang::ArraySubscriptExpr>())
            return;
        if (auto *me = parent.get<clang::MemberExpr>()) {
            if (me->isArrow())
                return;
        }
        break;
    }
    this->astTransform->TransformConcurrentMemAccess(&declRefExpr);
}

void CXXCodeRefactorMatcher::handleConcMemAlloc(clang::CallExpr &callExpr)
{
    if(isInTemplate(&callExpr))
        return;
    this->astTransform->TransformMemAlloc(&callExpr);
}

void CXXCodeRefactorMatcher::handleConcAtomic(clang::CallExpr &callExpr, const std::string &builtinName)
{
    if(isInTemplate(&callExpr))
        return;
    this->astTransform->TransformConcurrentAtomic(&callExpr, builtinName);
}

bool CXXCodeRefactorMatcher::isArgumentOfAtomicCall(clang::Stmt *stmt) {
    if (!stmt) return false;
    auto curParents = Ctx.getParents(*stmt);
    while (!curParents.empty()) {
        const auto &parent = curParents[0];
        if (parent.get<clang::ImplicitCastExpr>()) {
            curParents = Ctx.getParents(parent);
            continue;
        }
        if (auto *uo = parent.get<clang::UnaryOperator>()) {
            if (uo->getOpcode() == clang::UO_AddrOf) {
                curParents = Ctx.getParents(parent);
                continue;
            }
        }
        if (auto *ce = parent.get<clang::CallExpr>()) {
            auto *callee = ce->getDirectCallee();
            if (callee) {
                std::string name = callee->getNameAsString();
                if (name.rfind("__sync_", 0) == 0) {
                    auto pos = name.find_last_of('_');
                    if (pos != std::string::npos) {
                        std::string suffix = name.substr(pos + 1);
                        bool dig = !suffix.empty();
                        for (char c : suffix) if (c < '0' || c > '9') { dig = false; break; }
                        if (dig) name = name.substr(0, pos);
                    }
                }
                static const std::set<std::string> atomicBuiltins = {
                    "__sync_val_compare_and_swap", "__sync_bool_compare_and_swap",
                    "__sync_fetch_and_add", "__sync_fetch_and_sub", "__sync_fetch_and_or",
                    "__sync_fetch_and_and", "__sync_fetch_and_xor", "__sync_fetch_and_nand",
                    "__sync_add_and_fetch", "__sync_sub_and_fetch", "__sync_or_and_fetch",
                    "__sync_and_and_fetch", "__sync_xor_and_fetch", "__sync_nand_and_fetch",
                    "__sync_lock_test_and_set", "__sync_lock_release",
                    "__atomic_compare_exchange_n", "__atomic_compare_exchange",
                    "__atomic_exchange_n", "__atomic_exchange",
                    "__atomic_fetch_add", "__atomic_fetch_sub", "__atomic_fetch_and",
                    "__atomic_fetch_or", "__atomic_fetch_xor", "__atomic_fetch_nand",
                    "__atomic_load_n", "__atomic_load", "__atomic_store_n", "__atomic_store"
                };
                if (atomicBuiltins.count(name))
                    return true;
            }
        }
        break;
    }
    return false;
}

//-----------------------------------------------------------------------------
// ERE Filter implementation
//-----------------------------------------------------------------------------

std::string CXXCodeRefactorMatcher::getVarNameFromExpr(clang::Expr *expr) {
    if (!expr) return "";
    expr = expr->IgnoreParenImpCasts();
    if (auto *DRE = dyn_cast<DeclRefExpr>(expr)) {
        return DRE->getNameInfo().getAsString();
    }
    if (auto *UO = dyn_cast<UnaryOperator>(expr)) {
        if (UO->getOpcode() == UO_Deref)
            return getVarNameFromExpr(UO->getSubExpr());
    }
    if (auto *ME = dyn_cast<MemberExpr>(expr)) {
        return getVarNameFromExpr(ME->getBase());
    }
    if (auto *ASE = dyn_cast<ArraySubscriptExpr>(expr)) {
        return getVarNameFromExpr(ASE->getBase());
    }
    return "";
}

bool CXXCodeRefactorMatcher::collectDeleteVars(clang::Stmt *stmt, std::set<std::string> &deleteVars) {
    if (!stmt) return true;
    bool hasDelete = false;
    // Check if this is a CXXDeleteExpr
    if (auto *DE = dyn_cast<CXXDeleteExpr>(stmt)) {
        auto *arg = DE->getArgument();
        if (arg) {
            std::string varName = getVarNameFromExpr(arg->IgnoreParenImpCasts());
            if (!varName.empty()) {
                deleteVars.insert(varName);
            } else {
                // If we can't determine the variable, conservatively track "*"
                deleteVars.insert("*");
            }
        }
        hasDelete = true;
    }
    // Recurse into children
    for (auto it = stmt->child_begin(); it != stmt->child_end(); ++it) {
        if (*it) {
            if (collectDeleteVars(*it, deleteVars))
                hasDelete = true;
        }
    }
    return hasDelete;
}

bool CXXCodeRefactorMatcher::checkMayReachDelete(clang::Stmt *funcBody, clang::Expr *derefExpr) {
    if (!funcBody) return true; // conservative: no function body → instrument
    // Collect all delete expressions in the function
    std::set<std::string> deleteVars;
    bool hasDelete = collectDeleteVars(funcBody, deleteVars);
    // If no delete in function at all, filter passes (skip instrumentation)
    if (!hasDelete) return false;
    // Get the variable being dereferenced
    std::string derefVar = getVarNameFromExpr(derefExpr->IgnoreParenImpCasts());
    // If we can't determine the variable, conservatively instrument
    if (derefVar.empty()) return true;
    // Check if the deref variable matches any delete variable
    // Wildcard "*" means some delete has unknown target → be conservative
    if (deleteVars.count("*") > 0) return true;
    if (deleteVars.count(derefVar) > 0) return true;
    // No matching delete for this variable → can skip instrumentation
    return false;
}

bool CXXCodeRefactorMatcher::checkFilter(JointPoint &jp, clang::Stmt *matchedStmt) {
    if (!jp.hasFilter()) return true; // no filter → always instrument

    // Ensure astTransform is initialized
    if (!this->getInitializedFLag()) return true;

    FilterExpr filter = jp.getFilter();
    for (auto &atomPair : filter.getAtoms()) {
        auto &atom = atomPair.first;
        FilterFuncType func = atom.getFunc();
        // Only implement may_reach for now
        if (func == MAY_REACH_F) {
            // Find the enclosing function body
            clang::Stmt *funcBody = nullptr;
            auto parents = astTransform->asContext.getParents(*matchedStmt);
            // Walk up to find the FunctionDecl
            while (!parents.empty()) {
                if (auto *FD = parents[0].get<clang::FunctionDecl>()) {
                    funcBody = FD->getBody();
                    break;
                }
                if (auto *S = parents[0].get<clang::Stmt>()) {
                    parents = astTransform->asContext.getParents(*S);
                } else if (auto *D = parents[0].get<clang::Decl>()) {
                    parents = astTransform->asContext.getParents(*D);
                } else {
                    break;
                }
            }
            // For may_reach with delete: check if function has delete on same var
            if (funcBody) {
                // derefExpr: the expression being dereferenced
                clang::Expr *derefExpr = nullptr;
                if (auto *UO = dyn_cast<UnaryOperator>(matchedStmt)) {
                    derefExpr = UO->getSubExpr();
                } else if (auto *ME = dyn_cast<MemberExpr>(matchedStmt)) {
                    derefExpr = ME->getBase();
                } else if (auto *ASE = dyn_cast<ArraySubscriptExpr>(matchedStmt)) {
                    derefExpr = ASE->getBase();
                }
                if (!checkMayReachDelete(funcBody, derefExpr)) {
                    // Filter says: no delete reachable → skip
                    llvm::errs() << "[FILTER] Skipping instrumentation at "
                                 << matchedStmt->getBeginLoc().printToString(Ctx.getSourceManager())
                                 << " (no reachable delete)\n";
                    return false;
                }
            }
        } else if (func == MUST_REACH_F) {
            // For now, treat must_reach same as may_reach (conservative)
            // TODO: implement proper all-paths analysis
        }
        // MAY_HAVE / MUST_HAVE: future implementation
    }
    return true;
}