lexer grammar aspectLexer;

INCLUDE: 'include';
HASH: '#';
PERCENT:'%';
ALL:'...';
ASPECT:'aspect';
LB:'{';
RB:'}';
LP:'(';
RP:')';
ADVICE:'advice';
COLON: ':';
SCOPE:'::';
SEMICOLON:';';
EXECUTION:'execution';
CALL:'call';
EXPR:'expr';
DEREF:'deref';
ASSIGN:'assign';
UD:'ud';
END_PROGRAM:'endProgram';
AND:'&&';
OR:'||';
NOT:'!';
COMMA:',';
ARGS:'args';
RESULT:'result';
ASTPOS:'astpos';
TARGET:'target';
WITHIN:'within';
HOLDLOCK:'holdLock';
FILTER:'FILTER';
MAY_REACH:'may_reach';
MAY_HAVE:'may_have';
MUST_REACH:'must_reach';
MUST_HAVE:'must_have';
BEFORE:'before';
AFTER:'after';
AROUND:'around';
VOID:'void';
INT:'int';
FLOAT:'float';
CHAR:'char';
SHORT:'short';
DOUBLE:'double';
ASTERISK:'*';
ID: [0-9a-zA-Z_]+;
TEMPLATE:'<' .*? '>';
WS : [\t\r\n ]+ -> skip ;
LEFT_ARROW:'<';
RIGHT_ARROW:'>';
HEADER_STRING_Q:'"' .*? ('.c"'|'.h"');
HEADER_STRING_T:'<' .*? ('.c>'|'.h>');
STRING
  : '"' ( '\\' .     
         | ~["\\]     
        )* '"'
  ;
STRINGPOS
  : '"' ( '\\' .     
         | ~["\\]     
        )* '"'
  ;

