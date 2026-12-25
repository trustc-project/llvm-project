
// Generated from aspectParser.g4 by ANTLR 4.9.3

#pragma once


#include "antlr4-runtime.h"
#include "aspectParser.h"


namespace antlrcpptest {

/**
 * This class defines an abstract visitor for a parse tree
 * produced by aspectParser.
 */
class  aspectParserVisitor : public antlr4::tree::AbstractParseTreeVisitor {
public:

  /**
   * Visit parse trees produced by aspectParser.
   */
    virtual antlrcpp::Any visitStart(aspectParser::StartContext *context) = 0;

    virtual antlrcpp::Any visitElement(aspectParser::ElementContext *context) = 0;

    virtual antlrcpp::Any visitHeader(aspectParser::HeaderContext *context) = 0;

    virtual antlrcpp::Any visitAspect(aspectParser::AspectContext *context) = 0;

    virtual antlrcpp::Any visitAspect_block(aspectParser::Aspect_blockContext *context) = 0;

    virtual antlrcpp::Any visitDeclaration(aspectParser::DeclarationContext *context) = 0;

    virtual antlrcpp::Any visitFilter(aspectParser::FilterContext *context) = 0;

    virtual antlrcpp::Any visitFilter_expr(aspectParser::Filter_exprContext *context) = 0;

    virtual antlrcpp::Any visitFilter_and(aspectParser::Filter_andContext *context) = 0;

    virtual antlrcpp::Any visitFilter_atom(aspectParser::Filter_atomContext *context) = 0;

    virtual antlrcpp::Any visitFilter_func_name(aspectParser::Filter_func_nameContext *context) = 0;

    virtual antlrcpp::Any visitAdvice(aspectParser::AdviceContext *context) = 0;

    virtual antlrcpp::Any visitAdvice_type(aspectParser::Advice_typeContext *context) = 0;

    virtual antlrcpp::Any visitPointcuts(aspectParser::PointcutsContext *context) = 0;

    virtual antlrcpp::Any visitOr_pointcuts(aspectParser::Or_pointcutsContext *context) = 0;

    virtual antlrcpp::Any visitUnary_pointcut(aspectParser::Unary_pointcutContext *context) = 0;

    virtual antlrcpp::Any visitBase_pointcut(aspectParser::Base_pointcutContext *context) = 0;

    virtual antlrcpp::Any visitParam(aspectParser::ParamContext *context) = 0;

    virtual antlrcpp::Any visitParam_list(aspectParser::Param_listContext *context) = 0;

    virtual antlrcpp::Any visitId_list(aspectParser::Id_listContext *context) = 0;

    virtual antlrcpp::Any visitId_scope(aspectParser::Id_scopeContext *context) = 0;

    virtual antlrcpp::Any visitType(aspectParser::TypeContext *context) = 0;

    virtual antlrcpp::Any visitCode_block(aspectParser::Code_blockContext *context) = 0;


};

}  // namespace antlrcpptest
