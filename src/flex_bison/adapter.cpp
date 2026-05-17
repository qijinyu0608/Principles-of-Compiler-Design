#include "frontend.hpp"

#include <cstdlib>
#include <fstream>
#include <sstream>
#include <utility>

using namespace std;

int fb_parse(void);
int fb_lex(void);
extern FILE* fb_in;
void fb_restart(FILE* input_file);

namespace drawlang::fb {

// 当前 Bison 解析上下文。
ParseContext* g_parse_context = nullptr;
// 最近一次 Flex 识别出的 token。
Token g_current_token;
// Flex 扫描器维护的当前位置。
int g_line = 1;
int g_column = 1;

// 重置扫描状态，避免多次解析互相影响。
void resetScannerState() {
    g_line = 1;
    g_column = 1;
    g_current_token = Token{};
}

// 根据已扫描文本推进行列号。
void scannerAdvance(const char* text) {
    for (const char* cursor = text; *cursor != '\0'; ++cursor) {
        if (*cursor == '\n') {
            g_line += 1;
            g_column = 1;
        } else {
            g_column += 1;
        }
    }
}

// 处理换行。
void scannerNewline() {
    g_line += 1;
    g_column = 1;
}

// 跳过空白或注释，同时推进位置。
void scannerSkip(const char* text) {
    scannerAdvance(text);
}

// 构造当前 token，并更新扫描位置。
Token makeCurrentToken(TokenKind kind, const char* text, double number_value) {
    Token token;
    token.kind = kind;
    token.lexeme = text;
    token.number_value = number_value;
    token.location = {g_line, g_column};
    g_current_token = token;
    scannerAdvance(text);
    return g_current_token;
}

// 记录 Bison/Flex 错误，稍后转成 ParseError。
void recordParseError(const string& message, SourceLocation location) {
    if (g_parse_context != nullptr) {
        g_parse_context->error_message = message;
        g_parse_context->error_location = location;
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
    list->push_back(expr);
    return list;
}

// 向语句列表追加节点。
vector<Stmt*>* appendStmt(vector<Stmt*>* list, Stmt* stmt) {
    list->push_back(stmt);
    return list;
}

namespace {

// 将裸指针列表转成 unique_ptr 列表。
vector<ExprPtr> wrapExprList(vector<Expr*>* raw_args) {
    vector<ExprPtr> args;
    args.reserve(raw_args->size());
    for (Expr* expr : *raw_args) {
        args.emplace_back(expr);
    }
    delete raw_args;
    return args;
}

}  // namespace

// 将 Bison 临时语句列表转成 Program。
Program buildProgram(vector<Stmt*>* stmts) {
    Program program;
    program.statements.reserve(stmts->size());
    for (Stmt* stmt : *stmts) {
        program.statements.emplace_back(stmt);
    }
    delete stmts;
    return program;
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

// 构造图形语句。
Stmt* makeShapeStmt(ShapeKind kind, vector<Expr*>* args, SourceLocation location) {
    return new ShapeStmt(kind, wrapExprList(args), location);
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
    FILE* input = fopen(path.c_str(), "r");
    if (input == nullptr) {
        throw runtime_error("failed to open input file: " + path);
    }

    fb::resetScannerState();
    fb_restart(input);
    fb_in = input;

    vector<Token> tokens;
    while (true) {
        const int token = fb_lex();
        if (token == 0) {
            tokens.push_back(Token{TokenKind::End, "", 0.0, {fb::g_line, fb::g_column}});
            break;
        }
        tokens.push_back(fb::g_current_token);
    }

    fclose(input);
    return tokens;
}

// 调用 Bison 解析器，输出统一 AST。
Program parseBisonFile(const string& path) {
    FILE* input = fopen(path.c_str(), "r");
    if (input == nullptr) {
        throw runtime_error("failed to open input file: " + path);
    }

    fb::ParseContext context;
    fb::g_parse_context = &context;
    fb::resetScannerState();
    fb_restart(input);
    fb_in = input;

    const int result = fb_parse();
    fclose(input);
    fb::g_parse_context = nullptr;

    if (result != 0) {
        const string message = context.error_message.empty() ? "bison parser failed" : context.error_message;
        throw ParseError(message, context.error_location);
    }
    return std::move(context.program);
}

}  // namespace drawlang
