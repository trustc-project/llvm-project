//
// Created by sd on 2022/7/30.
//

//
// Created by sd on 2022/4/14.
//



#include "c/CodeRefactorMatcher.h"
#include "clang/Lex/HeaderSearchOptions.h"

using namespace llvm;
using namespace clang;
using namespace ast_matchers;


//-----------------------------------------------------------------------------
// CodeRefactorMatcher - implementation
//-----------------------------------------------------------------------------
/// this method is call when a ast node is matched
///
/// get the matched node and call transform method
void  CodeRefactorMatcher::run(const MatchFinder::MatchResult &Result) {
    if (!this->getInitializedFLag()) {
        this->initializeTransForm();
        //Ctx.getTranslationUnitDecl()->dump();
    }
    const string exeString = "execution";
    const string callString = "call";
    const string rtString = "rtstmt";
    const string derefUnaryString = "unary-deref";
    const string derefMemberString = "member-deref";
    const string derefArrayString = "array-deref";
    const string exitStmtString = "exit-endProgram";
    const string originRtString = "originRt-endProgram";
    const string callRtString = "calRt-endProgram";

    /// erase some specific attr in decl in mainFile to prevent incorrect decl::print
    const string alignvalueAttr = "alignvalueAttr";
    const string deprecatedAttr="deprecatedAttr";
    /// print() wrongly print the address of expr ast node instead of the value of expr
    /// we drop the attr to prevent compiling failed.
    auto *alignvalueAttrDecl = const_cast<clang::Decl *>(Result.Nodes.getNodeAs<clang::Decl>(
            alignvalueAttr));
    if (alignvalueAttrDecl && alignvalueAttrDecl->hasAttrs()) {
        auto attr=alignvalueAttrDecl->getAttr<AlignValueAttr>();
        alignvalueAttrDecl->dropAttr<AlignValueAttr>();
        return;
    }
    /// print() wrongly print the content of string in deprecatedAttr
    /// we chosed a fixed content to replace original.
    auto *deprecatedAttrDecl = const_cast<clang::Decl *>(Result.Nodes.getNodeAs<clang::Decl>(
            deprecatedAttr));
    if (deprecatedAttrDecl && deprecatedAttrDecl->hasAttrs()) {
        auto attr=deprecatedAttrDecl->getAttr<DeprecatedAttr>();
        attr->setMessage(Ctx,"This method is deprecated!");
        return;
    }

    JointPoint jp;
    vector<string>::iterator it;
    for (it = bindList.begin(); it != bindList.end(); it++) {
        auto bindStr = (*it);
        // Dedicated memsafe instrumentation: fixed join points, no Env/JointPoint.
        if (bindStr == "memsafe-free-call" || bindStr == "memsafe-malloc-call") {
            auto *pCallExpr = const_cast<clang::CallExpr *>(Result.Nodes.getNodeAs<clang::CallExpr>(bindStr));
            if (pCallExpr) {
                this->isModified = true;
                if (bindStr == "memsafe-free-call")
                    this->astTransform->memsafeFree(pCallExpr);
                else
                    this->astTransform->memsafeMalloc(pCallExpr);
            }
            continue;
        }
        jp = this->env.getJpForBind(bindStr);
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
                handleCallExpr(*pCallExpr, jp);
            }
        } else if (bindStr.find(derefUnaryString) != string::npos) {
            auto *pDeclRefExpr = const_cast<clang::DeclRefExpr *>(Result.Nodes.getNodeAs<clang::DeclRefExpr>(bindStr));
            if (pDeclRefExpr) {
                //pDeclRefExpr->dump();
                this->isModified = true;
                auto unary = const_cast<clang::UnaryOperator *>(Result.Nodes.getNodeAs<clang::UnaryOperator>("unary"));
                this->handleDeclRefExpr(*pDeclRefExpr, jp, unary);
            }
        } else if (bindStr.find(derefMemberString) != string::npos) {
            auto *pMemberExpr = const_cast<clang::MemberExpr *>(Result.Nodes.getNodeAs<clang::MemberExpr>(bindStr));
            if (pMemberExpr) {
                this->isModified = true;
                //pMemberExpr->dump();
                this->handleMemberExpr(*pMemberExpr, jp);
            }
        } else if (bindStr.find(derefArrayString) != string::npos) {
            auto *pArrayExpr = const_cast<clang::ArraySubscriptExpr *>(Result.Nodes.getNodeAs<clang::ArraySubscriptExpr>(
                    bindStr));
            if (pArrayExpr) {
                //pArrayExpr->dump();
                this->isModified = true;
                this->handleArrayExpr(*pArrayExpr, jp);
            }
        } else if (bindStr.find(exitStmtString) != string::npos) {
            auto *pCallExpr = const_cast<clang::CallExpr *>(Result.Nodes.getNodeAs<clang::CallExpr>(bindStr));
            if (pCallExpr) {
                this->isModified = true;
                this->handleCallExpr(*pCallExpr, jp);
            }
        } else if (bindStr.find(originRtString) != string::npos) {
            auto *pReturnStmt = const_cast<clang::ReturnStmt *>(Result.Nodes.getNodeAs<clang::ReturnStmt>(bindStr));
            if (pReturnStmt) {
                this->isModified = true;
                handleReturnStmt(*pReturnStmt, jp);
            }
        } else if (bindStr.find(callRtString) != string::npos) {
            auto *pReturnstmt = const_cast<clang::ReturnStmt *> (Result.Nodes.getNodeAs<clang::ReturnStmt>(
                    bindStr));
            if (pReturnstmt) {
                this->isModified = true;
                this->handleReturnStmt(*pReturnstmt, jp);
            }
        }
    }
}

