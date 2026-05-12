#include "frontend.hpp"

#include <cctype>
#include <fstream>
#include <sstream>
#include <unordered_map>

using namespace std;

namespace drawlang {
namespace {

string readFile(const string& path) {
    ifstream input(path);
    if (!input) {
        throw runtime_error("failed to open input file: " + path);
    }
    ostringstream buffer;
    buffer << input.rdbuf();
    return buffer.str();
}

class ManualLexer {
public:
    explicit ManualLexer(string source_in) : source(std::move(source_in)) {}

    vector<Token> tokenize() {
        vector<Token> tokens;
        while (!isAtEnd()) {
            skipTrivia();
            if (isAtEnd()) {
                break;
            }
            tokens.push_back(nextToken());
        }
        tokens.push_back(Token{TokenKind::End, "", 0.0, location});
        return tokens;
    }

private:
    string source;
    size_t index = 0;
    SourceLocation location;

    bool isAtEnd() const {
        return index >= source.size();
    }

    char peek() const {
        return isAtEnd() ? '\0' : source[index];
    }

    char peekNext() const {
        return (index + 1 >= source.size()) ? '\0' : source[index + 1];
    }

    char advance() {
        const char current = source[index++];
        if (current == '\n') {
            location.line += 1;
            location.column = 1;
        } else {
            location.column += 1;
        }
        return current;
    }

    void skipTrivia() {
        while (!isAtEnd()) {
            if (isspace(static_cast<unsigned char>(peek())) != 0) {
                advance();
                continue;
            }
            if (peek() == '#' ) {
                while (!isAtEnd() && peek() != '\n') {
                    advance();
                }
                continue;
            }
            if (peek() == '/' && peekNext() == '/') {
                advance();
                advance();
                while (!isAtEnd() && peek() != '\n') {
                    advance();
                }
                continue;
            }
            break;
        }
    }

    Token makeSimpleToken(TokenKind kind, SourceLocation start, string lexeme) {
        return Token{kind, std::move(lexeme), 0.0, start};
    }

    Token identifierOrKeyword() {
        const SourceLocation start = location;
        string lexeme;
        while (!isAtEnd() && (isalnum(static_cast<unsigned char>(peek())) != 0 || peek() == '_')) {
            lexeme.push_back(advance());
        }

        static const unordered_map<string, TokenKind> keywords = {
            {"LET", TokenKind::Let},
            {"SET_COLOR", TokenKind::SetColor},
            {"LINE", TokenKind::Line},
            {"RECT", TokenKind::Rect},
            {"CIRCLE", TokenKind::Circle},
            {"ELLIPSE", TokenKind::Ellipse},
            {"POLYGON", TokenKind::Polygon},
            {"TRANSLATE", TokenKind::Translate},
            {"ROTATE", TokenKind::Rotate},
            {"SCALE", TokenKind::Scale},
            {"PUSH", TokenKind::Push},
            {"POP", TokenKind::Pop},
        };

        const auto it = keywords.find(lexeme);
        if (it != keywords.end()) {
            return Token{it->second, lexeme, 0.0, start};
        }
        return Token{TokenKind::Identifier, lexeme, 0.0, start};
    }

    Token number() {
        const SourceLocation start = location;
        string lexeme;
        bool seen_dot = false;

        while (!isAtEnd()) {
            const char ch = peek();
            if (isdigit(static_cast<unsigned char>(ch)) != 0) {
                lexeme.push_back(advance());
            } else if (ch == '.' && !seen_dot) {
                seen_dot = true;
                lexeme.push_back(advance());
            } else {
                break;
            }
        }

        return Token{TokenKind::Number, lexeme, stod(lexeme), start};
    }

