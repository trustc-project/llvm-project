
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
    setState(39);
    _errHandler->sync(this);
    _la = _input->LA(1);
    while (_la == aspectParser::HASH

    || _la == aspectParser::ASPECT) {
      setState(36);
      element();
      setState(41);
      _errHandler->sync(this);
      _la = _input->LA(1);
    }
    setState(42);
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
    setState(46);
    _errHandler->sync(this);
    switch (_input->LA(1)) {
      case aspectParser::HASH: {
        enterOuterAlt(_localctx, 1);
        setState(44);
        header();
        break;
      }

      case aspectParser::ASPECT: {
        enterOuterAlt(_localctx, 2);
        setState(45);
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
    setState(54);
    _errHandler->sync(this);
    switch (getInterpreter<atn::ParserATNSimulator>()->adaptivePredict(_input, 2, _ctx)) {
    case 1: {
      enterOuterAlt(_localctx, 1);
      setState(48);
      match(aspectParser::HASH);
      setState(49);
      match(aspectParser::INCLUDE);
      setState(50);
      match(aspectParser::HEADER_STRING_Q);
      break;
    }

    case 2: {
      enterOuterAlt(_localctx, 2);
      setState(51);
      match(aspectParser::HASH);
      setState(52);
      match(aspectParser::INCLUDE);
      setState(53);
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
    setState(56);
    match(aspectParser::ASPECT);
    setState(57);
    match(aspectParser::ID);
    setState(58);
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
    setState(60);
    match(aspectParser::LB);
    setState(64);
    _errHandler->sync(this);
    _la = _input->LA(1);
    while (_la == aspectParser::ADVICE) {
      setState(61);
      declaration();
      setState(66);
      _errHandler->sync(this);
      _la = _input->LA(1);
    }
    setState(67);
    match(aspectParser::RB);
    setState(68);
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
    setState(70);
    match(aspectParser::ADVICE);
    setState(71);
    pointcuts(0);
    setState(72);
    match(aspectParser::COLON);
    setState(73);
    advice();
    setState(74);
    code_block();
   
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
  enterRule(_localctx, 12, aspectParser::RuleAdvice);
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
    setState(76);
    advice_type();
    setState(77);
    match(aspectParser::LP);
    setState(79);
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
      setState(78);
      param_list(0);
    }
    setState(81);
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
  enterRule(_localctx, 14, aspectParser::RuleAdvice_type);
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
    setState(83);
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
  size_t startState = 16;
  enterRecursionRule(_localctx, 16, aspectParser::RulePointcuts, precedence);

    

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
    setState(86);
    or_pointcuts(0);
    _ctx->stop = _input->LT(-1);
    setState(93);
    _errHandler->sync(this);
    alt = getInterpreter<atn::ParserATNSimulator>()->adaptivePredict(_input, 5, _ctx);
    while (alt != 2 && alt != atn::ATN::INVALID_ALT_NUMBER) {
      if (alt == 1) {
        if (!_parseListeners.empty())
          triggerExitRuleEvent();
        previousContext = _localctx;
        _localctx = _tracker.createInstance<PointcutsContext>(parentContext, parentState);
        pushNewRecursionContext(_localctx, startState, RulePointcuts);
        setState(88);

        if (!(precpred(_ctx, 1))) throw FailedPredicateException(this, "precpred(_ctx, 1)");
        setState(89);
        match(aspectParser::AND);
        setState(90);
        or_pointcuts(0); 
      }
      setState(95);
      _errHandler->sync(this);
      alt = getInterpreter<atn::ParserATNSimulator>()->adaptivePredict(_input, 5, _ctx);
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
  size_t startState = 18;
  enterRecursionRule(_localctx, 18, aspectParser::RuleOr_pointcuts, precedence);

    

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
    setState(104);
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
        setState(97);
        unary_pointcut();
        break;
      }

      case aspectParser::LP: {
        setState(98);
        match(aspectParser::LP);
        setState(99);
        or_pointcuts(0);
        setState(100);
        match(aspectParser::OR);
        setState(101);
        unary_pointcut();
        setState(102);
        match(aspectParser::RP);
        break;
      }

    default:
      throw NoViableAltException(this);
    }
    _ctx->stop = _input->LT(-1);
    setState(111);
    _errHandler->sync(this);
    alt = getInterpreter<atn::ParserATNSimulator>()->adaptivePredict(_input, 7, _ctx);
    while (alt != 2 && alt != atn::ATN::INVALID_ALT_NUMBER) {
      if (alt == 1) {
        if (!_parseListeners.empty())
          triggerExitRuleEvent();
        previousContext = _localctx;
        _localctx = _tracker.createInstance<Or_pointcutsContext>(parentContext, parentState);
        pushNewRecursionContext(_localctx, startState, RuleOr_pointcuts);
        setState(106);

        if (!(precpred(_ctx, 1))) throw FailedPredicateException(this, "precpred(_ctx, 1)");
        setState(107);
        match(aspectParser::OR);
        setState(108);
        unary_pointcut(); 
      }
      setState(113);
      _errHandler->sync(this);
      alt = getInterpreter<atn::ParserATNSimulator>()->adaptivePredict(_input, 7, _ctx);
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
  enterRule(_localctx, 20, aspectParser::RuleUnary_pointcut);

#if __cplusplus > 201703L
  auto onExit = finally([=, this] {
#else
  auto onExit = finally([=] {
#endif
    exitRule();
  });
  try {
    setState(117);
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
        setState(114);
        base_pointcut();
        break;
      }

      case aspectParser::NOT: {
        enterOuterAlt(_localctx, 2);
        setState(115);
        match(aspectParser::NOT);
        setState(116);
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
  enterRule(_localctx, 22, aspectParser::RuleBase_pointcut);

#if __cplusplus > 201703L
  auto onExit = finally([=, this] {
#else
  auto onExit = finally([=] {
#endif
    exitRule();
  });
  try {
    setState(171);
    _errHandler->sync(this);
    switch (_input->LA(1)) {
      case aspectParser::CALL: {
        enterOuterAlt(_localctx, 1);
        setState(119);
        match(aspectParser::CALL);
        setState(120);
        match(aspectParser::LP);
        setState(121);
        match(aspectParser::STRING);
        setState(122);
        match(aspectParser::RP);
        break;
      }

      case aspectParser::EXPR: {
        enterOuterAlt(_localctx, 2);
        setState(123);
        match(aspectParser::EXPR);
        setState(124);
        match(aspectParser::LP);
        setState(125);
        match(aspectParser::STRING);
        setState(126);
        match(aspectParser::RP);
        break;
      }

      case aspectParser::EXECUTION: {
        enterOuterAlt(_localctx, 3);
        setState(127);
        match(aspectParser::EXECUTION);
        setState(128);
        match(aspectParser::LP);
        setState(129);
        match(aspectParser::STRING);
        setState(130);
        match(aspectParser::RP);
        break;
      }

      case aspectParser::ARGS: {
        enterOuterAlt(_localctx, 4);
        setState(131);
        match(aspectParser::ARGS);
        setState(132);
        match(aspectParser::LP);
        setState(133);
        id_list(0);
        setState(134);
        match(aspectParser::RP);
        break;
      }

      case aspectParser::RESULT: {
        enterOuterAlt(_localctx, 5);
        setState(136);
        match(aspectParser::RESULT);
        setState(137);
        match(aspectParser::LP);
        setState(138);
        match(aspectParser::ID);
        setState(139);
        match(aspectParser::RP);
        break;
      }

      case aspectParser::ASTPOS: {
        enterOuterAlt(_localctx, 6);
        setState(140);
        match(aspectParser::ASTPOS);
        setState(141);
        match(aspectParser::LP);
        setState(142);
        match(aspectParser::STRING);
        setState(143);
        match(aspectParser::RP);
        break;
      }

      case aspectParser::TARGET: {
        enterOuterAlt(_localctx, 7);
        setState(144);
        match(aspectParser::TARGET);
        setState(145);
        match(aspectParser::LP);
        setState(146);
        match(aspectParser::ID);
        setState(147);
        match(aspectParser::RP);
        break;
      }

      case aspectParser::WITHIN: {
        enterOuterAlt(_localctx, 8);
        setState(148);
        match(aspectParser::WITHIN);
        setState(149);
        match(aspectParser::LP);
        setState(150);
        match(aspectParser::STRING);
        setState(151);
        match(aspectParser::RP);
        break;
      }

      case aspectParser::DEREF: {
        enterOuterAlt(_localctx, 9);
        setState(152);
        match(aspectParser::DEREF);
        setState(153);
        match(aspectParser::LP);
        setState(154);
        match(aspectParser::STRING);
        setState(155);
        match(aspectParser::RP);
        break;
      }

      case aspectParser::END_PROGRAM: {
        enterOuterAlt(_localctx, 10);
        setState(156);
        match(aspectParser::END_PROGRAM);
        setState(157);
        match(aspectParser::LP);
        setState(158);
        match(aspectParser::RP);
        break;
      }

      case aspectParser::HOLDLOCK: {
        enterOuterAlt(_localctx, 11);
        setState(159);
        match(aspectParser::HOLDLOCK);
        setState(160);
        match(aspectParser::LP);
        setState(161);
        match(aspectParser::ID);
        setState(162);
        match(aspectParser::RP);
        break;
      }

      case aspectParser::ASSIGN: {
        enterOuterAlt(_localctx, 12);
        setState(163);
        match(aspectParser::ASSIGN);
        setState(164);
        match(aspectParser::LP);
        setState(165);
        match(aspectParser::STRING);
        setState(166);
        match(aspectParser::RP);
        break;
      }

      case aspectParser::UD: {
        enterOuterAlt(_localctx, 13);
        setState(167);
        match(aspectParser::UD);
        setState(168);
        match(aspectParser::LP);
        setState(169);
        match(aspectParser::STRING);
        setState(170);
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
  enterRule(_localctx, 24, aspectParser::RuleParam);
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
    setState(173);
    type();
    setState(175);
    _errHandler->sync(this);

    _la = _input->LA(1);
    if (_la == aspectParser::ASTERISK) {
      setState(174);
      match(aspectParser::ASTERISK);
    }
    setState(177);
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
  size_t startState = 26;
  enterRecursionRule(_localctx, 26, aspectParser::RuleParam_list, precedence);

    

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
    setState(180);
    param();
    _ctx->stop = _input->LT(-1);
    setState(187);
    _errHandler->sync(this);
    alt = getInterpreter<atn::ParserATNSimulator>()->adaptivePredict(_input, 11, _ctx);
    while (alt != 2 && alt != atn::ATN::INVALID_ALT_NUMBER) {
      if (alt == 1) {
        if (!_parseListeners.empty())
          triggerExitRuleEvent();
        previousContext = _localctx;
        _localctx = _tracker.createInstance<Param_listContext>(parentContext, parentState);
        pushNewRecursionContext(_localctx, startState, RuleParam_list);
        setState(182);

        if (!(precpred(_ctx, 1))) throw FailedPredicateException(this, "precpred(_ctx, 1)");
        setState(183);
        match(aspectParser::COMMA);
        setState(184);
        param(); 
      }
      setState(189);
      _errHandler->sync(this);
      alt = getInterpreter<atn::ParserATNSimulator>()->adaptivePredict(_input, 11, _ctx);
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
  size_t startState = 28;
  enterRecursionRule(_localctx, 28, aspectParser::RuleId_list, precedence);

    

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
    setState(191);
    match(aspectParser::ID);
    _ctx->stop = _input->LT(-1);
    setState(198);
    _errHandler->sync(this);
    alt = getInterpreter<atn::ParserATNSimulator>()->adaptivePredict(_input, 12, _ctx);
    while (alt != 2 && alt != atn::ATN::INVALID_ALT_NUMBER) {
      if (alt == 1) {
        if (!_parseListeners.empty())
          triggerExitRuleEvent();
        previousContext = _localctx;
        _localctx = _tracker.createInstance<Id_listContext>(parentContext, parentState);
        pushNewRecursionContext(_localctx, startState, RuleId_list);
        setState(193);

        if (!(precpred(_ctx, 1))) throw FailedPredicateException(this, "precpred(_ctx, 1)");
        setState(194);
        match(aspectParser::COMMA);
        setState(195);
        match(aspectParser::ID); 
      }
      setState(200);
      _errHandler->sync(this);
      alt = getInterpreter<atn::ParserATNSimulator>()->adaptivePredict(_input, 12, _ctx);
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
  size_t startState = 30;
  enterRecursionRule(_localctx, 30, aspectParser::RuleId_scope, precedence);

    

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
    setState(202);
    match(aspectParser::ID);
    setState(204);
    _errHandler->sync(this);

    switch (getInterpreter<atn::ParserATNSimulator>()->adaptivePredict(_input, 13, _ctx)) {
    case 1: {
      setState(203);
      match(aspectParser::TEMPLATE);
      break;
    }

    default:
      break;
    }
    _ctx->stop = _input->LT(-1);
    setState(214);
    _errHandler->sync(this);
    alt = getInterpreter<atn::ParserATNSimulator>()->adaptivePredict(_input, 15, _ctx);
    while (alt != 2 && alt != atn::ATN::INVALID_ALT_NUMBER) {
      if (alt == 1) {
        if (!_parseListeners.empty())
          triggerExitRuleEvent();
        previousContext = _localctx;
        _localctx = _tracker.createInstance<Id_scopeContext>(parentContext, parentState);
        pushNewRecursionContext(_localctx, startState, RuleId_scope);
        setState(206);

        if (!(precpred(_ctx, 1))) throw FailedPredicateException(this, "precpred(_ctx, 1)");
        setState(207);
        match(aspectParser::SCOPE);
        setState(208);
        match(aspectParser::ID);
        setState(210);
        _errHandler->sync(this);

        switch (getInterpreter<atn::ParserATNSimulator>()->adaptivePredict(_input, 14, _ctx)) {
        case 1: {
          setState(209);
          match(aspectParser::TEMPLATE);
          break;
        }

        default:
          break;
        } 
      }
      setState(216);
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
  enterRule(_localctx, 32, aspectParser::RuleType);

#if __cplusplus > 201703L
  auto onExit = finally([=, this] {
#else
  auto onExit = finally([=] {
#endif
    exitRule();
  });
  try {
    setState(224);
    _errHandler->sync(this);
    switch (_input->LA(1)) {
      case aspectParser::VOID: {
        enterOuterAlt(_localctx, 1);
        setState(217);
        match(aspectParser::VOID);
        break;
      }

      case aspectParser::INT: {
        enterOuterAlt(_localctx, 2);
        setState(218);
        match(aspectParser::INT);
        break;
      }

      case aspectParser::FLOAT: {
        enterOuterAlt(_localctx, 3);
        setState(219);
        match(aspectParser::FLOAT);
        break;
      }

      case aspectParser::CHAR: {
        enterOuterAlt(_localctx, 4);
        setState(220);
        match(aspectParser::CHAR);
        break;
      }

      case aspectParser::SHORT: {
        enterOuterAlt(_localctx, 5);
        setState(221);
        match(aspectParser::SHORT);
        break;
      }

      case aspectParser::DOUBLE: {
        enterOuterAlt(_localctx, 6);
        setState(222);
        match(aspectParser::DOUBLE);
        break;
      }

      case aspectParser::ID: {
        enterOuterAlt(_localctx, 7);
        setState(223);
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
  enterRule(_localctx, 34, aspectParser::RuleCode_block);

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
    setState(226);
    match(aspectParser::LB);
    setState(230);
    _errHandler->sync(this);
    alt = getInterpreter<atn::ParserATNSimulator>()->adaptivePredict(_input, 17, _ctx);
    while (alt != 1 && alt != atn::ATN::INVALID_ALT_NUMBER) {
      if (alt == 1 + 1) {
        setState(227);
        matchWildcard(); 
      }
      setState(232);
      _errHandler->sync(this);
      alt = getInterpreter<atn::ParserATNSimulator>()->adaptivePredict(_input, 17, _ctx);
    }
    setState(233);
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
    case 8: return pointcutsSempred(antlrcpp::downCast<PointcutsContext *>(context), predicateIndex);
    case 9: return or_pointcutsSempred(antlrcpp::downCast<Or_pointcutsContext *>(context), predicateIndex);
    case 13: return param_listSempred(antlrcpp::downCast<Param_listContext *>(context), predicateIndex);
    case 14: return id_listSempred(antlrcpp::downCast<Id_listContext *>(context), predicateIndex);
    case 15: return id_scopeSempred(antlrcpp::downCast<Id_scopeContext *>(context), predicateIndex);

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
  "advice", "advice_type", "pointcuts", "or_pointcuts", "unary_pointcut", 
  "base_pointcut", "param", "param_list", "id_list", "id_scope", "type", 
  "code_block"
};

std::vector<std::string> aspectParser::_literalNames = {
  "", "'include'", "'#'", "'%'", "'...'", "'aspect'", "'{'", "'}'", "'('", 
  "')'", "'advice'", "':'", "'::'", "';'", "'execution'", "'call'", "'expr'", 
  "'deref'", "'assign'", "'ud'", "'endProgram'", "'&&'", "'||'", "'!'", 
  "','", "'args'", "'result'", "'astpos'", "'target'", "'within'", "'holdLock'", 
  "'before'", "'after'", "'around'", "'void'", "'int'", "'float'", "'char'", 
  "'short'", "'double'", "", "", "", "", "'<'", "'>'"
};

std::vector<std::string> aspectParser::_symbolicNames = {
  "", "INCLUDE", "HASH", "PERCENT", "ALL", "ASPECT", "LB", "RB", "LP", "RP", 
  "ADVICE", "COLON", "SCOPE", "SEMICOLON", "EXECUTION", "CALL", "EXPR", 
  "DEREF", "ASSIGN", "UD", "END_PROGRAM", "AND", "OR", "NOT", "COMMA", "ARGS", 
  "RESULT", "ASTPOS", "TARGET", "WITHIN", "HOLDLOCK", "BEFORE", "AFTER", 
  "AROUND", "VOID", "INT", "FLOAT", "CHAR", "SHORT", "DOUBLE", "ASTERISK", 
  "ID", "TEMPLATE", "WS", "LEFT_ARROW", "RIGHT_ARROW", "HEADER_STRING_Q", 
  "HEADER_STRING_T", "STRING", "STRINGPOS"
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
       0x3, 0x33, 0xee, 0x4, 0x2, 0x9, 0x2, 0x4, 0x3, 0x9, 0x3, 0x4, 0x4, 
       0x9, 0x4, 0x4, 0x5, 0x9, 0x5, 0x4, 0x6, 0x9, 0x6, 0x4, 0x7, 0x9, 
       0x7, 0x4, 0x8, 0x9, 0x8, 0x4, 0x9, 0x9, 0x9, 0x4, 0xa, 0x9, 0xa, 
       0x4, 0xb, 0x9, 0xb, 0x4, 0xc, 0x9, 0xc, 0x4, 0xd, 0x9, 0xd, 0x4, 
       0xe, 0x9, 0xe, 0x4, 0xf, 0x9, 0xf, 0x4, 0x10, 0x9, 0x10, 0x4, 0x11, 
       0x9, 0x11, 0x4, 0x12, 0x9, 0x12, 0x4, 0x13, 0x9, 0x13, 0x3, 0x2, 
       0x7, 0x2, 0x28, 0xa, 0x2, 0xc, 0x2, 0xe, 0x2, 0x2b, 0xb, 0x2, 0x3, 
       0x2, 0x3, 0x2, 0x3, 0x3, 0x3, 0x3, 0x5, 0x3, 0x31, 0xa, 0x3, 0x3, 
       0x4, 0x3, 0x4, 0x3, 0x4, 0x3, 0x4, 0x3, 0x4, 0x3, 0x4, 0x5, 0x4, 
       0x39, 0xa, 0x4, 0x3, 0x5, 0x3, 0x5, 0x3, 0x5, 0x3, 0x5, 0x3, 0x6, 
       0x3, 0x6, 0x7, 0x6, 0x41, 0xa, 0x6, 0xc, 0x6, 0xe, 0x6, 0x44, 0xb, 
       0x6, 0x3, 0x6, 0x3, 0x6, 0x3, 0x6, 0x3, 0x7, 0x3, 0x7, 0x3, 0x7, 
       0x3, 0x7, 0x3, 0x7, 0x3, 0x7, 0x3, 0x8, 0x3, 0x8, 0x3, 0x8, 0x5, 
       0x8, 0x52, 0xa, 0x8, 0x3, 0x8, 0x3, 0x8, 0x3, 0x9, 0x3, 0x9, 0x3, 
       0xa, 0x3, 0xa, 0x3, 0xa, 0x3, 0xa, 0x3, 0xa, 0x3, 0xa, 0x7, 0xa, 
       0x5e, 0xa, 0xa, 0xc, 0xa, 0xe, 0xa, 0x61, 0xb, 0xa, 0x3, 0xb, 0x3, 
       0xb, 0x3, 0xb, 0x3, 0xb, 0x3, 0xb, 0x3, 0xb, 0x3, 0xb, 0x3, 0xb, 
       0x5, 0xb, 0x6b, 0xa, 0xb, 0x3, 0xb, 0x3, 0xb, 0x3, 0xb, 0x7, 0xb, 
       0x70, 0xa, 0xb, 0xc, 0xb, 0xe, 0xb, 0x73, 0xb, 0xb, 0x3, 0xc, 0x3, 
       0xc, 0x3, 0xc, 0x5, 0xc, 0x78, 0xa, 0xc, 0x3, 0xd, 0x3, 0xd, 0x3, 
       0xd, 0x3, 0xd, 0x3, 0xd, 0x3, 0xd, 0x3, 0xd, 0x3, 0xd, 0x3, 0xd, 
       0x3, 0xd, 0x3, 0xd, 0x3, 0xd, 0x3, 0xd, 0x3, 0xd, 0x3, 0xd, 0x3, 
       0xd, 0x3, 0xd, 0x3, 0xd, 0x3, 0xd, 0x3, 0xd, 0x3, 0xd, 0x3, 0xd, 
       0x3, 0xd, 0x3, 0xd, 0x3, 0xd, 0x3, 0xd, 0x3, 0xd, 0x3, 0xd, 0x3, 
       0xd, 0x3, 0xd, 0x3, 0xd, 0x3, 0xd, 0x3, 0xd, 0x3, 0xd, 0x3, 0xd, 
       0x3, 0xd, 0x3, 0xd, 0x3, 0xd, 0x3, 0xd, 0x3, 0xd, 0x3, 0xd, 0x3, 
       0xd, 0x3, 0xd, 0x3, 0xd, 0x3, 0xd, 0x3, 0xd, 0x3, 0xd, 0x3, 0xd, 
       0x3, 0xd, 0x3, 0xd, 0x3, 0xd, 0x3, 0xd, 0x5, 0xd, 0xae, 0xa, 0xd, 
       0x3, 0xe, 0x3, 0xe, 0x5, 0xe, 0xb2, 0xa, 0xe, 0x3, 0xe, 0x3, 0xe, 
       0x3, 0xf, 0x3, 0xf, 0x3, 0xf, 0x3, 0xf, 0x3, 0xf, 0x3, 0xf, 0x7, 
       0xf, 0xbc, 0xa, 0xf, 0xc, 0xf, 0xe, 0xf, 0xbf, 0xb, 0xf, 0x3, 0x10, 
       0x3, 0x10, 0x3, 0x10, 0x3, 0x10, 0x3, 0x10, 0x3, 0x10, 0x7, 0x10, 
       0xc7, 0xa, 0x10, 0xc, 0x10, 0xe, 0x10, 0xca, 0xb, 0x10, 0x3, 0x11, 
       0x3, 0x11, 0x3, 0x11, 0x5, 0x11, 0xcf, 0xa, 0x11, 0x3, 0x11, 0x3, 
       0x11, 0x3, 0x11, 0x3, 0x11, 0x5, 0x11, 0xd5, 0xa, 0x11, 0x7, 0x11, 
       0xd7, 0xa, 0x11, 0xc, 0x11, 0xe, 0x11, 0xda, 0xb, 0x11, 0x3, 0x12, 
       0x3, 0x12, 0x3, 0x12, 0x3, 0x12, 0x3, 0x12, 0x3, 0x12, 0x3, 0x12, 
       0x5, 0x12, 0xe3, 0xa, 0x12, 0x3, 0x13, 0x3, 0x13, 0x7, 0x13, 0xe7, 
       0xa, 0x13, 0xc, 0x13, 0xe, 0x13, 0xea, 0xb, 0x13, 0x3, 0x13, 0x3, 
       0x13, 0x3, 0x13, 0x3, 0xe8, 0x7, 0x12, 0x14, 0x1c, 0x1e, 0x20, 0x14, 
       0x2, 0x4, 0x6, 0x8, 0xa, 0xc, 0xe, 0x10, 0x12, 0x14, 0x16, 0x18, 
       0x1a, 0x1c, 0x1e, 0x20, 0x22, 0x24, 0x2, 0x3, 0x3, 0x2, 0x21, 0x23, 
       0x2, 0xfd, 0x2, 0x29, 0x3, 0x2, 0x2, 0x2, 0x4, 0x30, 0x3, 0x2, 0x2, 
       0x2, 0x6, 0x38, 0x3, 0x2, 0x2, 0x2, 0x8, 0x3a, 0x3, 0x2, 0x2, 0x2, 
       0xa, 0x3e, 0x3, 0x2, 0x2, 0x2, 0xc, 0x48, 0x3, 0x2, 0x2, 0x2, 0xe, 
       0x4e, 0x3, 0x2, 0x2, 0x2, 0x10, 0x55, 0x3, 0x2, 0x2, 0x2, 0x12, 0x57, 
       0x3, 0x2, 0x2, 0x2, 0x14, 0x6a, 0x3, 0x2, 0x2, 0x2, 0x16, 0x77, 0x3, 
       0x2, 0x2, 0x2, 0x18, 0xad, 0x3, 0x2, 0x2, 0x2, 0x1a, 0xaf, 0x3, 0x2, 
       0x2, 0x2, 0x1c, 0xb5, 0x3, 0x2, 0x2, 0x2, 0x1e, 0xc0, 0x3, 0x2, 0x2, 
       0x2, 0x20, 0xcb, 0x3, 0x2, 0x2, 0x2, 0x22, 0xe2, 0x3, 0x2, 0x2, 0x2, 
       0x24, 0xe4, 0x3, 0x2, 0x2, 0x2, 0x26, 0x28, 0x5, 0x4, 0x3, 0x2, 0x27, 
       0x26, 0x3, 0x2, 0x2, 0x2, 0x28, 0x2b, 0x3, 0x2, 0x2, 0x2, 0x29, 0x27, 
       0x3, 0x2, 0x2, 0x2, 0x29, 0x2a, 0x3, 0x2, 0x2, 0x2, 0x2a, 0x2c, 0x3, 
       0x2, 0x2, 0x2, 0x2b, 0x29, 0x3, 0x2, 0x2, 0x2, 0x2c, 0x2d, 0x7, 0x2, 
       0x2, 0x3, 0x2d, 0x3, 0x3, 0x2, 0x2, 0x2, 0x2e, 0x31, 0x5, 0x6, 0x4, 
       0x2, 0x2f, 0x31, 0x5, 0x8, 0x5, 0x2, 0x30, 0x2e, 0x3, 0x2, 0x2, 0x2, 
       0x30, 0x2f, 0x3, 0x2, 0x2, 0x2, 0x31, 0x5, 0x3, 0x2, 0x2, 0x2, 0x32, 
       0x33, 0x7, 0x4, 0x2, 0x2, 0x33, 0x34, 0x7, 0x3, 0x2, 0x2, 0x34, 0x39, 
       0x7, 0x30, 0x2, 0x2, 0x35, 0x36, 0x7, 0x4, 0x2, 0x2, 0x36, 0x37, 
       0x7, 0x3, 0x2, 0x2, 0x37, 0x39, 0x7, 0x31, 0x2, 0x2, 0x38, 0x32, 
       0x3, 0x2, 0x2, 0x2, 0x38, 0x35, 0x3, 0x2, 0x2, 0x2, 0x39, 0x7, 0x3, 
       0x2, 0x2, 0x2, 0x3a, 0x3b, 0x7, 0x7, 0x2, 0x2, 0x3b, 0x3c, 0x7, 0x2b, 
       0x2, 0x2, 0x3c, 0x3d, 0x5, 0xa, 0x6, 0x2, 0x3d, 0x9, 0x3, 0x2, 0x2, 
       0x2, 0x3e, 0x42, 0x7, 0x8, 0x2, 0x2, 0x3f, 0x41, 0x5, 0xc, 0x7, 0x2, 
       0x40, 0x3f, 0x3, 0x2, 0x2, 0x2, 0x41, 0x44, 0x3, 0x2, 0x2, 0x2, 0x42, 
       0x40, 0x3, 0x2, 0x2, 0x2, 0x42, 0x43, 0x3, 0x2, 0x2, 0x2, 0x43, 0x45, 
       0x3, 0x2, 0x2, 0x2, 0x44, 0x42, 0x3, 0x2, 0x2, 0x2, 0x45, 0x46, 0x7, 
       0x9, 0x2, 0x2, 0x46, 0x47, 0x7, 0xf, 0x2, 0x2, 0x47, 0xb, 0x3, 0x2, 
       0x2, 0x2, 0x48, 0x49, 0x7, 0xc, 0x2, 0x2, 0x49, 0x4a, 0x5, 0x12, 
       0xa, 0x2, 0x4a, 0x4b, 0x7, 0xd, 0x2, 0x2, 0x4b, 0x4c, 0x5, 0xe, 0x8, 
       0x2, 0x4c, 0x4d, 0x5, 0x24, 0x13, 0x2, 0x4d, 0xd, 0x3, 0x2, 0x2, 
       0x2, 0x4e, 0x4f, 0x5, 0x10, 0x9, 0x2, 0x4f, 0x51, 0x7, 0xa, 0x2, 
       0x2, 0x50, 0x52, 0x5, 0x1c, 0xf, 0x2, 0x51, 0x50, 0x3, 0x2, 0x2, 
       0x2, 0x51, 0x52, 0x3, 0x2, 0x2, 0x2, 0x52, 0x53, 0x3, 0x2, 0x2, 0x2, 
       0x53, 0x54, 0x7, 0xb, 0x2, 0x2, 0x54, 0xf, 0x3, 0x2, 0x2, 0x2, 0x55, 
       0x56, 0x9, 0x2, 0x2, 0x2, 0x56, 0x11, 0x3, 0x2, 0x2, 0x2, 0x57, 0x58, 
       0x8, 0xa, 0x1, 0x2, 0x58, 0x59, 0x5, 0x14, 0xb, 0x2, 0x59, 0x5f, 
       0x3, 0x2, 0x2, 0x2, 0x5a, 0x5b, 0xc, 0x3, 0x2, 0x2, 0x5b, 0x5c, 0x7, 
       0x17, 0x2, 0x2, 0x5c, 0x5e, 0x5, 0x14, 0xb, 0x2, 0x5d, 0x5a, 0x3, 
       0x2, 0x2, 0x2, 0x5e, 0x61, 0x3, 0x2, 0x2, 0x2, 0x5f, 0x5d, 0x3, 0x2, 
       0x2, 0x2, 0x5f, 0x60, 0x3, 0x2, 0x2, 0x2, 0x60, 0x13, 0x3, 0x2, 0x2, 
       0x2, 0x61, 0x5f, 0x3, 0x2, 0x2, 0x2, 0x62, 0x63, 0x8, 0xb, 0x1, 0x2, 
       0x63, 0x6b, 0x5, 0x16, 0xc, 0x2, 0x64, 0x65, 0x7, 0xa, 0x2, 0x2, 
       0x65, 0x66, 0x5, 0x14, 0xb, 0x2, 0x66, 0x67, 0x7, 0x18, 0x2, 0x2, 
       0x67, 0x68, 0x5, 0x16, 0xc, 0x2, 0x68, 0x69, 0x7, 0xb, 0x2, 0x2, 
       0x69, 0x6b, 0x3, 0x2, 0x2, 0x2, 0x6a, 0x62, 0x3, 0x2, 0x2, 0x2, 0x6a, 
       0x64, 0x3, 0x2, 0x2, 0x2, 0x6b, 0x71, 0x3, 0x2, 0x2, 0x2, 0x6c, 0x6d, 
       0xc, 0x3, 0x2, 0x2, 0x6d, 0x6e, 0x7, 0x18, 0x2, 0x2, 0x6e, 0x70, 
       0x5, 0x16, 0xc, 0x2, 0x6f, 0x6c, 0x3, 0x2, 0x2, 0x2, 0x70, 0x73, 
       0x3, 0x2, 0x2, 0x2, 0x71, 0x6f, 0x3, 0x2, 0x2, 0x2, 0x71, 0x72, 0x3, 
       0x2, 0x2, 0x2, 0x72, 0x15, 0x3, 0x2, 0x2, 0x2, 0x73, 0x71, 0x3, 0x2, 
       0x2, 0x2, 0x74, 0x78, 0x5, 0x18, 0xd, 0x2, 0x75, 0x76, 0x7, 0x19, 
       0x2, 0x2, 0x76, 0x78, 0x5, 0x18, 0xd, 0x2, 0x77, 0x74, 0x3, 0x2, 
       0x2, 0x2, 0x77, 0x75, 0x3, 0x2, 0x2, 0x2, 0x78, 0x17, 0x3, 0x2, 0x2, 
       0x2, 0x79, 0x7a, 0x7, 0x11, 0x2, 0x2, 0x7a, 0x7b, 0x7, 0xa, 0x2, 
       0x2, 0x7b, 0x7c, 0x7, 0x32, 0x2, 0x2, 0x7c, 0xae, 0x7, 0xb, 0x2, 
       0x2, 0x7d, 0x7e, 0x7, 0x12, 0x2, 0x2, 0x7e, 0x7f, 0x7, 0xa, 0x2, 
       0x2, 0x7f, 0x80, 0x7, 0x32, 0x2, 0x2, 0x80, 0xae, 0x7, 0xb, 0x2, 
       0x2, 0x81, 0x82, 0x7, 0x10, 0x2, 0x2, 0x82, 0x83, 0x7, 0xa, 0x2, 
       0x2, 0x83, 0x84, 0x7, 0x32, 0x2, 0x2, 0x84, 0xae, 0x7, 0xb, 0x2, 
       0x2, 0x85, 0x86, 0x7, 0x1b, 0x2, 0x2, 0x86, 0x87, 0x7, 0xa, 0x2, 
       0x2, 0x87, 0x88, 0x5, 0x1e, 0x10, 0x2, 0x88, 0x89, 0x7, 0xb, 0x2, 
       0x2, 0x89, 0xae, 0x3, 0x2, 0x2, 0x2, 0x8a, 0x8b, 0x7, 0x1c, 0x2, 
       0x2, 0x8b, 0x8c, 0x7, 0xa, 0x2, 0x2, 0x8c, 0x8d, 0x7, 0x2b, 0x2, 
       0x2, 0x8d, 0xae, 0x7, 0xb, 0x2, 0x2, 0x8e, 0x8f, 0x7, 0x1d, 0x2, 
       0x2, 0x8f, 0x90, 0x7, 0xa, 0x2, 0x2, 0x90, 0x91, 0x7, 0x32, 0x2, 
       0x2, 0x91, 0xae, 0x7, 0xb, 0x2, 0x2, 0x92, 0x93, 0x7, 0x1e, 0x2, 
       0x2, 0x93, 0x94, 0x7, 0xa, 0x2, 0x2, 0x94, 0x95, 0x7, 0x2b, 0x2, 
       0x2, 0x95, 0xae, 0x7, 0xb, 0x2, 0x2, 0x96, 0x97, 0x7, 0x1f, 0x2, 
       0x2, 0x97, 0x98, 0x7, 0xa, 0x2, 0x2, 0x98, 0x99, 0x7, 0x32, 0x2, 
       0x2, 0x99, 0xae, 0x7, 0xb, 0x2, 0x2, 0x9a, 0x9b, 0x7, 0x13, 0x2, 
       0x2, 0x9b, 0x9c, 0x7, 0xa, 0x2, 0x2, 0x9c, 0x9d, 0x7, 0x32, 0x2, 
       0x2, 0x9d, 0xae, 0x7, 0xb, 0x2, 0x2, 0x9e, 0x9f, 0x7, 0x16, 0x2, 
       0x2, 0x9f, 0xa0, 0x7, 0xa, 0x2, 0x2, 0xa0, 0xae, 0x7, 0xb, 0x2, 0x2, 
       0xa1, 0xa2, 0x7, 0x20, 0x2, 0x2, 0xa2, 0xa3, 0x7, 0xa, 0x2, 0x2, 
       0xa3, 0xa4, 0x7, 0x2b, 0x2, 0x2, 0xa4, 0xae, 0x7, 0xb, 0x2, 0x2, 
       0xa5, 0xa6, 0x7, 0x14, 0x2, 0x2, 0xa6, 0xa7, 0x7, 0xa, 0x2, 0x2, 
       0xa7, 0xa8, 0x7, 0x32, 0x2, 0x2, 0xa8, 0xae, 0x7, 0xb, 0x2, 0x2, 
       0xa9, 0xaa, 0x7, 0x15, 0x2, 0x2, 0xaa, 0xab, 0x7, 0xa, 0x2, 0x2, 
       0xab, 0xac, 0x7, 0x32, 0x2, 0x2, 0xac, 0xae, 0x7, 0xb, 0x2, 0x2, 
       0xad, 0x79, 0x3, 0x2, 0x2, 0x2, 0xad, 0x7d, 0x3, 0x2, 0x2, 0x2, 0xad, 
       0x81, 0x3, 0x2, 0x2, 0x2, 0xad, 0x85, 0x3, 0x2, 0x2, 0x2, 0xad, 0x8a, 
       0x3, 0x2, 0x2, 0x2, 0xad, 0x8e, 0x3, 0x2, 0x2, 0x2, 0xad, 0x92, 0x3, 
       0x2, 0x2, 0x2, 0xad, 0x96, 0x3, 0x2, 0x2, 0x2, 0xad, 0x9a, 0x3, 0x2, 
       0x2, 0x2, 0xad, 0x9e, 0x3, 0x2, 0x2, 0x2, 0xad, 0xa1, 0x3, 0x2, 0x2, 
       0x2, 0xad, 0xa5, 0x3, 0x2, 0x2, 0x2, 0xad, 0xa9, 0x3, 0x2, 0x2, 0x2, 
       0xae, 0x19, 0x3, 0x2, 0x2, 0x2, 0xaf, 0xb1, 0x5, 0x22, 0x12, 0x2, 
       0xb0, 0xb2, 0x7, 0x2a, 0x2, 0x2, 0xb1, 0xb0, 0x3, 0x2, 0x2, 0x2, 
       0xb1, 0xb2, 0x3, 0x2, 0x2, 0x2, 0xb2, 0xb3, 0x3, 0x2, 0x2, 0x2, 0xb3, 
       0xb4, 0x7, 0x2b, 0x2, 0x2, 0xb4, 0x1b, 0x3, 0x2, 0x2, 0x2, 0xb5, 
       0xb6, 0x8, 0xf, 0x1, 0x2, 0xb6, 0xb7, 0x5, 0x1a, 0xe, 0x2, 0xb7, 
       0xbd, 0x3, 0x2, 0x2, 0x2, 0xb8, 0xb9, 0xc, 0x3, 0x2, 0x2, 0xb9, 0xba, 
       0x7, 0x1a, 0x2, 0x2, 0xba, 0xbc, 0x5, 0x1a, 0xe, 0x2, 0xbb, 0xb8, 
       0x3, 0x2, 0x2, 0x2, 0xbc, 0xbf, 0x3, 0x2, 0x2, 0x2, 0xbd, 0xbb, 0x3, 
       0x2, 0x2, 0x2, 0xbd, 0xbe, 0x3, 0x2, 0x2, 0x2, 0xbe, 0x1d, 0x3, 0x2, 
       0x2, 0x2, 0xbf, 0xbd, 0x3, 0x2, 0x2, 0x2, 0xc0, 0xc1, 0x8, 0x10, 
       0x1, 0x2, 0xc1, 0xc2, 0x7, 0x2b, 0x2, 0x2, 0xc2, 0xc8, 0x3, 0x2, 
       0x2, 0x2, 0xc3, 0xc4, 0xc, 0x3, 0x2, 0x2, 0xc4, 0xc5, 0x7, 0x1a, 
       0x2, 0x2, 0xc5, 0xc7, 0x7, 0x2b, 0x2, 0x2, 0xc6, 0xc3, 0x3, 0x2, 
       0x2, 0x2, 0xc7, 0xca, 0x3, 0x2, 0x2, 0x2, 0xc8, 0xc6, 0x3, 0x2, 0x2, 
       0x2, 0xc8, 0xc9, 0x3, 0x2, 0x2, 0x2, 0xc9, 0x1f, 0x3, 0x2, 0x2, 0x2, 
       0xca, 0xc8, 0x3, 0x2, 0x2, 0x2, 0xcb, 0xcc, 0x8, 0x11, 0x1, 0x2, 
       0xcc, 0xce, 0x7, 0x2b, 0x2, 0x2, 0xcd, 0xcf, 0x7, 0x2c, 0x2, 0x2, 
       0xce, 0xcd, 0x3, 0x2, 0x2, 0x2, 0xce, 0xcf, 0x3, 0x2, 0x2, 0x2, 0xcf, 
       0xd8, 0x3, 0x2, 0x2, 0x2, 0xd0, 0xd1, 0xc, 0x3, 0x2, 0x2, 0xd1, 0xd2, 
       0x7, 0xe, 0x2, 0x2, 0xd2, 0xd4, 0x7, 0x2b, 0x2, 0x2, 0xd3, 0xd5, 
       0x7, 0x2c, 0x2, 0x2, 0xd4, 0xd3, 0x3, 0x2, 0x2, 0x2, 0xd4, 0xd5, 
       0x3, 0x2, 0x2, 0x2, 0xd5, 0xd7, 0x3, 0x2, 0x2, 0x2, 0xd6, 0xd0, 0x3, 
       0x2, 0x2, 0x2, 0xd7, 0xda, 0x3, 0x2, 0x2, 0x2, 0xd8, 0xd6, 0x3, 0x2, 
       0x2, 0x2, 0xd8, 0xd9, 0x3, 0x2, 0x2, 0x2, 0xd9, 0x21, 0x3, 0x2, 0x2, 
       0x2, 0xda, 0xd8, 0x3, 0x2, 0x2, 0x2, 0xdb, 0xe3, 0x7, 0x24, 0x2, 
       0x2, 0xdc, 0xe3, 0x7, 0x25, 0x2, 0x2, 0xdd, 0xe3, 0x7, 0x26, 0x2, 
       0x2, 0xde, 0xe3, 0x7, 0x27, 0x2, 0x2, 0xdf, 0xe3, 0x7, 0x28, 0x2, 
       0x2, 0xe0, 0xe3, 0x7, 0x29, 0x2, 0x2, 0xe1, 0xe3, 0x5, 0x20, 0x11, 
       0x2, 0xe2, 0xdb, 0x3, 0x2, 0x2, 0x2, 0xe2, 0xdc, 0x3, 0x2, 0x2, 0x2, 
       0xe2, 0xdd, 0x3, 0x2, 0x2, 0x2, 0xe2, 0xde, 0x3, 0x2, 0x2, 0x2, 0xe2, 
       0xdf, 0x3, 0x2, 0x2, 0x2, 0xe2, 0xe0, 0x3, 0x2, 0x2, 0x2, 0xe2, 0xe1, 
       0x3, 0x2, 0x2, 0x2, 0xe3, 0x23, 0x3, 0x2, 0x2, 0x2, 0xe4, 0xe8, 0x7, 
       0x8, 0x2, 0x2, 0xe5, 0xe7, 0xb, 0x2, 0x2, 0x2, 0xe6, 0xe5, 0x3, 0x2, 
       0x2, 0x2, 0xe7, 0xea, 0x3, 0x2, 0x2, 0x2, 0xe8, 0xe9, 0x3, 0x2, 0x2, 
       0x2, 0xe8, 0xe6, 0x3, 0x2, 0x2, 0x2, 0xe9, 0xeb, 0x3, 0x2, 0x2, 0x2, 
       0xea, 0xe8, 0x3, 0x2, 0x2, 0x2, 0xeb, 0xec, 0x7, 0x9, 0x2, 0x2, 0xec, 
       0x25, 0x3, 0x2, 0x2, 0x2, 0x14, 0x29, 0x30, 0x38, 0x42, 0x51, 0x5f, 
       0x6a, 0x71, 0x77, 0xad, 0xb1, 0xbd, 0xc8, 0xce, 0xd4, 0xd8, 0xe2, 
       0xe8, 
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
