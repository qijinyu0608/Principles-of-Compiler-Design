#pragma once

#include <string>
#include <vector>

#include "ast.hpp"

namespace drawlang {

struct Diagnostic {
    std::string stage;
    std::string message;
    SourceLocation location;
};

struct Color {
    int red = 0;
    int green = 0;
    int blue = 0;
};

struct Matrix {
    double a = 1.0;
    double b = 0.0;
    double c = 0.0;
    double d = 1.0;
    double e = 0.0;
    double f = 0.0;

    static Matrix identity();
    static Matrix translation(double dx, double dy);
    static Matrix scale(double sx, double sy);
    static Matrix rotationDegrees(double degrees);

    std::string toSvg() const;
};

Matrix multiply(const Matrix& left, const Matrix& right);

struct DrawCommand {
    ShapeKind kind = ShapeKind::Line;
    std::vector<double> args;
    Color color;
    Matrix transform;
};

struct Scene {
    int width = 800;
    int height = 600;
    std::vector<DrawCommand> commands;
};

class SemanticAnalyzer {
public:
    std::vector<Diagnostic> check(const Program& program);
};

class Interpreter {
public:
    Scene execute(const Program& program) const;
};

class SvgRenderer {
public:
    void write(const Scene& scene, const std::string& path) const;
    std::string renderToString(const Scene& scene) const;
};

}  // namespace drawlang
