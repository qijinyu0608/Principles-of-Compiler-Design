#pragma once

#include <stdexcept>
#include <string>
#include <vector>

#include "ast.hpp"

namespace drawlang {

enum class FrontendMode { Manual, Bison };

class ParseError : public std::runtime_error {
public:
    ParseError(std::string message, SourceLocation location);

    SourceLocation location;
};

FrontendMode parseFrontendMode(const std::string& mode);
std::string frontendModeName(FrontendMode mode);

Program parseFile(FrontendMode mode, const std::string& path);
std::vector<Token> tokenizeFile(FrontendMode mode, const std::string& path);

Program parseManualFile(const std::string& path);
Program parseBisonFile(const std::string& path);
std::vector<Token> tokenizeManualFile(const std::string& path);
std::vector<Token> tokenizeFlexFile(const std::string& path);

}  // namespace drawlang

namespace drawlang::fb {

struct ParseContext {
    Program program;
    std::string error_message;
    SourceLocation error_location;
};

extern ParseContext* g_parse_context;
extern Token g_current_token;
extern int g_line;
extern int g_column;

void resetScannerState();
void scannerAdvance(const char* text);
void scannerNewline();
void scannerSkip(const char* text);
Token makeCurrentToken(TokenKind kind, const char* text, double number_value = 0.0);
void recordParseError(const std::string& message, SourceLocation location);

std::vector<Expr*>* newExprList();
std::vector<Stmt*>* newStmtList();
std::vector<Expr*>* appendExpr(std::vector<Expr*>* list, Expr* expr);
std::vector<Stmt*>* appendStmt(std::vector<Stmt*>* list, Stmt* stmt);
Program buildProgram(std::vector<Stmt*>* stmts);

Expr* makeNumberExpr(double value, SourceLocation location);
Expr* makeVariableExpr(const char* name, SourceLocation location);
Expr* makeUnaryExpr(TokenKind op, Expr* operand, SourceLocation location);
Expr* makeBinaryExpr(TokenKind op, Expr* left, Expr* right, SourceLocation location);
Stmt* makeLetStmt(const char* name, Expr* value, SourceLocation location);
Stmt* makeSetColorStmt(Expr* red, Expr* green, Expr* blue, SourceLocation location);
Stmt* makeShapeStmt(ShapeKind kind, std::vector<Expr*>* args, SourceLocation location);
Stmt* makeTransformStmt(TransformKind kind, std::vector<Expr*>* args, SourceLocation location);
Stmt* makePushStmt(SourceLocation location);
Stmt* makePopStmt(SourceLocation location);

}  // namespace drawlang::fb
