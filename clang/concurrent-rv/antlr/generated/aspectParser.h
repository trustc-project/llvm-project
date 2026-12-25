
// Generated from aspectParser.g4 by ANTLR 4.9.3

#pragma once


#include "antlr4-runtime.h"


namespace antlrcpptest {


class  aspectParser : public antlr4::Parser {
public:
  enum {
    INCLUDE = 1, HASH = 2, PERCENT = 3, ALL = 4, ASPECT = 5, LB = 6, RB = 7, 
    LP = 8, RP = 9, ADVICE = 10, COLON = 11, SCOPE = 12, SEMICOLON = 13, 
    EXECUTION = 14, CALL = 15, EXPR = 16, DEREF = 17, ASSIGN = 18, UD = 19, 
    END_PROGRAM = 20, AND = 21, OR = 22, NOT = 23, COMMA = 24, ARGS = 25, 
    RESULT = 26, ASTPOS = 27, TARGET = 28, WITHIN = 29, HOLDLOCK = 30, FILTER = 31, 
    MAY_REACH = 32, MAY_HAVE = 33, MUST_REACH = 34, MUST_HAVE = 35, BEFORE = 36, 
    AFTER = 37, AROUND = 38, VOID = 39, INT = 40, FLOAT = 41, CHAR = 42, 
    SHORT = 43, DOUBLE = 44, ASTERISK = 45, ID = 46, TEMPLATE = 47, WS = 48, 
    LEFT_ARROW = 49, RIGHT_ARROW = 50, HEADER_STRING_Q = 51, HEADER_STRING_T = 52, 
    STRING = 53, STRINGPOS = 54
  };

  enum {
    RuleStart = 0, RuleElement = 1, RuleHeader = 2, RuleAspect = 3, RuleAspect_block = 4, 
    RuleDeclaration = 5, RuleFilter = 6, RuleFilter_expr = 7, RuleFilter_and = 8, 
    RuleFilter_atom = 9, RuleFilter_func_name = 10, RuleAdvice = 11, RuleAdvice_type = 12, 
    RulePointcuts = 13, RuleOr_pointcuts = 14, RuleUnary_pointcut = 15, 
    RuleBase_pointcut = 16, RuleParam = 17, RuleParam_list = 18, RuleId_list = 19, 
    RuleId_scope = 20, RuleType = 21, RuleCode_block = 22
  };

  explicit aspectParser(antlr4::TokenStream *input);
  ~aspectParser();

  virtual std::string getGrammarFileName() const override;
  virtual const antlr4::atn::ATN& getATN() const override { return _atn; };
  virtual const std::vector<std::string>& getTokenNames() const override { return _tokenNames; }; // deprecated: use vocabulary instead.
  virtual const std::vector<std::string>& getRuleNames() const override;
  virtual antlr4::dfa::Vocabulary& getVocabulary() const override;


  class StartContext;
  class ElementContext;
  class HeaderContext;
  class AspectContext;
  class Aspect_blockContext;
  class DeclarationContext;
  class FilterContext;
  class Filter_exprContext;
  class Filter_andContext;
  class Filter_atomContext;
  class Filter_func_nameContext;
  class AdviceContext;
  class Advice_typeContext;
  class PointcutsContext;
  class Or_pointcutsContext;
  class Unary_pointcutContext;
  class Base_pointcutContext;
  class ParamContext;
  class Param_listContext;
  class Id_listContext;
  class Id_scopeContext;
  class TypeContext;
  class Code_blockContext; 

  class  StartContext : public antlr4::ParserRuleContext {
  public:
    StartContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    antlr4::tree::TerminalNode *EOF();
    std::vector<ElementContext *> element();
    ElementContext* element(size_t i);


    virtual antlrcpp::Any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  StartContext* start();

  class  ElementContext : public antlr4::ParserRuleContext {
  public:
    ElementContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    HeaderContext *header();
    AspectContext *aspect();


    virtual antlrcpp::Any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  ElementContext* element();

  class  HeaderContext : public antlr4::ParserRuleContext {
  public:
    HeaderContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    antlr4::tree::TerminalNode *HASH();
    antlr4::tree::TerminalNode *INCLUDE();
    antlr4::tree::TerminalNode *HEADER_STRING_Q();
    antlr4::tree::TerminalNode *HEADER_STRING_T();


    virtual antlrcpp::Any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  HeaderContext* header();

  class  AspectContext : public antlr4::ParserRuleContext {
  public:
    AspectContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    antlr4::tree::TerminalNode *ASPECT();
    antlr4::tree::TerminalNode *ID();
    Aspect_blockContext *aspect_block();


    virtual antlrcpp::Any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  AspectContext* aspect();

