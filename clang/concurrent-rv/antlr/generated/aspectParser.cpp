
// Generated from aspectParser.g4 by ANTLR 4.9.3


#include "aspectParserVisitor.h"

#include "aspectParser.h"


using namespace antlrcpp;
using namespace antlrcpptest;
using namespace antlr4;

aspectParser::aspectParser(TokenStream *input) : Parser(input) {
  _interpreter = new atn::ParserATNSimulator(this, _atn, _decisionToDFA, _sharedContextCache);
}

aspectParser::~aspectParser() {
  delete _interpreter;
}

std::string aspectParser::getGrammarFileName() const {
  return "aspectParser.g4";
}

const std::vector<std::string>& aspectParser::getRuleNames() const {
  return _ruleNames;
}

dfa::Vocabulary& aspectParser::getVocabulary() const {
  return _vocabulary;
}


//----------------- StartContext ------------------------------------------------------------------

aspectParser::StartContext::StartContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

tree::TerminalNode* aspectParser::StartContext::EOF() {
  return getToken(aspectParser::EOF, 0);
}

std::vector<aspectParser::ElementContext *> aspectParser::StartContext::element() {
  return getRuleContexts<aspectParser::ElementContext>();
}

aspectParser::ElementContext* aspectParser::StartContext::element(size_t i) {
  return getRuleContext<aspectParser::ElementContext>(i);
}


size_t aspectParser::StartContext::getRuleIndex() const {
  return aspectParser::RuleStart;
}


antlrcpp::Any aspectParser::StartContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<aspectParserVisitor*>(visitor))
    return parserVisitor->visitStart(this);
  else
    return visitor->visitChildren(this);
}

aspectParser::StartContext* aspectParser::start() {
  StartContext *_localctx = _tracker.createInstance<StartContext>(_ctx, getState());
  enterRule(_localctx, 0, aspectParser::RuleStart);
  size_t _la = 0;

#if __cplusplus > 201703L
  auto onExit = finally([=, this] {
#else
  auto onExit = finally([=] {
#endif
    exitRule();
  });
  try {
    enterOuterAlt(_localctx, 1);
    setState(49);
    _errHandler->sync(this);
    _la = _input->LA(1);
    while (_la == aspectParser::HASH

    || _la == aspectParser::ASPECT) {
      setState(46);
      element();
      setState(51);
      _errHandler->sync(this);
      _la = _input->LA(1);
    }
    setState(52);
    match(aspectParser::EOF);
   
  }
  catch (RecognitionException &e) {
    _errHandler->reportError(this, e);
    _localctx->exception = std::current_exception();
    _errHandler->recover(this, _localctx->exception);
  }

  return _localctx;
}

//----------------- ElementContext ------------------------------------------------------------------

aspectParser::ElementContext::ElementContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

aspectParser::HeaderContext* aspectParser::ElementContext::header() {
  return getRuleContext<aspectParser::HeaderContext>(0);
}

aspectParser::AspectContext* aspectParser::ElementContext::aspect() {
  return getRuleContext<aspectParser::AspectContext>(0);
}


size_t aspectParser::ElementContext::getRuleIndex() const {
  return aspectParser::RuleElement;
}


antlrcpp::Any aspectParser::ElementContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<aspectParserVisitor*>(visitor))
    return parserVisitor->visitElement(this);
  else
    return visitor->visitChildren(this);
}

aspectParser::ElementContext* aspectParser::element() {
  ElementContext *_localctx = _tracker.createInstance<ElementContext>(_ctx, getState());
  enterRule(_localctx, 2, aspectParser::RuleElement);

#if __cplusplus > 201703L
  auto onExit = finally([=, this] {
#else
  auto onExit = finally([=] {
#endif
    exitRule();
  });
  try {
    setState(56);
    _errHandler->sync(this);
    switch (_input->LA(1)) {
      case aspectParser::HASH: {
        enterOuterAlt(_localctx, 1);
        setState(54);
        header();
        break;
      }

      case aspectParser::ASPECT: {
        enterOuterAlt(_localctx, 2);
        setState(55);
        aspect();
        break;
      }

    default:
      throw NoViableAltException(this);
    }
   
  }
  catch (RecognitionException &e) {
    _errHandler->reportError(this, e);
    _localctx->exception = std::current_exception();
    _errHandler->recover(this, _localctx->exception);
  }

  return _localctx;
}

//----------------- HeaderContext ------------------------------------------------------------------

aspectParser::HeaderContext::HeaderContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

tree::TerminalNode* aspectParser::HeaderContext::HASH() {
  return getToken(aspectParser::HASH, 0);
}

tree::TerminalNode* aspectParser::HeaderContext::INCLUDE() {
  return getToken(aspectParser::INCLUDE, 0);
}

tree::TerminalNode* aspectParser::HeaderContext::HEADER_STRING_Q() {
  return getToken(aspectParser::HEADER_STRING_Q, 0);
}

tree::TerminalNode* aspectParser::HeaderContext::HEADER_STRING_T() {
  return getToken(aspectParser::HEADER_STRING_T, 0);
}


size_t aspectParser::HeaderContext::getRuleIndex() const {
  return aspectParser::RuleHeader;
}


antlrcpp::Any aspectParser::HeaderContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<aspectParserVisitor*>(visitor))
    return parserVisitor->visitHeader(this);
  else
    return visitor->visitChildren(this);
}

aspectParser::HeaderContext* aspectParser::header() {
  HeaderContext *_localctx = _tracker.createInstance<HeaderContext>(_ctx, getState());
  enterRule(_localctx, 4, aspectParser::RuleHeader);

#if __cplusplus > 201703L
  auto onExit = finally([=, this] {
#else
  auto onExit = finally([=] {
#endif
    exitRule();
  });
  try {
    setState(64);
    _errHandler->sync(this);
    switch (getInterpreter<atn::ParserATNSimulator>()->adaptivePredict(_input, 2, _ctx)) {
    case 1: {
      enterOuterAlt(_localctx, 1);
      setState(58);
      match(aspectParser::HASH);
      setState(59);
      match(aspectParser::INCLUDE);
      setState(60);
      match(aspectParser::HEADER_STRING_Q);
      break;
    }

    case 2: {
      enterOuterAlt(_localctx, 2);
      setState(61);
      match(aspectParser::HASH);
      setState(62);
      match(aspectParser::INCLUDE);
      setState(63);
      match(aspectParser::HEADER_STRING_T);
      break;
    }

    default:
      break;
    }
   
  }
  catch (RecognitionException &e) {
    _errHandler->reportError(this, e);
    _localctx->exception = std::current_exception();
    _errHandler->recover(this, _localctx->exception);
  }

  return _localctx;
}

//----------------- AspectContext ------------------------------------------------------------------

aspectParser::AspectContext::AspectContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

tree::TerminalNode* aspectParser::AspectContext::ASPECT() {
  return getToken(aspectParser::ASPECT, 0);
}

tree::TerminalNode* aspectParser::AspectContext::ID() {
  return getToken(aspectParser::ID, 0);
}

aspectParser::Aspect_blockContext* aspectParser::AspectContext::aspect_block() {
  return getRuleContext<aspectParser::Aspect_blockContext>(0);
}


size_t aspectParser::AspectContext::getRuleIndex() const {
  return aspectParser::RuleAspect;
}


antlrcpp::Any aspectParser::AspectContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<aspectParserVisitor*>(visitor))
    return parserVisitor->visitAspect(this);
  else
    return visitor->visitChildren(this);
}

aspectParser::AspectContext* aspectParser::aspect() {
  AspectContext *_localctx = _tracker.createInstance<AspectContext>(_ctx, getState());
  enterRule(_localctx, 6, aspectParser::RuleAspect);

#if __cplusplus > 201703L
  auto onExit = finally([=, this] {
#else
  auto onExit = finally([=] {
#endif
    exitRule();
  });
  try {
    enterOuterAlt(_localctx, 1);
    setState(66);
    match(aspectParser::ASPECT);
    setState(67);
    match(aspectParser::ID);
    setState(68);
    aspect_block();
   
  }
  catch (RecognitionException &e) {
    _errHandler->reportError(this, e);
    _localctx->exception = std::current_exception();
    _errHandler->recover(this, _localctx->exception);
  }

  return _localctx;
}

//----------------- Aspect_blockContext ------------------------------------------------------------------

aspectParser::Aspect_blockContext::Aspect_blockContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

tree::TerminalNode* aspectParser::Aspect_blockContext::LB() {
  return getToken(aspectParser::LB, 0);
}

tree::TerminalNode* aspectParser::Aspect_blockContext::RB() {
  return getToken(aspectParser::RB, 0);
}

tree::TerminalNode* aspectParser::Aspect_blockContext::SEMICOLON() {
  return getToken(aspectParser::SEMICOLON, 0);
}

std::vector<aspectParser::FilterContext *> aspectParser::Aspect_blockContext::filter() {
  return getRuleContexts<aspectParser::FilterContext>();
}

aspectParser::FilterContext* aspectParser::Aspect_blockContext::filter(size_t i) {
  return getRuleContext<aspectParser::FilterContext>(i);
}

std::vector<aspectParser::DeclarationContext *> aspectParser::Aspect_blockContext::declaration() {
  return getRuleContexts<aspectParser::DeclarationContext>();
}

aspectParser::DeclarationContext* aspectParser::Aspect_blockContext::declaration(size_t i) {
  return getRuleContext<aspectParser::DeclarationContext>(i);
}


size_t aspectParser::Aspect_blockContext::getRuleIndex() const {
  return aspectParser::RuleAspect_block;
}


antlrcpp::Any aspectParser::Aspect_blockContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<aspectParserVisitor*>(visitor))
    return parserVisitor->visitAspect_block(this);
  else
    return visitor->visitChildren(this);
}

aspectParser::Aspect_blockContext* aspectParser::aspect_block() {
  Aspect_blockContext *_localctx = _tracker.createInstance<Aspect_blockContext>(_ctx, getState());
  enterRule(_localctx, 8, aspectParser::RuleAspect_block);
  size_t _la = 0;

#if __cplusplus > 201703L
  auto onExit = finally([=, this] {
#else
  auto onExit = finally([=] {
#endif
    exitRule();
  });
  try {
    enterOuterAlt(_localctx, 1);
    setState(70);
    match(aspectParser::LB);
    setState(75);
    _errHandler->sync(this);
    _la = _input->LA(1);
    while (_la == aspectParser::ADVICE

    || _la == aspectParser::FILTER) {
      setState(73);
      _errHandler->sync(this);
      switch (_input->LA(1)) {
        case aspectParser::FILTER: {
          setState(71);
          filter();
          break;
        }

        case aspectParser::ADVICE: {
          setState(72);
          declaration();
          break;
        }

      default:
        throw NoViableAltException(this);
      }
      setState(77);
      _errHandler->sync(this);
      _la = _input->LA(1);
    }
    setState(78);
    match(aspectParser::RB);
    setState(79);
    match(aspectParser::SEMICOLON);
   
  }
  catch (RecognitionException &e) {
    _errHandler->reportError(this, e);
    _localctx->exception = std::current_exception();
    _errHandler->recover(this, _localctx->exception);
  }

  return _localctx;
}

//----------------- DeclarationContext ------------------------------------------------------------------

aspectParser::DeclarationContext::DeclarationContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

tree::TerminalNode* aspectParser::DeclarationContext::ADVICE() {
  return getToken(aspectParser::ADVICE, 0);
}

aspectParser::PointcutsContext* aspectParser::DeclarationContext::pointcuts() {
  return getRuleContext<aspectParser::PointcutsContext>(0);
}

tree::TerminalNode* aspectParser::DeclarationContext::COLON() {
  return getToken(aspectParser::COLON, 0);
}

aspectParser::AdviceContext* aspectParser::DeclarationContext::advice() {
  return getRuleContext<aspectParser::AdviceContext>(0);
}

aspectParser::Code_blockContext* aspectParser::DeclarationContext::code_block() {
  return getRuleContext<aspectParser::Code_blockContext>(0);
}


size_t aspectParser::DeclarationContext::getRuleIndex() const {
  return aspectParser::RuleDeclaration;
}


antlrcpp::Any aspectParser::DeclarationContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<aspectParserVisitor*>(visitor))
    return parserVisitor->visitDeclaration(this);
  else
    return visitor->visitChildren(this);
}

