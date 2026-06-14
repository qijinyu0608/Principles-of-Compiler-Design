
/*
 * ============================================================================
 * parser.y — Bison 语法分析器规则文件
 * ============================================================================
 *
 * Bison 读取此文件，基于 LALR(1) 算法生成语法分析器 fb_parser.cpp。
 * 与 Flex 生成的词法分析器配合：Bison 调用 fb_lex() 获取 Token，
 * 按文法规则进行移进-归约，归约时执行语义动作构造 AST 节点。
 *
 * 运行机制：
 *   1. Bison 将文法编译为 LALR(1) 分析表（action + goto 表）
 *   2. 运行时维护一个分析栈，初始状态为 0
 *   3. 每次从 fb_lex() 读一个 Token，查 action 表决定：
 *      - 移进（shift s）：将 Token 和状态 s 压栈
 *      - 归约（reduce n）：弹出栈顶 n 个符号，按产生式左侧非终结符查 goto 表压入新状态，
 *        同时执行 { } 中的语义动作（构造 AST 节点）
 *      - 接受（accept）：解析成功
 *      - 报错（error）：调用 fb_error()
 *   4. $1, $2, ..., $n = 产生式右侧第 1~n 个符号的语义值
 *      $$ = 归约结果（产生式左侧的语义值）
 *
 * Bison 文件结构（由 %% 分隔）：
 *   第一部分：C++ 声明、%union、%token/%type、优先级
 *   第二部分：BNF 产生式 + 语义动作
 *   第三部分：用户代码（fb_error 实现）
 *
 * 运算符优先级规则（从低到高）：+ -  <  * /  <  一元负号  <  ^
 * ============================================================================
 */

%{
/*
 * ---- C++ 代码块（复制到生成的 fb_parser.cpp 开头）----
 */
#include <cstdlib>
#include <vector>

#include "frontend.hpp"

using drawlang::Expr;
using drawlang::ShapeKind;
using drawlang::SourceLocation;
using drawlang::Stmt;
using drawlang::TokenKind;
using drawlang::TransformKind;

/* Flex 生成的词法函数：每次返回一个 Token */
int fb_lex(void);
/* 语法错误回调：Bison 遇到无法移进/归约的 Token 时调用 */
void fb_error(const char* message);

%}

/*
 * ---- Bison 声明段 ----
 */

/* %defines: 生成 fb_parser.hpp（含 %token 的 #define 常量），供 lexer.l 包含 */
%defines
/* %name-prefix: 所有生成函数加 fb_ 前缀，避免与系统默认 yy 冲突 */
%name-prefix="fb_"

/*
 * %union: Bison 语义值的 C 联合体。
 * 分析栈中每个符号的值都存放在此联合体的某个字段中。
 * 归约时通过 $n.字段名 或直接 $n（单一字段时）访问。
 */
%union {
    double number;                       /* 数值字面量（NUMBER）和表达式求值中间结果 */
    char* text;                          /* strdup 分配的 C 字符串（IDENTIFIER / STRING） */
    drawlang::Expr* expr;                /* 表达式子树根节点指针 */
    drawlang::Stmt* stmt;                /* 语句节点指针 */
    std::vector<drawlang::Expr*>* expr_list;   /* 表达式裸指针列表（逗号分隔的参数） */
    std::vector<drawlang::Stmt*>* stmt_list;   /* 语句裸指针列表（整个程序） */
}

/*
 * %token: 声明终结符（由词法分析器返回的 Token 种类）。
 * <number> 表示该 Token 的语义值存在 union.number 中。
 * <text> 表示存在 union.text 中。
 * 不带 <> 的 Token 没有附加语义值（如标点符号）。
 */
%token <number> NUMBER
%token <text> IDENTIFIER STRING
%token LET SET_COLOR SET_FILL LINE RECT ROUND_RECT CIRCLE ELLIPSE POLYGON ARC BEZIER STAR_SHAPE TEXT
%token TRANSLATE ROTATE SCALE PUSH POP
%token LPAREN RPAREN COMMA SEMICOLON ASSIGN PLUS MINUS STAR SLASH CARET

