%option noyywrap nodefault yylineno batch
%option prefix="fb_"

%{
#include <cstdlib>
#include <cstring>

#include "frontend.hpp"
#include "fb_parser.hpp"

/* Flex 词法规则：识别源码并返回 Bison token。 */
%}

%%

[ \t\r]+                { drawlang::fb::scannerSkip(yytext); }
\n                      { drawlang::fb::scannerNewline(); }
"//".*                  { drawlang::fb::scannerSkip(yytext); }
"#".*                   { drawlang::fb::scannerSkip(yytext); }
"LET"                   { drawlang::fb::makeCurrentToken(drawlang::TokenKind::Let, yytext); return LET; }
"SET_COLOR"             { drawlang::fb::makeCurrentToken(drawlang::TokenKind::SetColor, yytext); return SET_COLOR; }
"LINE"                  { drawlang::fb::makeCurrentToken(drawlang::TokenKind::Line, yytext); return LINE; }
"RECT"                  { drawlang::fb::makeCurrentToken(drawlang::TokenKind::Rect, yytext); return RECT; }
"CIRCLE"                { drawlang::fb::makeCurrentToken(drawlang::TokenKind::Circle, yytext); return CIRCLE; }
"ELLIPSE"               { drawlang::fb::makeCurrentToken(drawlang::TokenKind::Ellipse, yytext); return ELLIPSE; }
"POLYGON"               { drawlang::fb::makeCurrentToken(drawlang::TokenKind::Polygon, yytext); return POLYGON; }
"TRANSLATE"             { drawlang::fb::makeCurrentToken(drawlang::TokenKind::Translate, yytext); return TRANSLATE; }
"ROTATE"                { drawlang::fb::makeCurrentToken(drawlang::TokenKind::Rotate, yytext); return ROTATE; }
"SCALE"                 { drawlang::fb::makeCurrentToken(drawlang::TokenKind::Scale, yytext); return SCALE; }
"PUSH"                  { drawlang::fb::makeCurrentToken(drawlang::TokenKind::Push, yytext); return PUSH; }
"POP"                   { drawlang::fb::makeCurrentToken(drawlang::TokenKind::Pop, yytext); return POP; }
[0-9]+(\.[0-9]+)?       {
                            /* 数字 token 同时传递数值给 Bison。 */
                            drawlang::fb::makeCurrentToken(drawlang::TokenKind::Number, yytext, std::atof(yytext));
                            fb_lval.number = std::atof(yytext);
                            return NUMBER;
                        }
[A-Za-z_][A-Za-z0-9_]*  {
                            /* 非关键字标识符传递原文。 */
                            drawlang::fb::makeCurrentToken(drawlang::TokenKind::Identifier, yytext);
                            fb_lval.text = strdup(yytext);
                            return IDENTIFIER;
                        }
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
.                       {
                            /* 未知字符直接记录解析错误。 */
                            drawlang::fb::recordParseError(std::string("unexpected character: ") + yytext,
                                                           {drawlang::fb::g_line, drawlang::fb::g_column});
                            drawlang::fb::scannerAdvance(yytext);
                            return 0;
                        }

%%
