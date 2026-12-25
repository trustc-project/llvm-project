//
// Created by xyc on 2022/4/5.
//
#include <regex>
#include "aspectVistor.h"
using namespace std;
/// visit parser tree on top level
/// load the header and aspect info to env
/// return env
antlrcpp::Any aspectVisitor::visitStart(aspectParser::StartContext *context,string file_name){
    if(context){
        vector<string> headers;
        Aspect aspect;
        auto elements=context->element();
        for(auto element :elements)
        {
            if (element->header())
            {
                auto header=aspectVisitor::visitHeader(element->header()).as<string>();
                headers.push_back(header);
            }else{
                aspect=aspectVisitor::visitAspect(element->aspect()).as<Aspect>();
            }
        }
        Env env(headers,aspect);
        env.setFname(file_name);
        return env;
    }else{
        cout<<"context is empty!"<<endl;
        return nullptr;
    }
}


/// get system header or user header
antlrcpp::Any aspectVisitor::visitHeader(aspectParser::HeaderContext *context){
    if(context)
    {
        if(context->HEADER_STRING_Q())
        {
            return context->HEADER_STRING_Q()->getText();
        }else{
            return context->HEADER_STRING_T()->getText();
        };
    }else{
        cout<<"context is empty!"<<endl;
        return nullptr;
    }
}
/// get aspect info via add jointPoint to aspect.jpList
antlrcpp::Any aspectVisitor::visitAspect(aspectParser::AspectContext *context){
    if(context)
    {
        string class_name=context->ID()->getText();
        Aspect aspect(class_name);

        // Process filter and declaration elements in order
        // A FILTER applies to the next declaration that follows it
        FilterExpr pendingFilter;
        bool hasPendingFilter = false;

        auto block = context->aspect_block();
        for (auto &child : block->children) {
            // Check if this child is a filter context
            if (auto filterCtx = dynamic_cast<aspectParser::FilterContext*>(child)) {
                pendingFilter = aspectVisitor::visitFilter(filterCtx).as<FilterExpr>();
                hasPendingFilter = true;
            }
            // Check if this child is a declaration context
            else if (auto declCtx = dynamic_cast<aspectParser::DeclarationContext*>(child)) {
                auto jointPoint = aspectVisitor::visitDeclaration(declCtx).as<JointPoint>();
                if (hasPendingFilter) {
                    jointPoint.setFilter(pendingFilter);
                    hasPendingFilter = false;
                }
                aspect.addJointPoint(jointPoint);
            }
        }
        return aspect;
    }else{
        cout<<"context is empty!"<<endl;
        return nullptr;
    }
}
/// visit jointPoint declaration include two parts
/// part1:  visitPointcuts
/// part2:  visitAdvice
antlrcpp::Any aspectVisitor::visitDeclaration(aspectParser::DeclarationContext *context) {
    if (context)
    {
        string code=context->code_block()->getText();//NULL
        auto pointcut=aspectVisitor::visitPointcuts(context->pointcuts()).as<AndPointcut>();
        auto advice = aspectVisitor::visitAdvice(context->advice()).as<Advice>();
        JointPoint jointPoint(code,pointcut,advice);
        return jointPoint;
    }else{
        cout<<"context is empty!"<<endl;
        return nullptr;
    }
}
/// get pointcut info
/// build a new variable andPointcut and 
/// if has a next andPointcut call next func
/// return andPointcut
antlrcpp::Any aspectVisitor::visitPointcuts(aspectParser::PointcutsContext *context) {
    if (context)
    {
        AndPointcut andPointcut;
        if(context->pointcuts())
        {
            aspectVisitor::visitPointcuts(context->pointcuts(),&andPointcut);
        }
        auto pointcut=aspectVisitor::visitOrPointcuts(context->or_pointcuts()).as<OrPointcut>();
        andPointcut.addOrPointcut(pointcut);
        return andPointcut;
    }
    else{
        cout<<"context is empty!"<<endl;
        return nullptr;
    }
}
/// get pointcut info
/// add orPointcut info to parameter: andPointcut
/// return void
void aspectVisitor::visitPointcuts(aspectParser::PointcutsContext *context,AndPointcut* andPointcut){
    if (context)
    {
        if(context->pointcuts())
        {
            aspectVisitor::visitPointcuts(context->pointcuts(),andPointcut);
        }
        auto pointcut=aspectVisitor::visitOrPointcuts(context->or_pointcuts()).as<OrPointcut>();
        andPointcut->addOrPointcut(pointcut);
    }
    else{
        cout<<"context is empty!"<<endl;
    }
}
/// visit orPointcut info
/// build a orPointcut and add basePointcut to it
/// if has a next andPointcut call next func
/// return orPointcut
antlrcpp::Any aspectVisitor::visitOrPointcuts(aspectParser::Or_pointcutsContext *context) {
    if (context)
    {
        OrPointcut orPointcut;
        if(context->or_pointcuts())
        {
            aspectVisitor::visitOrPointcuts(context->or_pointcuts(),&orPointcut);
        }
        auto pointcut= aspectVisitor::visitUnaryPointcut(context->unary_pointcut()).as<BasePointcut>();
        orPointcut.addBasePointcut(pointcut);
        return orPointcut;
    }
    else{
        cout<<"context is empty!"<<endl;
        return nullptr;
    }
}
/// visit orPointcut
/// add basePointcut info to parameter: orPointcut
/// return void
void aspectVisitor::visitOrPointcuts(aspectParser::Or_pointcutsContext *context,OrPointcut* orPointcut ) {
    if (context)
    {
        auto pointcut= aspectVisitor::visitUnaryPointcut(context->unary_pointcut()).as<BasePointcut>();
        orPointcut->addBasePointcut(pointcut);
        if(context->or_pointcuts())
        {
            aspectVisitor::visitOrPointcuts(context->or_pointcuts(),orPointcut);
        }
    }
    else{
        cout<<"context is empty!"<<endl;
    }
}
/// visit unaryPointcut
/// build a basePointcut and return it
/// basePointcut include code and args or result and call or execution and so on.
antlrcpp::Any aspectVisitor::visitUnaryPointcut(aspectParser::Unary_pointcutContext *context) {
    if (context)
    {
        bool isNot=false;
        if(context->NOT())
        {
            isNot=true;
        }
        string text=context->base_pointcut()->getText();
        string pt=text.substr(0,text.find_first_of('('));
        if(context->base_pointcut()->CALL()||context->base_pointcut()->EXECUTION())
        {
            string func_string=context->base_pointcut()->STRING()->getText();
            BasePointcut basePointcut(pt,func_string,isNot);
            return basePointcut;
        }
        else if(context->base_pointcut()->ARGS())
        {
            auto identifier=aspectVisitor::visitIdList(context->base_pointcut()->id_list()).as<vector<string>>();
            BasePointcut basePointcut(pt,identifier,isNot);
            return basePointcut;
        }
        else if(context->base_pointcut()->RESULT())
        {
            vector<string> identifier_list;
            identifier_list.push_back(context->base_pointcut()->ID()->getText());
            BasePointcut basePointcut(pt,identifier_list,isNot);
            return basePointcut;
        }
        else if(context->base_pointcut()->ASTPOS()){
            /*vector<string> identifier_list;
            identifier_list.push_back(context->base_pointcut()->ID()->getText());
            BasePointcut basePointcut(pt,identifier_list,isNot);
            return basePointcut;*/
            string func_string=context->base_pointcut()->STRING()->getText();
            BasePointcut basePointcut(pt,func_string,isNot);
            return basePointcut;
        }
        else if(context->base_pointcut()->TARGET())
        {
            vector<string> identifier_list;
            identifier_list.push_back(context->base_pointcut()->ID()->getText());
            BasePointcut basePointcut(pt,identifier_list,isNot);
            return basePointcut;
        }
        else if (context->base_pointcut()->DEREF())
        {
            if(context->base_pointcut()->STRING())
            {
                string type_string=context->base_pointcut()->STRING()->getText();
                BasePointcut basePointcut(pt,type_string,isNot);
                return basePointcut;
            }else
            {
                BasePointcut basePointcut(pt,isNot);
                return basePointcut;
            }
        }
        else if (context->base_pointcut()->END_PROGRAM())
        {
            BasePointcut basePointcut(pt,"none",isNot);
            return basePointcut;
        }
        else if(context->base_pointcut()->WITHIN())
        {
            if(context->base_pointcut()->STRING())
            {
                string space_string=context->base_pointcut()->STRING()->getText();
                BasePointcut basePointcut(pt,space_string, false);
                return basePointcut;
            }else
            {
                BasePointcut basePointcut(pt, false);
                return basePointcut;
            }
        }
        else if(context->base_pointcut()->EXPR())
        {
            string func_string=context->base_pointcut()->STRING()->getText();
            BasePointcut basePointcut(pt,func_string,isNot);
            return basePointcut;
        }
        else if(context->base_pointcut()->ASSIGN()){
            string func_string=context->base_pointcut()->STRING()->getText();
            BasePointcut basePointcut(pt,func_string,isNot);
            return basePointcut;
        }
        else if(context->base_pointcut()->UD()){
            string func_string=context->base_pointcut()->STRING()->getText();
            func_string = std::regex_replace(
                    func_string,
                    std::regex(R"(\\")"),  // 匹配 \"
                    "\""                   // 替换成 "
            );
            BasePointcut basePointcut(pt,func_string,isNot);
            return basePointcut;
        }
        else if(context->base_pointcut()->HOLDLOCK())
        {
            vector<string> identifier_list;
            identifier_list.push_back(context->base_pointcut()->ID()->getText());
            BasePointcut basePointcut(pt,identifier_list,isNot);
            return basePointcut;
        }

    }
    else{
        cout<<"context is empty!"<<endl;
        return nullptr;
    }
    return nullptr;
}
/// get the id from context in args
/// and if next token is id call next func
antlrcpp::Any aspectVisitor::visitIdList(aspectParser::Id_listContext *context) {
    if (context)
    {
        vector<string> idList;
        if(context->id_list())
        {
            aspectVisitor::visitIdList(context->id_list(),&idList);
        }
        string id=context->ID()->getText();
        idList.push_back(id);
        return idList;
    }
    else{
        cout<<"context is empty!"<<endl;
        return nullptr;
    }
}
/// get id info and add to parameter idList
void aspectVisitor::visitIdList(aspectParser::Id_listContext *context, vector<string>* idList) {
    if (context)
    {
        string id=context->ID()->getText();
        idList->push_back(id);
        if(context->id_list())
        {
            aspectVisitor::visitIdList(context->id_list(),idList);
        }
    }
    else{
        cout<<"context is empty!"<<endl;
    }
}
/// visit advice in a jointPoint
/// call visitParamList to get the parameter info
antlrcpp::Any aspectVisitor::visitAdvice(aspectParser::AdviceContext *context) {
    if (context)
    {
        vector<Param> paramList;
        string advice_type= context->advice_type()->getText();
        if (context->param_list())
             paramList=aspectVisitor::visitParamList(context->param_list());//antlrcpp::Any not support vector<Param>
        Advice advice(advice_type,paramList);
        return advice;
    }
    else{
        cout<<"context is empty!"<<endl;
        return nullptr;
    }
}
/// add paramter in advice to paramList and
/// if next token is param_list call next func
vector<Param> aspectVisitor::visitParamList(aspectParser::Param_listContext *context) {
    vector<Param> paramList;
    if (context)
    {
        if(context->param_list())
        {
            aspectVisitor::visitParamList(context->param_list(),&paramList);
        }
        auto param=aspectVisitor::visitParam(context->param()).as<Param>();
        paramList.push_back(param);
        return paramList;
    }
    else{
        cout<<"context is empty!"<<endl;
    }
    return  paramList;
}
/// add paramter in advice to paramList
/// if next token is param_list call next func
void aspectVisitor::visitParamList(aspectParser::Param_listContext *context, vector<Param>* paramList) {
    if (context)
    {
        auto param=aspectVisitor::visitParam(context->param()).as<Param>();
        paramList->push_back(param);
        if(context->param_list())
        {
            aspectVisitor::visitParamList(context->param_list(),paramList);
        }
    }
    else{
        cout<<"context is empty!"<<endl;
    }
}
/// visit a param and load info to it
/// include varType and id
antlrcpp::Any aspectVisitor::visitParam(aspectParser::ParamContext *context) {
    if (context)
    {
        string tp=context->type()->getText();

        bool isPointer= false;
        string pointer="";
        if(context->ASTERISK()){
            isPointer=true;
            pointer=context->ASTERISK()->getText();
        }
        VarType vt(tp+pointer, isPointer);
        //vt.setPointer(pointer);
        string  name=context->ID()->getText();
        return Param(vt,name);
    }
    else{
        cout<<"context is empty!"<<endl;
        return nullptr;
    }
}