/*
 * %type: 声明非终结符归约后的语义值类型（对应 %union 中的字段）。
 */
%type <expr> expression additive multiplicative unary power primary
%type <stmt> statement
%type <expr_list> expr_list polygon_args
%type <stmt_list> stmt_list

/*
 * 优先级和结合性（从低到高）：解决移进规约冲突的
 *   %left:  左结合，同优先级不能相邻（否则产生冲突）
 *   %right: 右结合，允许链式写法（如 a^b^c = a^(b^c)）
 *   %prec:  在产生式中临时指定优先级（如一元负号借用 UMINUS）
 */
%left PLUS MINUS          /* 加减：优先级最低 */
%left STAR SLASH          /* 乘除：优先级高于加减 */
%right UMINUS             /* 一元负号（虚拟 Token，仅用于设定优先级） */
%right CARET              /* 乘方：优先级最高，右结合 */

/* 文法起始符号 */
%start input

%%

/*
 * ============================================================================
 * 语法规则（上下文无关文法 + 语义动作）
 * ============================================================================
 *
 * 格式：
 *   非终结符
 *     : 产生式1 { 语义动作1 }   ← 归约产生式1 时执行
 *     | 产生式2 { 语义动作2 }   ← 归约产生式2 时执行
 *     ;
 *
 * 语义动作中调用 adapter.cpp 的工厂函数构造 AST 节点，
 * 最终通过 buildProgram() 转为 unique_ptr 管理的 Program。
 * ============================================================================
 */

/* ===== 顶层：程序 ===== */
input
    : stmt_list
      {
          /* 将裸指针列表转为 unique_ptr 管理的 Program，存入解析上下文 */
          drawlang::fb::g_parse_context->program = drawlang::fb::buildProgram($1);
      }
    ;

/* ===== 语句列表（左递归实现顺序追加）===== */
stmt_list
    : /* empty */                          /* 空程序 */
      {
          $$ = drawlang::fb::newStmtList();
      }
    | stmt_list statement                  /* 已有列表 + 新语句 */
      {
          $$ = drawlang::fb::appendStmt($1, $2);
      }
    ;

