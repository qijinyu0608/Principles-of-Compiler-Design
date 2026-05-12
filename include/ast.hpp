#pragma once

#include <memory>
#include <string>
#include <vector>

namespace drawlang {

struct SourceLocation {
    int line = 1;
    int column = 1;
};

enum class TokenKind {
    End,
    Identifier,
    Number,
    Let,
    SetColor,
    Line,
    Rect,
    Circle,
    Ellipse,
    Polygon,
    Translate,
    Rotate,
    Scale,
    Push,
    Pop,
    LParen,
    RParen,
    Comma,
    Semicolon,
    Assign,
    Plus,
    Minus,
    Star,
    Slash,
    Caret
};

struct Token {
    TokenKind kind = TokenKind::End;
    std::string lexeme;
    double number_value = 0.0;
    SourceLocation location;
};

struct Expr;
struct Stmt;

using ExprPtr = std::unique_ptr<Expr>;
using StmtPtr = std::unique_ptr<Stmt>;

enum class ShapeKind { Line, Rect, Circle, Ellipse, Polygon };
enum class TransformKind { Translate, Rotate, Scale };

struct Node {
    explicit Node(SourceLocation loc) : location(loc) {}
    virtual ~Node() = default;

    SourceLocation location;
    virtual std::string dump(int indent = 0) const = 0;
};

struct Expr : Node {
    using Node::Node;
};

struct NumberExpr : Expr {
    NumberExpr(double value, SourceLocation loc);

    double value;
    std::string dump(int indent = 0) const override;
};

struct VariableExpr : Expr {
    VariableExpr(std::string name, SourceLocation loc);

    std::string name;
    std::string dump(int indent = 0) const override;
};

struct UnaryExpr : Expr {
    UnaryExpr(TokenKind op, ExprPtr operand, SourceLocation loc);

    TokenKind op;
    ExprPtr operand;
    std::string dump(int indent = 0) const override;
};

struct BinaryExpr : Expr {
    BinaryExpr(TokenKind op, ExprPtr left, ExprPtr right, SourceLocation loc);

    TokenKind op;
    ExprPtr left;
    ExprPtr right;
    std::string dump(int indent = 0) const override;
};

struct Stmt : Node {
    using Node::Node;
};

struct LetStmt : Stmt {
    LetStmt(std::string name, ExprPtr value, SourceLocation loc);

    std::string name;
    ExprPtr value;
    std::string dump(int indent = 0) const override;
};

struct SetColorStmt : Stmt {
    SetColorStmt(ExprPtr red, ExprPtr green, ExprPtr blue, SourceLocation loc);

    ExprPtr red;
    ExprPtr green;
    ExprPtr blue;
    std::string dump(int indent = 0) const override;
};

struct ShapeStmt : Stmt {
    ShapeStmt(ShapeKind kind, std::vector<ExprPtr> args, SourceLocation loc);

    ShapeKind kind;
    std::vector<ExprPtr> args;
    std::string dump(int indent = 0) const override;
};

struct TransformStmt : Stmt {
    TransformStmt(TransformKind kind, std::vector<ExprPtr> args, SourceLocation loc);

    TransformKind kind;
    std::vector<ExprPtr> args;
    std::string dump(int indent = 0) const override;
};

struct PushStmt : Stmt {
    explicit PushStmt(SourceLocation loc);
    std::string dump(int indent = 0) const override;
};

struct PopStmt : Stmt {
    explicit PopStmt(SourceLocation loc);
    std::string dump(int indent = 0) const override;
};

struct Program {
    std::vector<StmtPtr> statements;
    std::string dump() const;
};

std::string shapeKindName(ShapeKind kind);
std::string transformKindName(TransformKind kind);
std::string tokenKindName(TokenKind kind);
std::string formatTokens(const std::vector<Token>& tokens);

}  // namespace drawlang
