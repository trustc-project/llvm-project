//
// Created by xyc on 2022/4/5.
//

#ifndef TEST_ANLTR_POINTCUT_H
#define TEST_ANLTR_POINTCUT_H

#include<iostream>
#include <utility>
#include<vector>
#include<algorithm>
#include <cassert>
using namespace std;
typedef enum {
    CALL, EXECUTION, ARGS, RESULT, DEREF, END_PROGRAM, WITHIN,TARGET,EXPR,HOLDLOCK,COMPOUND, COMP_AND, COMP_OR, COMP_NOT, UNKNOWN_PC,ASSIGN,UD,ASTPOS
} PointcutType;
typedef enum {
    BEFORE, AFTER, AROUND, UNKNOWN_AD
} AdviceType;
typedef enum {
    VOID, INT, FLOAT, DOUBLE, CHAR, SHORT, ANY, UNKNOW_PA
} ParamType;

/// represent the type of variable
class VarType {
public:
    VarType() = default;

    VarType(string paramTypeString, bool isPtr) : isPtr(isPtr) {
        paramTypeString.erase(std::remove_if(paramTypeString.begin(), paramTypeString.end(), [](char c) {
            return (c == ' ');
        }), paramTypeString.end());
        if(isPtr)
        {
            string typeString=paramTypeString.substr(0,paramTypeString.find_first_of("*"));
            this->pointer=paramTypeString.substr(paramTypeString.find_first_of("*"));
            this->paramString = replaceSubStr(typeString,"string","basic_string<char>") + " "+pointer;
            this->paramType = converVarType(typeString);
        }else
        {
            this->paramString = replaceSubStr(paramTypeString,"string","basic_string<char>");
            this->paramType = converVarType( paramTypeString);
        }
    }
    string replaceSubStr(string resource_str, string sub_str, string new_str)
    {
        string::size_type pos = 0;
       if((pos = resource_str.find(sub_str)) != string::npos)   //替换所有指定子串
        {
            resource_str.replace(pos, sub_str.length(), new_str);
        }
        return resource_str;
    }
    string convertParamString(string paramString)
    {
        if(paramString.find("string")!=string::npos)
            return "std::basic_string<char>";
        else
            return paramString;
    }
    /// get the type of var from string
    static ParamType converVarType(const string &str) {
        if (str == "void") return VOID;
        if (str == "int") return INT;
        if (str == "float") return FLOAT;
        if (str == "double") return DOUBLE;
        if (str == "char") return CHAR;
        if (str == "short") return SHORT;
        if (str == "%") return ANY;
        return UNKNOW_PA;
    }

    void setPointer(string pPointer) {
        this->pointer = std::move(pPointer);
    }
    string getPointer()
    {
        if(isPtr)
            return pointer;
        return "";
    }
    string varToString() {
        string varString;
        if (paramType == VOID) varString = "void";
        else if (paramType == INT) varString = "int";
        else if (paramType == FLOAT) varString = "float";
        else if (paramType == DOUBLE) varString = "double";
        else if (paramType == CHAR) varString = "char";
        else if (paramType == SHORT) varString = "short";
        else if (paramType == ANY) varString = "%";
        if (isPtr)
            return varString + pointer;
        else
            return varString;
    }

    ParamType getParamType() {
        return this->paramType;
    }

    string getParamString() {
        return this->paramString;
    }

private:
    string paramString;
    ParamType paramType;
    bool isPtr;
    string pointer;
};

///represent the parameter info in advice
class Param {
public:
    explicit Param(VarType vt) : varType(std::move(vt)) {};

    Param(VarType vt, string name) : varType(std::move(vt)), varName(std::move(name)) {}

    string getVarName() {
        return this->varName;
    }

    string paramToString() {
        return varName;
    }

    VarType getVarType() {
        return this->varType;
    }

private:
    VarType varType;
    string varName;
};

/// represent the advice info in Ah file
class Advice {
public:
    Advice() = default;

    Advice(const string &adviceType, const vector<Param> &param_list) : paramList(param_list) {
        this->adviceType = convertAdviceType(adviceType);
        this->size = paramList.size();
    }

    static AdviceType convertAdviceType(const string &type) {
        if (type == "before") return BEFORE;
        else if (type == "after") return AFTER;
        else
            return AROUND;
    }

    string adviceTypeToString() {
        if (adviceType == BEFORE) return "before";
        else if (adviceType == AFTER) return "after";
        else
            return "around";
    }

