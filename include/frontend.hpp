// ============================================================================
// frontend.hpp — 编译器前端接口定义
// ============================================================================
//
// 本文件定义了 DrawLang 编译器前端的全部公共接口，包括：
//   1. 前端模式选择（手写 vs Flex/Bison）
//   2. 统一的词法分析和语法分析入口
//   3. ParseError 异常类（携带源码位置）
//   4. Flex/Bison 适配层接口（drawlang::fb 命名空间）
//
// 架构设计：
//   项目支持两套前端实现，输出完全相同的 AST：
//     - Manual：手写词法分析器（ManualLexer）+ 手写递归下降语法分析器（ManualParser）
//     - Bison：Flex 生成的词法分析器（fb_lex）+ Bison 生成的语法分析器（fb_parse）
//   通过 parseFile() / tokenizeFile() 统一分发，调用方不需要关心具体实现。
//   这种设计便于对比学习：手写版展示了"怎么做"，Flex/Bison 展示了"怎么声明"。
// ============================================================================

#pragma once

#include <stdexcept>
#include <string>
#include <vector>

#include "ast.hpp"

namespace drawlang {

// ============================================================================
// 第一部分：前端公共接口
// ============================================================================

// FrontendMode —— 前端模式枚举。
// Manual = 手写实现（纯 C++，适合理解编译器内部原理）
// Bison  = Flex/Bison 代码生成（修改 .l/.y 后重新 make 即可）
enum class FrontendMode { Manual, Bison };

// ParseError —— 语法/词法分析阶段的错误异常。
// 【统一的词法/语法错误载体】继承自 std::runtime_error，额外携带源码位置信息。
// 触发场景：
//   - 手写版：ManualLexer 遇到非法字符 / ManualParser 的 consume() 缺少期望 token / 表达式缺失
//   - Flex/Bison 版：Flex 兜底规则非法字符 / Bison fb_error() 语法不合法
//     → 都先暂存到 ParseContext → adapter.cpp 统一转成 ParseError 抛出
// main.cpp 的 catch 块捕获后打印 "parse error at line:col - message"
class ParseError : public std::runtime_error {
public:
    ParseError(std::string message, SourceLocation location);
    SourceLocation location;  // 错误发生的源码位置（行:列），用于定位报错点
};

// 命令行字符串 → 前端模式枚举（"manual"→Manual, "bison"→Bison）
FrontendMode parseFrontendMode(const std::string& mode);
// 前端模式 → 字符串（用于输出提示）
std::string frontendModeName(FrontendMode mode);

// ---- 统一分发入口 ----

// parseFile —— 按模式选择语法分析器，输入 .dsl 文件路径，输出 AST Program。
// 内部根据 mode 分发到 parseManualFile() 或 parseBisonFile()。
Program parseFile(FrontendMode mode, const std::string& path);

// tokenizeFile —— 按模式选择词法分析器，只做词法分析不做语法分析。
// 用于 --dump-tokens 模式和测试对比。
std::vector<Token> tokenizeFile(FrontendMode mode, const std::string& path);

// ---- 手写前端具体入口 ----

// parseManualFile —— 手写递归下降语法分析（ManualParser 类）。
// 流程：readFile() → ManualLexer.tokenize() → ManualParser.parseProgram()
Program parseManualFile(const std::string& path);

// tokenizeManualFile —— 手写词法分析（ManualLexer 类）。
// 只扫描 token 序列，不做语法分析。
std::vector<Token> tokenizeManualFile(const std::string& path);

// ---- Flex/Bison 前端具体入口 ----

// parseBisonFile —— 调用 Bison 生成的 fb_parse() 进行语法分析。
// 流程：fopen() → fb_restart() → fb_parse() → 从 ParseContext 取出 Program
Program parseBisonFile(const std::string& path);

// tokenizeFlexFile —— 循环调用 Flex 生成的 fb_lex() 收集 token。
// 不调用 fb_parse()，只获取 token 序列。
std::vector<Token> tokenizeFlexFile(const std::string& path);

}  // namespace drawlang

// ============================================================================
// 第二部分：Flex/Bison 适配层（drawlang::fb 子命名空间）
// ============================================================================
//
// 为什么需要适配层？
// Flex/Bison 生成的代码使用 C 风格全局变量和裸指针（历史原因），而项目其余部分
// 使用现代 C++（unique_ptr、string、vector）。
// 适配层的作用就是在两者之间"翻译"：
//   - Flex 规则动作中调用 makeCurrentToken() 记录 token
//   - Bison 语法动作中调用 makeShapeStmt() 等工厂函数构造 AST 节点
//   - buildProgram() 将 Bison 的裸指针列表转为 unique_ptr 管理的 Program
//
// 全局变量说明：
//   - g_parse_context：Bison 解析上下文指针，解析完成后从中取出 Program
//   - g_current_token：最近一次 Flex 识别出的 token（供 tokenizeFlexFile 收集）
//   - g_line / g_column：Flex 扫描器当前的行列位置
// ============================================================================

