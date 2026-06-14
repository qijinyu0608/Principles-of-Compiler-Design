// ============================================================================
// ast.hpp — DrawLang 绘图语言的抽象语法树（AST）定义
// ============================================================================
//
// 本文件是整个编译器前端的核心数据结构定义，所以所有文件都直接或者间接的依赖他，包含：
//   1. 源码位置（SourceLocation）—— 用于错误定位
//   2. 词法单元（Token/TokenKind）—— 词法分析的产出物
//   3. 抽象语法树节点（AST Node）—— 语法分析的产出物
//
// AST 设计采用面向对象的继承体系：
//   Node（基类）因为不同的阶段编译器需要区分对待他们
//   ├── Expr（表达式基类）有值的节点
//   │   ├── NumberExpr      —— 数字字面量，如 3.14
//   │   ├── VariableExpr    —— 变量引用，如 myVar
//   │   ├── UnaryExpr       —— 一元表达式，如 -x
//   │   └── BinaryExpr      —— 二元表达式，如 x + y
//   └── Stmt（语句基类）没有值的节点
//       ├── LetStmt         —— 变量定义，如 LET x = 10;
//       ├── SetColorStmt    —— 描边颜色设置
//       ├── SetFillStmt     —— 填充颜色设置
//       ├── ShapeStmt       —— 图形绘制（Line, Circle, Rect 等）
//       ├── TextStmt        —— 文字绘制
//       ├── TransformStmt   —— 坐标变换（平移/旋转/缩放）
//       ├── PushStmt        —— 保存变换矩阵
//       └── PopStmt         —— 恢复变换矩阵
//
// 内存管理：所有 AST 节点使用 std::unique_ptr 管理生命周期，
// 确保在语法分析或语义分析出错时自动释放内存，避免泄漏。
// 语义分析的 eval() 只处理 Expr 子类——只有表达式才能被求值，语句不需要
// 解释执行的 execute() 遍历 Stmt 列表——程序是由一条条语句组成的，表达式只是语句的参数

// ============================================================================

#pragma once

#include <memory>
#include <string>
#include <vector>

namespace drawlang {

// ============================================================================
// 第一部分：源码位置和词法单元（Token）
// ============================================================================

// SourceLocation —— 源码中的行列位置，用于错误定位和调试输出。
// 行号和列号都从 1 开始计数（符合文本编辑器习惯）。
// Flex 词法分析器和手写词法分析器都会维护当前的行列位置，
// 每当消耗一个字符时同步更新。
struct SourceLocation {
    int line = 1;    // 行号，从 1 开始
    int column = 1;  // 列号，从 1 开始，换行后重置为 1
};

// TokenKind —— 词法单元种类枚举。
// 这是手写词法分析器和 Flex 词法分析器共同产出的 token 类型。
// 每种 DSL 关键字都对应一个枚举值；运算符和标点符号也各有一个。
// Bison 语法分析器使用这些枚举值作为终结符编号（通过 %token 声明）。
enum class TokenKind {
    // --- 特殊 token ---
    End,        // 文件结束标记，不是真正的源码 token，由词法分析器附加

    // --- 带值的 token（词素内容由 Token.lexeme 承载）---
    Identifier, // 标识符（变量名），如 foo, myVar, x1
    Number,     // 数字字面量（整数或小数），如 42, 3.14，数值存于 Token.number_value
    String,     // 字符串字面量（双引号包围），如 "Hello World"，用于 TEXT 指令

    // --- 关键字 token（DSL 保留字）---
    Let,        // LET —— 变量定义关键字：LET name = expr;
    SetColor,   // SET_COLOR —— 设置当前描边颜色（RGB）：SET_COLOR(r, g, b);
    SetFill,    // SET_FILL —— 设置封闭图形填充色（RGB）：SET_FILL(r, g, b);

    // --- 图形绘制关键字 ---
    Line,       // LINE(x1, y1, x2, y2);           —— 直线
    Rect,       // RECT(x, y, w, h);               —— 矩形
    RoundRect,  // ROUND_RECT(x, y, w, h, rx, ry); —— 圆角矩形
    Circle,     // CIRCLE(cx, cy, r);              —— 圆形
    Ellipse,    // ELLIPSE(cx, cy, rx, ry);        —— 椭圆
    Polygon,    // POLYGON(x1,y1, x2,y2, ...);     —— 多边形（变长参数）
    Arc,        // ARC(cx, cy, r, startAngle, endAngle); —— 圆弧
    Bezier,     // BEZIER(x1,y1, cx1,cy1, cx2,cy2, x2,y2); —— 三阶贝塞尔曲线
    StarShape,  // STAR(cx, cy, outerR, innerR, points); —— 星形
    Text,       // TEXT(x, y, size, "content");    —— 文字