aspectParser::DeclarationContext* aspectParser::declaration() {
  DeclarationContext *_localctx = _tracker.createInstance<DeclarationContext>(_ctx, getState());
  enterRule(_localctx, 10, aspectParser::RuleDeclaration);

#if __cplusplus > 201703L
  auto onExit = finally([=, this] {
#else
  auto onExit = finally([=] {
#endif
    exitRule();
  });
  try {
    enterOuterAlt(_localctx, 1);
    setState(81);
    match(aspectParser::ADVICE);
    setState(82);
    pointcuts(0);
    setState(83);
    match(aspectParser::COLON);
    setState(84);
    advice();
    setState(85);
    code_block();
   
  }
  catch (RecognitionException &e) {
    _errHandler->reportError(this, e);
    _localctx->exception = std::current_exception();
    _errHandler->recover(this, _localctx->exception);
  }

  return _localctx;
}

//----------------- FilterContext ------------------------------------------------------------------

aspectParser::FilterContext::FilterContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

tree::TerminalNode* aspectParser::FilterContext::FILTER() {
  return getToken(aspectParser::FILTER, 0);
}

tree::TerminalNode* aspectParser::FilterContext::LP() {
  return getToken(aspectParser::LP, 0);
}

aspectParser::Filter_exprContext* aspectParser::FilterContext::filter_expr() {
  return getRuleContext<aspectParser::Filter_exprContext>(0);
}

tree::TerminalNode* aspectParser::FilterContext::RP() {
  return getToken(aspectParser::RP, 0);
}


size_t aspectParser::FilterContext::getRuleIndex() const {
  return aspectParser::RuleFilter;
}


antlrcpp::Any aspectParser::FilterContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<aspectParserVisitor*>(visitor))
    return parserVisitor->visitFilter(this);
  else
    return visitor->visitChildren(this);
}

aspectParser::FilterContext* aspectParser::filter() {
  FilterContext *_localctx = _tracker.createInstance<FilterContext>(_ctx, getState());
  enterRule(_localctx, 12, aspectParser::RuleFilter);

#if __cplusplus > 201703L
  auto onExit = finally([=, this] {
#else
  auto onExit = finally([=] {
#endif
    exitRule();
  });
  try {
    enterOuterAlt(_localctx, 1);
    setState(87);
    match(aspectParser::FILTER);
    setState(88);
    match(aspectParser::LP);
    setState(89);
    filter_expr();
    setState(90);
    match(aspectParser::RP);
   
  }
  catch (RecognitionException &e) {
    _errHandler->reportError(this, e);
    _localctx->exception = std::current_exception();
    _errHandler->recover(this, _localctx->exception);
  }

  return _localctx;
}

//----------------- Filter_exprContext ------------------------------------------------------------------

aspectParser::Filter_exprContext::Filter_exprContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

std::vector<aspectParser::Filter_andContext *> aspectParser::Filter_exprContext::filter_and() {
  return getRuleContexts<aspectParser::Filter_andContext>();
}

aspectParser::Filter_andContext* aspectParser::Filter_exprContext::filter_and(size_t i) {
  return getRuleContext<aspectParser::Filter_andContext>(i);
}

std::vector<tree::TerminalNode *> aspectParser::Filter_exprContext::OR() {
  return getTokens(aspectParser::OR);
}

tree::TerminalNode* aspectParser::Filter_exprContext::OR(size_t i) {
  return getToken(aspectParser::OR, i);
}


size_t aspectParser::Filter_exprContext::getRuleIndex() const {
  return aspectParser::RuleFilter_expr;
}


antlrcpp::Any aspectParser::Filter_exprContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<aspectParserVisitor*>(visitor))
    return parserVisitor->visitFilter_expr(this);
  else
    return visitor->visitChildren(this);
}

aspectParser::Filter_exprContext* aspectParser::filter_expr() {
  Filter_exprContext *_localctx = _tracker.createInstance<Filter_exprContext>(_ctx, getState());
  enterRule(_localctx, 14, aspectParser::RuleFilter_expr);
  size_t _la = 0;

#if __cplusplus > 201703L
  auto onExit = finally([=, this] {
#else
  auto onExit = finally([=] {
#endif
    exitRule();
  });
  try {
    enterOuterAlt(_localctx, 1);
    setState(92);
    filter_and();
    setState(97);
    _errHandler->sync(this);
    _la = _input->LA(1);
    while (_la == aspectParser::OR) {
      setState(93);
      match(aspectParser::OR);
      setState(94);
      filter_and();
      setState(99);
      _errHandler->sync(this);
      _la = _input->LA(1);
    }
   
  }
  catch (RecognitionException &e) {
    _errHandler->reportError(this, e);
    _localctx->exception = std::current_exception();
    _errHandler->recover(this, _localctx->exception);
  }

  return _localctx;
}

//----------------- Filter_andContext ------------------------------------------------------------------

aspectParser::Filter_andContext::Filter_andContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

std::vector<aspectParser::Filter_atomContext *> aspectParser::Filter_andContext::filter_atom() {
  return getRuleContexts<aspectParser::Filter_atomContext>();
}

aspectParser::Filter_atomContext* aspectParser::Filter_andContext::filter_atom(size_t i) {
  return getRuleContext<aspectParser::Filter_atomContext>(i);
}

std::vector<tree::TerminalNode *> aspectParser::Filter_andContext::AND() {
  return getTokens(aspectParser::AND);
}

tree::TerminalNode* aspectParser::Filter_andContext::AND(size_t i) {
  return getToken(aspectParser::AND, i);
}


size_t aspectParser::Filter_andContext::getRuleIndex() const {
  return aspectParser::RuleFilter_and;
}


antlrcpp::Any aspectParser::Filter_andContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<aspectParserVisitor*>(visitor))
    return parserVisitor->visitFilter_and(this);
  else
    return visitor->visitChildren(this);
}

aspectParser::Filter_andContext* aspectParser::filter_and() {
  Filter_andContext *_localctx = _tracker.createInstance<Filter_andContext>(_ctx, getState());
  enterRule(_localctx, 16, aspectParser::RuleFilter_and);
  size_t _la = 0;

#if __cplusplus > 201703L
  auto onExit = finally([=, this] {
#else
  auto onExit = finally([=] {
#endif
    exitRule();
  });
  try {
    enterOuterAlt(_localctx, 1);
    setState(100);
    filter_atom();
    setState(105);
    _errHandler->sync(this);
    _la = _input->LA(1);
    while (_la == aspectParser::AND) {
      setState(101);
      match(aspectParser::AND);
      setState(102);
      filter_atom();
      setState(107);
      _errHandler->sync(this);
      _la = _input->LA(1);
    }
   
  }
  catch (RecognitionException &e) {
    _errHandler->reportError(this, e);
    _localctx->exception = std::current_exception();
    _errHandler->recover(this, _localctx->exception);
  }

  return _localctx;
}

//----------------- Filter_atomContext ------------------------------------------------------------------

aspectParser::Filter_atomContext::Filter_atomContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

aspectParser::Filter_func_nameContext* aspectParser::Filter_atomContext::filter_func_name() {
  return getRuleContext<aspectParser::Filter_func_nameContext>(0);
}

std::vector<tree::TerminalNode *> aspectParser::Filter_atomContext::LP() {
  return getTokens(aspectParser::LP);
}

tree::TerminalNode* aspectParser::Filter_atomContext::LP(size_t i) {
  return getToken(aspectParser::LP, i);
}

tree::TerminalNode* aspectParser::Filter_atomContext::CALL() {
  return getToken(aspectParser::CALL, 0);
}

tree::TerminalNode* aspectParser::Filter_atomContext::STRING() {
  return getToken(aspectParser::STRING, 0);
}

std::vector<tree::TerminalNode *> aspectParser::Filter_atomContext::RP() {
  return getTokens(aspectParser::RP);
}

tree::TerminalNode* aspectParser::Filter_atomContext::RP(size_t i) {
  return getToken(aspectParser::RP, i);
}

tree::TerminalNode* aspectParser::Filter_atomContext::COMMA() {
  return getToken(aspectParser::COMMA, 0);
}

tree::TerminalNode* aspectParser::Filter_atomContext::ID() {
  return getToken(aspectParser::ID, 0);
}


size_t aspectParser::Filter_atomContext::getRuleIndex() const {
  return aspectParser::RuleFilter_atom;
}


antlrcpp::Any aspectParser::Filter_atomContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<aspectParserVisitor*>(visitor))
    return parserVisitor->visitFilter_atom(this);
  else
    return visitor->visitChildren(this);
}

aspectParser::Filter_atomContext* aspectParser::filter_atom() {
  Filter_atomContext *_localctx = _tracker.createInstance<Filter_atomContext>(_ctx, getState());
  enterRule(_localctx, 18, aspectParser::RuleFilter_atom);

#if __cplusplus > 201703L
  auto onExit = finally([=, this] {
#else
  auto onExit = finally([=] {
#endif
    exitRule();
  });
  try {
    enterOuterAlt(_localctx, 1);
    setState(108);
    filter_func_name();
    setState(109);
    match(aspectParser::LP);
    setState(110);
    match(aspectParser::CALL);
    setState(111);
    match(aspectParser::LP);
    setState(112);
    match(aspectParser::STRING);
    setState(113);
    match(aspectParser::RP);
    setState(114);
    match(aspectParser::COMMA);
    setState(115);
    match(aspectParser::ID);
    setState(116);
    match(aspectParser::RP);
   
  }
  catch (RecognitionException &e) {
    _errHandler->reportError(this, e);
    _localctx->exception = std::current_exception();
    _errHandler->recover(this, _localctx->exception);
  }

  return _localctx;
}

//----------------- Filter_func_nameContext ------------------------------------------------------------------

aspectParser::Filter_func_nameContext::Filter_func_nameContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

tree::TerminalNode* aspectParser::Filter_func_nameContext::MAY_REACH() {
  return getToken(aspectParser::MAY_REACH, 0);
}

tree::TerminalNode* aspectParser::Filter_func_nameContext::MAY_HAVE() {
  return getToken(aspectParser::MAY_HAVE, 0);
}

tree::TerminalNode* aspectParser::Filter_func_nameContext::MUST_REACH() {
  return getToken(aspectParser::MUST_REACH, 0);
}

tree::TerminalNode* aspectParser::Filter_func_nameContext::MUST_HAVE() {
  return getToken(aspectParser::MUST_HAVE, 0);
}


size_t aspectParser::Filter_func_nameContext::getRuleIndex() const {
  return aspectParser::RuleFilter_func_name;
}


antlrcpp::Any aspectParser::Filter_func_nameContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<aspectParserVisitor*>(visitor))
    return parserVisitor->visitFilter_func_name(this);
  else
    return visitor->visitChildren(this);
}

aspectParser::Filter_func_nameContext* aspectParser::filter_func_name() {
  Filter_func_nameContext *_localctx = _tracker.createInstance<Filter_func_nameContext>(_ctx, getState());
  enterRule(_localctx, 20, aspectParser::RuleFilter_func_name);
  size_t _la = 0;

#if __cplusplus > 201703L
  auto onExit = finally([=, this] {
#else
  auto onExit = finally([=] {
#endif
    exitRule();
  });
  try {
    enterOuterAlt(_localctx, 1);
    setState(118);
    _la = _input->LA(1);
    if (!((((_la & ~ 0x3fULL) == 0) &&
      ((1ULL << _la) & ((1ULL << aspectParser::MAY_REACH)
      | (1ULL << aspectParser::MAY_HAVE)
      | (1ULL << aspectParser::MUST_REACH)
      | (1ULL << aspectParser::MUST_HAVE))) != 0))) {
    _errHandler->recoverInline(this);
    }
    else {
      _errHandler->reportMatch(this);
      consume();
    }
   
  }
  catch (RecognitionException &e) {
    _errHandler->reportError(this, e);
    _localctx->exception = std::current_exception();
    _errHandler->recover(this, _localctx->exception);
  }

  return _localctx;
}

//----------------- AdviceContext ------------------------------------------------------------------

aspectParser::AdviceContext::AdviceContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

aspectParser::Advice_typeContext* aspectParser::AdviceContext::advice_type() {
  return getRuleContext<aspectParser::Advice_typeContext>(0);
}

tree::TerminalNode* aspectParser::AdviceContext::LP() {
  return getToken(aspectParser::LP, 0);
}

tree::TerminalNode* aspectParser::AdviceContext::RP() {
  return getToken(aspectParser::RP, 0);
}

aspectParser::Param_listContext* aspectParser::AdviceContext::param_list() {
  return getRuleContext<aspectParser::Param_listContext>(0);
}


size_t aspectParser::AdviceContext::getRuleIndex() const {
  return aspectParser::RuleAdvice;
}


antlrcpp::Any aspectParser::AdviceContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<aspectParserVisitor*>(visitor))
    return parserVisitor->visitAdvice(this);
  else
    return visitor->visitChildren(this);
}

