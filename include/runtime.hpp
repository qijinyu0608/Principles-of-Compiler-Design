// ============================================================================
// runtime.hpp — 运行时数据结构与接口定义
// ============================================================================
//
// 本文件定义了 DrawLang 编译器"后端"的所有数据结构，即从 AST 到 SVG 输出
// 之间需要的全部类型和接口：
//
//   1. Diagnostic —— 语义分析阶段发现的错误，即报错信息
//   2. Color —— RGB 颜色（三个 0-255 整数），描边色和填充色都用它
//   3. Matrix —— SVG 2D 仿射变换矩阵（6 参数），坐标变换最后都会转换成它
//   4. DrawCommand —— 解释执行产生的单条绘图命令，已经是 AST 的一次求值结果
//   5. Scene —— 整个画布场景（尺寸 + 绘图命令列表），最终输出的中间产物
//   6. SemanticAnalyzer —— 语义分析器入口，校验变量定义、参数范围等
//   7. Interpreter —— AST 解释执行器，把 AST 变成 Scene
//   8. SvgRenderer —— SVG 文件输出器，把 Scene 变成 .svg 文件
//
// 处理管线：
//   AST (Program)
//     → SemanticAnalyzer.check()   → 诊断信息列表（非空时阻止执行）
//     → Interpreter.execute()      → Scene（绘图命令列表）
//     → SvgRenderer.write()        → SVG 文件（.svg）
// ============================================================================

#pragma once

#include <string>
#include <vector>

#include "ast.hpp"

namespace drawlang {

// ============================================================================
// 第一部分：语义检查结果
// ============================================================================

// Diagnostic —— 一条语义错误诊断信息。
// SemanticAnalyzer.check() 遍历 AST，发现语义问题后收集到 vector<Diagnostic>。
// 语义检查不会修改 AST，只读分析。
struct Diagnostic {
    std::string stage;     // 错误阶段标识，固定为 "semantic"
    std::string message;   // 人类可读的错误描述
    SourceLocation location;  // 错误发生的源码位置
};

// ============================================================================
// 第二部分：绘图运行时数据结构
// ============================================================================

// Color —— RGB 颜色值，每个分量范围 [0, 255]（整数）。
// 语义分析阶段验证分量在此范围内，超出则报错。
// SVG 输出时转为 "rgb(r,g,b)" 字符串。
struct Color {
    int red = 0;     // 红色分量（0-255）
    int green = 0;   // 绿色分量（0-255）
    int blue = 0;    // 蓝色分量（0-255）
};

// Matrix —— SVG 2D 仿射变换矩阵。
// 6 个参数 (a, b, c, d, e, f) 对应 SVG transform="matrix(a b c d e f)"：
//
//   [ a  c  e ]   [ x ]
//   [ b  d  f ] * [ y ]
//   [ 0  0  1 ]   [ 1 ]
//
//   新_x = a*x + c*y + e
//   新_y = b*x + d*y + f
//
// 其中：
//   a, d —— 缩放因子（identity 时 = 1）
//   b, c —— 旋转/斜切因子（identity 时 = 0）
//   e, f —— 平移量（identity 时 = 0）
//
// 变换通过矩阵乘法累积：新矩阵 = 新变换矩阵 × 当前矩阵（左乘）
struct Matrix {
    double a = 1.0;  // 水平缩放
    double b = 0.0;  // 垂直斜切
    double c = 0.0;  // 水平斜切
    double d = 1.0;  // 垂直缩放
    double e = 0.0;  // 水平平移（像素）
    double f = 0.0;  // 垂直平移（像素）

    // ---- 工厂方法：构造常用变换矩阵 ----

    // 单位矩阵（无变换）
    static Matrix identity();

    // 平移矩阵：向右移动 dx，向下移动 dy
    static Matrix translation(double dx, double dy);

    // 缩放矩阵：水平缩放 sx 倍，垂直缩放 sy 倍
    static Matrix scale(double sx, double sy);

