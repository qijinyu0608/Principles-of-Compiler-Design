/*
 * ============================================================================
 * lexer.l — Flex 词法分析器规则文件
 * ============================================================================
 *
 * Flex 读取此文件，生成 C++ 词法分析器 fb_lexer.cpp。
 * 核心函数 fb_lex() 被 Bison 调用，每次返回下一个 Token。
 *
 * 工作原理：
 *   1. Flex 将正则规则编译为 DFA（确定有限状态自动机）
 *   2. fb_lex() 运行时逐字符扫描源码，按"最长匹配"原则匹配正则
 *   3. 匹配成功 → 执行 { } 中的动作（构造 Token、更新位置、返回 token 编号）
 *   4. 空白/注释被匹配后直接跳过，不返回 Token
 *   5. 关键字规则优先于标识符规则（写在前面）；非法字符由兜底规则 . 捕获
 *
 * 文件结构（由 %% 分隔）：
 *   第一部分：%option、%{ C++ 代码，编译成cpp之后要放进去的代码段 %}  Flex 内置的预定义选项
 *   第二部分：正则模式 + { 动作代码 } —— 规则段 通过正则匹配
 *   第三部分：用户代码（本项目为空）
 *
 * 前缀 fb_ 避免与默认 yy 前缀冲突。
 * 重要：%% 之间不支持独立注释行，注释只能放在 { } 内部。
 * ============================================================================
 */

%option noyywrap nodefault yylineno batch
%option prefix="fb_"

%{
#include <cstdlib>
#include <cstring>

#include "frontend.hpp"
#include "fb_parser.hpp"
%}

%%

/* ====== 空白和注释：匹配后跳过，不返回 Token ====== */
[ \t\r]+                { drawlang::fb::scannerSkip(yytext); }
\n                      { drawlang::fb::scannerNewline(); }
"//".*                  { drawlang::fb::scannerSkip(yytext); }
"#".*                   { drawlang::fb::scannerSkip(yytext); }

/* ====== 关键字：位于标识符规则之前，优先匹配 ====== */
"LET"                   { drawlang::fb::makeCurrentToken(drawlang::TokenKind::Let, yytext); return LET; }
"SET_COLOR"             { drawlang::fb::makeCurrentToken(drawlang::TokenKind::SetColor, yytext); return SET_COLOR; }
"SET_FILL"              { drawlang::fb::makeCurrentToken(drawlang::TokenKind::SetFill, yytext); return SET_FILL; }
"LINE"                  { drawlang::fb::makeCurrentToken(drawlang::TokenKind::Line, yytext); return LINE; }
"RECT"                  { drawlang::fb::makeCurrentToken(drawlang::TokenKind::Rect, yytext); return RECT; }
"ROUND_RECT"            { drawlang::fb::makeCurrentToken(drawlang::TokenKind::RoundRect, yytext); return ROUND_RECT; }
"CIRCLE"                { drawlang::fb::makeCurrentToken(drawlang::TokenKind::Circle, yytext); return CIRCLE; }
"ELLIPSE"               { drawlang::fb::makeCurrentToken(drawlang::TokenKind::Ellipse, yytext); return ELLIPSE; }
"POLYGON"               { drawlang::fb::makeCurrentToken(drawlang::TokenKind::Polygon, yytext); return POLYGON; }
"ARC"                   { drawlang::fb::makeCurrentToken(drawlang::TokenKind::Arc, yytext); return ARC; }
"BEZIER"                { drawlang::fb::makeCurrentToken(drawlang::TokenKind::Bezier, yytext); return BEZIER; }
"STAR"                  { drawlang::fb::makeCurrentToken(drawlang::TokenKind::StarShape, yytext); return STAR_SHAPE; }
"TEXT"                  { drawlang::fb::makeCurrentToken(drawlang::TokenKind::Text, yytext); return TEXT; }
"TRANSLATE"             { drawlang::fb::makeCurrentToken(drawlang::TokenKind::Translate, yytext); return TRANSLATE; }
"ROTATE"                { drawlang::fb::makeCurrentToken(drawlang::TokenKind::Rotate, yytext); return ROTATE; }
"SCALE"                 { drawlang::fb::makeCurrentToken(drawlang::TokenKind::Scale, yytext); return SCALE; }
"PUSH"                  { drawlang::fb::makeCurrentToken(drawlang::TokenKind::Push, yytext); return PUSH; }
"POP"                   { drawlang::fb::makeCurrentToken(drawlang::TokenKind::Pop, yytext); return POP; }

/* ====== 数字：整数或小数，同时传给统一 Token 和 Bison 正则表达式 ====== */
[0-9]+(\.[0-9]+)?       {
                            drawlang::fb::makeCurrentToken(drawlang::TokenKind::Number, yytext, std::atof(yytext));
                            fb_lval.number = std::atof(yytext);
                            return NUMBER;
                        }

/* ====== 字符串：用于 TEXT 指令的内容，保留原始引号原文 ====== */
\"([^\"\\\n]|\\.)*\"    {
                            drawlang::fb::makeCurrentToken(drawlang::TokenKind::String, yytext);
                            fb_lval.text = strdup(yytext);
                            return STRING;
                        }

/* ====== 标识符：未命中关键字的字母数字串作为变量名 ====== */
[A-Za-z_][A-Za-z0-9_]*  {
                            drawlang::fb::makeCurrentToken(drawlang::TokenKind::Identifier, yytext);
                            fb_lval.text = strdup(yytext);
                            return IDENTIFIER;
                        }

/* ====== 运算符和标点 ====== */
"("                     { drawlang::fb::makeCurrentToken(drawlang::TokenKind::LParen, yytext); return LPAREN; }
")"                     { drawlang::fb::makeCurrentToken(drawlang::TokenKind::RParen, yytext); return RPAREN; }
","                     { drawlang::fb::makeCurrentToken(drawlang::TokenKind::Comma, yytext); return COMMA; }
";"                     { drawlang::fb::makeCurrentToken(drawlang::TokenKind::Semicolon, yytext); return SEMICOLON; }
"="                     { drawlang::fb::makeCurrentToken(drawlang::TokenKind::Assign, yytext); return ASSIGN; }
"+"                     { drawlang::fb::makeCurrentToken(drawlang::TokenKind::Plus, yytext); return PLUS; }
"-"                     { drawlang::fb::makeCurrentToken(drawlang::TokenKind::Minus, yytext); return MINUS; }
"*"                     { drawlang::fb::makeCurrentToken(drawlang::TokenKind::Star, yytext); return STAR; }
"/"                     { drawlang::fb::makeCurrentToken(drawlang::TokenKind::Slash, yytext); return SLASH; }
"^"                     { drawlang::fb::makeCurrentToken(drawlang::TokenKind::Caret, yytext); return CARET; }

/* ====== 兜底规则：捕获任何未被上面规则匹配的非法字符 ====== */
.                       {
                            /* 【词法错误】非法字符（如 @ ~）→ 记录错误到上下文，返回 0 通知 Bison 停止 */
                            drawlang::fb::recordParseError(std::string("unexpected character: ") + yytext,
                                                           {drawlang::fb::g_line, drawlang::fb::g_column});
                            drawlang::fb::scannerAdvance(yytext);
                            return 0;  /* 返回 0 触发 Bison 语法错误，最终由 adapter.cpp 转成 ParseError 抛出 */
                        }

%%