    AdviceType getAdviceType() {
        return this->adviceType;
    }

    vector<Param> getParam() {
        return this->paramList;
    }

    Param getCorreParam(string varName)
    {
        for(auto& param:paramList)
        {
            if(param.getVarName()==varName)
                return param;
        }
        assert("Can not find the corresponding Parameter.");
        return paramList[0];
    }

private:
    AdviceType adviceType;
    /// contain parameters in advice
    vector<Param> paramList;
    int size;
};

/// describe the info of a func in advice

class   Func {
public:
    Func() {
        this->isEmpty = true;
    };

    explicit Func(const string &funcString, int type = 0) {
        this->isEmpty = false;
        if (type == 1)
            setExprString(funcString);
        else if(type == 2){
            setVarname(funcString);
        }
        else {

            auto lrIndex = funcString.find_first_of('(');
            auto rtIndexEnd = funcString.find_first_of(' ');
            string rtString;
            if (lrIndex != string::npos)
                rtString = funcString.substr(1, rtIndexEnd - 1);
            else {
                this->funcName = "none";
                this->setArgsFromString(funcString);
                return;
            }
            string noRtFuncString = funcString.substr(rtIndexEnd + 1);
            noRtFuncString.erase(std::remove_if(noRtFuncString.begin(), noRtFuncString.end(), [](char c) {
                return (c == '\"');
            }), noRtFuncString.end());
            if (noRtFuncString.find("new") != string::npos) {
                methodKeyWord = "new";
                noRtFuncString = noRtFuncString.substr(3 + 1);
                rtString = "%";
            } else if (noRtFuncString.find("delete") != string::npos) {
                methodKeyWord = "delete";
                noRtFuncString = noRtFuncString.substr(6 + 1);
                rtString = "%";
            }

            if (funcString.find_first_of("::") != string::npos&&noRtFuncString.find_first_of(' ')<noRtFuncString.find_first_of('(')) {
                this->declScope = noRtFuncString.substr(0, noRtFuncString.find_first_of(' '));
                if (declScope.find_last_of(":") != declScope.size() - 1)
                    declScope += "::";
                noRtFuncString = noRtFuncString.substr(noRtFuncString.find_first_of(' ') + 1);
            }
            if (funcString.find_first_of(".") != string::npos && funcString.find_first_of(".") < lrIndex) {
                this->ownerType = replaceSubStr(noRtFuncString.substr(0, noRtFuncString.find_first_of(".")),"string","basic_string<char>");
                //ownerType += "::";
                noRtFuncString = noRtFuncString.substr(noRtFuncString.find_first_of(".") + 1);
            }
            if (rtString.find('*') != string::npos)
                this->varType = VarType(rtString, true);
            else
                this->varType = VarType(rtString, false);
            if (funcString.find("operator") != string::npos) {
                this->operatorOp = noRtFuncString.substr(8, noRtFuncString.find_first_of('(') - 8);
            }
            this->funcName = noRtFuncString.substr(0,
                                                   noRtFuncString.find_first_of('('));
            string argString = funcString.substr(funcString.find_first_of('(') + 1,
                                                 funcString.find_first_of(')') - funcString.find_first_of('(') - 1);
            this->setArgsFromString(argString);
        }

    }

    void setExprString(const  string &exprString)
    {
        string noRtFuncString=exprString.substr(0);
        noRtFuncString.erase(std::remove_if(noRtFuncString.begin(), noRtFuncString.end(), [](char c) {
            return (c == '\"');
        }), noRtFuncString.end());
        if (noRtFuncString.find("new") != string::npos) {
            methodKeyWord = "new";
            noRtFuncString = noRtFuncString.substr(3 + 1);
            this->varType=VarType("%", false);
        } else if (noRtFuncString.find("delete") != string::npos) {
            methodKeyWord = "delete";
            noRtFuncString = noRtFuncString.substr(6 + 1);
            this->varType=VarType("%", false);
        }
        if (exprString.find_first_of("::") != string::npos&&noRtFuncString.find_first_of(' ')<noRtFuncString.find_first_of('(')) {
            this->declScope = noRtFuncString.substr(0, noRtFuncString.find_first_of(' '));
//            if (declScope.find_last_of(":") != declScope.size() - 1)
//                declScope += "::";

            noRtFuncString = noRtFuncString.substr(noRtFuncString.find_first_of(' ') + 1,noRtFuncString.size()-noRtFuncString.find_first_of(' ') - 1);

        }
        this->funcName =replaceSubStr(noRtFuncString.substr(0,
                                               noRtFuncString.find_first_of('(')),"string","basic_string");
        string argString = noRtFuncString.substr(noRtFuncString.find_first_of('(') + 1,
                                                 noRtFuncString.find_first_of(')') - noRtFuncString.find_first_of('(') - 1);
        this->setArgsFromString(argString);
    }