    // 旋转矩阵：绕原点旋转 degrees 度（角度制，顺时针为正）
    // 内部转为弧度：radians = degrees × π / 180
    // 矩阵：[[cos, -sin, 0], [sin, cos, 0], [0, 0, 1]]
    static Matrix rotationDegrees(double degrees);

    // 输出 SVG 格式的矩阵字符串："matrix(a b c d e f)"
    std::string toSvg() const;
};

// multiply —— 二维仿射矩阵乘法（左乘）。
// 用于累积变换：current_transform = multiply(delta, current_transform)
// 即先施加 delta 变换，再在结果上施加已有的 current_transform。
Matrix multiply(const Matrix& left, const Matrix& right);

// ============================================================================
// 第三部分：解释执行结果
// ============================================================================

// DrawCommand —— 解释器执行一条语句后产生的单条绘图命令。已经是ast的一次求值结果
// 这是 AST 语句的"求值结果"，包含渲染 SVG 所需的所有信息。
// 例如 CIRCLE(100,200,50); 产生：
//   kind=Circle, args={100,200,50}, stroke_color=当前描边色,
//   fill_color=当前填充色, has_fill=是否有填充, transform=当前累积变换矩阵
struct DrawCommand {
    ShapeKind kind = ShapeKind::Line;  // 图形类型
    std::vector<double> args;          // 已求值的参数列表（数值，不再包含表达式）
    std::string text;                  // TEXT 命令的文字内容（其他命令为空串）
    Color stroke_color;                // 当前描边颜色
    Color fill_color;                  // 当前填充颜色
    bool has_fill = false;             // 是否设置过填充色（没有则 fill="none"）
    Matrix transform;                  // 当前累积的变换矩阵
};

// Scene —— 整个画布场景。
// Interpreter 执行完整个 Program 后产出一个 Scene。
struct Scene {
    int width = 800;   // SVG 画布宽度（像素）
    int height = 600;  // SVG 画布高度（像素）
    std::vector<DrawCommand> commands;  // 按源码顺序排列的绘图命令
};

// ============================================================================
// 第四部分：语义分析、解释执行和 SVG 输出接口
// ============================================================================

// SemanticAnalyzer —— 语义分析器。
// 遍历 AST，收集所有语义错误（变量未定义、参数范围错误、除零等）。
// 如果 check() 返回非空 vector，表示程序有语义错误，不应继续执行。
class SemanticAnalyzer {
public:
    // check —— 检查 AST 的语义合法性。
    // 返回诊断信息列表；列表为空表示通过检查，可以安全执行。
    std::vector<Diagnostic> check(const Program& program);
};

// Interpreter —— AST 解释执行器。
// 顺序执行 Program 中的每条语句：
//   - LetStmt：更新变量表
//   - SetColorStmt / SetFillStmt：更新当前颜色状态
//   - ShapeStmt / TextStmt：求值参数并生成 DrawCommand
//   - TransformStmt：累积变换矩阵
//   - PushStmt / PopStmt：管理变换栈
// 返回包含所有绘图命令的 Scene。
class Interpreter {
public:
    Scene execute(const Program& program) const;
};

// SvgRenderer —— SVG 渲染器。
// 将 Scene 中的 DrawCommand 列表渲染为标准 SVG 文件或字符串。
// 每种 ShapeKind 映射到不同 SVG 元素：
//   Line→<line>, Rect→<rect>, Circle→<circle>, Ellipse→<ellipse>,
//   Polygon/Star→<polygon>, Arc/Bezier→<path>, Text→<text>
class SvgRenderer {
public:
    // write —— 将场景渲染为 SVG 并写入文件
    void write(const Scene& scene, const std::string& path) const;

    // renderToString —— 将场景渲染为 SVG 字符串（用于测试和调试）
    std::string renderToString(const Scene& scene) const;
};

}  // namespace drawlang
