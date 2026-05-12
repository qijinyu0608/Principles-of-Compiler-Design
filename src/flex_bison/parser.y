
%{
#include <cstdlib>
#include <vector>

#include "frontend.hpp"

using drawlang::Expr;
using drawlang::ShapeKind;
using drawlang::SourceLocation;
using drawlang::Stmt;
using drawlang::TokenKind;
using drawlang::TransformKind;

int fb_lex(void);
void fb_error(const char* message);
%}

%defines
%name-prefix="fb_"

%union {
    double number;
    char* text;
    drawlang::Expr* expr;
    drawlang::Stmt* stmt;
    std::vector<drawlang::Expr*>* expr_list;
    std::vector<drawlang::Stmt*>* stmt_list;
}

%token <number> NUMBER
%token <text> IDENTIFIER
%token LET SET_COLOR LINE RECT CIRCLE ELLIPSE POLYGON TRANSLATE ROTATE SCALE PUSH POP
%token LPAREN RPAREN COMMA SEMICOLON ASSIGN PLUS MINUS STAR SLASH CARET

%type <expr> expression additive multiplicative unary power primary
%type <stmt> statement
%type <expr_list> expr_list polygon_args
%type <stmt_list> stmt_list

%left PLUS MINUS
%left STAR SLASH
%right UMINUS
%right CARET

%start input

%%

input
    : stmt_list
      {
          drawlang::fb::g_parse_context->program = drawlang::fb::buildProgram($1);
      }
    ;

stmt_list
    : /* empty */
      {
          $$ = drawlang::fb::newStmtList();
      }
    | stmt_list statement
      {
          $$ = drawlang::fb::appendStmt($1, $2);
      }
    ;

statement
    : LET IDENTIFIER ASSIGN expression SEMICOLON
      {
          $$ = drawlang::fb::makeLetStmt($2, $4, {drawlang::fb::g_current_token.location.line, 1});
          std::free($2);
      }
    | SET_COLOR LPAREN expression COMMA expression COMMA expression RPAREN SEMICOLON
      {
          $$ = drawlang::fb::makeSetColorStmt($3, $5, $7, drawlang::fb::g_current_token.location);
      }
    | LINE LPAREN expression COMMA expression COMMA expression COMMA expression RPAREN SEMICOLON
      {
          auto* args = drawlang::fb::newExprList();
          drawlang::fb::appendExpr(args, $3);
          drawlang::fb::appendExpr(args, $5);
          drawlang::fb::appendExpr(args, $7);
          drawlang::fb::appendExpr(args, $9);
          $$ = drawlang::fb::makeShapeStmt(ShapeKind::Line, args, drawlang::fb::g_current_token.location);
      }
    | RECT LPAREN expression COMMA expression COMMA expression COMMA expression RPAREN SEMICOLON
      {
          auto* args = drawlang::fb::newExprList();
          drawlang::fb::appendExpr(args, $3);
          drawlang::fb::appendExpr(args, $5);
          drawlang::fb::appendExpr(args, $7);
          drawlang::fb::appendExpr(args, $9);
          $$ = drawlang::fb::makeShapeStmt(ShapeKind::Rect, args, drawlang::fb::g_current_token.location);
      }
    | CIRCLE LPAREN expression COMMA expression COMMA expression RPAREN SEMICOLON
      {
          auto* args = drawlang::fb::newExprList();
          drawlang::fb::appendExpr(args, $3);
          drawlang::fb::appendExpr(args, $5);
          drawlang::fb::appendExpr(args, $7);
          $$ = drawlang::fb::makeShapeStmt(ShapeKind::Circle, args, drawlang::fb::g_current_token.location);
      }
    | ELLIPSE LPAREN expression COMMA expression COMMA expression COMMA expression RPAREN SEMICOLON
      {
          auto* args = drawlang::fb::newExprList();
          drawlang::fb::appendExpr(args, $3);
          drawlang::fb::appendExpr(args, $5);
          drawlang::fb::appendExpr(args, $7);
          drawlang::fb::appendExpr(args, $9);
          $$ = drawlang::fb::makeShapeStmt(ShapeKind::Ellipse, args, drawlang::fb::g_current_token.location);
      }
    | POLYGON LPAREN polygon_args RPAREN SEMICOLON
      {
          $$ = drawlang::fb::makeShapeStmt(ShapeKind::Polygon, $3, drawlang::fb::g_current_token.location);
      }
    | TRANSLATE LPAREN expression COMMA expression RPAREN SEMICOLON
      {
          auto* args = drawlang::fb::newExprList();
          drawlang::fb::appendExpr(args, $3);
          drawlang::fb::appendExpr(args, $5);
          $$ = drawlang::fb::makeTransformStmt(TransformKind::Translate, args, drawlang::fb::g_current_token.location);
      }
    | ROTATE LPAREN expression RPAREN SEMICOLON
      {
          auto* args = drawlang::fb::newExprList();
          drawlang::fb::appendExpr(args, $3);
          $$ = drawlang::fb::makeTransformStmt(TransformKind::Rotate, args, drawlang::fb::g_current_token.location);
      }
    | SCALE LPAREN expression COMMA expression RPAREN SEMICOLON
      {
          auto* args = drawlang::fb::newExprList();
          drawlang::fb::appendExpr(args, $3);
          drawlang::fb::appendExpr(args, $5);
          $$ = drawlang::fb::makeTransformStmt(TransformKind::Scale, args, drawlang::fb::g_current_token.location);
      }
    | PUSH SEMICOLON
      {
          $$ = drawlang::fb::makePushStmt(drawlang::fb::g_current_token.location);
      }
    | POP SEMICOLON
      {
          $$ = drawlang::fb::makePopStmt(drawlang::fb::g_current_token.location);
      }
    ;