    void setVarname(const  string &varnameString){
        string noRtFuncString=varnameString.substr(0);
        noRtFuncString.erase(std::remove_if(noRtFuncString.begin(), noRtFuncString.end(), [](char c) {
            return (c == '\"');
        }), noRtFuncString.end());
        this->varname = noRtFuncString;
    }

    string replaceSubStr(string resource_str, string sub_str, string new_str)
    {
        string::size_type pos = 0;
        if((pos = resource_str.find(sub_str)) != string::npos)   //替换所有指定子串
        {
            resource_str.replace(pos, sub_str.length(), new_str);
        }
        return resource_str;
    }
    void setArgsFromString(string argString) {
        if(argString.size()==0)
            return ;
        argString.erase(std::remove_if(argString.begin(), argString.end(), [](char c) {
            return (c == '\"'|| c==' ');
        }), argString.end());

        if (argString == "...")
        {
            this->paramList.emplace_back(VarType("%",false));
        }
        else {
            int leftPos = 0;
            int rightPos;
            int depth=0;
            for (int i = 0; i < argString.size(); ++i) {
                if(argString[i]=='<')
                    depth++;
                if(argString[i]=='>')
                    depth--;
                if (argString[i] == ','&&depth==0) {
                    rightPos = i;
                    string arg = argString.substr(leftPos, rightPos - leftPos);
                    if (arg.find('*') != string::npos) {
                        this->paramList.emplace_back(
                                VarType(arg, true));
                    } else {
                        this->paramList.emplace_back(VarType(arg, false));
                    }
                    leftPos = i + 1;
                }
            }
            rightPos = argString.size();

            string arg;

            arg = argString.substr(leftPos , rightPos - leftPos );
            if (arg.find('*') != string::npos) {
                this->paramList.emplace_back(VarType(arg, true));
            } else {
                this->paramList.emplace_back(VarType(arg, false));
            }
        }
    }
    string convertParamString(string paramString)
    {
        if(paramString.find("string")!=string::npos)
            return "std::basic_string<char>";
        else
            return paramString;
    }
    string convertNameString(string nameString)
    {
        if(nameString.find("string")!=string::npos)
            return "basic_string";
        else
            return nameString;
    }
    string getName() {
        return this->funcName;
    }
    string getCompleteName()
    {

        return declScope+ownerType;
    }
    string getScopeName()
    {
        return this->declScope;
    }

    bool getIsEmpty() const {
        return this->isEmpty;
    }
    string getMethodKeyWord()
    {
        return methodKeyWord;
    }
    string getOperatorOp()
    {
        return this->operatorOp;
    }
    vector<Param> getParamList() {
        return this->paramList;
    }

    VarType getRtType()
    {
        return varType;
    }
    string getVarname(){
        return this->varname;
    }
private:
    bool isEmpty;
    string funcName;
    string varname;
    string ownerType;
    string declScope;
    VarType varType;
    vector<Param> paramList;
    string methodKeyWord;
    string operatorOp;
};

/// basepointcut contains basepointcut and unarypointcut
/// content is function declaration or idList/id
class BasePointcut {
public:
    BasePointcut() = default;

    BasePointcut(const string &type, bool isNot) : isNot(isNot) {
        this->pointcutType = convertParamType(type);
        this->func = new Func();
    }

    BasePointcut(const string &type, const string &funcString, bool isNot) : funcString(funcString), isNot(isNot) {
        this->pointcutType = convertParamType(type);
        if(pointcutType==WITHIN)
        {
            this->setSpace(funcString);
            this->func = new Func();
        }else if(pointcutType==EXPR)
        {
            this->func=new Func(funcString,1);
        }
        else if(pointcutType==ASSIGN){
            this->setVarname(funcString);
            //this->func=new Func(funcString,2);
            this->func = new Func();
        }
        else if(pointcutType ==UD){
            this->setUDVarname(funcString);
            //this->func=new Func(funcString,2);
            this->func = new Func();
        }
        else if(pointcutType == ASTPOS){
            this->setVarname(funcString);
            //this->func=new Func(funcString,2);
            this->func = new Func();
        }
        else
            this->func = new Func(funcString);
    }

