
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

/* Bison 语法规则：识别语句和表达式并构造 AST。 */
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
    /* 程序入口：语句列表构成完整 Program。 */
    : stmt_list
      {
          drawlang::fb::g_parse_context->program = drawlang::fb::buildProgram($1);
      }
    ;

stmt_list
    /* 允许空程序，也允许多条语句顺序排列。 */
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
    /* 变量定义。 */
    : LET IDENTIFIER ASSIGN expression SEMICOLON
      {
          $$ = drawlang::fb::makeLetStmt($2, $4, {drawlang::fb::g_current_token.location.line, 1});
          std::free($2);
      }
    /* 颜色设置。 */
    | SET_COLOR LPAREN expression COMMA expression COMMA expression RPAREN SEMICOLON
      {
          $$ = drawlang::fb::makeSetColorStmt($3, $5, $7, drawlang::fb::g_current_token.location);
      }
    /* 直线绘制。 */
    | LINE LPAREN expression COMMA expression COMMA expression COMMA expression RPAREN SEMICOLON
      {
          auto* args = drawlang::fb::newExprList();
          drawlang::fb::appendExpr(args, $3);
          drawlang::fb::appendExpr(args, $5);
          drawlang::fb::appendExpr(args, $7);
          drawlang::fb::appendExpr(args, $9);
          $$ = drawlang::fb::makeShapeStmt(ShapeKind::Line, args, drawlang::fb::g_current_token.location);
      }
    /* 矩形绘制。 */
    | RECT LPAREN expression COMMA expression COMMA expression COMMA expression RPAREN SEMICOLON
      {
          auto* args = drawlang::fb::newExprList();
          drawlang::fb::appendExpr(args, $3);
          drawlang::fb::appendExpr(args, $5);
          drawlang::fb::appendExpr(args, $7);
          drawlang::fb::appendExpr(args, $9);
          $$ = drawlang::fb::makeShapeStmt(ShapeKind::Rect, args, drawlang::fb::g_current_token.location);
      }
    /* 圆形绘制。 */
    | CIRCLE LPAREN expression COMMA expression COMMA expression RPAREN SEMICOLON
      {
          auto* args = drawlang::fb::newExprList();
          drawlang::fb::appendExpr(args, $3);
          drawlang::fb::appendExpr(args, $5);
          drawlang::fb::appendExpr(args, $7);
          $$ = drawlang::fb::makeShapeStmt(ShapeKind::Circle, args, drawlang::fb::g_current_token.location);
      }
    /* 椭圆绘制。 */
    | ELLIPSE LPAREN expression COMMA expression COMMA expression COMMA expression RPAREN SEMICOLON
      {
          auto* args = drawlang::fb::newExprList();
          drawlang::fb::appendExpr(args, $3);
          drawlang::fb::appendExpr(args, $5);
          drawlang::fb::appendExpr(args, $7);
          drawlang::fb::appendExpr(args, $9);
          $$ = drawlang::fb::makeShapeStmt(ShapeKind::Ellipse, args, drawlang::fb::g_current_token.location);
      }
    /* 多边形绘制，参数个数交给语义阶段检查。 */
    | POLYGON LPAREN polygon_args RPAREN SEMICOLON
      {
          $$ = drawlang::fb::makeShapeStmt(ShapeKind::Polygon, $3, drawlang::fb::g_current_token.location);
      }
    /* 平移变换。 */
    | TRANSLATE LPAREN expression COMMA expression RPAREN SEMICOLON
      {
          auto* args = drawlang::fb::newExprList();
          drawlang::fb::appendExpr(args, $3);
          drawlang::fb::appendExpr(args, $5);
          $$ = drawlang::fb::makeTransformStmt(TransformKind::Translate, args, drawlang::fb::g_current_token.location);
      }
    /* 旋转变换。 */
    | ROTATE LPAREN expression RPAREN SEMICOLON
      {
          auto* args = drawlang::fb::newExprList();
          drawlang::fb::appendExpr(args, $3);
          $$ = drawlang::fb::makeTransformStmt(TransformKind::Rotate, args, drawlang::fb::g_current_token.location);
      }
    /* 缩放变换。 */
    | SCALE LPAREN expression COMMA expression RPAREN SEMICOLON
      {
          auto* args = drawlang::fb::newExprList();
          drawlang::fb::appendExpr(args, $3);
          drawlang::fb::appendExpr(args, $5);
          $$ = drawlang::fb::makeTransformStmt(TransformKind::Scale, args, drawlang::fb::g_current_token.location);
      }
    /* 保存当前变换。 */
    | PUSH SEMICOLON
      {
          $$ = drawlang::fb::makePushStmt(drawlang::fb::g_current_token.location);
      }
    /* 恢复上一层变换。 */
    | POP SEMICOLON
      {
          $$ = drawlang::fb::makePopStmt(drawlang::fb::g_current_token.location);
      }
    ;

polygon_args
    /* POLYGON 允许空参数，具体合法性由语义检查。 */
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
    /* 逗号分隔的表达式列表。 */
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
    /* 表达式入口。 */
    : additive
      {
          $$ = $1;
      }
    ;

additive
    /* 加减优先级，左递归天然左结合。 */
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
    /* 乘除优先级，高于加减。 */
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
    /* 一元负号，高于乘除。 */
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
    /* 乘方优先级，高于一元外层解析。 */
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
    /* 基础表达式：数字、变量、括号。 */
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
    /* Bison 发现语法错误时记录到上下文。 */
    drawlang::fb::recordParseError(message, {drawlang::fb::g_line, drawlang::fb::g_column});
}