namespace drawlang::fb {

// ParseContext —— Bison 解析过程中共享的上下文结构体。
// 在 parseBisonFile() 中创建，地址赋给 g_parse_context。
// Bison 语法动作通过 g_parse_context 写入解析结果或错误信息。
struct ParseContext {
    Program program;              // 解析成功后的 AST（由 input 产生式的动作填充）
    std::string error_message;    // 解析失败时的错误描述
    SourceLocation error_location;// 解析失败时的源码位置
};

// ---- Flex/Bison 之间共享的全局状态 ----

extern ParseContext* g_parse_context;  // 指向当前解析上下文的全局指针
extern Token g_current_token;          // Flex 最近一次识别出的 token
extern int g_line;                     // Flex 扫描器的当前行号（从 1 开始）
extern int g_column;                   // Flex 扫描器的当前列号（从 1 开始）

// ---- 扫描器位置维护函数（由 Flex 规则动作调用） ----

// resetScannerState —— 重置扫描器状态到初始值（行=1, 列=1），
// 在每次解析前调用，避免上次解析的状态残留。
void resetScannerState();

// scannerAdvance —— 根据已扫描的文本推进行列号。
// 遍历文本中的每个字符：遇到 \n 则行+1 列=1，否则列+1。
// Flex 扫描到空白、注释或普通 token 后调用此函数更新位置。
void scannerAdvance(const char* text);

// scannerNewline —— 处理换行：行号+1，列号重置为 1。
// 在 Flex 中由 \n 规则直接调用（无需传文本，效率更高）。
void scannerNewline();

// scannerSkip —— 跳过空白/注释等无关文本，同时推进行列位置。
// 内部调用 scannerAdvance()，语义上表示这些文本不产生 token。
void scannerSkip(const char* text);

// makeCurrentToken —— 根据 Flex 扫描到的文本构造一个 Token，
// 记录到 g_current_token，同时推进行列位置。
// 参数：
//   kind:      token 类别（Number, Identifier, Let 等）
//   text:      源码中的原文
//   number_value: 若为数字 token，传递解析后的数值（默认 0.0）
// 返回构造好的 Token（即 g_current_token）。
Token makeCurrentToken(TokenKind kind, const char* text, double number_value = 0.0);

// recordParseError —— 记录解析错误到 g_parse_context。
// Flex 遇到非法字符或 Bison 遇到语法错误时调用。
void recordParseError(const std::string& message, SourceLocation location);

// ---- Bison 语法动作中使用的临时列表工具 ----
// 注意：这些函数返回裸指针 vector（new 出来的），
// 由 buildProgram() / wrapExprList() 负责转为 unique_ptr 并释放。

std::vector<Expr*>* newExprList();         // 创建空的表达式裸指针列表
std::vector<Stmt*>* newStmtList();         // 创建空的语句裸指针列表
std::vector<Expr*>* appendExpr(std::vector<Expr*>* list, Expr* expr);  // 追加表达式
std::vector<Stmt*>* appendStmt(std::vector<Stmt*>* list, Stmt* stmt);  // 追加语句
Program buildProgram(std::vector<Stmt*>* stmts);  // 将语句裸指针列表转为 Program（转移所有权）

// ---- Bison 语法动作中构造 AST 节点的工厂函数 ----
// 每个函数对应一种 AST 节点类型，参数是 Bison 的 $n 语义值。
// 返回裸指针（Expr* 或 Stmt*），由上层包装为 unique_ptr。

Expr* makeNumberExpr(double value, SourceLocation location);
Expr* makeVariableExpr(const char* name, SourceLocation location);
Expr* makeUnaryExpr(TokenKind op, Expr* operand, SourceLocation location);
Expr* makeBinaryExpr(TokenKind op, Expr* left, Expr* right, SourceLocation location);
Stmt* makeLetStmt(const char* name, Expr* value, SourceLocation location);
Stmt* makeSetColorStmt(Expr* red, Expr* green, Expr* blue, SourceLocation location);
Stmt* makeSetFillStmt(Expr* red, Expr* green, Expr* blue, SourceLocation location);
Stmt* makeShapeStmt(ShapeKind kind, std::vector<Expr*>* args, SourceLocation location);
Stmt* makeTextStmt(std::vector<Expr*>* args, const char* text, SourceLocation location);
Stmt* makeTransformStmt(TransformKind kind, std::vector<Expr*>* args, SourceLocation location);
Stmt* makePushStmt(SourceLocation location);
Stmt* makePopStmt(SourceLocation location);

}  // namespace drawlang::fb