aspectParser::AdviceContext* aspectParser::advice() {
  AdviceContext *_localctx = _tracker.createInstance<AdviceContext>(_ctx, getState());
  enterRule(_localctx, 22, aspectParser::RuleAdvice);
  size_t _la = 0;

#if __cplusplus > 201703L
  auto onExit = finally([=, this] {
#else
  auto onExit = finally([=] {
#endif
    exitRule();
  });
  try {
    enterOuterAlt(_localctx, 1);
    setState(120);
    advice_type();
    setState(121);
    match(aspectParser::LP);
    setState(123);
    _errHandler->sync(this);

    _la = _input->LA(1);
    if ((((_la & ~ 0x3fULL) == 0) &&
      ((1ULL << _la) & ((1ULL << aspectParser::VOID)
      | (1ULL << aspectParser::INT)
      | (1ULL << aspectParser::FLOAT)
      | (1ULL << aspectParser::CHAR)
      | (1ULL << aspectParser::SHORT)
      | (1ULL << aspectParser::DOUBLE)
      | (1ULL << aspectParser::ID))) != 0)) {
      setState(122);
      param_list(0);
    }
    setState(125);
    match(aspectParser::RP);
   
  }
  catch (RecognitionException &e) {
    _errHandler->reportError(this, e);
    _localctx->exception = std::current_exception();
    _errHandler->recover(this, _localctx->exception);
  }

  return _localctx;
}

//----------------- Advice_typeContext ------------------------------------------------------------------

aspectParser::Advice_typeContext::Advice_typeContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

tree::TerminalNode* aspectParser::Advice_typeContext::BEFORE() {
  return getToken(aspectParser::BEFORE, 0);
}

tree::TerminalNode* aspectParser::Advice_typeContext::AFTER() {
  return getToken(aspectParser::AFTER, 0);
}

tree::TerminalNode* aspectParser::Advice_typeContext::AROUND() {
  return getToken(aspectParser::AROUND, 0);
}


size_t aspectParser::Advice_typeContext::getRuleIndex() const {
  return aspectParser::RuleAdvice_type;
}


antlrcpp::Any aspectParser::Advice_typeContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<aspectParserVisitor*>(visitor))
    return parserVisitor->visitAdvice_type(this);
  else
    return visitor->visitChildren(this);
}

aspectParser::Advice_typeContext* aspectParser::advice_type() {
  Advice_typeContext *_localctx = _tracker.createInstance<Advice_typeContext>(_ctx, getState());
  enterRule(_localctx, 24, aspectParser::RuleAdvice_type);
  size_t _la = 0;

#if __cplusplus > 201703L
  auto onExit = finally([=, this] {
#else
  auto onExit = finally([=] {
#endif
    exitRule();
  });
  try {
    enterOuterAlt(_localctx, 1);
    setState(127);
    _la = _input->LA(1);
    if (!((((_la & ~ 0x3fULL) == 0) &&
      ((1ULL << _la) & ((1ULL << aspectParser::BEFORE)
      | (1ULL << aspectParser::AFTER)
      | (1ULL << aspectParser::AROUND))) != 0))) {
    _errHandler->recoverInline(this);
    }
    else {
      _errHandler->reportMatch(this);
      consume();
    }
   
  }
  catch (RecognitionException &e) {
    _errHandler->reportError(this, e);
    _localctx->exception = std::current_exception();
    _errHandler->recover(this, _localctx->exception);
  }

  return _localctx;
}

//----------------- PointcutsContext ------------------------------------------------------------------

aspectParser::PointcutsContext::PointcutsContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

aspectParser::Or_pointcutsContext* aspectParser::PointcutsContext::or_pointcuts() {
  return getRuleContext<aspectParser::Or_pointcutsContext>(0);
}

aspectParser::PointcutsContext* aspectParser::PointcutsContext::pointcuts() {
  return getRuleContext<aspectParser::PointcutsContext>(0);
}

tree::TerminalNode* aspectParser::PointcutsContext::AND() {
  return getToken(aspectParser::AND, 0);
}


size_t aspectParser::PointcutsContext::getRuleIndex() const {
  return aspectParser::RulePointcuts;
}


antlrcpp::Any aspectParser::PointcutsContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<aspectParserVisitor*>(visitor))
    return parserVisitor->visitPointcuts(this);
  else
    return visitor->visitChildren(this);
}


aspectParser::PointcutsContext* aspectParser::pointcuts() {
   return pointcuts(0);
}

aspectParser::PointcutsContext* aspectParser::pointcuts(int precedence) {
  ParserRuleContext *parentContext = _ctx;
  size_t parentState = getState();
  aspectParser::PointcutsContext *_localctx = _tracker.createInstance<PointcutsContext>(_ctx, parentState);
  aspectParser::PointcutsContext *previousContext = _localctx;
  (void)previousContext; // Silence compiler, in case the context is not used by generated code.
  size_t startState = 26;
  enterRecursionRule(_localctx, 26, aspectParser::RulePointcuts, precedence);

    

#if __cplusplus > 201703L
  auto onExit = finally([=, this] {
#else
  auto onExit = finally([=] {
#endif
    unrollRecursionContexts(parentContext);
  });
  try {
    size_t alt;
    enterOuterAlt(_localctx, 1);
    setState(130);
    or_pointcuts(0);
    _ctx->stop = _input->LT(-1);
    setState(137);
    _errHandler->sync(this);
    alt = getInterpreter<atn::ParserATNSimulator>()->adaptivePredict(_input, 8, _ctx);
    while (alt != 2 && alt != atn::ATN::INVALID_ALT_NUMBER) {
      if (alt == 1) {
        if (!_parseListeners.empty())
          triggerExitRuleEvent();
        previousContext = _localctx;
        _localctx = _tracker.createInstance<PointcutsContext>(parentContext, parentState);
        pushNewRecursionContext(_localctx, startState, RulePointcuts);
        setState(132);

        if (!(precpred(_ctx, 1))) throw FailedPredicateException(this, "precpred(_ctx, 1)");
        setState(133);
        match(aspectParser::AND);
        setState(134);
        or_pointcuts(0); 
      }
      setState(139);
      _errHandler->sync(this);
      alt = getInterpreter<atn::ParserATNSimulator>()->adaptivePredict(_input, 8, _ctx);
    }
  }
  catch (RecognitionException &e) {
    _errHandler->reportError(this, e);
    _localctx->exception = std::current_exception();
    _errHandler->recover(this, _localctx->exception);
  }
  return _localctx;
}

//----------------- Or_pointcutsContext ------------------------------------------------------------------

aspectParser::Or_pointcutsContext::Or_pointcutsContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

aspectParser::Unary_pointcutContext* aspectParser::Or_pointcutsContext::unary_pointcut() {
  return getRuleContext<aspectParser::Unary_pointcutContext>(0);
}

tree::TerminalNode* aspectParser::Or_pointcutsContext::LP() {
  return getToken(aspectParser::LP, 0);
}

aspectParser::Or_pointcutsContext* aspectParser::Or_pointcutsContext::or_pointcuts() {
  return getRuleContext<aspectParser::Or_pointcutsContext>(0);
}

tree::TerminalNode* aspectParser::Or_pointcutsContext::OR() {
  return getToken(aspectParser::OR, 0);
}

tree::TerminalNode* aspectParser::Or_pointcutsContext::RP() {
  return getToken(aspectParser::RP, 0);
}


size_t aspectParser::Or_pointcutsContext::getRuleIndex() const {
  return aspectParser::RuleOr_pointcuts;
}


antlrcpp::Any aspectParser::Or_pointcutsContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<aspectParserVisitor*>(visitor))
    return parserVisitor->visitOr_pointcuts(this);
  else
    return visitor->visitChildren(this);
}


aspectParser::Or_pointcutsContext* aspectParser::or_pointcuts() {
   return or_pointcuts(0);
}

aspectParser::Or_pointcutsContext* aspectParser::or_pointcuts(int precedence) {
  ParserRuleContext *parentContext = _ctx;
  size_t parentState = getState();
  aspectParser::Or_pointcutsContext *_localctx = _tracker.createInstance<Or_pointcutsContext>(_ctx, parentState);
  aspectParser::Or_pointcutsContext *previousContext = _localctx;
  (void)previousContext; // Silence compiler, in case the context is not used by generated code.
  size_t startState = 28;
  enterRecursionRule(_localctx, 28, aspectParser::RuleOr_pointcuts, precedence);

    

#if __cplusplus > 201703L
  auto onExit = finally([=, this] {
#else
  auto onExit = finally([=] {
#endif
    unrollRecursionContexts(parentContext);
  });
  try {
    size_t alt;
    enterOuterAlt(_localctx, 1);
    setState(148);
    _errHandler->sync(this);
    switch (_input->LA(1)) {
      case aspectParser::EXECUTION:
      case aspectParser::CALL:
      case aspectParser::EXPR:
      case aspectParser::DEREF:
      case aspectParser::ASSIGN:
      case aspectParser::UD:
      case aspectParser::END_PROGRAM:
      case aspectParser::NOT:
      case aspectParser::ARGS:
      case aspectParser::RESULT:
      case aspectParser::ASTPOS:
      case aspectParser::TARGET:
      case aspectParser::WITHIN:
      case aspectParser::HOLDLOCK: {
        setState(141);
        unary_pointcut();
        break;
      }

      case aspectParser::LP: {
        setState(142);
        match(aspectParser::LP);
        setState(143);
        or_pointcuts(0);
        setState(144);
        match(aspectParser::OR);
        setState(145);
        unary_pointcut();
        setState(146);
        match(aspectParser::RP);
        break;
      }

    default:
      throw NoViableAltException(this);
    }
    _ctx->stop = _input->LT(-1);
    setState(155);
    _errHandler->sync(this);
    alt = getInterpreter<atn::ParserATNSimulator>()->adaptivePredict(_input, 10, _ctx);
    while (alt != 2 && alt != atn::ATN::INVALID_ALT_NUMBER) {
      if (alt == 1) {
        if (!_parseListeners.empty())
          triggerExitRuleEvent();
        previousContext = _localctx;
        _localctx = _tracker.createInstance<Or_pointcutsContext>(parentContext, parentState);
        pushNewRecursionContext(_localctx, startState, RuleOr_pointcuts);
        setState(150);

        if (!(precpred(_ctx, 1))) throw FailedPredicateException(this, "precpred(_ctx, 1)");
        setState(151);
        match(aspectParser::OR);
        setState(152);
        unary_pointcut(); 
      }
      setState(157);
      _errHandler->sync(this);
      alt = getInterpreter<atn::ParserATNSimulator>()->adaptivePredict(_input, 10, _ctx);
    }
  }
  catch (RecognitionException &e) {
    _errHandler->reportError(this, e);
    _localctx->exception = std::current_exception();
    _errHandler->recover(this, _localctx->exception);
  }
  return _localctx;
}

//----------------- Unary_pointcutContext ------------------------------------------------------------------

aspectParser::Unary_pointcutContext::Unary_pointcutContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

aspectParser::Base_pointcutContext* aspectParser::Unary_pointcutContext::base_pointcut() {
  return getRuleContext<aspectParser::Base_pointcutContext>(0);
}

tree::TerminalNode* aspectParser::Unary_pointcutContext::NOT() {
  return getToken(aspectParser::NOT, 0);
}


size_t aspectParser::Unary_pointcutContext::getRuleIndex() const {
  return aspectParser::RuleUnary_pointcut;
}


antlrcpp::Any aspectParser::Unary_pointcutContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<aspectParserVisitor*>(visitor))
    return parserVisitor->visitUnary_pointcut(this);
  else
    return visitor->visitChildren(this);
}