    // --- 坐标变换关键字 ---
    Translate,  // TRANSLATE(dx, dy);  —— 平移
    Rotate,     // ROTATE(angle);      —— 旋转（角度制）
    Scale,      // SCALE(sx, sy);      —— 缩放
    Push,       // PUSH; —— 将当前变换矩阵压入栈顶（保存状态）
    Pop,        // POP;  —— 从栈顶弹出变换矩阵（恢复状态）

    // --- 标点符号 token ---
    LParen,     // (
    RParen,     // )
    Comma,      // ,
    Semicolon,  // ;
    Assign,     // =

    // --- 运算符 token ---
    Plus,       // +  加法
    Minus,      // -  减法或一元负号（由语法分析上下文区分）
    Star,       // *  乘法
    Slash,      // /  除法
    Caret       // ^  乘方（右结合，优先级最高）
};

// Token —— 一个完整的词法单元。
// 由词法分析器（Flex 或手写）扫描源码字符串产生，
// 包含该 token 的类别、原文词素、数值（如果是数字）和源码位置。
struct Token {
    TokenKind kind = TokenKind::End;  // token 类别
    std::string lexeme;               // 源码中的原文（如 "3.14", "myVar", "(" ）
    double number_value = 0.0;        // 若 kind==Number，存储解析后的数值
    SourceLocation location;          // token 在源码中的起始位置（用于报错）
};

// ============================================================================
// 第二部分：AST（抽象语法树）节点定义
// ============================================================================
//
// AST 是从源码解析出的树形中间表示。它与源码的线性 token 序列不同：
// token 序列只做扁平分类（如 "这是一个数字"），而 AST 表达了程序的结构
// （如 "这是一个加法表达式，左操作数是变量 x，右操作数是数字 5"）。
//
// 设计要点：
//   - 所有节点共享 Node 基类，通过虚函数 dump() 实现多态输出
//   - Expr（表达式）和 Stmt（语句）是两个平行的继承子树
//   - 使用 unique_ptr 管理所有权，节点被销毁时自动释放子树
//   - 每个节点记录其源码位置（SourceLocation），便于错误报告
// ============================================================================

// 前置声明（供 ExprPtr / StmtPtr 类型别名使用）
struct Expr;
struct Stmt;

// 指针类型别名：统一使用 std::unique_ptr 管理 AST 节点的生命周期。
// 例如 ExprPtr 就是 unique_ptr<Expr>，当 unique_ptr 析构时自动 delete 节点。
// unique_ptr 让 AST 树形结构拥有明确的独占所有权，构建时用 std::move 转移、析构时自动递归释放，整个编译器零 delete、零泄漏。
using ExprPtr = std::unique_ptr<Expr>;
using StmtPtr = std::unique_ptr<Stmt>;

// ShapeKind —— 支持的图形类型枚举。
// 语法分析阶段确定图形种类，语义分析阶段检查参数合法性，
// 解释执行阶段根据此枚举生成不同的 SVG 元素。
enum class ShapeKind {
    Line,      // 直线：需要 4 个参数 (x1, y1, x2, y2)
    Rect,      // 矩形：需要 4 个参数 (x, y, w, h)
    RoundRect, // 圆角矩形：需要 6 个参数 (x, y, w, h, rx, ry)
    Circle,    // 圆形：需要 3 个参数 (cx, cy, r)
    Ellipse,   // 椭圆：需要 4 个参数 (cx, cy, rx, ry)
    Polygon,   // 多边形：变长参数 (x1,y1, x2,y2, ...)，语义分析检查 ≥6 个且为偶数
    Arc,       // 圆弧：需要 5 个参数 (cx, cy, r, startAngle, endAngle)
    Bezier,    // 三阶贝塞尔曲线：需要 8 个参数 (x1,y1,cx1,cy1,cx2,cy2,x2,y2)
    Star,      // 星形：需要 5 个参数 (cx, cy, outerR, innerR, points)
    Text       // 文字：由 TextStmt 专门处理（含字符串参数）
};

// TransformKind —— 支持的坐标变换类型枚举。
// 变换以矩阵形式累积，PUSH/POP 管理变换栈。
enum class TransformKind {
    Translate,  // 平移：需要 2 个参数 (dx, dy)
    Rotate,     // 旋转：需要 1 个参数 (angle)，角度制
    Scale       // 缩放：需要 2 个参数 (sx, sy)
};

// Node —— AST 所有节点的抽象基类。
// 采用虚析构函数确保派生类能被正确析构；
// dump() 是纯虚函数，每个子类必须实现自己的文本输出格式。
struct Node {
    explicit Node(SourceLocation loc) : location(loc) {}
    virtual ~Node() = default;