/* ===== 语句：每种 DSL 指令一条产生式 ===== */
statement
    /* LET name = expr; */
    : LET IDENTIFIER ASSIGN expression SEMICOLON
      {
          $$ = drawlang::fb::makeLetStmt($2, $4, {drawlang::fb::g_current_token.location.line, 1});
          std::free($2);  /* strdup 的字符串用完必须 free */
      }

    /* SET_COLOR(r, g, b); */
    | SET_COLOR LPAREN expression COMMA expression COMMA expression RPAREN SEMICOLON
      {
          $$ = drawlang::fb::makeSetColorStmt($3, $5, $7, drawlang::fb::g_current_token.location);
      }

    /* SET_FILL(r, g, b); */
    | SET_FILL LPAREN expression COMMA expression COMMA expression RPAREN SEMICOLON
      {
          $$ = drawlang::fb::makeSetFillStmt($3, $5, $7, drawlang::fb::g_current_token.location);
      }

    /* LINE(x1, y1, x2, y2); */
    | LINE LPAREN expression COMMA expression COMMA expression COMMA expression RPAREN SEMICOLON
      {
          auto* args = drawlang::fb::newExprList();
          drawlang::fb::appendExpr(args, $3);
          drawlang::fb::appendExpr(args, $5);
          drawlang::fb::appendExpr(args, $7);
          drawlang::fb::appendExpr(args, $9);
          $$ = drawlang::fb::makeShapeStmt(ShapeKind::Line, args, drawlang::fb::g_current_token.location);
      }

    /* RECT(x, y, w, h); */
    | RECT LPAREN expression COMMA expression COMMA expression COMMA expression RPAREN SEMICOLON
      {
          auto* args = drawlang::fb::newExprList();
          drawlang::fb::appendExpr(args, $3);
          drawlang::fb::appendExpr(args, $5);
          drawlang::fb::appendExpr(args, $7);
          drawlang::fb::appendExpr(args, $9);
          $$ = drawlang::fb::makeShapeStmt(ShapeKind::Rect, args, drawlang::fb::g_current_token.location);
      }

    /* ROUND_RECT(x, y, w, h, rx, ry); */
    | ROUND_RECT LPAREN expression COMMA expression COMMA expression COMMA expression COMMA expression COMMA expression RPAREN SEMICOLON
      {
          auto* args = drawlang::fb::newExprList();
          drawlang::fb::appendExpr(args, $3);
          drawlang::fb::appendExpr(args, $5);
          drawlang::fb::appendExpr(args, $7);
          drawlang::fb::appendExpr(args, $9);
          drawlang::fb::appendExpr(args, $11);
          drawlang::fb::appendExpr(args, $13);
          $$ = drawlang::fb::makeShapeStmt(ShapeKind::RoundRect, args, drawlang::fb::g_current_token.location);
      }

    /* CIRCLE(cx, cy, r); */
    | CIRCLE LPAREN expression COMMA expression COMMA expression RPAREN SEMICOLON
      {
          auto* args = drawlang::fb::newExprList();
          drawlang::fb::appendExpr(args, $3);
          drawlang::fb::appendExpr(args, $5);
          drawlang::fb::appendExpr(args, $7);
          $$ = drawlang::fb::makeShapeStmt(ShapeKind::Circle, args, drawlang::fb::g_current_token.location);
      }

    /* ELLIPSE(cx, cy, rx, ry); */
    | ELLIPSE LPAREN expression COMMA expression COMMA expression COMMA expression RPAREN SEMICOLON
      {
          auto* args = drawlang::fb::newExprList();
          drawlang::fb::appendExpr(args, $3);
          drawlang::fb::appendExpr(args, $5);
          drawlang::fb::appendExpr(args, $7);
          drawlang::fb::appendExpr(args, $9);
          $$ = drawlang::fb::makeShapeStmt(ShapeKind::Ellipse, args, drawlang::fb::g_current_token.location);
      }

    /* POLYGON(x1,y1, x2,y2, ...); —— 变长参数，个数留给语义分析检查 */
    | POLYGON LPAREN polygon_args RPAREN SEMICOLON
      {
          $$ = drawlang::fb::makeShapeStmt(ShapeKind::Polygon, $3, drawlang::fb::g_current_token.location);
      }

    /* ARC(cx, cy, r, startAngle, endAngle); */
    | ARC LPAREN expression COMMA expression COMMA expression COMMA expression COMMA expression RPAREN SEMICOLON
      {
          auto* args = drawlang::fb::newExprList();
          drawlang::fb::appendExpr(args, $3);
          drawlang::fb::appendExpr(args, $5);
          drawlang::fb::appendExpr(args, $7);
          drawlang::fb::appendExpr(args, $9);
          drawlang::fb::appendExpr(args, $11);
          $$ = drawlang::fb::makeShapeStmt(ShapeKind::Arc, args, drawlang::fb::g_current_token.location);
      }

    /* BEZIER(x1,y1, cx1,cy1, cx2,cy2, x2,y2); —— 三阶贝塞尔 */
    | BEZIER LPAREN expression COMMA expression COMMA expression COMMA expression COMMA expression COMMA expression COMMA expression COMMA expression RPAREN SEMICOLON
      {
          auto* args = drawlang::fb::newExprList();
          drawlang::fb::appendExpr(args, $3);
          drawlang::fb::appendExpr(args, $5);
          drawlang::fb::appendExpr(args, $7);
          drawlang::fb::appendExpr(args, $9);
          drawlang::fb::appendExpr(args, $11);
          drawlang::fb::appendExpr(args, $13);
          drawlang::fb::appendExpr(args, $15);
          drawlang::fb::appendExpr(args, $17);
          $$ = drawlang::fb::makeShapeStmt(ShapeKind::Bezier, args, drawlang::fb::g_current_token.location);
      }

    /* STAR(cx, cy, outerR, innerR, points); */
    | STAR_SHAPE LPAREN expression COMMA expression COMMA expression COMMA expression COMMA expression RPAREN SEMICOLON
      {
          auto* args = drawlang::fb::newExprList();
          drawlang::fb::appendExpr(args, $3);
          drawlang::fb::appendExpr(args, $5);
          drawlang::fb::appendExpr(args, $7);
          drawlang::fb::appendExpr(args, $9);
          drawlang::fb::appendExpr(args, $11);
          $$ = drawlang::fb::makeShapeStmt(ShapeKind::Star, args, drawlang::fb::g_current_token.location);
      }

    /* TEXT(x, y, size, "content"); */
    | TEXT LPAREN expression COMMA expression COMMA expression COMMA STRING RPAREN SEMICOLON
      {
          auto* args = drawlang::fb::newExprList();
          drawlang::fb::appendExpr(args, $3);   /* x */
          drawlang::fb::appendExpr(args, $5);   /* y */
          drawlang::fb::appendExpr(args, $7);   /* size */
          /* $9 是 strdup 的字符串，makeTextStmt 内部解码转义后 strdup 再次复制 */
          $$ = drawlang::fb::makeTextStmt(args, $9, drawlang::fb::g_current_token.location);
          std::free($9);
      }

    /* TRANSLATE(dx, dy); */
    | TRANSLATE LPAREN expression COMMA expression RPAREN SEMICOLON
      {
          auto* args = drawlang::fb::newExprList();
          drawlang::fb::appendExpr(args, $3);
          drawlang::fb::appendExpr(args, $5);
          $$ = drawlang::fb::makeTransformStmt(TransformKind::Translate, args, drawlang::fb::g_current_token.location);
      }

    /* ROTATE(angle); */
    | ROTATE LPAREN expression RPAREN SEMICOLON
      {
          auto* args = drawlang::fb::newExprList();
          drawlang::fb::appendExpr(args, $3);
          $$ = drawlang::fb::makeTransformStmt(TransformKind::Rotate, args, drawlang::fb::g_current_token.location);
      }
    /* SCALE(sx, sy); */
    | SCALE LPAREN expression COMMA expression RPAREN SEMICOLON
      {
          auto* args = drawlang::fb::newExprList();
          drawlang::fb::appendExpr(args, $3);
          drawlang::fb::appendExpr(args, $5);
          $$ = drawlang::fb::makeTransformStmt(TransformKind::Scale, args, drawlang::fb::g_current_token.location);
      }
    /* PUSH; — 保存变换矩阵到栈顶 */
    | PUSH SEMICOLON
      {
          $$ = drawlang::fb::makePushStmt(drawlang::fb::g_current_token.location);
      }
    /* POP; — 从栈顶恢复变换矩阵 */
    | POP SEMICOLON
      {
          $$ = drawlang::fb::makePopStmt(drawlang::fb::g_current_token.location);
      }
    ;