/// initialize the astTransform
void  CodeRefactorMatcher::initializeTransForm() {
    this->astTransform = new  AstTransform(CI.getSema(), rvcheaderPath, Ctx, CI);
    this->astTransform->setEnv(this->env);
    this->isInitialized= true;
}

//void CodeRefactorMatcher::setInsertHeadersFlag() {
//    this->isInsertHeaders = true;
//}

///// output the header info from ah file
//void CodeRefactorMatcher::insertHeaders() {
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
void  CodeRefactorMatcher::handleFuncDecl(clang::FunctionDecl &funcDecl, JointPoint &jp) {
    /// get the being handled basePointcut
    BasePointcut basePointcut= getBaseFromJp(jp);
    /// transform FuncDecl
    this->astTransform->TransformFuncDecl(&funcDecl, basePointcut, jp);
}

/// handle with  matched CallExpr
void
 CodeRefactorMatcher::handleCallExpr(clang::CallExpr &callExpr, JointPoint &jp) {
    /// get the being handled basePointcut
    BasePointcut basePointcut= getBaseFromJp(jp);
    ///transform CallExpr
    this->astTransform->TransformCallExpr(&callExpr, basePointcut, jp);
}


/// handle with DeclRefExpr matched deref pointcut
void
 CodeRefactorMatcher::handleDeclRefExpr(clang::DeclRefExpr &declRefExpr, JointPoint &jp,
                                          clang::UnaryOperator *unaryOperator) {

    if(declRefExpr.isNonOdrUse()==NOUR_Unevaluated)
    {
        return;
    }

    BasePointcut basePointcut= getBaseFromJp(jp);
    if(this->getDerefType().empty()&&!basePointcut.getFunc()->getIsEmpty())
    {
        for(auto param:basePointcut.getFunc()->getParamList())
        {
            this->addType2Deref(param.getVarType().getParamString());
        }
    }
    if(!this->checkTypeInDeref(declRefExpr.getType().getAsString()))
        return ;
    this->astTransform->TransformDeclRefExpr(&declRefExpr, basePointcut, jp, unaryOperator);
}

void  CodeRefactorMatcher::handleMemberExpr(clang::MemberExpr &memberExpr, JointPoint &jp) {
    if(memberExpr.isNonOdrUse()==NOUR_Unevaluated)
    {
        return;
    }
    BasePointcut basePointcut= getBaseFromJp(jp);
    if(this->getDerefType().empty()&&!basePointcut.getFunc()->getIsEmpty())
    {
        for(auto param:basePointcut.getFunc()->getParamList())
        {
            this->addType2Deref(param.getVarType().getParamString());
        }
    }
  if(!this->checkTypeInDeref(memberExpr.getBase()->getType().getAsString()))
    return ;
  this->astTransform->TransformMemberExpr(&memberExpr, basePointcut, jp);
}

