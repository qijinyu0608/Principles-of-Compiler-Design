#pragma once

#include <stdexcept>
#include <string>
#include <vector>

#include "ast.hpp"

namespace drawlang {

// ===== 前端公共接口 =====

// 前端模式：手写或 Flex/Bison。
enum class FrontendMode { Manual, Bison };

// 语法/词法错误，携带源码位置。
class ParseError : public std::runtime_error {
public:
    ParseError(std::string message, SourceLocation location);

    SourceLocation location;
};

// 命令行字符串和前端枚举互转。
FrontendMode parseFrontendMode(const std::string& mode);
std::string frontendModeName(FrontendMode mode);

// 统一入口：按模式选择具体前端。
Program parseFile(FrontendMode mode, const std::string& path);
std::vector<Token> tokenizeFile(FrontendMode mode, const std::string& path);

// 手写前端入口：手工词法分析 + 递归下降语法分析。
Program parseManualFile(const std::string& path);
std::vector<Token> tokenizeManualFile(const std::string& path);

// Flex/Bison 前端入口：Flex 词法分析 + Bison 语法分析。
Program parseBisonFile(const std::string& path);
std::vector<Token> tokenizeFlexFile(const std::string& path);

}  // namespace drawlang

namespace drawlang::fb {

// ===== Flex/Bison 适配层接口 =====

// Bison 解析时共享的上下文。
struct ParseContext {
    Program program;
    std::string error_message;
    SourceLocation error_location;
};

// Flex/Bison 之间共享的扫描状态。
extern ParseContext* g_parse_context;
extern Token g_current_token;
extern int g_line;
extern int g_column;

// 扫描器位置维护。
void resetScannerState();
void scannerAdvance(const char* text);
void scannerNewline();
void scannerSkip(const char* text);
Token makeCurrentToken(TokenKind kind, const char* text, double number_value = 0.0);
void recordParseError(const std::string& message, SourceLocation location);

// Bison 动作里使用的临时列表工具。
std::vector<Expr*>* newExprList();
std::vector<Stmt*>* newStmtList();
std::vector<Expr*>* appendExpr(std::vector<Expr*>* list, Expr* expr);
std::vector<Stmt*>* appendStmt(std::vector<Stmt*>* list, Stmt* stmt);
Program buildProgram(std::vector<Stmt*>* stmts);

// Bison 动作里构造 AST 的工厂函数。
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
