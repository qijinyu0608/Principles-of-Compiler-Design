// ============================================================================
// adapter.cpp — Flex/Bison 适配层实现
// ============================================================================
// 本文件是 Flex/Bison 生成的 C 风格代码与项目 C++ 代码之间的桥梁。
// Flex 规则动作和 Bison 语法动作中调用的所有辅助函数都在这里实现。
// ============================================================================

#include "frontend.hpp"

#include <cstdlib>
#include <fstream>
#include <sstream>
#include <utility>

using namespace std;

// Flex/Bison 生成的函数声明
int fb_parse(void);
int fb_lex(void);
extern FILE* fb_in;
void fb_restart(FILE* input_file);

namespace drawlang::fb {

// ============================================================================
// 全局状态变量
// g_parse_context: Bison 解析上下文指针，语法动作通过它写入结果/错误
// g_current_token: Flex 最近识别出的 token
// g_line/g_column: Flex 扫描器当前行列位置
// ============================================================================
ParseContext* g_parse_context = nullptr;
// 最近一次 Flex 识别出的 token。
Token g_current_token;
// Flex 扫描器维护的当前位置。
int g_line = 1;
int g_column = 1;

// 重置扫描状态，避免多次解析互相影响。
void resetScannerState() {
    g_line = 1;                 // 新文件从第 1 行开始
    g_column = 1;               // 新文件从第 1 列开始
    g_current_token = Token{};  // 清空上一次扫描留下的 token
}

// 根据已扫描文本推进行列号。
void scannerAdvance(const char* text) {
    for (const char* cursor = text; *cursor != '\0'; ++cursor) {
        if (*cursor == '\n') {
            g_line += 1;   // 换行后行号增加
            g_column = 1;  // 新行列号回到 1
        } else {
            g_column += 1;  // 普通字符只推进列号
        }
    }
}

// 处理换行。
void scannerNewline() {
    g_line += 1;   // 单独处理 \n，比 scannerAdvance 更直接
    g_column = 1;  // 换行后回到第 1 列
}

// 跳过空白或注释，同时推进位置。
void scannerSkip(const char* text) {
    scannerAdvance(text);
}

// 构造当前 token，并更新扫描位置。
Token makeCurrentToken(TokenKind kind, const char* text, double number_value) {
    Token token;                       // 即将返回给上层的统一 Token
    token.kind = kind;                 // token 类型
    token.lexeme = text;               // Flex 当前匹配到的原文 yytext
    token.number_value = number_value; // 数字 token 的数值，非数字为默认 0
    token.location = {g_line, g_column};  // token 起始位置
    g_current_token = token;           // 记录给 tokenizeFlexFile() 收集
    scannerAdvance(text);              // 消耗 token 文本后推进位置
    return g_current_token;            // 返回同一个 token
}

// 记录 Bison/Flex 错误，稍后转成 ParseError。
// 【错误中转站】Flex 兜底规则和 Bison fb_error() 都调用此函数
// 把错误信息和位置暂存到 ParseContext，等 fb_parse() 返回后统一抛出
void recordParseError(const string& message, SourceLocation location) {
    if (g_parse_context != nullptr) {
        g_parse_context->error_message = message;      // 暂存错误描述
        g_parse_context->error_location = location;    // 暂存错误位置（行:列）
    }
}

// 创建表达式裸指针列表，供 Bison 动作临时使用。
vector<Expr*>* newExprList() {
    return new vector<Expr*>();
}

// 创建语句裸指针列表，供 Bison 动作临时使用。
vector<Stmt*>* newStmtList() {
    return new vector<Stmt*>();
}

// 向表达式列表追加节点。
vector<Expr*>* appendExpr(vector<Expr*>* list, Expr* expr) {
    list->push_back(expr);  // Bison 动作传来的 expr 所有权暂存在列表中
    return list;            // 返回原列表，便于语义动作赋给 $$
}

// 向语句列表追加节点。
vector<Stmt*>* appendStmt(vector<Stmt*>* list, Stmt* stmt) {
    list->push_back(stmt);  // Bison 动作传来的 stmt 所有权暂存在列表中
    return list;            // 返回原列表，便于语义动作赋给 $$
}

namespace {

// 将带引号的源码字符串转换为 TEXT 节点保存的实际文本。
string decodeStringLiteral(const char* literal) {
    string value;  // 解码后的真实文本
    const string source = literal == nullptr ? "" : literal;  // 防御空指针输入
    for (size_t i = 1; i + 1 < source.size(); ++i) {
        if (source[i] == '\\' && i + 1 < source.size() - 1) {
            const char escaped = source[++i];  // 读取反斜杠后的字符
            switch (escaped) {
                case 'n': value.push_back('\n'); break;
                case 't': value.push_back('\t'); break;
                case '"': value.push_back('"'); break;
                case '\\': value.push_back('\\'); break;
                default: value.push_back(escaped); break;
            }
            continue;  // 转义序列已处理
        }
        value.push_back(source[i]);  // 普通字符直接保留
    }
    return value;  // 不包含外层双引号
}

// 将裸指针列表转成 unique_ptr 列表。
vector<ExprPtr> wrapExprList(vector<Expr*>* raw_args) {
    vector<ExprPtr> args;          // 目标 unique_ptr 列表
    args.reserve(raw_args->size());  // 预留容量
    for (Expr* expr : *raw_args) {
        args.emplace_back(expr);  // 接管裸指针所有权
    }
    delete raw_args;  // 删除临时 vector 容器本身
    return args;      // 返回由 unique_ptr 管理的表达式列表
}

}  // namespace

// 将 Bison 临时语句列表转成 Program。
Program buildProgram(vector<Stmt*>* stmts) {
    Program program;  // AST 根节点
    program.statements.reserve(stmts->size());  // 预留顶层语句容量
    for (Stmt* stmt : *stmts) {
        program.statements.emplace_back(stmt);  // 接管 Bison 临时 Stmt* 所有权
    }
    delete stmts;  // 删除临时 vector 容器
    return program;  // 返回完整 AST
}

// 构造数字表达式。
Expr* makeNumberExpr(double value, SourceLocation location) {
    return new NumberExpr(value, location);
}

// 构造变量表达式。
Expr* makeVariableExpr(const char* name, SourceLocation location) {
    return new VariableExpr(name, location);
}

// 构造一元表达式。
Expr* makeUnaryExpr(TokenKind op, Expr* operand, SourceLocation location) {
    return new UnaryExpr(op, ExprPtr(operand), location);
}

// 构造二元表达式。
Expr* makeBinaryExpr(TokenKind op, Expr* left, Expr* right, SourceLocation location) {
    return new BinaryExpr(op, ExprPtr(left), ExprPtr(right), location);
}

// 构造 LET 语句。
Stmt* makeLetStmt(const char* name, Expr* value, SourceLocation location) {
    return new LetStmt(name, ExprPtr(value), location);
}

// 构造 SET_COLOR 语句。
Stmt* makeSetColorStmt(Expr* red, Expr* green, Expr* blue, SourceLocation location) {
    return new SetColorStmt(ExprPtr(red), ExprPtr(green), ExprPtr(blue), location);
}

// 构造 SET_FILL 语句。
Stmt* makeSetFillStmt(Expr* red, Expr* green, Expr* blue, SourceLocation location) {
    return new SetFillStmt(ExprPtr(red), ExprPtr(green), ExprPtr(blue), location);
}

// 构造图形语句。
Stmt* makeShapeStmt(ShapeKind kind, vector<Expr*>* args, SourceLocation location) {
    return new ShapeStmt(kind, wrapExprList(args), location);
}

// 构造 TEXT 语句。
Stmt* makeTextStmt(vector<Expr*>* args, const char* text, SourceLocation location) {
    return new TextStmt(wrapExprList(args), decodeStringLiteral(text), location);
}

// 构造变换语句。
Stmt* makeTransformStmt(TransformKind kind, vector<Expr*>* args, SourceLocation location) {
    return new TransformStmt(kind, wrapExprList(args), location);
}

// 构造 PUSH 语句。
Stmt* makePushStmt(SourceLocation location) {
    return new PushStmt(location);
}

// 构造 POP 语句。
Stmt* makePopStmt(SourceLocation location) {
    return new PopStmt(location);
}

}  // namespace drawlang::fb