/* ===== POLYGON 参数：逗号分隔的表达式列表（变长）===== */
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

/* ===== 表达式列表（逗号分隔）===== */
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

/*
 * ===== 算术表达式：通过非终结符层级体现运算符优先级 =====
 *
 * 优先级从低到高： + -  <  * /  <  一元负号  <  ^
 *                    additive   multiplicative   unary   power
 *
 * 左递归产生式天然对应左结合（a+b+c = (a+b)+c）
 * %right CARET 使乘方右结合（a^b^c = a^(b^c)）
 */

expression
    : additive
      {
          $$ = $1;
      }
    ;

/* 加减：优先级最低，左结合 */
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

/* 乘除：优先级高于加减，左结合 */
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

/* 一元负号：高于乘除，%prec UMINUS 指定优先级高于二元减号 */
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

/* 乘方：优先级最高，右结合 */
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

/* 基础表达式：数字字面量、变量引用、括号子表达式 */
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
          $$ = $2;  /* 括号只改变解析路径，不产生额外节点 */
      }
    ;

%%

/* ===== Bison 错误回调 ===== */
void fb_error(const char* message) {
    /* 【语法错误】Bison 的 LALR 分析表发现当前 token 无法移进/归约时自动调用此函数 */
    /* 将错误信息和当前位置存入全局上下文，等 fb_parse() 返回后由 adapter.cpp 转成 ParseError 抛出 */
    drawlang::fb::recordParseError(message, {drawlang::fb::g_line, drawlang::fb::g_column});
}
