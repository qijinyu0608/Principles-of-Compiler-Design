// 本文件集中实现绘图语言解释器的共享核心：
// 1. AST 和 token 的文本输出，便于展示词法/语法分析结果；
// 2. 手写前端与 Flex/Bison 前端的统一分发入口；
// 3. 语义检查，包括变量、表达式、颜色、图形参数和变换栈；
// 4. 解释执行，将合法 AST 转成绘图场景；
// 5. 矩阵变换和 SVG 渲染。
#include "frontend.hpp"
#include "runtime.hpp"

#include <cmath>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <stdexcept>
#include <unordered_map>
#include <utility>

using namespace std;

namespace drawlang {
namespace {

// 生成缩进空格，供 AST dump 使用。
string indentText(int indent) {
    return string(indent, ' ');
}

// 统一输出表达式参数列表。
string dumpExpressionList(const vector<ExprPtr>& args, int indent) {
    ostringstream out;
    for (const auto& arg : args) {
        out << arg->dump(indent + 2) << "\n";
    }
    return out.str();
}

// 表达式求值结果，ok 表示是否可继续检查。
struct EvalResult {
    double value = 0.0;
    bool ok = true;
};

// 内部语义检查器，保存变量表和变换栈深度。
class SemanticChecker {
public:
    // 顺序检查每条语句。
    vector<Diagnostic> run(const Program& program) {
        for (const auto& stmt : program.statements) {
            checkStmt(*stmt);
        }
        return diagnostics;
    }

private:
    unordered_map<string, double> variables;
    vector<Diagnostic> diagnostics;
    int transform_stack_depth = 1;

    // 记录一条语义错误。
    void addDiagnostic(const string& message, SourceLocation location) {
        diagnostics.push_back({"semantic", message, location});
    }

    // 尝试在语义阶段计算表达式。
    EvalResult eval(const Expr& expr) {
        if (const auto* number = dynamic_cast<const NumberExpr*>(&expr)) {
            return {number->value, isfinite(number->value)};
        }
        if (const auto* variable = dynamic_cast<const VariableExpr*>(&expr)) {
            const auto it = variables.find(variable->name);
            if (it == variables.end()) {
                addDiagnostic("undefined variable: " + variable->name, expr.location);
                return {0.0, false};
            }
            return {it->second, true};
        }
        if (const auto* unary = dynamic_cast<const UnaryExpr*>(&expr)) {
            const auto operand = eval(*unary->operand);
            if (!operand.ok) {
                return {0.0, false};
            }
            if (unary->op == TokenKind::Minus) {
                return {-operand.value, isfinite(-operand.value)};
            }
            return {operand.value, operand.ok};
        }
        if (const auto* binary = dynamic_cast<const BinaryExpr*>(&expr)) {
            const auto left = eval(*binary->left);
            const auto right = eval(*binary->right);
            if (!left.ok || !right.ok) {
                return {0.0, false};
            }

            double value = 0.0;
            switch (binary->op) {
                case TokenKind::Plus: value = left.value + right.value; break;
                case TokenKind::Minus: value = left.value - right.value; break;
                case TokenKind::Star: value = left.value * right.value; break;
                case TokenKind::Slash:
                    if (abs(right.value) < 1e-12) {
                        addDiagnostic("division by zero", binary->right->location);
                        return {0.0, false};
                    }
                    value = left.value / right.value;
                    break;
                case TokenKind::Caret: value = pow(left.value, right.value); break;
                default:
                    addDiagnostic("unsupported operator in semantic evaluation", expr.location);
                    return {0.0, false};
            }
            if (!isfinite(value)) {
                addDiagnostic("expression result is not finite", expr.location);
                return {0.0, false};
            }
            return {value, true};
        }

        addDiagnostic("unknown expression node", expr.location);
        return {0.0, false};
    }

    // 批量计算参数，便于检查图形/变换。
    vector<EvalResult> evalArguments(const vector<ExprPtr>& args) {
        vector<EvalResult> results;
        results.reserve(args.size());
        for (const auto& arg : args) {
            results.push_back(eval(*arg));
        }
        return results;
    }

