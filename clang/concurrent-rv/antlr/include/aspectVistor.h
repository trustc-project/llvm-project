//
// Created by xyc on 2022/4/5.
//

#ifndef TEST_ANLTR_ASPECTVISTOR_H
#define TEST_ANLTR_ASPECTVISTOR_H
#include <string>
#include "antlr4-runtime.h"
#include "aspectParserBaseVisitor.h"
#include "pointcut.h"
using namespace antlrcpptest;
class  aspectVisitor :  aspectParserBaseVisitor {
public:
    antlrcpp::Any visitStart(aspectParser::StartContext *context,string fileName);
    antlrcpp::Any visitHeader(aspectParser::HeaderContext *context);
    antlrcpp::Any visitAspect(aspectParser::AspectContext *context);
    antlrcpp::Any visitDeclaration(aspectParser::DeclarationContext *context);
    antlrcpp::Any visitAdvice(aspectParser::AdviceContext *context);
    antlrcpp::Any visitPointcuts(aspectParser::PointcutsContext *context);
    void visitPointcuts(aspectParser::PointcutsContext *context,AndPointcut* andPointcut);
    antlrcpp::Any visitOrPointcuts(aspectParser::Or_pointcutsContext *context);
    void visitOrPointcuts(aspectParser::Or_pointcutsContext *context,OrPointcut* orPointcut);
    antlrcpp::Any visitUnaryPointcut(aspectParser::Unary_pointcutContext *context);
    antlrcpp::Any visitIdList(aspectParser::Id_listContext *context);
    void visitIdList(aspectParser::Id_listContext *context,vector<string>*);
    vector<Param> visitParamList(aspectParser::Param_listContext *context);
    void visitParamList(aspectParser::Param_listContext *context,vector<Param>*);
    antlrcpp::Any visitParam(aspectParser::ParamContext *context);
    // Filter visitors
    antlrcpp::Any visitFilter(aspectParser::FilterContext *context);
    antlrcpp::Any visitFilter_expr(aspectParser::Filter_exprContext *context);
    antlrcpp::Any visitFilter_and(aspectParser::Filter_andContext *context);
    antlrcpp::Any visitFilter_atom(aspectParser::Filter_atomContext *context);

};

#endif //TEST_ANLTR_ASPECTVISTOR_H