    BasePointcut(const string &type, vector<string> identifierList, bool isNot) : identifierList(
            std::move(identifierList)), isNot(isNot) {
        this->pointcutType = convertParamType(type);
        this->func = new Func();
    }

    static PointcutType convertParamType(const string &type) {
        if (type == "call" || type== "operator") return CALL;
        else if (type == "execution") return EXECUTION;
        else if (type == "args") return ARGS;
        else if (type == "result") return RESULT;
        else if (type == "target") return TARGET;
        else if (type == "endProgram") return END_PROGRAM;
        else if(type=="within") return WITHIN;
        else if(type=="expr") return EXPR;
        else if(type=="holdLock") return HOLDLOCK;
        else if(type=="assign")  return ASSIGN;
        else if(type=="ud") return UD;
        else if(type=="astpos") return ASTPOS;
        else return DEREF;
    }

    PointcutType getPointcutType() {
        return this->pointcutType;
    }

    string getFuncString() {
        return this->funcString;
    }

    vector<string> getIdentifier() {
        return this->identifierList;
    }

    bool getIsNot() const {
        return this->isNot;
    }

    Func *getFunc() {
        if (!(this->func->getIsEmpty()))
            return this->func;
        return new Func();
    }
    void setSpace(string spaceString)
    {
        spaceString.erase(std::remove_if(spaceString.begin(), spaceString.end(), [](char c) {
            return (c == '\"');
        }), spaceString.end());
        string regex="::";
        if(spaceString.find('(')!=string::npos)
        {
            if(spaceString.find(regex)==string::npos)
            {
                this->funcSpace=spaceString.substr(0,spaceString.find_first_of('('));
                //this->nameSpace="::";
            }else{
                this->funcSpace=spaceString.substr(spaceString.find_last_of(regex)+1,spaceString.find_first_of('(')-spaceString.find_last_of(regex)-1);
                this->nameSpace=spaceString.substr(0,spaceString.find_last_of(regex)-1);
            }

        }else
            this->nameSpace=spaceString;
    }
    string getNameSpace()
    {
        return this->nameSpace;
    }
    string getFuncSpace()
    {
        return this->funcSpace;
    }
    string getVarname(){
        return this->varname;
    }
    string getUDkey(){
        return this->udkey;
    }
    void setUDkey(string s){
        this->udkey = s;
    }
    void setVarname(const  string &varnameString){
        string noRtFuncString=varnameString.substr(0);
        noRtFuncString.erase(std::remove_if(noRtFuncString.begin(), noRtFuncString.end(), [](char c) {
            return (c == '\"');
        }), noRtFuncString.end());
        this->varname = noRtFuncString;
    }
    void setUDVarname(const string &UDstring){
        string  noString = UDstring;
        if (UDstring.size() >= 4)
            /*UDstring.rfind("\"", 0) == 0 &&               // 开头是 \"
            UDstring.compare(UDstring.size()-2, 2, "\"") == 0) // 结尾是 \"*/
        {
            noString = noString.substr(1,noString.size()-2);
        }
        this->varname = noString;
    }

private:
    PointcutType pointcutType;
    string funcString;
    string nameSpace="";
    string funcSpace="";
    string varname="";
    vector<string> identifierList;
    string udkey="sss";
    /// isNot: represent is a unarypointcut or not
    bool isNot;
    Func *func= nullptr;
};

/// contains mutiple basepointcuts
class OrPointcut {
public:
    OrPointcut() {
        this->size = 0;
    }

    void addBasePointcut(const BasePointcut &basePointcut) {
        this->basepointcutList.push_back(basePointcut);
        this->size++;
    }

    vector<BasePointcut> getBasePointcuts() {
        return this->basepointcutList;
    }

private:
    vector<BasePointcut> basepointcutList;
    int size;
};

/// contains mutiple orpointcuts
class AndPointcut {
public:
    AndPointcut() {
        this->size = 0;
    };

    void addOrPointcut(const OrPointcut &orPointcut) {
        this->orPointcutList.push_back(orPointcut);
        this->size++;
    };

