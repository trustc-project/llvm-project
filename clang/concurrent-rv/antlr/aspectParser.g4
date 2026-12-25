parser grammar aspectParser;
options {
	tokenVocab = aspectLexer;
}

start:
    element* EOF
    ;
element:
    header
    |aspect
    ;
header:
    HASH INCLUDE HEADER_STRING_Q
    |HASH INCLUDE HEADER_STRING_T
    ;
aspect:
    ASPECT ID aspect_block
    ;
aspect_block:
    LB (filter | declaration)* RB SEMICOLON
    ;
declaration:
    ADVICE pointcuts COLON advice code_block
    ;
filter:
    FILTER LP filter_expr RP
    ;
filter_expr:
    filter_and (OR filter_and)*
    ;
filter_and:
    filter_atom (AND filter_atom)*
    ;
filter_atom:
    filter_func_name LP CALL LP STRING RP COMMA ID RP
    ;
filter_func_name:
    MAY_REACH
    |MAY_HAVE
    |MUST_REACH
    |MUST_HAVE
    ;
advice:
   advice_type LP param_list? RP;
advice_type:
    BEFORE|AFTER|AROUND
    ;
pointcuts:
     or_pointcuts
    |pointcuts AND  or_pointcuts
    ;
or_pointcuts:
    unary_pointcut
    |LP or_pointcuts OR unary_pointcut RP
    |or_pointcuts OR unary_pointcut
    ;
unary_pointcut:
    base_pointcut
    |NOT base_pointcut
    ;
base_pointcut:
    CALL LP  STRING RP
    |EXPR LP STRING RP
    |EXECUTION LP STRING RP
    |ARGS LP id_list RP
    |RESULT LP ID RP
    |ASTPOS LP STRING RP
    |TARGET LP ID RP
    |WITHIN LP STRING RP
    |DEREF LP STRING RP
    |END_PROGRAM LP RP
    |HOLDLOCK LP ID RP
    |ASSIGN LP STRING RP
    |UD LP STRING RP
    ;
param:
    type ASTERISK? ID
    ;
param_list:
    param
    |param_list COMMA param
    ;
id_list:
    ID
    |id_list COMMA ID
    ;
id_scope:
    ID TEMPLATE?
    |id_scope SCOPE ID TEMPLATE?
    ;
type:
    VOID
    |INT
    |FLOAT
    |CHAR
    |SHORT
    |DOUBLE
    |id_scope
    ;
code_block:
    LB .*?  RB
    ;