    // 检查图形参数数量和取值范围。
    void checkShape(const ShapeStmt& stmt) {
        const auto values = evalArguments(stmt.args);
        for (const auto& result : values) {
            if (!result.ok) {
                return;
            }
        }

        switch (stmt.kind) {
            case ShapeKind::Line:
                if (stmt.args.size() != 4) {
                    addDiagnostic("LINE expects 4 arguments", stmt.location);
                }
                break;
            case ShapeKind::Rect:
                if (stmt.args.size() != 4) {
                    addDiagnostic("RECT expects 4 arguments", stmt.location);
                    break;
                }
                if (values[2].value <= 0.0 || values[3].value <= 0.0) {
                    addDiagnostic("RECT width and height must be positive", stmt.location);
                }
                break;
            case ShapeKind::Circle:
                if (stmt.args.size() != 3) {
                    addDiagnostic("CIRCLE expects 3 arguments", stmt.location);
                    break;
                }
                if (values[2].value <= 0.0) {
                    addDiagnostic("CIRCLE radius must be positive", stmt.location);
                }
                break;
            case ShapeKind::Ellipse:
                if (stmt.args.size() != 4) {
                    addDiagnostic("ELLIPSE expects 4 arguments", stmt.location);
                    break;
                }
                if (values[2].value <= 0.0 || values[3].value <= 0.0) {
                    addDiagnostic("ELLIPSE radii must be positive", stmt.location);
                }
                break;
            case ShapeKind::Polygon:
                if (stmt.args.size() < 6) {
                    addDiagnostic("POLYGON needs at least 3 points", stmt.location);
                }
                if (stmt.args.size() % 2 != 0) {
                    addDiagnostic("POLYGON expects an even number of coordinates", stmt.location);
                }
                break;
        }
    }

    // 检查变换参数数量和有效性。
    void checkTransform(const TransformStmt& stmt) {
        const auto values = evalArguments(stmt.args);
        for (const auto& result : values) {
            if (!result.ok) {
                return;
            }
        }

        switch (stmt.kind) {
            case TransformKind::Translate:
                if (stmt.args.size() != 2) {
                    addDiagnostic("TRANSLATE expects 2 arguments", stmt.location);
                }
                break;
            case TransformKind::Rotate:
                if (stmt.args.size() != 1) {
                    addDiagnostic("ROTATE expects 1 argument", stmt.location);
                }
                break;
            case TransformKind::Scale:
                if (stmt.args.size() != 2) {
                    addDiagnostic("SCALE expects 2 arguments", stmt.location);
                } else if (abs(values[0].value) < 1e-12 || abs(values[1].value) < 1e-12) {
                    addDiagnostic("SCALE factors must be non-zero", stmt.location);
                }
                break;
        }
    }