    Token nextToken() {
        const SourceLocation start = location;
        const char ch = advance();

        switch (ch) {
            case '(': return makeSimpleToken(TokenKind::LParen, start, "(");
            case ')': return makeSimpleToken(TokenKind::RParen, start, ")");
            case ',': return makeSimpleToken(TokenKind::Comma, start, ",");
            case ';': return makeSimpleToken(TokenKind::Semicolon, start, ";");
            case '=': return makeSimpleToken(TokenKind::Assign, start, "=");
            case '+': return makeSimpleToken(TokenKind::Plus, start, "+");
            case '-': return makeSimpleToken(TokenKind::Minus, start, "-");
            case '*': return makeSimpleToken(TokenKind::Star, start, "*");
            case '/': return makeSimpleToken(TokenKind::Slash, start, "/");
            case '^': return makeSimpleToken(TokenKind::Caret, start, "^");
            default:
                if (isalpha(static_cast<unsigned char>(ch)) != 0 || ch == '_') {
                    index -= 1;
                    location = start;
                    return identifierOrKeyword();
                }
                if (isdigit(static_cast<unsigned char>(ch)) != 0 || ch == '.') {
                    index -= 1;
                    location = start;
                    return number();
                }
                throw ParseError("unexpected character: " + string(1, ch), start);
        }
    }
};

class ManualParser {
public:
    explicit ManualParser(vector<Token> tokens_in) : tokens(std::move(tokens_in)) {}

    Program parseProgram() {
        Program program;
        while (!check(TokenKind::End)) {
            program.statements.push_back(parseStatement());
        }
        return program;
    }

private:
    vector<Token> tokens;
    size_t current = 0;

    bool check(TokenKind kind) const {
        return peek().kind == kind;
    }

    const Token& peek() const {
        return tokens[current];
    }

    const Token& previous() const {
        return tokens[current - 1];
    }

    bool match(TokenKind kind) {
        if (check(kind)) {
            current += 1;
            return true;
        }
        return false;
    }

    const Token& consume(TokenKind kind, const string& message) {
        if (!check(kind)) {
            throw ParseError(message + ", got " + tokenKindName(peek().kind), peek().location);
        }
        current += 1;
        return previous();
    }

    StmtPtr parseStatement() {
        if (match(TokenKind::Let)) {
            return parseLet(previous().location);
        }
        if (match(TokenKind::SetColor)) {
            return parseSetColor(previous().location);
        }
        if (match(TokenKind::Line)) {
            return parseShape(ShapeKind::Line, 4, previous().location);
        }
        if (match(TokenKind::Rect)) {
            return parseShape(ShapeKind::Rect, 4, previous().location);
        }
        if (match(TokenKind::Circle)) {
            return parseShape(ShapeKind::Circle, 3, previous().location);
        }
        if (match(TokenKind::Ellipse)) {
            return parseShape(ShapeKind::Ellipse, 4, previous().location);
        }
        if (match(TokenKind::Polygon)) {
            return parsePolygon(previous().location);
        }
        if (match(TokenKind::Translate)) {
            return parseTransform(TransformKind::Translate, 2, previous().location);
        }
        if (match(TokenKind::Rotate)) {
            return parseTransform(TransformKind::Rotate, 1, previous().location);
        }
        if (match(TokenKind::Scale)) {
            return parseTransform(TransformKind::Scale, 2, previous().location);
        }
        if (match(TokenKind::Push)) {
            consume(TokenKind::Semicolon, "expected ';' after PUSH");
            return make_unique<PushStmt>(previous().location);
        }
        if (match(TokenKind::Pop)) {
            consume(TokenKind::Semicolon, "expected ';' after POP");
            return make_unique<PopStmt>(previous().location);
        }
        throw ParseError("unexpected statement start: " + tokenKindName(peek().kind), peek().location);
    }

    StmtPtr parseLet(SourceLocation location) {
        const Token& identifier = consume(TokenKind::Identifier, "expected identifier after LET");
        consume(TokenKind::Assign, "expected '=' in LET statement");
        ExprPtr value = parseExpression();
        consume(TokenKind::Semicolon, "expected ';' after LET statement");
        return make_unique<LetStmt>(identifier.lexeme, std::move(value), location);
    }

    StmtPtr parseSetColor(SourceLocation location) {
        consume(TokenKind::LParen, "expected '(' after SET_COLOR");
        ExprPtr red = parseExpression();
        consume(TokenKind::Comma, "expected ',' after red");
        ExprPtr green = parseExpression();
        consume(TokenKind::Comma, "expected ',' after green");
        ExprPtr blue = parseExpression();
        consume(TokenKind::RParen, "expected ')' after SET_COLOR arguments");
        consume(TokenKind::Semicolon, "expected ';' after SET_COLOR");
        return make_unique<SetColorStmt>(std::move(red), std::move(green), std::move(blue), location);
    }