void  CodeRefactorMatcher::handleArrayExpr(ArraySubscriptExpr &arrayExpr, JointPoint &jp) {
    auto declRefExpr=this->astTransform->getDeclRefFromMemberOrArray(&arrayExpr);
    if(declRefExpr)
        if(declRefExpr->isNonOdrUse()==NOUR_Unevaluated)
        {
            return;
        }
    BasePointcut basePointcut= getBaseFromJp(jp);
    if(this->getDerefType().empty()&&!basePointcut.getFunc()->getIsEmpty())
    {
        for(auto param:basePointcut.getFunc()->getParamList())
        {
            this->addType2Deref(param.getVarType().getParamString());
        }
    }
    if(!this->checkTypeInDeref(arrayExpr.getBase()->getType().getAsString()))
        return ;
    this->astTransform->TransforArrayExpr(&arrayExpr, basePointcut, jp);
}

/// handle with matched ReturnStmt
void  CodeRefactorMatcher::handleReturnStmt(clang::ReturnStmt &rtStmt, JointPoint &jp) {
    BasePointcut basePointcut= getBaseFromJp(jp);
    astTransform->TransformReturnStmt(&rtStmt, basePointcut,jp);
}

std::string  CodeRefactorMatcher::getNewFileName() {
    return this->newFileName;
}

void  CodeRefactorMatcher::setEnv(const Env &pEnv) {
    this->env = pEnv;
    this->setRVCHeaderPath();
}

/// this method is called when every matched node is processed
/// output the modified ast to source "C" code or
/// output the unmodified source code
void  CodeRefactorMatcher::onEndOfTranslationUnit() {
   // auto flag=this->astTransform->importAspect();
   // Ctx.getTranslationUnitDecl()->dump();
//    if(!flag)
//    {
//        llvm::errs()<<"Import AspectUnit failed!"<<"\n";
//    }
    if(this->printSource)
        ;
    auto policy = new PrintingPolicy(Ctx.getLangOpts());
    /// wirte __RVC_*.h to output
    if(astTransform && this->astTransform->aspectUnit)
    {
        auto aspectUnit=this->astTransform->aspectUnit->getASTContext().getTranslationUnitDecl();
        aspectUnit->print(*outputFile, *policy, 0, true);
    }
    /// wirte pre compiled code to output
    auto translationUnit = Ctx.getTranslationUnitDecl();
    translationUnit->print(*outputFile, *policy, 0, true);
    outputFile->flush();

}

void  CodeRefactorMatcher::setNewFileName(const string &fName) {
    this->newFileName = fName;
}

//bool CodeRefactorMatcher::getInsertHeadersFlag() const {
//    return this->isInsertHeaders;
//}

bool  CodeRefactorMatcher::getInitializedFLag()const{
    return this->isInitialized;
}
/// set *_RVC.h path
void  CodeRefactorMatcher::setRVCHeaderPath() {
    if (aspectPath.find_last_of('/') != string::npos)
        this->rvcheaderPath =
                aspectPath.substr(0, aspectPath.find_last_of('/')) + "/__RVC_" + env.getAspect().getClassName() +
                "_Monitor.h";
    else
        this->rvcheaderPath = "__RVC_" + env.getAspect().getClassName() + "_Monitor.h";
}