  class  Aspect_blockContext : public antlr4::ParserRuleContext {
  public:
    Aspect_blockContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    antlr4::tree::TerminalNode *LB();
    antlr4::tree::TerminalNode *RB();
    antlr4::tree::TerminalNode *SEMICOLON();
    std::vector<FilterContext *> filter();
    FilterContext* filter(size_t i);
    std::vector<DeclarationContext *> declaration();
    DeclarationContext* declaration(size_t i);


    virtual antlrcpp::Any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  Aspect_blockContext* aspect_block();

  class  DeclarationContext : public antlr4::ParserRuleContext {
  public:
    DeclarationContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    antlr4::tree::TerminalNode *ADVICE();
    PointcutsContext *pointcuts();
    antlr4::tree::TerminalNode *COLON();
    AdviceContext *advice();
    Code_blockContext *code_block();


    virtual antlrcpp::Any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  DeclarationContext* declaration();

  class  FilterContext : public antlr4::ParserRuleContext {
  public:
    FilterContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    antlr4::tree::TerminalNode *FILTER();
    antlr4::tree::TerminalNode *LP();
    Filter_exprContext *filter_expr();
    antlr4::tree::TerminalNode *RP();


    virtual antlrcpp::Any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  FilterContext* filter();

  class  Filter_exprContext : public antlr4::ParserRuleContext {
  public:
    Filter_exprContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    std::vector<Filter_andContext *> filter_and();
    Filter_andContext* filter_and(size_t i);
    std::vector<antlr4::tree::TerminalNode *> OR();
    antlr4::tree::TerminalNode* OR(size_t i);


    virtual antlrcpp::Any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  Filter_exprContext* filter_expr();

  class  Filter_andContext : public antlr4::ParserRuleContext {
  public:
    Filter_andContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    std::vector<Filter_atomContext *> filter_atom();
    Filter_atomContext* filter_atom(size_t i);
    std::vector<antlr4::tree::TerminalNode *> AND();
    antlr4::tree::TerminalNode* AND(size_t i);


    virtual antlrcpp::Any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  Filter_andContext* filter_and();

  class  Filter_atomContext : public antlr4::ParserRuleContext {
  public:
    Filter_atomContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    Filter_func_nameContext *filter_func_name();
    std::vector<antlr4::tree::TerminalNode *> LP();
    antlr4::tree::TerminalNode* LP(size_t i);
    antlr4::tree::TerminalNode *CALL();
    antlr4::tree::TerminalNode *STRING();
    std::vector<antlr4::tree::TerminalNode *> RP();
    antlr4::tree::TerminalNode* RP(size_t i);
    antlr4::tree::TerminalNode *COMMA();
    antlr4::tree::TerminalNode *ID();


    virtual antlrcpp::Any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  Filter_atomContext* filter_atom();

  class  Filter_func_nameContext : public antlr4::ParserRuleContext {
  public:
    Filter_func_nameContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    antlr4::tree::TerminalNode *MAY_REACH();
    antlr4::tree::TerminalNode *MAY_HAVE();
    antlr4::tree::TerminalNode *MUST_REACH();
    antlr4::tree::TerminalNode *MUST_HAVE();


    virtual antlrcpp::Any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  Filter_func_nameContext* filter_func_name();

  class  AdviceContext : public antlr4::ParserRuleContext {
  public:
    AdviceContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    Advice_typeContext *advice_type();
    antlr4::tree::TerminalNode *LP();
    antlr4::tree::TerminalNode *RP();
    Param_listContext *param_list();


    virtual antlrcpp::Any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  AdviceContext* advice();

  class  Advice_typeContext : public antlr4::ParserRuleContext {
  public:
    Advice_typeContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    antlr4::tree::TerminalNode *BEFORE();
    antlr4::tree::TerminalNode *AFTER();
    antlr4::tree::TerminalNode *AROUND();


    virtual antlrcpp::Any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  Advice_typeContext* advice_type();

  class  PointcutsContext : public antlr4::ParserRuleContext {
  public:
    PointcutsContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    Or_pointcutsContext *or_pointcuts();
    PointcutsContext *pointcuts();
    antlr4::tree::TerminalNode *AND();


    virtual antlrcpp::Any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  PointcutsContext* pointcuts();
  PointcutsContext* pointcuts(int precedence);
  class  Or_pointcutsContext : public antlr4::ParserRuleContext {
  public:
    Or_pointcutsContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    Unary_pointcutContext *unary_pointcut();
    antlr4::tree::TerminalNode *LP();
    Or_pointcutsContext *or_pointcuts();
    antlr4::tree::TerminalNode *OR();
    antlr4::tree::TerminalNode *RP();


    virtual antlrcpp::Any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  Or_pointcutsContext* or_pointcuts();
  Or_pointcutsContext* or_pointcuts(int precedence);
  class  Unary_pointcutContext : public antlr4::ParserRuleContext {
  public:
    Unary_pointcutContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    Base_pointcutContext *base_pointcut();
    antlr4::tree::TerminalNode *NOT();