    vector<OrPointcut> getOrPointcuts() {
        return this->orPointcutList;
    }

    BasePointcut getWithin()
    {

        for(auto orPointcut:this->orPointcutList)
        {
            for(auto baseP : orPointcut.getBasePointcuts())
                if(baseP.getPointcutType()==WITHIN) {
                    return baseP;
                }
        }
        return this->orPointcutList[0].getBasePointcuts().at(0);

    }
private:
    vector<OrPointcut> orPointcutList;
    int size;
};

/// Filter expression types for FILTER directives
typedef enum {
    MAY_REACH_F, MAY_HAVE_F, MUST_REACH_F, MUST_HAVE_F
} FilterFuncType;

class FilterAtom {
public:
    FilterAtom() = default;
    FilterAtom(FilterFuncType func, string callExpr, string key)
        : func(func), callExpr(std::move(callExpr)), key(std::move(key)) {}

    FilterFuncType getFunc() const { return func; }
    string getCallExpr() const { return callExpr; }
    string getKey() const { return key; }

    string funcToString() const {
        switch (func) {
            case MAY_REACH_F: return "may_reach";
            case MAY_HAVE_F: return "may_have";
            case MUST_REACH_F: return "must_reach";
            case MUST_HAVE_F: return "must_have";
        }
        return "unknown";
    }
private:
    FilterFuncType func;
    string callExpr;
    string key;
};

typedef enum {
    FILTER_AND, FILTER_OR
} FilterLogicOp;

/// Represents a parsed filter expression as a flat list of (atom, operator) pairs.
/// Expression: atom1 OP1 atom2 OP2 atom3 ...
/// The last atom has no operator (ignored).
class FilterExpr {
public:
    FilterExpr() = default;

    void addAtom(const FilterAtom &atom, FilterLogicOp op) {
        atoms.emplace_back(atom, op);
    }
    void addAtomLast(const FilterAtom &atom) {
        atoms.emplace_back(atom, FILTER_AND); // op unused for last element
    }

    bool isEmpty() const { return atoms.empty(); }

    /// Returns the expression as a string for debugging
    string toString() const {
        string result;
        for (size_t i = 0; i < atoms.size(); i++) {
            result += atoms[i].first.funcToString() + "(call(" + atoms[i].first.getCallExpr()
                      + "), " + atoms[i].first.getKey() + ")";
            if (i + 1 < atoms.size()) {
                result += atoms[i].second == FILTER_AND ? " && " : " || ";
            }
        }
        return result;
    }

    const vector<pair<FilterAtom, FilterLogicOp>>& getAtoms() const { return atoms; }

private:
    vector<pair<FilterAtom, FilterLogicOp>> atoms;
};

/// contain an AndPointcut 、advice and code
class JointPoint {
public:
    JointPoint() = default;

    JointPoint(string code, AndPointcut pointcut, Advice advice, FilterExpr filter = FilterExpr())
        : advice(std::move(advice)), pointcut(std::move(pointcut)), filter(std::move(filter)) {
        this->code = code;
    };

    string getCode() {
        return this->code;
    };

    string getCallRVCName() {
        return this->code.substr(1, this->code.find_first_of('(') - 1);
    }

    void setAdvice(Advice pAdvice) {
        this->advice = std::move(pAdvice);
    }

    Advice getAdvice() {
        return this->advice;
    }

    AndPointcut getPoincut() {
        return this->pointcut;
    };

    void changeCode(string code) {
        this->code += code;
    }

    void processCode(string varName, string varIndex) {
        if (code.find(varName) != string::npos)
            code.replace(code.find(varName), varName.size(), varName + varIndex);
    }

    FilterExpr getFilter() const { return filter; }
    void setFilter(const FilterExpr &f) { this->filter = f; }
    bool hasFilter() const { return !filter.isEmpty(); }

private:
    Advice advice;
    AndPointcut pointcut;
    string code;
    FilterExpr filter;
};

/// represent the aspect info from ah file
/// contain aspect name and jointPoint List
class Aspect {
public:
    Aspect() = default;

    explicit Aspect(string name) : className(std::move(name)) {
    };

    void addJointPoint(const JointPoint &jp) {
        jsList.push_back(jp);
    }

    string getClassName() {
        return this->className;
    }

    vector<JointPoint> getJointPoint() {
        return this->jsList;
    }

private:
    string className;
    vector<JointPoint> jsList;
};