    SourceLocation location;  // 该节点对应源码的起始位置

    // 以缩进文本形式输出该节点及其子树（用于 --dump-ast 和调试）
    // indent: 当前缩进空格数，每嵌套一层 +2
    virtual std::string dump(int indent = 0) const = 0;
};

// Expr —— 表达式基类。
// 表达式是有值的节点，可以在运行时求值得到一个 double。
// 目前使用 using Node::Node 继承基类构造函数。
struct Expr : Node {
    using Node::Node;
};

// ---------------------------------------------------------------------------
// 具体表达式节点
// ---------------------------------------------------------------------------

// NumberExpr —— 数字字面量表达式。
// 例如源码中的 42 或 3.14，求值结果就是其 value。
struct NumberExpr : Expr {
    NumberExpr(double value, SourceLocation loc);
    double value;  // 解析后的数值
    std::string dump(int indent = 0) const override;
};

// VariableExpr —— 变量引用表达式。
// 例如源码中的 myVar，求值时从变量表中查找其绑定的数值。
struct VariableExpr : Expr {
    VariableExpr(std::string name, SourceLocation loc);
    std::string name;  // 变量名（大小写敏感）
    std::string dump(int indent = 0) const override;
};

// UnaryExpr —— 一元表达式。
// 目前主要用于一元负号（-x），由语法分析的 parseUnary() 产生。
// op 字段记录运算符种类（通常是 Minus），operand 是被操作的子表达式。
struct UnaryExpr : Expr {
    UnaryExpr(TokenKind op, ExprPtr operand, SourceLocation loc);
    TokenKind op;      // 运算符种类（通常为 TokenKind::Minus）
    ExprPtr operand;   // 操作数子表达式
    std::string dump(int indent = 0) const override;
};

// BinaryExpr —— 二元表达式。
// 表示两个表达式之间的运算：加减乘除和乘方。
// 运算符优先级通过语法分析阶段的递归下降层级来实现：
// parseAdditive > parseMultiplicative > parseUnary > parsePower > parsePrimary
struct BinaryExpr : Expr {
    BinaryExpr(TokenKind op, ExprPtr left, ExprPtr right, SourceLocation loc);
    TokenKind op;      // 运算符：Plus / Minus / Star / Slash / Caret
    ExprPtr left;      // 左操作数
    ExprPtr right;     // 右操作数
    std::string dump(int indent = 0) const override;
};

// ---------------------------------------------------------------------------
// 语句基类及具体语句节点
// ---------------------------------------------------------------------------

// Stmt —— 语句基类。其他的都是继承来的，是具体语句类型对应的数据结构
// 语句是没有返回值的程序单元，顺序执行产生副作用
// （修改变量、设置颜色、绘制图形、变换坐标系等）。
struct Stmt : Node {
    using Node::Node;
};

// LetStmt —— 变量定义语句。
// 语法：LET name = expr;
// 语义：在变量表中绑定 name → expr 的求值结果
// 例如：LET radius = 50 + 10;
struct LetStmt : Stmt {
    LetStmt(std::string name, ExprPtr value, SourceLocation loc);
    std::string name;   // 变量名
    ExprPtr value;      // 赋值的表达式（右侧）
    std::string dump(int indent = 0) const override;
};

// SetColorStmt —— 描边颜色设置语句。
// 语法：SET_COLOR(r, g, b);
// 语义：将当前描边颜色设为 (r, g, b)，范围为 [0, 255]
// 影响后续所有图形的边框/线条颜色（直到下一次 SET_COLOR）
struct SetColorStmt : Stmt {
    SetColorStmt(ExprPtr red, ExprPtr green, ExprPtr blue, SourceLocation loc);
    ExprPtr red;     // 红色分量表达式
    ExprPtr green;   // 绿色分量表达式
    ExprPtr blue;    // 蓝色分量表达式
    std::string dump(int indent = 0) const override;
};

// SetFillStmt —— 填充颜色设置语句。
// 语法：SET_FILL(r, g, b);
// 语义：将当前填充色设为 (r, g, b)
// 只影响封闭图形（Rect, Circle, Ellipse, Polygon, Star 等）的内部填充，
// 对 Line、Arc、Bezier 等开放路径不生效。
struct SetFillStmt : Stmt {
    SetFillStmt(ExprPtr red, ExprPtr green, ExprPtr blue, SourceLocation loc);
    ExprPtr red;     // 红色分量表达式
    ExprPtr green;   // 绿色分量表达式
    ExprPtr blue;    // 蓝色分量表达式
    std::string dump(int indent = 0) const override;
};

// ShapeStmt —— 图形绘制语句（Line 除外，Text 除外）。
// 语法：SHAPE_KIND(expr, expr, ...);
// kind 标识图形类型，args 是参数表达式列表。
// 参数个数在语法分析阶段确定（POLYGON 是变长的），
// 参数取值范围在语义分析阶段检查（如半径 > 0）。
struct ShapeStmt : Stmt {
    ShapeStmt(ShapeKind kind, std::vector<ExprPtr> args, SourceLocation loc);
    ShapeKind kind;                  // 图形类型
    std::vector<ExprPtr> args;       // 参数表达式列表
    std::string dump(int indent = 0) const override;
};

// TextStmt —— 文字绘制语句。
// 语法：TEXT(x, y, size, "content");
// 前三个参数是坐标和字号（数值表达式），第四个是字符串字面量。
// TextStmt 独立于 ShapeStmt，因为需要额外存储字符串内容。
struct TextStmt : Stmt {
    TextStmt(std::vector<ExprPtr> args, std::string text, SourceLocation loc);
    std::vector<ExprPtr> args;  // 前三个参数：x, y, size 的表达式
    std::string text;           // 已解码的文本内容（去掉了外层引号，处理了转义）
    std::string dump(int indent = 0) const override;
};

// TransformStmt —— 坐标变换语句。
// 语法：TRANSFORM_KIND(expr, ...);
// 每种变换有固定的参数个数（Translate=2, Rotate=1, Scale=2）。
// 变换会累积到当前变换矩阵中（通过矩阵乘法）。
struct TransformStmt : Stmt {
    TransformStmt(TransformKind kind, std::vector<ExprPtr> args, SourceLocation loc);
    TransformKind kind;              // 变换类型
    std::vector<ExprPtr> args;       // 参数表达式列表
    std::string dump(int indent = 0) const override;
};

// PushStmt —— 保存当前变换矩阵。
// 语法：PUSH;
// 语义：将当前的累积变换矩阵压入变换栈，后续变换在栈顶副本上进行。
// 与 POP 配对使用，实现局部坐标系变换（类似 SVG 的 <g transform="...">）。
struct PushStmt : Stmt {
    explicit PushStmt(SourceLocation loc);
    std::string dump(int indent = 0) const override;
};

// PopStmt —— 恢复上一层变换矩阵。
// 语法：POP;
// 语义：从变换栈弹出栈顶矩阵，恢复到 PUSH 之前的状态。
// 语义分析检查 POP 次数不超过 PUSH 次数（防止栈下溢）。
struct PopStmt : Stmt {
    explicit PopStmt(SourceLocation loc);
    std::string dump(int indent = 0) const override;
};

// ============================================================================
// 第三部分：程序根节点和辅助工具
// ============================================================================

// Program —— 整个 DSL 源程序的 AST 根节点。
// 包含一个语句列表（按源码顺序），整个程序就是这些语句的顺序执行。
// 语法分析和语义分析完成后，Interpreter 遍历此列表逐条执行。
struct Program {
    std::vector<StmtPtr> statements;  // 程序中的所有语句（持有所有权）
    std::string dump() const;         // 递归输出整棵 AST 的文本表示
};

// --- 枚举转字符串的工具函数 ---
// 用于 AST dump 输出和 token 格式化，使输出可读。
// 例如 shapeKindName(ShapeKind::Circle) 返回 "CIRCLE"

std::string shapeKindName(ShapeKind kind);       // 图形类型 → 字符串
std::string transformKindName(TransformKind kind); // 变换类型 → 字符串
std::string tokenKindName(TokenKind kind);         // token 类型 → 字符串

// formatTokens —— 将 token 序列格式化为可比较的文本。
// 每行格式：TOKEN_KIND|lexeme|line|column[|number_value]
// 用于 --dump-tokens 输出和测试对比（cmp -s 比较手写和 Flex 的 token 一致性）。
std::string formatTokens(const std::vector<Token>& tokens);

}  // namespace drawlang
