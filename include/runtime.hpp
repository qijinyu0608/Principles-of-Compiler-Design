#pragma once

#include <string>
#include <vector>

#include "ast.hpp"

namespace drawlang {

// ===== 语义检查结果 =====

// 语义错误信息，包含阶段、描述和位置。
struct Diagnostic {
    std::string stage;
    std::string message;
    SourceLocation location;
};

// ===== 绘图运行时数据 =====

// RGB 颜色。
struct Color {
    int red = 0;
    int green = 0;
    int blue = 0;
};

// SVG 使用的二维仿射变换矩阵：a-f 对应 SVG matrix(a b c d e f)。
struct Matrix {
    double a = 1.0;
    double b = 0.0;
    double c = 0.0;
    double d = 1.0;
    double e = 0.0;
    double f = 0.0;

    // 常用矩阵构造函数。
    static Matrix identity();
    static Matrix translation(double dx, double dy);
    static Matrix scale(double sx, double sy);
    static Matrix rotationDegrees(double degrees);

    // 输出 SVG matrix(...) 字符串。
    std::string toSvg() const;
};

// 矩阵相乘，用于叠加变换。
Matrix multiply(const Matrix& left, const Matrix& right);

// ===== 解释执行结果 =====

// 一条最终绘图命令。
struct DrawCommand {
    ShapeKind kind = ShapeKind::Line;
    std::vector<double> args;
    Color color;
    Matrix transform;
};

// 解释执行后的画布场景。
struct Scene {
    int width = 800;
    int height = 600;
    std::vector<DrawCommand> commands;
};

// ===== 语义分析、解释执行和 SVG 输出 =====

// 语义分析器：只检查，不生成图形。
class SemanticAnalyzer {
public:
    std::vector<Diagnostic> check(const Program& program);
};

// 解释器：把 AST 转成 Scene。
class Interpreter {
public:
    Scene execute(const Program& program) const;
};

// SVG 渲染器：把 Scene 写成文件或字符串。
class SvgRenderer {
public:
    void write(const Scene& scene, const std::string& path) const;
    std::string renderToString(const Scene& scene) const;
};

}  // namespace drawlang