    virtual antlrcpp::Any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  Unary_pointcutContext* unary_pointcut();

  class  Base_pointcutContext : public antlr4::ParserRuleContext {
  public:
    Base_pointcutContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    antlr4::tree::TerminalNode *CALL();
    antlr4::tree::TerminalNode *LP();
    antlr4::tree::TerminalNode *STRING();
    antlr4::tree::TerminalNode *RP();
    antlr4::tree::TerminalNode *EXPR();
    antlr4::tree::TerminalNode *EXECUTION();
    antlr4::tree::TerminalNode *ARGS();
    Id_listContext *id_list();
    antlr4::tree::TerminalNode *RESULT();
    antlr4::tree::TerminalNode *ID();
    antlr4::tree::TerminalNode *ASTPOS();
    antlr4::tree::TerminalNode *TARGET();
    antlr4::tree::TerminalNode *WITHIN();
    antlr4::tree::TerminalNode *DEREF();
    antlr4::tree::TerminalNode *END_PROGRAM();
    antlr4::tree::TerminalNode *HOLDLOCK();
    antlr4::tree::TerminalNode *ASSIGN();
    antlr4::tree::TerminalNode *UD();


    virtual antlrcpp::Any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  Base_pointcutContext* base_pointcut();

  class  ParamContext : public antlr4::ParserRuleContext {
  public:
    ParamContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    TypeContext *type();
    antlr4::tree::TerminalNode *ID();
    antlr4::tree::TerminalNode *ASTERISK();


    virtual antlrcpp::Any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  ParamContext* param();

  class  Param_listContext : public antlr4::ParserRuleContext {
  public:
    Param_listContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    ParamContext *param();
    Param_listContext *param_list();
    antlr4::tree::TerminalNode *COMMA();


    virtual antlrcpp::Any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  Param_listContext* param_list();
  Param_listContext* param_list(int precedence);
  class  Id_listContext : public antlr4::ParserRuleContext {
  public:
    Id_listContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    antlr4::tree::TerminalNode *ID();
    Id_listContext *id_list();
    antlr4::tree::TerminalNode *COMMA();


    virtual antlrcpp::Any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  Id_listContext* id_list();
  Id_listContext* id_list(int precedence);
  class  Id_scopeContext : public antlr4::ParserRuleContext {
  public:
    Id_scopeContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    antlr4::tree::TerminalNode *ID();
    antlr4::tree::TerminalNode *TEMPLATE();
    Id_scopeContext *id_scope();
    antlr4::tree::TerminalNode *SCOPE();


    virtual antlrcpp::Any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  Id_scopeContext* id_scope();
  Id_scopeContext* id_scope(int precedence);
  class  TypeContext : public antlr4::ParserRuleContext {
  public:
    TypeContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    antlr4::tree::TerminalNode *VOID();
    antlr4::tree::TerminalNode *INT();
    antlr4::tree::TerminalNode *FLOAT();
    antlr4::tree::TerminalNode *CHAR();
    antlr4::tree::TerminalNode *SHORT();
    antlr4::tree::TerminalNode *DOUBLE();
    Id_scopeContext *id_scope();


    virtual antlrcpp::Any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  TypeContext* type();

  class  Code_blockContext : public antlr4::ParserRuleContext {
  public:
    Code_blockContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    antlr4::tree::TerminalNode *LB();
    antlr4::tree::TerminalNode *RB();


    virtual antlrcpp::Any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  Code_blockContext* code_block();


  virtual bool sempred(antlr4::RuleContext *_localctx, size_t ruleIndex, size_t predicateIndex) override;
  bool pointcutsSempred(PointcutsContext *_localctx, size_t predicateIndex);
  bool or_pointcutsSempred(Or_pointcutsContext *_localctx, size_t predicateIndex);
  bool param_listSempred(Param_listContext *_localctx, size_t predicateIndex);
  bool id_listSempred(Id_listContext *_localctx, size_t predicateIndex);
  bool id_scopeSempred(Id_scopeContext *_localctx, size_t predicateIndex);

private:
  static std::vector<antlr4::dfa::DFA> _decisionToDFA;
  static antlr4::atn::PredictionContextCache _sharedContextCache;
  static std::vector<std::string> _ruleNames;
  static std::vector<std::string> _tokenNames;

  static std::vector<std::string> _literalNames;
  static std::vector<std::string> _symbolicNames;
  static antlr4::dfa::Vocabulary _vocabulary;
  static antlr4::atn::ATN _atn;
  static std::vector<uint16_t> _serializedATN;


  struct Initializer {
    Initializer();
  };
  static Initializer _init;
};

}  // namespace antlrcpptest
