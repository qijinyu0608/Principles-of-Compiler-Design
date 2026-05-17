#pragma once

#include <memory>
#include <string>
#include <vector>

namespace drawlang {

// ===== 源码位置和 token =====

// 源码中的行列位置，用于报错定位。
struct SourceLocation {
    int line = 1;
    int column = 1;
};

// 词法单元种类，手写和 Flex 前端共用。
enum class TokenKind {
    End,        // 文件结束
    Identifier, // 标识符，例如变量名
    Number,     // 数字常量
    Let,        // LET 变量定义关键字
    SetColor,   // SET_COLOR 设置画笔颜色关键字
    Line,       // LINE 直线绘制关键字
    Rect,       // RECT 矩形绘制关键字
    Circle,     // CIRCLE 圆形绘制关键字
    Ellipse,    // ELLIPSE 椭圆绘制关键字
    Polygon,    // POLYGON 多边形绘制关键字
    Translate,  // TRANSLATE 平移变换关键字
    Rotate,     // ROTATE 旋转变换关键字
    Scale,      // SCALE 缩放变换关键字
    Push,       // PUSH 保存当前变换状态
    Pop,        // POP 恢复上一层变换状态
    LParen,     // 左括号 (
    RParen,     // 右括号 )
    Comma,      // 逗号 ,
    Semicolon,  // 分号 ;
    Assign,     // 赋值符号 =
    Plus,       // 加法运算符 +
    Minus,      // 减法或一元负号 -
    Star,       // 乘法运算符 *
    Slash,      // 除法运算符 /
    Caret       // 乘方运算符 ^
};

// 一个 token 保存类别、原文、数值和位置。
struct Token {
    TokenKind kind = TokenKind::End;
    std::string lexeme;
    double number_value = 0.0;
    SourceLocation location;
};

// ===== AST 基础类型 =====

struct Expr;
struct Stmt;

// AST 节点统一使用 unique_ptr 管理生命周期。
using ExprPtr = std::unique_ptr<Expr>;
using StmtPtr = std::unique_ptr<Stmt>;

// 支持的图形和变换类型。
enum class ShapeKind { Line, Rect, Circle, Ellipse, Polygon };
enum class TransformKind { Translate, Rotate, Scale };

// AST 基类：所有节点都记录源码位置，并能 dump 成文本。
struct Node {
    explicit Node(SourceLocation loc) : location(loc) {}
    virtual ~Node() = default;

    SourceLocation location;
    virtual std::string dump(int indent = 0) const = 0;
};

// 表达式基类。
struct Expr : Node {
    using Node::Node;
};

// ===== 表达式节点 =====

// 数字字面量表达式。
struct NumberExpr : Expr {
    NumberExpr(double value, SourceLocation loc);

    double value;
    std::string dump(int indent = 0) const override;
};

// 变量引用表达式。
struct VariableExpr : Expr {
    VariableExpr(std::string name, SourceLocation loc);

    std::string name;
    std::string dump(int indent = 0) const override;
};

// 一元表达式，目前主要用于负号。
struct UnaryExpr : Expr {
    UnaryExpr(TokenKind op, ExprPtr operand, SourceLocation loc);

    TokenKind op;
    ExprPtr operand;
    std::string dump(int indent = 0) const override;
};

// 二元表达式，表示加减乘除和乘方。
struct BinaryExpr : Expr {
    BinaryExpr(TokenKind op, ExprPtr left, ExprPtr right, SourceLocation loc);

    TokenKind op;
    ExprPtr left;
    ExprPtr right;
    std::string dump(int indent = 0) const override;
};

// ===== 语句节点 =====

// 语句基类。
struct Stmt : Node {
    using Node::Node;
};

// 变量定义语句：LET name = expr;
struct LetStmt : Stmt {
    LetStmt(std::string name, ExprPtr value, SourceLocation loc);

    std::string name;
    ExprPtr value;
    std::string dump(int indent = 0) const override;
};

// 当前画笔颜色设置语句。
struct SetColorStmt : Stmt {
    SetColorStmt(ExprPtr red, ExprPtr green, ExprPtr blue, SourceLocation loc);

    ExprPtr red;
    ExprPtr green;
    ExprPtr blue;
    std::string dump(int indent = 0) const override;
};

// 图形绘制语句，参数数量由语义分析检查。
struct ShapeStmt : Stmt {
    ShapeStmt(ShapeKind kind, std::vector<ExprPtr> args, SourceLocation loc);

    ShapeKind kind;
    std::vector<ExprPtr> args;
    std::string dump(int indent = 0) const override;
};

// 坐标变换语句。
struct TransformStmt : Stmt {
    TransformStmt(TransformKind kind, std::vector<ExprPtr> args, SourceLocation loc);

    TransformKind kind;
    std::vector<ExprPtr> args;
    std::string dump(int indent = 0) const override;
};

// 保存当前变换矩阵。
struct PushStmt : Stmt {
    explicit PushStmt(SourceLocation loc);
    std::string dump(int indent = 0) const override;
};

// 恢复上一层变换矩阵。
struct PopStmt : Stmt {
    explicit PopStmt(SourceLocation loc);
    std::string dump(int indent = 0) const override;
};

// ===== 程序根节点和输出工具 =====

// 一整个源程序的 AST 根节点。
struct Program {
    std::vector<StmtPtr> statements;
    std::string dump() const;
};

// 名称格式化函数，用于 AST/token 输出。
std::string shapeKindName(ShapeKind kind);
std::string transformKindName(TransformKind kind);
std::string tokenKindName(TokenKind kind);
// 将 token 序列转成可比较的文本。
std::string formatTokens(const std::vector<Token>& tokens);

}  // namespace drawlang