    StmtPtr parseShape(ShapeKind kind, int arity, SourceLocation location) {
        consume(TokenKind::LParen, "expected '(' after shape");
        vector<ExprPtr> args;
        for (int i = 0; i < arity; ++i) {
            args.push_back(parseExpression());
            if (i + 1 < arity) {
                consume(TokenKind::Comma, "expected ',' between shape arguments");
            }
        }
        consume(TokenKind::RParen, "expected ')' after shape arguments");
        consume(TokenKind::Semicolon, "expected ';' after shape statement");
        return make_unique<ShapeStmt>(kind, std::move(args), location);
    }

    StmtPtr parsePolygon(SourceLocation location) {
        consume(TokenKind::LParen, "expected '(' after POLYGON");
        vector<ExprPtr> args;
        if (!check(TokenKind::RParen)) {
            args.push_back(parseExpression());
            while (match(TokenKind::Comma)) {
                args.push_back(parseExpression());
            }
        }
        consume(TokenKind::RParen, "expected ')' after POLYGON arguments");
        consume(TokenKind::Semicolon, "expected ';' after POLYGON");
        return make_unique<ShapeStmt>(ShapeKind::Polygon, std::move(args), location);
    }

    StmtPtr parseTransform(TransformKind kind, int arity, SourceLocation location) {
        consume(TokenKind::LParen, "expected '(' after transform");
        vector<ExprPtr> args;
        for (int i = 0; i < arity; ++i) {
            args.push_back(parseExpression());
            if (i + 1 < arity) {
                consume(TokenKind::Comma, "expected ',' between transform arguments");
            }
        }
        consume(TokenKind::RParen, "expected ')' after transform arguments");
        consume(TokenKind::Semicolon, "expected ';' after transform");
        return make_unique<TransformStmt>(kind, std::move(args), location);
    }

    ExprPtr parseExpression() {
        return parseAdditive();
    }

    ExprPtr parseAdditive() {
        ExprPtr expr = parseMultiplicative();
        while (match(TokenKind::Plus) || match(TokenKind::Minus)) {
            const Token op = previous();
            ExprPtr right = parseMultiplicative();
            expr = make_unique<BinaryExpr>(op.kind, std::move(expr), std::move(right), op.location);
        }
        return expr;
    }

    ExprPtr parseMultiplicative() {
        ExprPtr expr = parseUnary();
        while (match(TokenKind::Star) || match(TokenKind::Slash)) {
            const Token op = previous();
            ExprPtr right = parseUnary();
            expr = make_unique<BinaryExpr>(op.kind, std::move(expr), std::move(right), op.location);
        }
        return expr;
    }

    ExprPtr parseUnary() {
        if (match(TokenKind::Minus)) {
            const Token op = previous();
            return make_unique<UnaryExpr>(TokenKind::Minus, parseUnary(), op.location);
        }
        return parsePower();
    }

    ExprPtr parsePower() {
        ExprPtr left = parsePrimary();
        if (match(TokenKind::Caret)) {
            const Token op = previous();
            ExprPtr right = parseUnary();
            left = make_unique<BinaryExpr>(op.kind, std::move(left), std::move(right), op.location);
        }
        return left;
    }

    ExprPtr parsePrimary() {
        if (match(TokenKind::Number)) {
            return make_unique<NumberExpr>(previous().number_value, previous().location);
        }
        if (match(TokenKind::Identifier)) {
            return make_unique<VariableExpr>(previous().lexeme, previous().location);
        }
        if (match(TokenKind::LParen)) {
            ExprPtr expr = parseExpression();
            consume(TokenKind::RParen, "expected ')' after expression");
            return expr;
        }
        throw ParseError("expected expression", peek().location);
    }
};

}  // namespace

vector<Token> tokenizeManualFile(const string& path) {
    return ManualLexer(readFile(path)).tokenize();
}

Program parseManualFile(const string& path) {
    return ManualParser(tokenizeManualFile(path)).parseProgram();
}

}  // namespace drawlang