BasePointcut  CodeRefactorMatcher::getBaseFromJp(JointPoint &jp) {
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
//
///// get origin headers from origin stream
//void CodeRefactorMatcher::setOriginHeaders() {
//    string tmp;
//    string originHeader;
//    bool flag = false;
//    for (auto it = CodeRefactorRewriter.getEditBuffer(Ctx.getSourceManager().getMainFileID()).begin();
//         it != CodeRefactorRewriter.getEditBuffer(Ctx.getSourceManager().getMainFileID()).end();
//         it++) {
//        if (*it == '#') {
//            auto itTmp = it;
//            for (int i = 0; i < 4; ++i) {
//                tmp += *(itTmp++);
//            }
//            if (tmp == "#inc") {
//                while (true) {
//                    if (*(itTmp) == '\n')
//                        break;
//                    if (*(itTmp) == ' ' || *(itTmp) == '>') {
//                        itTmp++;
//                        continue;
//                    }
//                    if (*(itTmp) == '<') {
//                        flag = true;
//                        itTmp++;
//                        continue;
//                    }
//                    if (*(itTmp) == '"') {
//                        flag = false;
//                        itTmp++;
//                        continue;
//                    }
//                    originHeader += *(itTmp);
//                    itTmp++;
//                }
//                if (flag) {
//                    this->originSystemHeaders.push_back(originHeader);
//                    flag - false;
//                } else
//                    this->originUserHeaders.push_back(originHeader);
//                originHeader = "";
//            }
//            tmp = "";
//        }
//    }
//}

///// get the headers of input file
//void CodeRefactorMatcher::setHeaders() {
//    vector<string> processedHeaders;
//    this->setOriginHeaders();
//    auto translationUnit = Ctx.getTranslationUnitDecl();
//    /// entries is a vector contains parent paths of system headers where are finded of input file
//    /// example : /usr/include
//    auto entries = CI.getPreprocessor().getHeaderSearchInfo().getHeaderSearchOpts().UserEntries;
//    /// add current path to entries
//    entries.push_back(*new clang::HeaderSearchOptions::Entry(".", clang::frontend::Quoted, 0, 1));
//    entries.push_back(
//            *new clang::HeaderSearchOptions::Entry(this->oldFileName.substr(0, this->oldFileName.find_last_of('/')),
//                                                   clang::frontend::Quoted, 0, 1));
//    auto filePath = this->oldFileName;
//    /// traverse the translateUnit and get the source file of each decl
//    /// add the file to headerList
//    for (auto it = translationUnit->decls_begin(); it != translationUnit->decls_end(); it++) {
//        if (!Ctx.getSourceManager().isInMainFile((*it)->getLocation())) {
//            auto spellSourceLoacation = Ctx.getSourceManager().getSpellingLoc((*it)->getLocation());
//            if (spellSourceLoacation.isValid()) {
//                auto headerPath = CI.getSourceManager().getBufferName(spellSourceLoacation).str();
//                auto charateristic = CI.getSourceManager().getFileCharacteristic(spellSourceLoacation);
//                string includeStr = "#include ";
//                bool flag = false;
//                if (std::find(processedHeaders.begin(), processedHeaders.end(), headerPath) !=
//                    processedHeaders.end())
//                    continue;
//                else
//                    processedHeaders.push_back(headerPath);
//                if (charateristic == 0 && headerPath != "<scratch space>") {
////                    /*for(auto originHeader:originUserHeaders)
////                    {
////                        if (headerPath.find(originHeader)!=string::npos)
////                        {
////                            includeStr = includeStr + "\"" + originHeader + "\"\n";
////                            originUserHeaders.erase(std::find(originUserHeaders.begin(), originUserHeaders.end(),originHeader));
////                            flag = true;
////                            break;
////                        }
////                    }*/
//
//                    for (auto entry: entries) {
//                        if (headerPath.substr(0, entry.Path.length()) == entry.Path) {
//                            includeStr = includeStr + "\"" + headerPath.substr(entry.Path.length() + 1) + "\"\n";
//                            flag = true;
//                            break;
//                        }
//                    }
//                } else {
//                    for (auto originHeader: originSystemHeaders) {
//                        if (headerPath.find(originHeader) != string::npos) {
//                            auto tmp = headerPath.substr(headerPath.length() - originHeader.length() - 1);
//                            if (tmp.find_first_of('/') != 0)
//                                continue;
//                            includeStr = includeStr + "<" + originHeader + ">\n";
//                            originSystemHeaders.erase(
//                                    std::find(originSystemHeaders.begin(), originSystemHeaders.end(), originHeader));
//                            flag = true;
//                            break;
//                        }
//                    }
//                }
//                if (flag) {
//                    flag = false;
//                    headerList.push_back(includeStr);
//                    includeStr = "#include ";
//                }
//            }
//        }
//    }
//}

vector<string>  CodeRefactorMatcher::getDerefType() {
    return this->derefTypeList;
}

void  CodeRefactorMatcher::addType2Deref(string type)
{
    this->derefTypeList.push_back(type);
}
bool   CodeRefactorMatcher::checkTypeInDeref(string type)
{
    vector <string> ::iterator i;
    i = find(derefTypeList.begin(), derefTypeList.end(),type);
    if (i == derefTypeList.end())
        return false;
    return true;

}