polygon_args
    : expr_list
      {
          $$ = $1;
      }
    | /* empty */
      {
          $$ = drawlang::fb::newExprList();
      }
    ;

expr_list
    : expression
      {
          $$ = drawlang::fb::newExprList();
          drawlang::fb::appendExpr($$, $1);
      }
    | expr_list COMMA expression
      {
          $$ = drawlang::fb::appendExpr($1, $3);
      }
    ;

expression
    : additive
      {
          $$ = $1;
      }
    ;

additive
    : additive PLUS multiplicative
      {
          $$ = drawlang::fb::makeBinaryExpr(TokenKind::Plus, $1, $3, drawlang::fb::g_current_token.location);
      }
    | additive MINUS multiplicative
      {
          $$ = drawlang::fb::makeBinaryExpr(TokenKind::Minus, $1, $3, drawlang::fb::g_current_token.location);
      }
    | multiplicative
      {
          $$ = $1;
      }
    ;

multiplicative
    : multiplicative STAR unary
      {
          $$ = drawlang::fb::makeBinaryExpr(TokenKind::Star, $1, $3, drawlang::fb::g_current_token.location);
      }
    | multiplicative SLASH unary
      {
          $$ = drawlang::fb::makeBinaryExpr(TokenKind::Slash, $1, $3, drawlang::fb::g_current_token.location);
      }
    | unary
      {
          $$ = $1;
      }
    ;

unary
    : MINUS unary %prec UMINUS
      {
          $$ = drawlang::fb::makeUnaryExpr(TokenKind::Minus, $2, drawlang::fb::g_current_token.location);
      }
    | power
      {
          $$ = $1;
      }
    ;

power
    : primary CARET unary
      {
          $$ = drawlang::fb::makeBinaryExpr(TokenKind::Caret, $1, $3, drawlang::fb::g_current_token.location);
      }
    | primary
      {
          $$ = $1;
      }
    ;

primary
    : NUMBER
      {
          $$ = drawlang::fb::makeNumberExpr($1, drawlang::fb::g_current_token.location);
      }
    | IDENTIFIER
      {
          $$ = drawlang::fb::makeVariableExpr($1, drawlang::fb::g_current_token.location);
          std::free($1);
      }
    | LPAREN expression RPAREN
      {
          $$ = $2;
      }
    ;

%%

void fb_error(const char* message) {
    drawlang::fb::recordParseError(message, {drawlang::fb::g_line, drawlang::fb::g_column});
}