    // 按具体语句类型执行语义检查。
    void checkStmt(const Stmt& stmt) {
        if (const auto* let_stmt = dynamic_cast<const LetStmt*>(&stmt)) {
            const auto value = eval(*let_stmt->value);
            if (value.ok) {
                variables[let_stmt->name] = value.value;
            }
            return;
        }
        if (const auto* color_stmt = dynamic_cast<const SetColorStmt*>(&stmt)) {
            const auto red = eval(*color_stmt->red);
            const auto green = eval(*color_stmt->green);
            const auto blue = eval(*color_stmt->blue);
            if (!red.ok || !green.ok || !blue.ok) {
                return;
            }
            const double color_values[] = {red.value, green.value, blue.value};
            for (double value : color_values) {
                if (value < 0.0 || value > 255.0) {
                    addDiagnostic("SET_COLOR values must be in [0, 255]", stmt.location);
                    break;
                }
            }
            return;
        }
        if (const auto* shape_stmt = dynamic_cast<const ShapeStmt*>(&stmt)) {
            checkShape(*shape_stmt);
            return;
        }
        if (const auto* transform_stmt = dynamic_cast<const TransformStmt*>(&stmt)) {
            checkTransform(*transform_stmt);
            return;
        }
        if (dynamic_cast<const PushStmt*>(&stmt)) {
            transform_stack_depth += 1;
            return;
        }
        if (dynamic_cast<const PopStmt*>(&stmt)) {
            transform_stack_depth -= 1;
            if (transform_stack_depth <= 0) {
                addDiagnostic("POP would underflow the transform stack", stmt.location);
                transform_stack_depth = 1;
            }
        }
    }
};

// 运行期表达式求值，语义检查通过后再调用。
double evalExpr(const Expr& expr, const unordered_map<string, double>& variables) {
    if (const auto* number = dynamic_cast<const NumberExpr*>(&expr)) {
        return number->value;
    }
    if (const auto* variable = dynamic_cast<const VariableExpr*>(&expr)) {
        const auto it = variables.find(variable->name);
        if (it == variables.end()) {
            throw runtime_error("undefined variable during execution: " + variable->name);
        }
        return it->second;
    }
    if (const auto* unary = dynamic_cast<const UnaryExpr*>(&expr)) {
        const double operand = evalExpr(*unary->operand, variables);
        if (unary->op == TokenKind::Minus) {
            return -operand;
        }
        return operand;
    }
    if (const auto* binary = dynamic_cast<const BinaryExpr*>(&expr)) {
        const double left = evalExpr(*binary->left, variables);
        const double right = evalExpr(*binary->right, variables);
        switch (binary->op) {
            case TokenKind::Plus: return left + right;
            case TokenKind::Minus: return left - right;
            case TokenKind::Star: return left * right;
            case TokenKind::Slash: return left / right;
            case TokenKind::Caret: return pow(left, right);
            default: break;
        }
    }
    throw runtime_error("unsupported expression during execution");
}

// 运行期批量计算语句参数。
vector<double> evalRuntimeArgs(const vector<ExprPtr>& args, const unordered_map<string, double>& variables) {
    vector<double> values;
    values.reserve(args.size());
    for (const auto& arg : args) {
        values.push_back(evalExpr(*arg, variables));
    }
    return values;
}

// 将 SET_COLOR 表达式求值并转成整数 RGB。
Color toColor(const SetColorStmt& stmt, const unordered_map<string, double>& variables) {
    const int red = static_cast<int>(lround(evalExpr(*stmt.red, variables)));
    const int green = static_cast<int>(lround(evalExpr(*stmt.green, variables)));
    const int blue = static_cast<int>(lround(evalExpr(*stmt.blue, variables)));
    return {red, green, blue};
}

// 生成 SVG 颜色字符串。
string colorToSvg(const Color& color) {
    return "rgb(" + to_string(color.red) + "," + to_string(color.green) + "," + to_string(color.blue) + ")";
}

// 把一条绘图命令渲染成 SVG 元素。
string renderCommand(const DrawCommand& command) {
    const string color = colorToSvg(command.color);
    const string transform = command.transform.toSvg();

    ostringstream out;
    switch (command.kind) {
        case ShapeKind::Line:
            out << "<line x1=\"" << command.args[0] << "\" y1=\"" << command.args[1]
                << "\" x2=\"" << command.args[2] << "\" y2=\"" << command.args[3]
                << "\" stroke=\"" << color << "\" fill=\"none\" transform=\"" << transform << "\" />";
            break;
        case ShapeKind::Rect:
            out << "<rect x=\"" << command.args[0] << "\" y=\"" << command.args[1]
                << "\" width=\"" << command.args[2] << "\" height=\"" << command.args[3]
                << "\" stroke=\"" << color << "\" fill=\"none\" transform=\"" << transform << "\" />";
            break;
        case ShapeKind::Circle:
            out << "<circle cx=\"" << command.args[0] << "\" cy=\"" << command.args[1]
                << "\" r=\"" << command.args[2] << "\" stroke=\"" << color
                << "\" fill=\"none\" transform=\"" << transform << "\" />";
            break;
        case ShapeKind::Ellipse:
            out << "<ellipse cx=\"" << command.args[0] << "\" cy=\"" << command.args[1]
                << "\" rx=\"" << command.args[2] << "\" ry=\"" << command.args[3]
                << "\" stroke=\"" << color << "\" fill=\"none\" transform=\"" << transform << "\" />";
            break;
        case ShapeKind::Polygon:
            out << "<polygon points=\"";
            for (size_t i = 0; i + 1 < command.args.size(); i += 2) {
                if (i > 0) {
                    out << " ";
                }
                out << command.args[i] << "," << command.args[i + 1];
            }
            out << "\" stroke=\"" << color << "\" fill=\"none\" transform=\"" << transform << "\" />";
            break;
    }
    return out.str();
}

}  // namespace

// 数字表达式节点构造。
NumberExpr::NumberExpr(double value_in, SourceLocation loc) : Expr(loc), value(value_in) {}

// 输出数字表达式。
string NumberExpr::dump(int indent) const {
    ostringstream out;
    out << indentText(indent) << "Number(" << value << ")";
    return out.str();
}

// 变量表达式节点构造。
VariableExpr::VariableExpr(string name_in, SourceLocation loc) : Expr(loc), name(std::move(name_in)) {}

// 输出变量表达式。
string VariableExpr::dump(int indent) const {
    return indentText(indent) + "Variable(" + name + ")";
}

// 一元表达式节点构造。
UnaryExpr::UnaryExpr(TokenKind op_in, ExprPtr operand_in, SourceLocation loc)
    : Expr(loc), op(op_in), operand(std::move(operand_in)) {}

// 输出一元表达式。
string UnaryExpr::dump(int indent) const {
    ostringstream out;
    out << indentText(indent) << "Unary(" << tokenKindName(op) << ")\n";
    out << operand->dump(indent + 2);
    return out.str();
}

// 二元表达式节点构造。
BinaryExpr::BinaryExpr(TokenKind op_in, ExprPtr left_in, ExprPtr right_in, SourceLocation loc)
    : Expr(loc), op(op_in), left(std::move(left_in)), right(std::move(right_in)) {}

// 输出二元表达式。
string BinaryExpr::dump(int indent) const {
    ostringstream out;
    out << indentText(indent) << "Binary(" << tokenKindName(op) << ")\n";
    out << left->dump(indent + 2) << "\n";
    out << right->dump(indent + 2);
    return out.str();
}

// LET 语句节点构造。
LetStmt::LetStmt(string name_in, ExprPtr value_in, SourceLocation loc)
    : Stmt(loc), name(std::move(name_in)), value(std::move(value_in)) {}

// 输出 LET 语句。
string LetStmt::dump(int indent) const {
    ostringstream out;
    out << indentText(indent) << "Let(" << name << ")\n";
    out << value->dump(indent + 2);
    return out.str();
}

// SET_COLOR 语句节点构造。
SetColorStmt::SetColorStmt(ExprPtr red_in, ExprPtr green_in, ExprPtr blue_in, SourceLocation loc)
    : Stmt(loc), red(std::move(red_in)), green(std::move(green_in)), blue(std::move(blue_in)) {}

// 输出 SET_COLOR 语句。
string SetColorStmt::dump(int indent) const {
    ostringstream out;
    out << indentText(indent) << "SetColor\n";
    out << red->dump(indent + 2) << "\n";
    out << green->dump(indent + 2) << "\n";
    out << blue->dump(indent + 2);
    return out.str();
}

// 图形语句节点构造。
ShapeStmt::ShapeStmt(ShapeKind kind_in, vector<ExprPtr> args_in, SourceLocation loc)
    : Stmt(loc), kind(kind_in), args(std::move(args_in)) {}

// 输出图形语句。
string ShapeStmt::dump(int indent) const {
    ostringstream out;
    out << indentText(indent) << "Shape(" << shapeKindName(kind) << ")";
    if (!args.empty()) {
        out << "\n" << dumpExpressionList(args, indent);
    }
    return out.str();
}

// 变换语句节点构造。
TransformStmt::TransformStmt(TransformKind kind_in, vector<ExprPtr> args_in, SourceLocation loc)
    : Stmt(loc), kind(kind_in), args(std::move(args_in)) {}

// 输出变换语句。
string TransformStmt::dump(int indent) const {
    ostringstream out;
    out << indentText(indent) << "Transform(" << transformKindName(kind) << ")";
    if (!args.empty()) {
        out << "\n" << dumpExpressionList(args, indent);
    }
    return out.str();
}

// PUSH 语句节点构造。
PushStmt::PushStmt(SourceLocation loc) : Stmt(loc) {}

// 输出 PUSH 语句。
string PushStmt::dump(int indent) const {
    return indentText(indent) + "Push";
}

// POP 语句节点构造。
PopStmt::PopStmt(SourceLocation loc) : Stmt(loc) {}

// 输出 POP 语句。
string PopStmt::dump(int indent) const {
    return indentText(indent) + "Pop";
}

// 输出整棵 AST。
string Program::dump() const {
    ostringstream out;
    out << "Program\n";
    for (const auto& stmt : statements) {
        out << stmt->dump(2) << "\n";
    }
    return out.str();
}

// 图形枚举转名称。
string shapeKindName(ShapeKind kind) {
    switch (kind) {
        case ShapeKind::Line: return "LINE";
        case ShapeKind::Rect: return "RECT";
        case ShapeKind::Circle: return "CIRCLE";
        case ShapeKind::Ellipse: return "ELLIPSE";
        case ShapeKind::Polygon: return "POLYGON";
    }
    return "UNKNOWN_SHAPE";
}

// 变换枚举转名称。
string transformKindName(TransformKind kind) {
    switch (kind) {
        case TransformKind::Translate: return "TRANSLATE";
        case TransformKind::Rotate: return "ROTATE";
        case TransformKind::Scale: return "SCALE";
    }
    return "UNKNOWN_TRANSFORM";
}

// token 枚举转名称。
string tokenKindName(TokenKind kind) {
    switch (kind) {
        case TokenKind::End: return "END";
        case TokenKind::Identifier: return "IDENTIFIER";
        case TokenKind::Number: return "NUMBER";
        case TokenKind::Let: return "LET";
        case TokenKind::SetColor: return "SET_COLOR";
        case TokenKind::Line: return "LINE";
        case TokenKind::Rect: return "RECT";
        case TokenKind::Circle: return "CIRCLE";
        case TokenKind::Ellipse: return "ELLIPSE";
        case TokenKind::Polygon: return "POLYGON";
        case TokenKind::Translate: return "TRANSLATE";
        case TokenKind::Rotate: return "ROTATE";
        case TokenKind::Scale: return "SCALE";
        case TokenKind::Push: return "PUSH";
        case TokenKind::Pop: return "POP";
        case TokenKind::LParen: return "LPAREN";
        case TokenKind::RParen: return "RPAREN";
        case TokenKind::Comma: return "COMMA";
        case TokenKind::Semicolon: return "SEMICOLON";
        case TokenKind::Assign: return "ASSIGN";
        case TokenKind::Plus: return "PLUS";
        case TokenKind::Minus: return "MINUS";
        case TokenKind::Star: return "STAR";
        case TokenKind::Slash: return "SLASH";
        case TokenKind::Caret: return "CARET";
    }
    return "UNKNOWN";
}

// 格式化 token 序列，用于 --dump-tokens 和测试对比。
string formatTokens(const vector<Token>& tokens) {
    ostringstream out;
    out << fixed << setprecision(6);
    for (const auto& token : tokens) {
        out << tokenKindName(token.kind)
            << "|" << token.lexeme
            << "|" << token.location.line
            << "|" << token.location.column;
        if (token.kind == TokenKind::Number) {
            out << "|" << token.number_value;
        }
        out << "\n";
    }
    return out.str();
}

// 构造带位置的解析错误。
ParseError::ParseError(string message, SourceLocation location_in)
    : runtime_error(std::move(message)), location(location_in) {}

// 解析命令行传入的前端模式。
FrontendMode parseFrontendMode(const string& mode) {
    if (mode == "manual") {
        return FrontendMode::Manual;
    }
    if (mode == "bison") {
        return FrontendMode::Bison;
    }
    throw invalid_argument("unsupported mode: " + mode);
}

// 前端模式转字符串。
string frontendModeName(FrontendMode mode) {
    return mode == FrontendMode::Manual ? "manual" : "bison";
}

// 按模式选择语法分析入口。
Program parseFile(FrontendMode mode, const string& path) {
    return mode == FrontendMode::Manual ? parseManualFile(path) : parseBisonFile(path);
}

// 按模式选择词法分析入口。
vector<Token> tokenizeFile(FrontendMode mode, const string& path) {
    return mode == FrontendMode::Manual ? tokenizeManualFile(path) : tokenizeFlexFile(path);
}

// 对外语义检查入口。
vector<Diagnostic> SemanticAnalyzer::check(const Program& program) {
    return SemanticChecker().run(program);
}

// 单位矩阵。
Matrix Matrix::identity() {
    return {};
}

// 平移矩阵。
Matrix Matrix::translation(double dx, double dy) {
    Matrix matrix;
    matrix.e = dx;
    matrix.f = dy;
    return matrix;
}

// 缩放矩阵。
Matrix Matrix::scale(double sx, double sy) {
    Matrix matrix;
    matrix.a = sx;
    matrix.d = sy;
    return matrix;
}

// 旋转矩阵，角度单位为度。
Matrix Matrix::rotationDegrees(double degrees) {
    const double radians = degrees * M_PI / 180.0;
    Matrix matrix;
    matrix.a = cos(radians);
    matrix.b = sin(radians);
    matrix.c = -sin(radians);
    matrix.d = cos(radians);
    return matrix;
}

// 输出 SVG matrix(...)。
string Matrix::toSvg() const {
    return "matrix(" + to_string(a) + " " + to_string(b) + " " + to_string(c) + " " +
           to_string(d) + " " + to_string(e) + " " + to_string(f) + ")";
}

// 二维仿射矩阵乘法。
Matrix multiply(const Matrix& left, const Matrix& right) {
    Matrix result;
    result.a = left.a * right.a + left.c * right.b;
    result.b = left.b * right.a + left.d * right.b;
    result.c = left.a * right.c + left.c * right.d;
    result.d = left.b * right.c + left.d * right.d;
    result.e = left.a * right.e + left.c * right.f + left.e;
    result.f = left.b * right.e + left.d * right.f + left.f;
    return result;
}

// 解释执行 AST，生成绘图场景。
Scene Interpreter::execute(const Program& program) const {
    Scene scene;
    unordered_map<string, double> variables;
    Color current_color{0, 0, 0};
    Matrix current_transform = Matrix::identity();
    vector<Matrix> transform_stack;
    transform_stack.push_back(current_transform);

    for (const auto& stmt_ptr : program.statements) {
        const Stmt& stmt = *stmt_ptr;
        if (const auto* let_stmt = dynamic_cast<const LetStmt*>(&stmt)) {
            variables[let_stmt->name] = evalExpr(*let_stmt->value, variables);
            continue;
        }
        if (const auto* color_stmt = dynamic_cast<const SetColorStmt*>(&stmt)) {
            current_color = toColor(*color_stmt, variables);
            continue;
        }
        if (const auto* shape_stmt = dynamic_cast<const ShapeStmt*>(&stmt)) {
            scene.commands.push_back({
                shape_stmt->kind,
                evalRuntimeArgs(shape_stmt->args, variables),
                current_color,
                current_transform,
            });
            continue;
        }
        if (const auto* transform_stmt = dynamic_cast<const TransformStmt*>(&stmt)) {
            const auto values = evalRuntimeArgs(transform_stmt->args, variables);
            Matrix delta = Matrix::identity();
            switch (transform_stmt->kind) {
                case TransformKind::Translate:
                    delta = Matrix::translation(values[0], values[1]);
                    break;
                case TransformKind::Rotate:
                    delta = Matrix::rotationDegrees(values[0]);
                    break;
                case TransformKind::Scale:
                    delta = Matrix::scale(values[0], values[1]);
                    break;
            }
            current_transform = multiply(delta, current_transform);
            transform_stack.back() = current_transform;
            continue;
        }
        if (dynamic_cast<const PushStmt*>(&stmt)) {
            transform_stack.push_back(current_transform);
            continue;
        }
        if (dynamic_cast<const PopStmt*>(&stmt)) {
            if (transform_stack.size() > 1) {
                transform_stack.pop_back();
                current_transform = transform_stack.back();
            }
        }
    }

    return scene;
}

// 将场景渲染为 SVG 文本。
string SvgRenderer::renderToString(const Scene& scene) const {
    ostringstream out;
    out << "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"" << scene.width
        << "\" height=\"" << scene.height << "\" viewBox=\"0 0 " << scene.width << " " << scene.height << "\">\n";
    for (const auto& command : scene.commands) {
        out << "  " << renderCommand(command) << "\n";
    }
    out << "</svg>\n";
    return out.str();
}

// 将 SVG 文本写入文件。
void SvgRenderer::write(const Scene& scene, const string& path) const {
    ofstream out(path);
    if (!out) {
        throw runtime_error("failed to open output file: " + path);
    }
    out << renderToString(scene);
}

}  // namespace drawlang