namespace drawlang {
// 调用 Flex 扫描器，输出 token 序列。
vector<Token> tokenizeFlexFile(const string& path) {
    FILE* input = fopen(path.c_str(), "r");  // Flex 使用 C FILE* 作为输入源
    if (input == nullptr) {
        throw runtime_error("failed to open input file: " + path);
    }

    fb::resetScannerState();  // 每次扫描前重置行列和当前 token
    fb_restart(input);        // 通知 Flex 切换到当前输入文件
    fb_in = input;            // 设置 Flex 全局输入指针

    vector<Token> tokens;  // 收集 Flex 扫描出的统一 Token
    while (true) {
        const int token = fb_lex();  // 扫描下一个 token，返回 Bison token 编号
        if (token == 0) {
            tokens.push_back(Token{TokenKind::End, "", 0.0, {fb::g_line, fb::g_column}});  // EOF token
            break;  // Flex 返回 0 表示结束
        }
        tokens.push_back(fb::g_current_token);  // makeCurrentToken 已经填好统一 token
    }

    fclose(input);  // 关闭输入文件
    return tokens;  // 返回 token 序列
}

// 调用 Bison 解析器，输出统一 AST。
Program parseBisonFile(const string& path) {
    FILE* input = fopen(path.c_str(), "r");  // Bison 通过 Flex 间接读取这个文件
    if (input == nullptr) {
        throw runtime_error("failed to open input file: " + path);
    }

    fb::ParseContext context;       // 本次解析的上下文，保存 AST 或错误
    fb::g_parse_context = &context; // 让 Bison 语义动作可以写入上下文
    fb::resetScannerState();        // 重置扫描器位置状态
    fb_restart(input);              // 通知 Flex 切换输入文件
    fb_in = input;                  // 设置 Flex 全局输入指针

    const int result = fb_parse();  // 启动 Bison 语法分析
    fclose(input);                  // 解析结束后关闭文件
    fb::g_parse_context = nullptr;  // 清空全局上下文，避免悬空指针

    if (result != 0) {
        // 【错误抛出】fb_parse() 返回非零 = 语法分析失败
        // 从上下文取出 recordParseError 暂存的错误信息，转成统一的 ParseError 抛出
        const string message = context.error_message.empty() ? "bison parser failed" : context.error_message;  // 兜底错误消息
        throw ParseError(message, context.error_location);  // 抛给 main.cpp 的 catch 块统一输出
    }
    return std::move(context.program);  // 返回 Bison 语义动作构造好的 AST
}

}  // namespace drawlang