aspectParser::Unary_pointcutContext* aspectParser::unary_pointcut() {
  Unary_pointcutContext *_localctx = _tracker.createInstance<Unary_pointcutContext>(_ctx, getState());
  enterRule(_localctx, 30, aspectParser::RuleUnary_pointcut);

#if __cplusplus > 201703L
  auto onExit = finally([=, this] {
#else
  auto onExit = finally([=] {
#endif
    exitRule();
  });
  try {
    setState(161);
    _errHandler->sync(this);
    switch (_input->LA(1)) {
      case aspectParser::EXECUTION:
      case aspectParser::CALL:
      case aspectParser::EXPR:
      case aspectParser::DEREF:
      case aspectParser::ASSIGN:
      case aspectParser::UD:
      case aspectParser::END_PROGRAM:
      case aspectParser::ARGS:
      case aspectParser::RESULT:
      case aspectParser::ASTPOS:
      case aspectParser::TARGET:
      case aspectParser::WITHIN:
      case aspectParser::HOLDLOCK: {
        enterOuterAlt(_localctx, 1);
        setState(158);
        base_pointcut();
        break;
      }

      case aspectParser::NOT: {
        enterOuterAlt(_localctx, 2);
        setState(159);
        match(aspectParser::NOT);
        setState(160);
        base_pointcut();
        break;
      }

    default:
      throw NoViableAltException(this);
    }
   
  }
  catch (RecognitionException &e) {
    _errHandler->reportError(this, e);
    _localctx->exception = std::current_exception();
    _errHandler->recover(this, _localctx->exception);
  }

  return _localctx;
}

//----------------- Base_pointcutContext ------------------------------------------------------------------

aspectParser::Base_pointcutContext::Base_pointcutContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

tree::TerminalNode* aspectParser::Base_pointcutContext::CALL() {
  return getToken(aspectParser::CALL, 0);
}

tree::TerminalNode* aspectParser::Base_pointcutContext::LP() {
  return getToken(aspectParser::LP, 0);
}

tree::TerminalNode* aspectParser::Base_pointcutContext::STRING() {
  return getToken(aspectParser::STRING, 0);
}

tree::TerminalNode* aspectParser::Base_pointcutContext::RP() {
  return getToken(aspectParser::RP, 0);
}

tree::TerminalNode* aspectParser::Base_pointcutContext::EXPR() {
  return getToken(aspectParser::EXPR, 0);
}

tree::TerminalNode* aspectParser::Base_pointcutContext::EXECUTION() {
  return getToken(aspectParser::EXECUTION, 0);
}

tree::TerminalNode* aspectParser::Base_pointcutContext::ARGS() {
  return getToken(aspectParser::ARGS, 0);
}

aspectParser::Id_listContext* aspectParser::Base_pointcutContext::id_list() {
  return getRuleContext<aspectParser::Id_listContext>(0);
}

tree::TerminalNode* aspectParser::Base_pointcutContext::RESULT() {
  return getToken(aspectParser::RESULT, 0);
}

tree::TerminalNode* aspectParser::Base_pointcutContext::ID() {
  return getToken(aspectParser::ID, 0);
}

tree::TerminalNode* aspectParser::Base_pointcutContext::ASTPOS() {
  return getToken(aspectParser::ASTPOS, 0);
}

tree::TerminalNode* aspectParser::Base_pointcutContext::TARGET() {
  return getToken(aspectParser::TARGET, 0);
}

tree::TerminalNode* aspectParser::Base_pointcutContext::WITHIN() {
  return getToken(aspectParser::WITHIN, 0);
}

tree::TerminalNode* aspectParser::Base_pointcutContext::DEREF() {
  return getToken(aspectParser::DEREF, 0);
}

tree::TerminalNode* aspectParser::Base_pointcutContext::END_PROGRAM() {
  return getToken(aspectParser::END_PROGRAM, 0);
}

tree::TerminalNode* aspectParser::Base_pointcutContext::HOLDLOCK() {
  return getToken(aspectParser::HOLDLOCK, 0);
}

tree::TerminalNode* aspectParser::Base_pointcutContext::ASSIGN() {
  return getToken(aspectParser::ASSIGN, 0);
}

tree::TerminalNode* aspectParser::Base_pointcutContext::UD() {
  return getToken(aspectParser::UD, 0);
}


size_t aspectParser::Base_pointcutContext::getRuleIndex() const {
  return aspectParser::RuleBase_pointcut;
}


antlrcpp::Any aspectParser::Base_pointcutContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<aspectParserVisitor*>(visitor))
    return parserVisitor->visitBase_pointcut(this);
  else
    return visitor->visitChildren(this);
}

aspectParser::Base_pointcutContext* aspectParser::base_pointcut() {
  Base_pointcutContext *_localctx = _tracker.createInstance<Base_pointcutContext>(_ctx, getState());
  enterRule(_localctx, 32, aspectParser::RuleBase_pointcut);

#if __cplusplus > 201703L
  auto onExit = finally([=, this] {
#else
  auto onExit = finally([=] {
#endif
    exitRule();
  });
  try {
    setState(215);
    _errHandler->sync(this);
    switch (_input->LA(1)) {
      case aspectParser::CALL: {
        enterOuterAlt(_localctx, 1);
        setState(163);
        match(aspectParser::CALL);
        setState(164);
        match(aspectParser::LP);
        setState(165);
        match(aspectParser::STRING);
        setState(166);
        match(aspectParser::RP);
        break;
      }

      case aspectParser::EXPR: {
        enterOuterAlt(_localctx, 2);
        setState(167);
        match(aspectParser::EXPR);
        setState(168);
        match(aspectParser::LP);
        setState(169);
        match(aspectParser::STRING);
        setState(170);
        match(aspectParser::RP);
        break;
      }

      case aspectParser::EXECUTION: {
        enterOuterAlt(_localctx, 3);
        setState(171);
        match(aspectParser::EXECUTION);
        setState(172);
        match(aspectParser::LP);
        setState(173);
        match(aspectParser::STRING);
        setState(174);
        match(aspectParser::RP);
        break;
      }

      case aspectParser::ARGS: {
        enterOuterAlt(_localctx, 4);
        setState(175);
        match(aspectParser::ARGS);
        setState(176);
        match(aspectParser::LP);
        setState(177);
        id_list(0);
        setState(178);
        match(aspectParser::RP);
        break;
      }

      case aspectParser::RESULT: {
        enterOuterAlt(_localctx, 5);
        setState(180);
        match(aspectParser::RESULT);
        setState(181);
        match(aspectParser::LP);
        setState(182);
        match(aspectParser::ID);
        setState(183);
        match(aspectParser::RP);
        break;
      }

      case aspectParser::ASTPOS: {
        enterOuterAlt(_localctx, 6);
        setState(184);
        match(aspectParser::ASTPOS);
        setState(185);
        match(aspectParser::LP);
        setState(186);
        match(aspectParser::STRING);
        setState(187);
        match(aspectParser::RP);
        break;
      }

      case aspectParser::TARGET: {
        enterOuterAlt(_localctx, 7);
        setState(188);
        match(aspectParser::TARGET);
        setState(189);
        match(aspectParser::LP);
        setState(190);
        match(aspectParser::ID);
        setState(191);
        match(aspectParser::RP);
        break;
      }

      case aspectParser::WITHIN: {
        enterOuterAlt(_localctx, 8);
        setState(192);
        match(aspectParser::WITHIN);
        setState(193);
        match(aspectParser::LP);
        setState(194);
        match(aspectParser::STRING);
        setState(195);
        match(aspectParser::RP);
        break;
      }

      case aspectParser::DEREF: {
        enterOuterAlt(_localctx, 9);
        setState(196);
        match(aspectParser::DEREF);
        setState(197);
        match(aspectParser::LP);
        setState(198);
        match(aspectParser::STRING);
        setState(199);
        match(aspectParser::RP);
        break;
      }

      case aspectParser::END_PROGRAM: {
        enterOuterAlt(_localctx, 10);
        setState(200);
        match(aspectParser::END_PROGRAM);
        setState(201);
        match(aspectParser::LP);
        setState(202);
        match(aspectParser::RP);
        break;
      }

      case aspectParser::HOLDLOCK: {
        enterOuterAlt(_localctx, 11);
        setState(203);
        match(aspectParser::HOLDLOCK);
        setState(204);
        match(aspectParser::LP);
        setState(205);
        match(aspectParser::ID);
        setState(206);
        match(aspectParser::RP);
        break;
      }

      case aspectParser::ASSIGN: {
        enterOuterAlt(_localctx, 12);
        setState(207);
        match(aspectParser::ASSIGN);
        setState(208);
        match(aspectParser::LP);
        setState(209);
        match(aspectParser::STRING);
        setState(210);
        match(aspectParser::RP);
        break;
      }

      case aspectParser::UD: {
        enterOuterAlt(_localctx, 13);
        setState(211);
        match(aspectParser::UD);
        setState(212);
        match(aspectParser::LP);
        setState(213);
        match(aspectParser::STRING);
        setState(214);
        match(aspectParser::RP);
        break;
      }

    default:
      throw NoViableAltException(this);
    }
   
  }
  catch (RecognitionException &e) {
    _errHandler->reportError(this, e);
    _localctx->exception = std::current_exception();
    _errHandler->recover(this, _localctx->exception);
  }

  return _localctx;
}

//----------------- ParamContext ------------------------------------------------------------------

aspectParser::ParamContext::ParamContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

aspectParser::TypeContext* aspectParser::ParamContext::type() {
  return getRuleContext<aspectParser::TypeContext>(0);
}

tree::TerminalNode* aspectParser::ParamContext::ID() {
  return getToken(aspectParser::ID, 0);
}

tree::TerminalNode* aspectParser::ParamContext::ASTERISK() {
  return getToken(aspectParser::ASTERISK, 0);
}


size_t aspectParser::ParamContext::getRuleIndex() const {
  return aspectParser::RuleParam;
}


antlrcpp::Any aspectParser::ParamContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<aspectParserVisitor*>(visitor))
    return parserVisitor->visitParam(this);
  else
    return visitor->visitChildren(this);
}

aspectParser::ParamContext* aspectParser::param() {
  ParamContext *_localctx = _tracker.createInstance<ParamContext>(_ctx, getState());
  enterRule(_localctx, 34, aspectParser::RuleParam);
  size_t _la = 0;

#if __cplusplus > 201703L
  auto onExit = finally([=, this] {
#else
  auto onExit = finally([=] {
#endif
    exitRule();
  });
  try {
    enterOuterAlt(_localctx, 1);
    setState(217);
    type();
    setState(219);
    _errHandler->sync(this);

    _la = _input->LA(1);
    if (_la == aspectParser::ASTERISK) {
      setState(218);
      match(aspectParser::ASTERISK);
    }
    setState(221);
    match(aspectParser::ID);
   
  }
  catch (RecognitionException &e) {
    _errHandler->reportError(this, e);
    _localctx->exception = std::current_exception();
    _errHandler->recover(this, _localctx->exception);
  }

  return _localctx;
}

//----------------- Param_listContext ------------------------------------------------------------------

aspectParser::Param_listContext::Param_listContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

aspectParser::ParamContext* aspectParser::Param_listContext::param() {
  return getRuleContext<aspectParser::ParamContext>(0);
}

aspectParser::Param_listContext* aspectParser::Param_listContext::param_list() {
  return getRuleContext<aspectParser::Param_listContext>(0);
}

tree::TerminalNode* aspectParser::Param_listContext::COMMA() {
  return getToken(aspectParser::COMMA, 0);
}


size_t aspectParser::Param_listContext::getRuleIndex() const {
  return aspectParser::RuleParam_list;
}


antlrcpp::Any aspectParser::Param_listContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<aspectParserVisitor*>(visitor))
    return parserVisitor->visitParam_list(this);
  else
    return visitor->visitChildren(this);
}


aspectParser::Param_listContext* aspectParser::param_list() {
   return param_list(0);
}