//-----------------------------------------------------------------------------
// Filter expression visitors
//-----------------------------------------------------------------------------

antlrcpp::Any aspectVisitor::visitFilter(aspectParser::FilterContext *context) {
    if (context) {
        return aspectVisitor::visitFilter_expr(context->filter_expr()).as<FilterExpr>();
    }
    return FilterExpr();
}

antlrcpp::Any aspectVisitor::visitFilter_expr(aspectParser::Filter_exprContext *context) {
    FilterExpr expr;
    // Collect all filter_and groups, joined by OR
    auto andGroups = context->filter_and();
    for (size_t g = 0; g < andGroups.size(); g++) {
        auto atoms = aspectVisitor::visitFilter_and(andGroups[g]).as<vector<FilterAtom>>();
        for (size_t i = 0; i < atoms.size(); i++) {
            if (g + 1 < andGroups.size() || i + 1 < atoms.size()) {
                // Determine operator: use AND between atoms in same group, OR between groups
                FilterLogicOp op = (i + 1 < atoms.size()) ? FILTER_AND : FILTER_OR;
                expr.addAtom(atoms[i], op);
            } else {
                expr.addAtomLast(atoms[i]);
            }
        }
    }
    return expr;
}

antlrcpp::Any aspectVisitor::visitFilter_and(aspectParser::Filter_andContext *context) {
    vector<FilterAtom> atoms;
    for (auto atomCtx : context->filter_atom()) {
        atoms.push_back(aspectVisitor::visitFilter_atom(atomCtx).as<FilterAtom>());
    }
    return atoms;
}

antlrcpp::Any aspectVisitor::visitFilter_atom(aspectParser::Filter_atomContext *context) {
    string funcName = context->filter_func_name()->getText();
    string callStr = context->STRING()->getText();
    string key = context->ID()->getText();

    FilterFuncType func;
    if (funcName == "may_reach") func = MAY_REACH_F;
    else if (funcName == "may_have") func = MAY_HAVE_F;
    else if (funcName == "must_reach") func = MUST_REACH_F;
    else func = MUST_HAVE_F; // must_have

    return FilterAtom(func, callStr, key);
}