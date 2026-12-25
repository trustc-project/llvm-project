
// Generated from aspectLexer.g4 by ANTLR 4.9.3

#pragma once


#include "antlr4-runtime.h"


namespace antlrcpptest {


class  aspectLexer : public antlr4::Lexer {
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

  explicit aspectLexer(antlr4::CharStream *input);
  ~aspectLexer();

  virtual std::string getGrammarFileName() const override;
  virtual const std::vector<std::string>& getRuleNames() const override;

  virtual const std::vector<std::string>& getChannelNames() const override;
  virtual const std::vector<std::string>& getModeNames() const override;
  virtual const std::vector<std::string>& getTokenNames() const override; // deprecated, use vocabulary instead
  virtual antlr4::dfa::Vocabulary& getVocabulary() const override;

  virtual const std::vector<uint16_t> getSerializedATN() const override;
  virtual const antlr4::atn::ATN& getATN() const override;

private:
  static std::vector<antlr4::dfa::DFA> _decisionToDFA;
  static antlr4::atn::PredictionContextCache _sharedContextCache;
  static std::vector<std::string> _ruleNames;
  static std::vector<std::string> _tokenNames;
  static std::vector<std::string> _channelNames;
  static std::vector<std::string> _modeNames;

  static std::vector<std::string> _literalNames;
  static std::vector<std::string> _symbolicNames;
  static antlr4::dfa::Vocabulary _vocabulary;
  static antlr4::atn::ATN _atn;
  static std::vector<uint16_t> _serializedATN;


  // Individual action functions triggered by action() above.

  // Individual semantic predicate functions triggered by sempred() above.

  struct Initializer {
    Initializer();
  };
  static Initializer _init;
};

}  // namespace antlrcpptest