aspectParser::Param_listContext* aspectParser::param_list(int precedence) {
  ParserRuleContext *parentContext = _ctx;
  size_t parentState = getState();
  aspectParser::Param_listContext *_localctx = _tracker.createInstance<Param_listContext>(_ctx, parentState);
  aspectParser::Param_listContext *previousContext = _localctx;
  (void)previousContext; // Silence compiler, in case the context is not used by generated code.
  size_t startState = 36;
  enterRecursionRule(_localctx, 36, aspectParser::RuleParam_list, precedence);

    

#if __cplusplus > 201703L
  auto onExit = finally([=, this] {
#else
  auto onExit = finally([=] {
#endif
    unrollRecursionContexts(parentContext);
  });
  try {
    size_t alt;
    enterOuterAlt(_localctx, 1);
    setState(224);
    param();
    _ctx->stop = _input->LT(-1);
    setState(231);
    _errHandler->sync(this);
    alt = getInterpreter<atn::ParserATNSimulator>()->adaptivePredict(_input, 14, _ctx);
    while (alt != 2 && alt != atn::ATN::INVALID_ALT_NUMBER) {
      if (alt == 1) {
        if (!_parseListeners.empty())
          triggerExitRuleEvent();
        previousContext = _localctx;
        _localctx = _tracker.createInstance<Param_listContext>(parentContext, parentState);
        pushNewRecursionContext(_localctx, startState, RuleParam_list);
        setState(226);

        if (!(precpred(_ctx, 1))) throw FailedPredicateException(this, "precpred(_ctx, 1)");
        setState(227);
        match(aspectParser::COMMA);
        setState(228);
        param(); 
      }
      setState(233);
      _errHandler->sync(this);
      alt = getInterpreter<atn::ParserATNSimulator>()->adaptivePredict(_input, 14, _ctx);
    }
  }
  catch (RecognitionException &e) {
    _errHandler->reportError(this, e);
    _localctx->exception = std::current_exception();
    _errHandler->recover(this, _localctx->exception);
  }
  return _localctx;
}

//----------------- Id_listContext ------------------------------------------------------------------

aspectParser::Id_listContext::Id_listContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

tree::TerminalNode* aspectParser::Id_listContext::ID() {
  return getToken(aspectParser::ID, 0);
}

aspectParser::Id_listContext* aspectParser::Id_listContext::id_list() {
  return getRuleContext<aspectParser::Id_listContext>(0);
}

tree::TerminalNode* aspectParser::Id_listContext::COMMA() {
  return getToken(aspectParser::COMMA, 0);
}


size_t aspectParser::Id_listContext::getRuleIndex() const {
  return aspectParser::RuleId_list;
}


antlrcpp::Any aspectParser::Id_listContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<aspectParserVisitor*>(visitor))
    return parserVisitor->visitId_list(this);
  else
    return visitor->visitChildren(this);
}


aspectParser::Id_listContext* aspectParser::id_list() {
   return id_list(0);
}

aspectParser::Id_listContext* aspectParser::id_list(int precedence) {
  ParserRuleContext *parentContext = _ctx;
  size_t parentState = getState();
  aspectParser::Id_listContext *_localctx = _tracker.createInstance<Id_listContext>(_ctx, parentState);
  aspectParser::Id_listContext *previousContext = _localctx;
  (void)previousContext; // Silence compiler, in case the context is not used by generated code.
  size_t startState = 38;
  enterRecursionRule(_localctx, 38, aspectParser::RuleId_list, precedence);

    

#if __cplusplus > 201703L
  auto onExit = finally([=, this] {
#else
  auto onExit = finally([=] {
#endif
    unrollRecursionContexts(parentContext);
  });
  try {
    size_t alt;
    enterOuterAlt(_localctx, 1);
    setState(235);
    match(aspectParser::ID);
    _ctx->stop = _input->LT(-1);
    setState(242);
    _errHandler->sync(this);
    alt = getInterpreter<atn::ParserATNSimulator>()->adaptivePredict(_input, 15, _ctx);
    while (alt != 2 && alt != atn::ATN::INVALID_ALT_NUMBER) {
      if (alt == 1) {
        if (!_parseListeners.empty())
          triggerExitRuleEvent();
        previousContext = _localctx;
        _localctx = _tracker.createInstance<Id_listContext>(parentContext, parentState);
        pushNewRecursionContext(_localctx, startState, RuleId_list);
        setState(237);

        if (!(precpred(_ctx, 1))) throw FailedPredicateException(this, "precpred(_ctx, 1)");
        setState(238);
        match(aspectParser::COMMA);
        setState(239);
        match(aspectParser::ID); 
      }
      setState(244);
      _errHandler->sync(this);
      alt = getInterpreter<atn::ParserATNSimulator>()->adaptivePredict(_input, 15, _ctx);
    }
  }
  catch (RecognitionException &e) {
    _errHandler->reportError(this, e);
    _localctx->exception = std::current_exception();
    _errHandler->recover(this, _localctx->exception);
  }
  return _localctx;
}

//----------------- Id_scopeContext ------------------------------------------------------------------

aspectParser::Id_scopeContext::Id_scopeContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

tree::TerminalNode* aspectParser::Id_scopeContext::ID() {
  return getToken(aspectParser::ID, 0);
}

tree::TerminalNode* aspectParser::Id_scopeContext::TEMPLATE() {
  return getToken(aspectParser::TEMPLATE, 0);
}

aspectParser::Id_scopeContext* aspectParser::Id_scopeContext::id_scope() {
  return getRuleContext<aspectParser::Id_scopeContext>(0);
}

tree::TerminalNode* aspectParser::Id_scopeContext::SCOPE() {
  return getToken(aspectParser::SCOPE, 0);
}


size_t aspectParser::Id_scopeContext::getRuleIndex() const {
  return aspectParser::RuleId_scope;
}


antlrcpp::Any aspectParser::Id_scopeContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<aspectParserVisitor*>(visitor))
    return parserVisitor->visitId_scope(this);
  else
    return visitor->visitChildren(this);
}


aspectParser::Id_scopeContext* aspectParser::id_scope() {
   return id_scope(0);
}

aspectParser::Id_scopeContext* aspectParser::id_scope(int precedence) {
  ParserRuleContext *parentContext = _ctx;
  size_t parentState = getState();
  aspectParser::Id_scopeContext *_localctx = _tracker.createInstance<Id_scopeContext>(_ctx, parentState);
  aspectParser::Id_scopeContext *previousContext = _localctx;
  (void)previousContext; // Silence compiler, in case the context is not used by generated code.
  size_t startState = 40;
  enterRecursionRule(_localctx, 40, aspectParser::RuleId_scope, precedence);

    

#if __cplusplus > 201703L
  auto onExit = finally([=, this] {
#else
  auto onExit = finally([=] {
#endif
    unrollRecursionContexts(parentContext);
  });
  try {
    size_t alt;
    enterOuterAlt(_localctx, 1);
    setState(246);
    match(aspectParser::ID);
    setState(248);
    _errHandler->sync(this);

    switch (getInterpreter<atn::ParserATNSimulator>()->adaptivePredict(_input, 16, _ctx)) {
    case 1: {
      setState(247);
      match(aspectParser::TEMPLATE);
      break;
    }

    default:
      break;
    }
    _ctx->stop = _input->LT(-1);
    setState(258);
    _errHandler->sync(this);
    alt = getInterpreter<atn::ParserATNSimulator>()->adaptivePredict(_input, 18, _ctx);
    while (alt != 2 && alt != atn::ATN::INVALID_ALT_NUMBER) {
      if (alt == 1) {
        if (!_parseListeners.empty())
          triggerExitRuleEvent();
        previousContext = _localctx;
        _localctx = _tracker.createInstance<Id_scopeContext>(parentContext, parentState);
        pushNewRecursionContext(_localctx, startState, RuleId_scope);
        setState(250);

        if (!(precpred(_ctx, 1))) throw FailedPredicateException(this, "precpred(_ctx, 1)");
        setState(251);
        match(aspectParser::SCOPE);
        setState(252);
        match(aspectParser::ID);
        setState(254);
        _errHandler->sync(this);

        switch (getInterpreter<atn::ParserATNSimulator>()->adaptivePredict(_input, 17, _ctx)) {
        case 1: {
          setState(253);
          match(aspectParser::TEMPLATE);
          break;
        }

        default:
          break;
        } 
      }
      setState(260);
      _errHandler->sync(this);
      alt = getInterpreter<atn::ParserATNSimulator>()->adaptivePredict(_input, 18, _ctx);
    }
  }
  catch (RecognitionException &e) {
    _errHandler->reportError(this, e);
    _localctx->exception = std::current_exception();
    _errHandler->recover(this, _localctx->exception);
  }
  return _localctx;
}

//----------------- TypeContext ------------------------------------------------------------------

aspectParser::TypeContext::TypeContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

tree::TerminalNode* aspectParser::TypeContext::VOID() {
  return getToken(aspectParser::VOID, 0);
}

tree::TerminalNode* aspectParser::TypeContext::INT() {
  return getToken(aspectParser::INT, 0);
}

tree::TerminalNode* aspectParser::TypeContext::FLOAT() {
  return getToken(aspectParser::FLOAT, 0);
}

tree::TerminalNode* aspectParser::TypeContext::CHAR() {
  return getToken(aspectParser::CHAR, 0);
}

tree::TerminalNode* aspectParser::TypeContext::SHORT() {
  return getToken(aspectParser::SHORT, 0);
}

tree::TerminalNode* aspectParser::TypeContext::DOUBLE() {
  return getToken(aspectParser::DOUBLE, 0);
}

aspectParser::Id_scopeContext* aspectParser::TypeContext::id_scope() {
  return getRuleContext<aspectParser::Id_scopeContext>(0);
}


size_t aspectParser::TypeContext::getRuleIndex() const {
  return aspectParser::RuleType;
}


antlrcpp::Any aspectParser::TypeContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<aspectParserVisitor*>(visitor))
    return parserVisitor->visitType(this);
  else
    return visitor->visitChildren(this);
}

aspectParser::TypeContext* aspectParser::type() {
  TypeContext *_localctx = _tracker.createInstance<TypeContext>(_ctx, getState());
  enterRule(_localctx, 42, aspectParser::RuleType);

#if __cplusplus > 201703L
  auto onExit = finally([=, this] {
#else
  auto onExit = finally([=] {
#endif
    exitRule();
  });
  try {
    setState(268);
    _errHandler->sync(this);
    switch (_input->LA(1)) {
      case aspectParser::VOID: {
        enterOuterAlt(_localctx, 1);
        setState(261);
        match(aspectParser::VOID);
        break;
      }

      case aspectParser::INT: {
        enterOuterAlt(_localctx, 2);
        setState(262);
        match(aspectParser::INT);
        break;
      }

      case aspectParser::FLOAT: {
        enterOuterAlt(_localctx, 3);
        setState(263);
        match(aspectParser::FLOAT);
        break;
      }

      case aspectParser::CHAR: {
        enterOuterAlt(_localctx, 4);
        setState(264);
        match(aspectParser::CHAR);
        break;
      }

      case aspectParser::SHORT: {
        enterOuterAlt(_localctx, 5);
        setState(265);
        match(aspectParser::SHORT);
        break;
      }

      case aspectParser::DOUBLE: {
        enterOuterAlt(_localctx, 6);
        setState(266);
        match(aspectParser::DOUBLE);
        break;
      }

      case aspectParser::ID: {
        enterOuterAlt(_localctx, 7);
        setState(267);
        id_scope(0);
        break;
      }

    default:
      throw NoViableAltException(this);
    }
   
  }
  catch (RecognitionException &e) {
    _errHandler->reportError(this, e);
    _localctx->exception = std::current_exception();
    _errHandler->recover(this, _localctx->exception);
  }

  return _localctx;
}

//----------------- Code_blockContext ------------------------------------------------------------------

aspectParser::Code_blockContext::Code_blockContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

tree::TerminalNode* aspectParser::Code_blockContext::LB() {
  return getToken(aspectParser::LB, 0);
}

tree::TerminalNode* aspectParser::Code_blockContext::RB() {
  return getToken(aspectParser::RB, 0);
}


size_t aspectParser::Code_blockContext::getRuleIndex() const {
  return aspectParser::RuleCode_block;
}


antlrcpp::Any aspectParser::Code_blockContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<aspectParserVisitor*>(visitor))
    return parserVisitor->visitCode_block(this);
  else
    return visitor->visitChildren(this);
}