/// represent the all info of ah file
/// contain the header and aspect info
class Env {
public:
    Env() = default;

    Env(vector<string> headers, Aspect aspect) : aspect(std::move(aspect)), headers(std::move(headers)) {
        this->processHeader();
        this->varIndex = 0;
    };

    void setFname(string pFileName) {
        pFileName = pFileName.substr(pFileName.find_last_of('/') + 1);
        this->fileName = pFileName;
    }

    /// transform the "*.c" to "*.h" in headerList
    void processHeader() {
        vector<string>::iterator it;
        int pos;
        string prefix, suffix;
        string hSuffix = ".h\"";
        for (it = this->headers.begin(); it != this->headers.end(); it++) {
            string header = (*it);
            pos = header.find('.');
            prefix = header.substr(0, pos);
            suffix = header.substr(pos, header.size() - pos - 1);
            if (suffix == ".c" && prefix.find("__RVC") != string::npos) {
                header = prefix + hSuffix;
                this->headers.erase(it);
                this->headers.push_back(header);
            }
        }
    }
    /// return the target JointPoint by udkey
    JointPoint getJpforUDkey(const string &udkey){
        auto jps = this->aspect.getJointPoint();
        for (auto jp: jps) {
            for(auto basepoint:jp.getPoincut().getOrPointcuts()){
                for(auto base : basepoint.getBasePointcuts()){
                   if(base.getFuncString()==udkey){
                        return jp;
                    }
                }
            }
        }
       // return jps.front();
    }

    /// return the target JointPoint by bindString
    /// example bindString: malloc-execution-rtstmt-after-code
    JointPoint getJpForBind(const string &bindString) {

        auto jps = this->aspect.getJointPoint();
        string code="";
        if(bindString.find("assign-stmt")!=string::npos||bindString.find("decl-init")!=string::npos){
            for (auto jp: jps) {
                code  = jp.getCode();
                for(auto basepoint:jp.getPoincut().getOrPointcuts()){
                    for(auto base : basepoint.getBasePointcuts()){
                        if(base.getPointcutType()==ASSIGN && bindString.find(code)!=string::npos && bindString.find(jp.getAdvice().adviceTypeToString())!=string::npos &&bindString.find(base.getVarname())!=string::npos){
                            return jp;
                        }
                    }
                }
            }
        }
        if(bindString.find("__RVC")!=-string::npos){
            code=bindString.substr(bindString.find_last_of('-')+1);
            for (auto jp: jps) {
                if(jp.getCode().find(code)!=string::npos)
                    return jp;
            }
        }

        PointcutType pt = BasePointcut::convertParamType(
                bindString.substr(bindString.find_first_of('-') + 1,
                                  bindString.find('-', bindString.find_first_of('-') + 1) -
                                  bindString.find_first_of('-') - 1));
        string funcName;
        if (pt == DEREF || pt == END_PROGRAM)
            funcName = "none";
        else
            funcName = bindString.substr(0, bindString.find_first_of('-'));

        AdviceType at = Advice::convertAdviceType(
                bindString.substr(bindString.find_last_of('-') + 1, bindString.size() - bindString.find_last_of('-')));


        for (auto jp: jps) {
            if (jp.getAdvice().getAdviceType() != at)
                continue;
            auto andpointcut = jp.getPoincut();
            for (auto orpointcut: andpointcut.getOrPointcuts()) {
                for (auto base: orpointcut.getBasePointcuts())
                    if (!base.getFunc()->getIsEmpty() && base.getFunc()->getMethodKeyWord()+base.getFunc()->getName() == funcName &&
                        base.getPointcutType() == pt)
                        return jp;
            }
        }
        return *new JointPoint();
    }

    void addHeader(const string &header) {
        this->headers.push_back(header);
    }

    void setHeaders(vector<string> pHeaders) {
        this->headers = std::move(pHeaders);
    }

    void setAspect(Aspect pAspect) {
        this->aspect = std::move(pAspect);
    }

    Aspect getAspect() { return this->aspect; };

    string getFilename() { return this->fileName; };

    vector<string> getHeaders() { return this->headers; };

    /// add prefix to varName
    /// example : key->key_1
    string getVarIndex() {
        this->varIndex++;
        return "_" + to_string(varIndex);
    }

private:
    string fileName;
    vector<string> headers;
    Aspect aspect;
    int varIndex;
};


#endif //TEST_ANLTR_POINTCUT_H
