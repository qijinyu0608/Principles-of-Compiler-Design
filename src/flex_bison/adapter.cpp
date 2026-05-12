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

ParseContext* g_parse_context = nullptr;
Token g_current_token;
int g_line = 1;
int g_column = 1;

void resetScannerState() {
    g_line = 1;
    g_column = 1;
    g_current_token = Token{};
}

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

void scannerNewline() {
    g_line += 1;
    g_column = 1;
}

void scannerSkip(const char* text) {
    scannerAdvance(text);
}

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

void recordParseError(const string& message, SourceLocation location) {
    if (g_parse_context != nullptr) {
        g_parse_context->error_message = message;
        g_parse_context->error_location = location;
    }
}

vector<Expr*>* newExprList() {
    return new vector<Expr*>();
}

vector<Stmt*>* newStmtList() {
    return new vector<Stmt*>();
}

vector<Expr*>* appendExpr(vector<Expr*>* list, Expr* expr) {
    list->push_back(expr);
    return list;
}

vector<Stmt*>* appendStmt(vector<Stmt*>* list, Stmt* stmt) {
    list->push_back(stmt);
    return list;
}

namespace {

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

Program buildProgram(vector<Stmt*>* stmts) {
    Program program;
    program.statements.reserve(stmts->size());
    for (Stmt* stmt : *stmts) {
        program.statements.emplace_back(stmt);
    }
    delete stmts;
    return program;
}

Expr* makeNumberExpr(double value, SourceLocation location) {
    return new NumberExpr(value, location);
}

Expr* makeVariableExpr(const char* name, SourceLocation location) {
    return new VariableExpr(name, location);
}

Expr* makeUnaryExpr(TokenKind op, Expr* operand, SourceLocation location) {
    return new UnaryExpr(op, ExprPtr(operand), location);
}

Expr* makeBinaryExpr(TokenKind op, Expr* left, Expr* right, SourceLocation location) {
    return new BinaryExpr(op, ExprPtr(left), ExprPtr(right), location);
}

Stmt* makeLetStmt(const char* name, Expr* value, SourceLocation location) {
    return new LetStmt(name, ExprPtr(value), location);
}

Stmt* makeSetColorStmt(Expr* red, Expr* green, Expr* blue, SourceLocation location) {
    return new SetColorStmt(ExprPtr(red), ExprPtr(green), ExprPtr(blue), location);
}

Stmt* makeShapeStmt(ShapeKind kind, vector<Expr*>* args, SourceLocation location) {
    return new ShapeStmt(kind, wrapExprList(args), location);
}

Stmt* makeTransformStmt(TransformKind kind, vector<Expr*>* args, SourceLocation location) {
    return new TransformStmt(kind, wrapExprList(args), location);
}

Stmt* makePushStmt(SourceLocation location) {
    return new PushStmt(location);
}

Stmt* makePopStmt(SourceLocation location) {
    return new PopStmt(location);
}

}  // namespace drawlang::fb

namespace drawlang {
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