aspectParser::Code_blockContext* aspectParser::code_block() {
  Code_blockContext *_localctx = _tracker.createInstance<Code_blockContext>(_ctx, getState());
  enterRule(_localctx, 44, aspectParser::RuleCode_block);

#if __cplusplus > 201703L
  auto onExit = finally([=, this] {
#else
  auto onExit = finally([=] {
#endif
    exitRule();
  });
  try {
    size_t alt;
    enterOuterAlt(_localctx, 1);
    setState(270);
    match(aspectParser::LB);
    setState(274);
    _errHandler->sync(this);
    alt = getInterpreter<atn::ParserATNSimulator>()->adaptivePredict(_input, 20, _ctx);
    while (alt != 1 && alt != atn::ATN::INVALID_ALT_NUMBER) {
      if (alt == 1 + 1) {
        setState(271);
        matchWildcard(); 
      }
      setState(276);
      _errHandler->sync(this);
      alt = getInterpreter<atn::ParserATNSimulator>()->adaptivePredict(_input, 20, _ctx);
    }
    setState(277);
    match(aspectParser::RB);
   
  }
  catch (RecognitionException &e) {
    _errHandler->reportError(this, e);
    _localctx->exception = std::current_exception();
    _errHandler->recover(this, _localctx->exception);
  }

  return _localctx;
}

bool aspectParser::sempred(RuleContext *context, size_t ruleIndex, size_t predicateIndex) {
  switch (ruleIndex) {
    case 13: return pointcutsSempred(antlrcpp::downCast<PointcutsContext *>(context), predicateIndex);
    case 14: return or_pointcutsSempred(antlrcpp::downCast<Or_pointcutsContext *>(context), predicateIndex);
    case 18: return param_listSempred(antlrcpp::downCast<Param_listContext *>(context), predicateIndex);
    case 19: return id_listSempred(antlrcpp::downCast<Id_listContext *>(context), predicateIndex);
    case 20: return id_scopeSempred(antlrcpp::downCast<Id_scopeContext *>(context), predicateIndex);

  default:
    break;
  }
  return true;
}

bool aspectParser::pointcutsSempred(PointcutsContext *_localctx, size_t predicateIndex) {
  switch (predicateIndex) {
    case 0: return precpred(_ctx, 1);

  default:
    break;
  }
  return true;
}

bool aspectParser::or_pointcutsSempred(Or_pointcutsContext *_localctx, size_t predicateIndex) {
  switch (predicateIndex) {
    case 1: return precpred(_ctx, 1);

  default:
    break;
  }
  return true;
}

bool aspectParser::param_listSempred(Param_listContext *_localctx, size_t predicateIndex) {
  switch (predicateIndex) {
    case 2: return precpred(_ctx, 1);

  default:
    break;
  }
  return true;
}

bool aspectParser::id_listSempred(Id_listContext *_localctx, size_t predicateIndex) {
  switch (predicateIndex) {
    case 3: return precpred(_ctx, 1);

  default:
    break;
  }
  return true;
}

bool aspectParser::id_scopeSempred(Id_scopeContext *_localctx, size_t predicateIndex) {
  switch (predicateIndex) {
    case 4: return precpred(_ctx, 1);

  default:
    break;
  }
  return true;
}

// Static vars and initialization.
std::vector<dfa::DFA> aspectParser::_decisionToDFA;
atn::PredictionContextCache aspectParser::_sharedContextCache;

// We own the ATN which in turn owns the ATN states.
atn::ATN aspectParser::_atn;
std::vector<uint16_t> aspectParser::_serializedATN;

std::vector<std::string> aspectParser::_ruleNames = {
  "start", "element", "header", "aspect", "aspect_block", "declaration", 
  "filter", "filter_expr", "filter_and", "filter_atom", "filter_func_name", 
  "advice", "advice_type", "pointcuts", "or_pointcuts", "unary_pointcut", 
  "base_pointcut", "param", "param_list", "id_list", "id_scope", "type", 
  "code_block"
};

std::vector<std::string> aspectParser::_literalNames = {
  "", "'include'", "'#'", "'%'", "'...'", "'aspect'", "'{'", "'}'", "'('", 
  "')'", "'advice'", "':'", "'::'", "';'", "'execution'", "'call'", "'expr'", 
  "'deref'", "'assign'", "'ud'", "'endProgram'", "'&&'", "'||'", "'!'", 
  "','", "'args'", "'result'", "'astpos'", "'target'", "'within'", "'holdLock'", 
  "'FILTER'", "'may_reach'", "'may_have'", "'must_reach'", "'must_have'", 
  "'before'", "'after'", "'around'", "'void'", "'int'", "'float'", "'char'", 
  "'short'", "'double'", "'*'", "", "", "", "'<'", "'>'"
};

std::vector<std::string> aspectParser::_symbolicNames = {
  "", "INCLUDE", "HASH", "PERCENT", "ALL", "ASPECT", "LB", "RB", "LP", "RP", 
  "ADVICE", "COLON", "SCOPE", "SEMICOLON", "EXECUTION", "CALL", "EXPR", 
  "DEREF", "ASSIGN", "UD", "END_PROGRAM", "AND", "OR", "NOT", "COMMA", "ARGS", 
  "RESULT", "ASTPOS", "TARGET", "WITHIN", "HOLDLOCK", "FILTER", "MAY_REACH", 
  "MAY_HAVE", "MUST_REACH", "MUST_HAVE", "BEFORE", "AFTER", "AROUND", "VOID", 
  "INT", "FLOAT", "CHAR", "SHORT", "DOUBLE", "ASTERISK", "ID", "TEMPLATE", 
  "WS", "LEFT_ARROW", "RIGHT_ARROW", "HEADER_STRING_Q", "HEADER_STRING_T", 
  "STRING", "STRINGPOS"
};

dfa::Vocabulary aspectParser::_vocabulary(_literalNames, _symbolicNames);

std::vector<std::string> aspectParser::_tokenNames;

aspectParser::Initializer::Initializer() {
	for (size_t i = 0; i < _symbolicNames.size(); ++i) {
		std::string name = _vocabulary.getLiteralName(i);
		if (name.empty()) {
			name = _vocabulary.getSymbolicName(i);
		}

		if (name.empty()) {
			_tokenNames.push_back("<INVALID>");
		} else {
      _tokenNames.push_back(name);
    }
	}

  static const uint16_t serializedATNSegment0[] = {
    0x3, 0x608b, 0xa72a, 0x8133, 0xb9ed, 0x417c, 0x3be7, 0x7786, 0x5964, 
       0x3, 0x38, 0x11a, 0x4, 0x2, 0x9, 0x2, 0x4, 0x3, 0x9, 0x3, 0x4, 0x4, 
       0x9, 0x4, 0x4, 0x5, 0x9, 0x5, 0x4, 0x6, 0x9, 0x6, 0x4, 0x7, 0x9, 
       0x7, 0x4, 0x8, 0x9, 0x8, 0x4, 0x9, 0x9, 0x9, 0x4, 0xa, 0x9, 0xa, 
       0x4, 0xb, 0x9, 0xb, 0x4, 0xc, 0x9, 0xc, 0x4, 0xd, 0x9, 0xd, 0x4, 
       0xe, 0x9, 0xe, 0x4, 0xf, 0x9, 0xf, 0x4, 0x10, 0x9, 0x10, 0x4, 0x11, 
       0x9, 0x11, 0x4, 0x12, 0x9, 0x12, 0x4, 0x13, 0x9, 0x13, 0x4, 0x14, 
       0x9, 0x14, 0x4, 0x15, 0x9, 0x15, 0x4, 0x16, 0x9, 0x16, 0x4, 0x17, 
       0x9, 0x17, 0x4, 0x18, 0x9, 0x18, 0x3, 0x2, 0x7, 0x2, 0x32, 0xa, 0x2, 
       0xc, 0x2, 0xe, 0x2, 0x35, 0xb, 0x2, 0x3, 0x2, 0x3, 0x2, 0x3, 0x3, 
       0x3, 0x3, 0x5, 0x3, 0x3b, 0xa, 0x3, 0x3, 0x4, 0x3, 0x4, 0x3, 0x4, 
       0x3, 0x4, 0x3, 0x4, 0x3, 0x4, 0x5, 0x4, 0x43, 0xa, 0x4, 0x3, 0x5, 
       0x3, 0x5, 0x3, 0x5, 0x3, 0x5, 0x3, 0x6, 0x3, 0x6, 0x3, 0x6, 0x7, 
       0x6, 0x4c, 0xa, 0x6, 0xc, 0x6, 0xe, 0x6, 0x4f, 0xb, 0x6, 0x3, 0x6, 
       0x3, 0x6, 0x3, 0x6, 0x3, 0x7, 0x3, 0x7, 0x3, 0x7, 0x3, 0x7, 0x3, 
       0x7, 0x3, 0x7, 0x3, 0x8, 0x3, 0x8, 0x3, 0x8, 0x3, 0x8, 0x3, 0x8, 
       0x3, 0x9, 0x3, 0x9, 0x3, 0x9, 0x7, 0x9, 0x62, 0xa, 0x9, 0xc, 0x9, 
       0xe, 0x9, 0x65, 0xb, 0x9, 0x3, 0xa, 0x3, 0xa, 0x3, 0xa, 0x7, 0xa, 
       0x6a, 0xa, 0xa, 0xc, 0xa, 0xe, 0xa, 0x6d, 0xb, 0xa, 0x3, 0xb, 0x3, 
       0xb, 0x3, 0xb, 0x3, 0xb, 0x3, 0xb, 0x3, 0xb, 0x3, 0xb, 0x3, 0xb, 
       0x3, 0xb, 0x3, 0xb, 0x3, 0xc, 0x3, 0xc, 0x3, 0xd, 0x3, 0xd, 0x3, 
       0xd, 0x5, 0xd, 0x7e, 0xa, 0xd, 0x3, 0xd, 0x3, 0xd, 0x3, 0xe, 0x3, 
       0xe, 0x3, 0xf, 0x3, 0xf, 0x3, 0xf, 0x3, 0xf, 0x3, 0xf, 0x3, 0xf, 
       0x7, 0xf, 0x8a, 0xa, 0xf, 0xc, 0xf, 0xe, 0xf, 0x8d, 0xb, 0xf, 0x3, 
       0x10, 0x3, 0x10, 0x3, 0x10, 0x3, 0x10, 0x3, 0x10, 0x3, 0x10, 0x3, 
       0x10, 0x3, 0x10, 0x5, 0x10, 0x97, 0xa, 0x10, 0x3, 0x10, 0x3, 0x10, 
       0x3, 0x10, 0x7, 0x10, 0x9c, 0xa, 0x10, 0xc, 0x10, 0xe, 0x10, 0x9f, 
       0xb, 0x10, 0x3, 0x11, 0x3, 0x11, 0x3, 0x11, 0x5, 0x11, 0xa4, 0xa, 
       0x11, 0x3, 0x12, 0x3, 0x12, 0x3, 0x12, 0x3, 0x12, 0x3, 0x12, 0x3, 
       0x12, 0x3, 0x12, 0x3, 0x12, 0x3, 0x12, 0x3, 0x12, 0x3, 0x12, 0x3, 
       0x12, 0x3, 0x12, 0x3, 0x12, 0x3, 0x12, 0x3, 0x12, 0x3, 0x12, 0x3, 
       0x12, 0x3, 0x12, 0x3, 0x12, 0x3, 0x12, 0x3, 0x12, 0x3, 0x12, 0x3, 
       0x12, 0x3, 0x12, 0x3, 0x12, 0x3, 0x12, 0x3, 0x12, 0x3, 0x12, 0x3, 
       0x12, 0x3, 0x12, 0x3, 0x12, 0x3, 0x12, 0x3, 0x12, 0x3, 0x12, 0x3, 
       0x12, 0x3, 0x12, 0x3, 0x12, 0x3, 0x12, 0x3, 0x12, 0x3, 0x12, 0x3, 
       0x12, 0x3, 0x12, 0x3, 0x12, 0x3, 0x12, 0x3, 0x12, 0x3, 0x12, 0x3, 
       0x12, 0x3, 0x12, 0x3, 0x12, 0x3, 0x12, 0x3, 0x12, 0x5, 0x12, 0xda, 
       0xa, 0x12, 0x3, 0x13, 0x3, 0x13, 0x5, 0x13, 0xde, 0xa, 0x13, 0x3, 
       0x13, 0x3, 0x13, 0x3, 0x14, 0x3, 0x14, 0x3, 0x14, 0x3, 0x14, 0x3, 
       0x14, 0x3, 0x14, 0x7, 0x14, 0xe8, 0xa, 0x14, 0xc, 0x14, 0xe, 0x14, 
       0xeb, 0xb, 0x14, 0x3, 0x15, 0x3, 0x15, 0x3, 0x15, 0x3, 0x15, 0x3, 
       0x15, 0x3, 0x15, 0x7, 0x15, 0xf3, 0xa, 0x15, 0xc, 0x15, 0xe, 0x15, 
       0xf6, 0xb, 0x15, 0x3, 0x16, 0x3, 0x16, 0x3, 0x16, 0x5, 0x16, 0xfb, 
       0xa, 0x16, 0x3, 0x16, 0x3, 0x16, 0x3, 0x16, 0x3, 0x16, 0x5, 0x16, 
       0x101, 0xa, 0x16, 0x7, 0x16, 0x103, 0xa, 0x16, 0xc, 0x16, 0xe, 0x16, 
       0x106, 0xb, 0x16, 0x3, 0x17, 0x3, 0x17, 0x3, 0x17, 0x3, 0x17, 0x3, 
       0x17, 0x3, 0x17, 0x3, 0x17, 0x5, 0x17, 0x10f, 0xa, 0x17, 0x3, 0x18, 
       0x3, 0x18, 0x7, 0x18, 0x113, 0xa, 0x18, 0xc, 0x18, 0xe, 0x18, 0x116, 
       0xb, 0x18, 0x3, 0x18, 0x3, 0x18, 0x3, 0x18, 0x3, 0x114, 0x7, 0x1c, 
       0x1e, 0x26, 0x28, 0x2a, 0x19, 0x2, 0x4, 0x6, 0x8, 0xa, 0xc, 0xe, 
       0x10, 0x12, 0x14, 0x16, 0x18, 0x1a, 0x1c, 0x1e, 0x20, 0x22, 0x24, 
       0x26, 0x28, 0x2a, 0x2c, 0x2e, 0x2, 0x4, 0x3, 0x2, 0x22, 0x25, 0x3, 
       0x2, 0x26, 0x28, 0x2, 0x127, 0x2, 0x33, 0x3, 0x2, 0x2, 0x2, 0x4, 
       0x3a, 0x3, 0x2, 0x2, 0x2, 0x6, 0x42, 0x3, 0x2, 0x2, 0x2, 0x8, 0x44, 
       0x3, 0x2, 0x2, 0x2, 0xa, 0x48, 0x3, 0x2, 0x2, 0x2, 0xc, 0x53, 0x3, 
       0x2, 0x2, 0x2, 0xe, 0x59, 0x3, 0x2, 0x2, 0x2, 0x10, 0x5e, 0x3, 0x2, 
       0x2, 0x2, 0x12, 0x66, 0x3, 0x2, 0x2, 0x2, 0x14, 0x6e, 0x3, 0x2, 0x2, 
       0x2, 0x16, 0x78, 0x3, 0x2, 0x2, 0x2, 0x18, 0x7a, 0x3, 0x2, 0x2, 0x2, 
       0x1a, 0x81, 0x3, 0x2, 0x2, 0x2, 0x1c, 0x83, 0x3, 0x2, 0x2, 0x2, 0x1e, 
       0x96, 0x3, 0x2, 0x2, 0x2, 0x20, 0xa3, 0x3, 0x2, 0x2, 0x2, 0x22, 0xd9, 
       0x3, 0x2, 0x2, 0x2, 0x24, 0xdb, 0x3, 0x2, 0x2, 0x2, 0x26, 0xe1, 0x3, 
       0x2, 0x2, 0x2, 0x28, 0xec, 0x3, 0x2, 0x2, 0x2, 0x2a, 0xf7, 0x3, 0x2, 
       0x2, 0x2, 0x2c, 0x10e, 0x3, 0x2, 0x2, 0x2, 0x2e, 0x110, 0x3, 0x2, 
       0x2, 0x2, 0x30, 0x32, 0x5, 0x4, 0x3, 0x2, 0x31, 0x30, 0x3, 0x2, 0x2, 
       0x2, 0x32, 0x35, 0x3, 0x2, 0x2, 0x2, 0x33, 0x31, 0x3, 0x2, 0x2, 0x2, 
       0x33, 0x34, 0x3, 0x2, 0x2, 0x2, 0x34, 0x36, 0x3, 0x2, 0x2, 0x2, 0x35, 
       0x33, 0x3, 0x2, 0x2, 0x2, 0x36, 0x37, 0x7, 0x2, 0x2, 0x3, 0x37, 0x3, 
       0x3, 0x2, 0x2, 0x2, 0x38, 0x3b, 0x5, 0x6, 0x4, 0x2, 0x39, 0x3b, 0x5, 
       0x8, 0x5, 0x2, 0x3a, 0x38, 0x3, 0x2, 0x2, 0x2, 0x3a, 0x39, 0x3, 0x2, 
       0x2, 0x2, 0x3b, 0x5, 0x3, 0x2, 0x2, 0x2, 0x3c, 0x3d, 0x7, 0x4, 0x2, 
       0x2, 0x3d, 0x3e, 0x7, 0x3, 0x2, 0x2, 0x3e, 0x43, 0x7, 0x35, 0x2, 
       0x2, 0x3f, 0x40, 0x7, 0x4, 0x2, 0x2, 0x40, 0x41, 0x7, 0x3, 0x2, 0x2, 
       0x41, 0x43, 0x7, 0x36, 0x2, 0x2, 0x42, 0x3c, 0x3, 0x2, 0x2, 0x2, 
       0x42, 0x3f, 0x3, 0x2, 0x2, 0x2, 0x43, 0x7, 0x3, 0x2, 0x2, 0x2, 0x44, 
       0x45, 0x7, 0x7, 0x2, 0x2, 0x45, 0x46, 0x7, 0x30, 0x2, 0x2, 0x46, 
       0x47, 0x5, 0xa, 0x6, 0x2, 0x47, 0x9, 0x3, 0x2, 0x2, 0x2, 0x48, 0x4d, 
       0x7, 0x8, 0x2, 0x2, 0x49, 0x4c, 0x5, 0xe, 0x8, 0x2, 0x4a, 0x4c, 0x5, 
       0xc, 0x7, 0x2, 0x4b, 0x49, 0x3, 0x2, 0x2, 0x2, 0x4b, 0x4a, 0x3, 0x2, 
       0x2, 0x2, 0x4c, 0x4f, 0x3, 0x2, 0x2, 0x2, 0x4d, 0x4b, 0x3, 0x2, 0x2, 
       0x2, 0x4d, 0x4e, 0x3, 0x2, 0x2, 0x2, 0x4e, 0x50, 0x3, 0x2, 0x2, 0x2, 
       0x4f, 0x4d, 0x3, 0x2, 0x2, 0x2, 0x50, 0x51, 0x7, 0x9, 0x2, 0x2, 0x51, 
       0x52, 0x7, 0xf, 0x2, 0x2, 0x52, 0xb, 0x3, 0x2, 0x2, 0x2, 0x53, 0x54, 
       0x7, 0xc, 0x2, 0x2, 0x54, 0x55, 0x5, 0x1c, 0xf, 0x2, 0x55, 0x56, 
       0x7, 0xd, 0x2, 0x2, 0x56, 0x57, 0x5, 0x18, 0xd, 0x2, 0x57, 0x58, 
       0x5, 0x2e, 0x18, 0x2, 0x58, 0xd, 0x3, 0x2, 0x2, 0x2, 0x59, 0x5a, 
       0x7, 0x21, 0x2, 0x2, 0x5a, 0x5b, 0x7, 0xa, 0x2, 0x2, 0x5b, 0x5c, 
       0x5, 0x10, 0x9, 0x2, 0x5c, 0x5d, 0x7, 0xb, 0x2, 0x2, 0x5d, 0xf, 0x3, 
       0x2, 0x2, 0x2, 0x5e, 0x63, 0x5, 0x12, 0xa, 0x2, 0x5f, 0x60, 0x7, 
       0x18, 0x2, 0x2, 0x60, 0x62, 0x5, 0x12, 0xa, 0x2, 0x61, 0x5f, 0x3, 
       0x2, 0x2, 0x2, 0x62, 0x65, 0x3, 0x2, 0x2, 0x2, 0x63, 0x61, 0x3, 0x2, 
       0x2, 0x2, 0x63, 0x64, 0x3, 0x2, 0x2, 0x2, 0x64, 0x11, 0x3, 0x2, 0x2, 
       0x2, 0x65, 0x63, 0x3, 0x2, 0x2, 0x2, 0x66, 0x6b, 0x5, 0x14, 0xb, 
       0x2, 0x67, 0x68, 0x7, 0x17, 0x2, 0x2, 0x68, 0x6a, 0x5, 0x14, 0xb, 
       0x2, 0x69, 0x67, 0x3, 0x2, 0x2, 0x2, 0x6a, 0x6d, 0x3, 0x2, 0x2, 0x2, 
       0x6b, 0x69, 0x3, 0x2, 0x2, 0x2, 0x6b, 0x6c, 0x3, 0x2, 0x2, 0x2, 0x6c, 
       0x13, 0x3, 0x2, 0x2, 0x2, 0x6d, 0x6b, 0x3, 0x2, 0x2, 0x2, 0x6e, 0x6f, 
       0x5, 0x16, 0xc, 0x2, 0x6f, 0x70, 0x7, 0xa, 0x2, 0x2, 0x70, 0x71, 
       0x7, 0x11, 0x2, 0x2, 0x71, 0x72, 0x7, 0xa, 0x2, 0x2, 0x72, 0x73, 
       0x7, 0x37, 0x2, 0x2, 0x73, 0x74, 0x7, 0xb, 0x2, 0x2, 0x74, 0x75, 
       0x7, 0x1a, 0x2, 0x2, 0x75, 0x76, 0x7, 0x30, 0x2, 0x2, 0x76, 0x77, 
       0x7, 0xb, 0x2, 0x2, 0x77, 0x15, 0x3, 0x2, 0x2, 0x2, 0x78, 0x79, 0x9, 
       0x2, 0x2, 0x2, 0x79, 0x17, 0x3, 0x2, 0x2, 0x2, 0x7a, 0x7b, 0x5, 0x1a, 
       0xe, 0x2, 0x7b, 0x7d, 0x7, 0xa, 0x2, 0x2, 0x7c, 0x7e, 0x5, 0x26, 
       0x14, 0x2, 0x7d, 0x7c, 0x3, 0x2, 0x2, 0x2, 0x7d, 0x7e, 0x3, 0x2, 
       0x2, 0x2, 0x7e, 0x7f, 0x3, 0x2, 0x2, 0x2, 0x7f, 0x80, 0x7, 0xb, 0x2, 
       0x2, 0x80, 0x19, 0x3, 0x2, 0x2, 0x2, 0x81, 0x82, 0x9, 0x3, 0x2, 0x2, 
       0x82, 0x1b, 0x3, 0x2, 0x2, 0x2, 0x83, 0x84, 0x8, 0xf, 0x1, 0x2, 0x84, 
       0x85, 0x5, 0x1e, 0x10, 0x2, 0x85, 0x8b, 0x3, 0x2, 0x2, 0x2, 0x86, 
       0x87, 0xc, 0x3, 0x2, 0x2, 0x87, 0x88, 0x7, 0x17, 0x2, 0x2, 0x88, 
       0x8a, 0x5, 0x1e, 0x10, 0x2, 0x89, 0x86, 0x3, 0x2, 0x2, 0x2, 0x8a, 
       0x8d, 0x3, 0x2, 0x2, 0x2, 0x8b, 0x89, 0x3, 0x2, 0x2, 0x2, 0x8b, 0x8c, 
       0x3, 0x2, 0x2, 0x2, 0x8c, 0x1d, 0x3, 0x2, 0x2, 0x2, 0x8d, 0x8b, 0x3, 
       0x2, 0x2, 0x2, 0x8e, 0x8f, 0x8, 0x10, 0x1, 0x2, 0x8f, 0x97, 0x5, 
       0x20, 0x11, 0x2, 0x90, 0x91, 0x7, 0xa, 0x2, 0x2, 0x91, 0x92, 0x5, 
       0x1e, 0x10, 0x2, 0x92, 0x93, 0x7, 0x18, 0x2, 0x2, 0x93, 0x94, 0x5, 
       0x20, 0x11, 0x2, 0x94, 0x95, 0x7, 0xb, 0x2, 0x2, 0x95, 0x97, 0x3, 
       0x2, 0x2, 0x2, 0x96, 0x8e, 0x3, 0x2, 0x2, 0x2, 0x96, 0x90, 0x3, 0x2, 
       0x2, 0x2, 0x97, 0x9d, 0x3, 0x2, 0x2, 0x2, 0x98, 0x99, 0xc, 0x3, 0x2, 
       0x2, 0x99, 0x9a, 0x7, 0x18, 0x2, 0x2, 0x9a, 0x9c, 0x5, 0x20, 0x11, 
       0x2, 0x9b, 0x98, 0x3, 0x2, 0x2, 0x2, 0x9c, 0x9f, 0x3, 0x2, 0x2, 0x2, 
       0x9d, 0x9b, 0x3, 0x2, 0x2, 0x2, 0x9d, 0x9e, 0x3, 0x2, 0x2, 0x2, 0x9e, 
       0x1f, 0x3, 0x2, 0x2, 0x2, 0x9f, 0x9d, 0x3, 0x2, 0x2, 0x2, 0xa0, 0xa4, 
       0x5, 0x22, 0x12, 0x2, 0xa1, 0xa2, 0x7, 0x19, 0x2, 0x2, 0xa2, 0xa4, 
       0x5, 0x22, 0x12, 0x2, 0xa3, 0xa0, 0x3, 0x2, 0x2, 0x2, 0xa3, 0xa1, 
       0x3, 0x2, 0x2, 0x2, 0xa4, 0x21, 0x3, 0x2, 0x2, 0x2, 0xa5, 0xa6, 0x7, 
       0x11, 0x2, 0x2, 0xa6, 0xa7, 0x7, 0xa, 0x2, 0x2, 0xa7, 0xa8, 0x7, 
       0x37, 0x2, 0x2, 0xa8, 0xda, 0x7, 0xb, 0x2, 0x2, 0xa9, 0xaa, 0x7, 
       0x12, 0x2, 0x2, 0xaa, 0xab, 0x7, 0xa, 0x2, 0x2, 0xab, 0xac, 0x7, 
       0x37, 0x2, 0x2, 0xac, 0xda, 0x7, 0xb, 0x2, 0x2, 0xad, 0xae, 0x7, 
       0x10, 0x2, 0x2, 0xae, 0xaf, 0x7, 0xa, 0x2, 0x2, 0xaf, 0xb0, 0x7, 
       0x37, 0x2, 0x2, 0xb0, 0xda, 0x7, 0xb, 0x2, 0x2, 0xb1, 0xb2, 0x7, 
       0x1b, 0x2, 0x2, 0xb2, 0xb3, 0x7, 0xa, 0x2, 0x2, 0xb3, 0xb4, 0x5, 
       0x28, 0x15, 0x2, 0xb4, 0xb5, 0x7, 0xb, 0x2, 0x2, 0xb5, 0xda, 0x3, 
       0x2, 0x2, 0x2, 0xb6, 0xb7, 0x7, 0x1c, 0x2, 0x2, 0xb7, 0xb8, 0x7, 
       0xa, 0x2, 0x2, 0xb8, 0xb9, 0x7, 0x30, 0x2, 0x2, 0xb9, 0xda, 0x7, 
       0xb, 0x2, 0x2, 0xba, 0xbb, 0x7, 0x1d, 0x2, 0x2, 0xbb, 0xbc, 0x7, 
       0xa, 0x2, 0x2, 0xbc, 0xbd, 0x7, 0x37, 0x2, 0x2, 0xbd, 0xda, 0x7, 
       0xb, 0x2, 0x2, 0xbe, 0xbf, 0x7, 0x1e, 0x2, 0x2, 0xbf, 0xc0, 0x7, 
       0xa, 0x2, 0x2, 0xc0, 0xc1, 0x7, 0x30, 0x2, 0x2, 0xc1, 0xda, 0x7, 
       0xb, 0x2, 0x2, 0xc2, 0xc3, 0x7, 0x1f, 0x2, 0x2, 0xc3, 0xc4, 0x7, 
       0xa, 0x2, 0x2, 0xc4, 0xc5, 0x7, 0x37, 0x2, 0x2, 0xc5, 0xda, 0x7, 
       0xb, 0x2, 0x2, 0xc6, 0xc7, 0x7, 0x13, 0x2, 0x2, 0xc7, 0xc8, 0x7, 
       0xa, 0x2, 0x2, 0xc8, 0xc9, 0x7, 0x37, 0x2, 0x2, 0xc9, 0xda, 0x7, 
       0xb, 0x2, 0x2, 0xca, 0xcb, 0x7, 0x16, 0x2, 0x2, 0xcb, 0xcc, 0x7, 
       0xa, 0x2, 0x2, 0xcc, 0xda, 0x7, 0xb, 0x2, 0x2, 0xcd, 0xce, 0x7, 0x20, 
       0x2, 0x2, 0xce, 0xcf, 0x7, 0xa, 0x2, 0x2, 0xcf, 0xd0, 0x7, 0x30, 
       0x2, 0x2, 0xd0, 0xda, 0x7, 0xb, 0x2, 0x2, 0xd1, 0xd2, 0x7, 0x14, 
       0x2, 0x2, 0xd2, 0xd3, 0x7, 0xa, 0x2, 0x2, 0xd3, 0xd4, 0x7, 0x37, 
       0x2, 0x2, 0xd4, 0xda, 0x7, 0xb, 0x2, 0x2, 0xd5, 0xd6, 0x7, 0x15, 
       0x2, 0x2, 0xd6, 0xd7, 0x7, 0xa, 0x2, 0x2, 0xd7, 0xd8, 0x7, 0x37, 
       0x2, 0x2, 0xd8, 0xda, 0x7, 0xb, 0x2, 0x2, 0xd9, 0xa5, 0x3, 0x2, 0x2, 
       0x2, 0xd9, 0xa9, 0x3, 0x2, 0x2, 0x2, 0xd9, 0xad, 0x3, 0x2, 0x2, 0x2, 
       0xd9, 0xb1, 0x3, 0x2, 0x2, 0x2, 0xd9, 0xb6, 0x3, 0x2, 0x2, 0x2, 0xd9, 
       0xba, 0x3, 0x2, 0x2, 0x2, 0xd9, 0xbe, 0x3, 0x2, 0x2, 0x2, 0xd9, 0xc2, 
       0x3, 0x2, 0x2, 0x2, 0xd9, 0xc6, 0x3, 0x2, 0x2, 0x2, 0xd9, 0xca, 0x3, 
       0x2, 0x2, 0x2, 0xd9, 0xcd, 0x3, 0x2, 0x2, 0x2, 0xd9, 0xd1, 0x3, 0x2, 
       0x2, 0x2, 0xd9, 0xd5, 0x3, 0x2, 0x2, 0x2, 0xda, 0x23, 0x3, 0x2, 0x2, 
       0x2, 0xdb, 0xdd, 0x5, 0x2c, 0x17, 0x2, 0xdc, 0xde, 0x7, 0x2f, 0x2, 
       0x2, 0xdd, 0xdc, 0x3, 0x2, 0x2, 0x2, 0xdd, 0xde, 0x3, 0x2, 0x2, 0x2, 
       0xde, 0xdf, 0x3, 0x2, 0x2, 0x2, 0xdf, 0xe0, 0x7, 0x30, 0x2, 0x2, 
       0xe0, 0x25, 0x3, 0x2, 0x2, 0x2, 0xe1, 0xe2, 0x8, 0x14, 0x1, 0x2, 
       0xe2, 0xe3, 0x5, 0x24, 0x13, 0x2, 0xe3, 0xe9, 0x3, 0x2, 0x2, 0x2, 
       0xe4, 0xe5, 0xc, 0x3, 0x2, 0x2, 0xe5, 0xe6, 0x7, 0x1a, 0x2, 0x2, 
       0xe6, 0xe8, 0x5, 0x24, 0x13, 0x2, 0xe7, 0xe4, 0x3, 0x2, 0x2, 0x2, 
       0xe8, 0xeb, 0x3, 0x2, 0x2, 0x2, 0xe9, 0xe7, 0x3, 0x2, 0x2, 0x2, 0xe9, 
       0xea, 0x3, 0x2, 0x2, 0x2, 0xea, 0x27, 0x3, 0x2, 0x2, 0x2, 0xeb, 0xe9, 
       0x3, 0x2, 0x2, 0x2, 0xec, 0xed, 0x8, 0x15, 0x1, 0x2, 0xed, 0xee, 
       0x7, 0x30, 0x2, 0x2, 0xee, 0xf4, 0x3, 0x2, 0x2, 0x2, 0xef, 0xf0, 
       0xc, 0x3, 0x2, 0x2, 0xf0, 0xf1, 0x7, 0x1a, 0x2, 0x2, 0xf1, 0xf3, 
       0x7, 0x30, 0x2, 0x2, 0xf2, 0xef, 0x3, 0x2, 0x2, 0x2, 0xf3, 0xf6, 
       0x3, 0x2, 0x2, 0x2, 0xf4, 0xf2, 0x3, 0x2, 0x2, 0x2, 0xf4, 0xf5, 0x3, 
       0x2, 0x2, 0x2, 0xf5, 0x29, 0x3, 0x2, 0x2, 0x2, 0xf6, 0xf4, 0x3, 0x2, 
       0x2, 0x2, 0xf7, 0xf8, 0x8, 0x16, 0x1, 0x2, 0xf8, 0xfa, 0x7, 0x30, 
       0x2, 0x2, 0xf9, 0xfb, 0x7, 0x31, 0x2, 0x2, 0xfa, 0xf9, 0x3, 0x2, 
       0x2, 0x2, 0xfa, 0xfb, 0x3, 0x2, 0x2, 0x2, 0xfb, 0x104, 0x3, 0x2, 
       0x2, 0x2, 0xfc, 0xfd, 0xc, 0x3, 0x2, 0x2, 0xfd, 0xfe, 0x7, 0xe, 0x2, 
       0x2, 0xfe, 0x100, 0x7, 0x30, 0x2, 0x2, 0xff, 0x101, 0x7, 0x31, 0x2, 
       0x2, 0x100, 0xff, 0x3, 0x2, 0x2, 0x2, 0x100, 0x101, 0x3, 0x2, 0x2, 
       0x2, 0x101, 0x103, 0x3, 0x2, 0x2, 0x2, 0x102, 0xfc, 0x3, 0x2, 0x2, 
       0x2, 0x103, 0x106, 0x3, 0x2, 0x2, 0x2, 0x104, 0x102, 0x3, 0x2, 0x2, 
       0x2, 0x104, 0x105, 0x3, 0x2, 0x2, 0x2, 0x105, 0x2b, 0x3, 0x2, 0x2, 
       0x2, 0x106, 0x104, 0x3, 0x2, 0x2, 0x2, 0x107, 0x10f, 0x7, 0x29, 0x2, 
       0x2, 0x108, 0x10f, 0x7, 0x2a, 0x2, 0x2, 0x109, 0x10f, 0x7, 0x2b, 
       0x2, 0x2, 0x10a, 0x10f, 0x7, 0x2c, 0x2, 0x2, 0x10b, 0x10f, 0x7, 0x2d, 
       0x2, 0x2, 0x10c, 0x10f, 0x7, 0x2e, 0x2, 0x2, 0x10d, 0x10f, 0x5, 0x2a, 
       0x16, 0x2, 0x10e, 0x107, 0x3, 0x2, 0x2, 0x2, 0x10e, 0x108, 0x3, 0x2, 
       0x2, 0x2, 0x10e, 0x109, 0x3, 0x2, 0x2, 0x2, 0x10e, 0x10a, 0x3, 0x2, 
       0x2, 0x2, 0x10e, 0x10b, 0x3, 0x2, 0x2, 0x2, 0x10e, 0x10c, 0x3, 0x2, 
       0x2, 0x2, 0x10e, 0x10d, 0x3, 0x2, 0x2, 0x2, 0x10f, 0x2d, 0x3, 0x2, 
       0x2, 0x2, 0x110, 0x114, 0x7, 0x8, 0x2, 0x2, 0x111, 0x113, 0xb, 0x2, 
       0x2, 0x2, 0x112, 0x111, 0x3, 0x2, 0x2, 0x2, 0x113, 0x116, 0x3, 0x2, 
       0x2, 0x2, 0x114, 0x115, 0x3, 0x2, 0x2, 0x2, 0x114, 0x112, 0x3, 0x2, 
       0x2, 0x2, 0x115, 0x117, 0x3, 0x2, 0x2, 0x2, 0x116, 0x114, 0x3, 0x2, 
       0x2, 0x2, 0x117, 0x118, 0x7, 0x9, 0x2, 0x2, 0x118, 0x2f, 0x3, 0x2, 
       0x2, 0x2, 0x17, 0x33, 0x3a, 0x42, 0x4b, 0x4d, 0x63, 0x6b, 0x7d, 0x8b, 
       0x96, 0x9d, 0xa3, 0xd9, 0xdd, 0xe9, 0xf4, 0xfa, 0x100, 0x104, 0x10e, 
       0x114, 
  };

  _serializedATN.insert(_serializedATN.end(), serializedATNSegment0,
    serializedATNSegment0 + sizeof(serializedATNSegment0) / sizeof(serializedATNSegment0[0]));


  atn::ATNDeserializer deserializer;
  _atn = deserializer.deserialize(_serializedATN);

  size_t count = _atn.getNumberOfDecisions();
  _decisionToDFA.reserve(count);
  for (size_t i = 0; i < count; i++) { 
    _decisionToDFA.emplace_back(_atn.getDecisionState(i), i);
  }
}

aspectParser::Initializer aspectParser::_init;
