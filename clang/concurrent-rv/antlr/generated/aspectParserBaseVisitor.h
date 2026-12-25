
// Generated from aspectParser.g4 by ANTLR 4.9.3

#pragma once


#include "antlr4-runtime.h"
#include "aspectParserVisitor.h"


namespace antlrcpptest {

/**
 * This class provides an empty implementation of aspectParserVisitor, which can be
 * extended to create a visitor which only needs to handle a subset of the available methods.
 */
class  aspectParserBaseVisitor : public aspectParserVisitor {
public:

  virtual antlrcpp::Any visitStart(aspectParser::StartContext *ctx) override {
    return visitChildren(ctx);
  }

  virtual antlrcpp::Any visitElement(aspectParser::ElementContext *ctx) override {
    return visitChildren(ctx);
  }

  virtual antlrcpp::Any visitHeader(aspectParser::HeaderContext *ctx) override {
    return visitChildren(ctx);
  }

  virtual antlrcpp::Any visitAspect(aspectParser::AspectContext *ctx) override {
    return visitChildren(ctx);
  }

  virtual antlrcpp::Any visitAspect_block(aspectParser::Aspect_blockContext *ctx) override {
    return visitChildren(ctx);
  }

  virtual antlrcpp::Any visitDeclaration(aspectParser::DeclarationContext *ctx) override {
    return visitChildren(ctx);
  }

  virtual antlrcpp::Any visitFilter(aspectParser::FilterContext *ctx) override {
    return visitChildren(ctx);
  }

  virtual antlrcpp::Any visitFilter_expr(aspectParser::Filter_exprContext *ctx) override {
    return visitChildren(ctx);
  }

  virtual antlrcpp::Any visitFilter_and(aspectParser::Filter_andContext *ctx) override {
    return visitChildren(ctx);
  }

  virtual antlrcpp::Any visitFilter_atom(aspectParser::Filter_atomContext *ctx) override {
    return visitChildren(ctx);
  }

  virtual antlrcpp::Any visitFilter_func_name(aspectParser::Filter_func_nameContext *ctx) override {
    return visitChildren(ctx);
  }

  virtual antlrcpp::Any visitAdvice(aspectParser::AdviceContext *ctx) override {
    return visitChildren(ctx);
  }

  virtual antlrcpp::Any visitAdvice_type(aspectParser::Advice_typeContext *ctx) override {
    return visitChildren(ctx);
  }

  virtual antlrcpp::Any visitPointcuts(aspectParser::PointcutsContext *ctx) override {
    return visitChildren(ctx);
  }

  virtual antlrcpp::Any visitOr_pointcuts(aspectParser::Or_pointcutsContext *ctx) override {
    return visitChildren(ctx);
  }

  virtual antlrcpp::Any visitUnary_pointcut(aspectParser::Unary_pointcutContext *ctx) override {
    return visitChildren(ctx);
  }

  virtual antlrcpp::Any visitBase_pointcut(aspectParser::Base_pointcutContext *ctx) override {
    return visitChildren(ctx);
  }

  virtual antlrcpp::Any visitParam(aspectParser::ParamContext *ctx) override {
    return visitChildren(ctx);
  }

  virtual antlrcpp::Any visitParam_list(aspectParser::Param_listContext *ctx) override {
    return visitChildren(ctx);
  }

  virtual antlrcpp::Any visitId_list(aspectParser::Id_listContext *ctx) override {
    return visitChildren(ctx);
  }

  virtual antlrcpp::Any visitId_scope(aspectParser::Id_scopeContext *ctx) override {
    return visitChildren(ctx);
  }

  virtual antlrcpp::Any visitType(aspectParser::TypeContext *ctx) override {
    return visitChildren(ctx);
  }

  virtual antlrcpp::Any visitCode_block(aspectParser::Code_blockContext *ctx) override {
    return visitChildren(ctx);
  }


};

}  // namespace antlrcpptest
