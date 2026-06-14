// ============================================================================
// core.cpp — DrawLang 解释器的共享核心实现
// ============================================================================
//
// 本文件集中实现了从 AST 到 SVG 输出的完整后端流水线，分为五大模块：
//
//   1. AST 节点的 dump() 方法 —— 树形文本输出（供 --dump-ast 使用）
//   2. 前端统一分发入口 —— parseFile/tokenizeFile 按模式分派
//   3. 语义检查器（SemanticChecker）—— 变量、表达式、颜色、图形参数、变换栈
//   4. 解释执行器（Interpreter）—— AST → Scene（绘图命令列表）
//   5. SVG 渲染器 —— Scene → SVG XML 文本并写入文件
//
// 以及公共工具：Matrix 运算、枚举转字符串、颜色处理等。
// ============================================================================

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

// ============================================================================
// 通用工具函数
// ============================================================================

// indentText —— 生成指定数量的缩进空格（AST dump 时使用）
// indent=0 产生空串，indent=2 产生 "  "，每嵌套一层 +2
string indentText(int indent) {
    return string(indent, ' ');  // 直接构造 indent 个空格
}

// dumpExpressionList —— 输出表达式参数列表（用于 Shape/Transform 的 dump）
string dumpExpressionList(const vector<ExprPtr>& args, int indent) {
    ostringstream out;  // 拼接所有参数表达式的 dump 文本
    for (const auto& arg : args) {
        out << arg->dump(indent + 2) << "\n";  // 参数作为子节点，多缩进一级
    }
    return out.str();  // 返回带换行的参数列表文本
}

// ============================================================================
// EvalResult —— 语义阶段表达式求值的返回值
// ============================================================================
// ok=true  表示表达式可以正常求值
// ok=false 表示求值过程中遇到了语义错误（变量未定义、除零等）
struct EvalResult {
    double value = 0.0;
    bool ok = true;
};

// ============================================================================
// SemanticChecker —— 内部语义检查器
// ============================================================================
//
// 遍历 AST，在不执行程序的情况下静态检查语义合法性。
// 检查内容包括：
//   1. 变量未定义引用
//   2. 表达式除零、无穷大
//   3. 颜色分量范围 [0, 255]
//   4. 图形参数数量和取值范围（半径>0、点数≥3 等）
//   5. 变换栈的 PUSH/POP 平衡
//
// 设计要点：
//   - 维护一个变量表（unordered_map<string, double>），
//     遇到 LET 语句时记录变量 → 常数值的映射
//   - 语义阶段尝试对表达式求值（eval），
//     如果求值中途失败则标记 ok=false 并跳过后续检查
//   - 变换栈深度用整数计数器模拟，PUSH +1，POP -1
// ============================================================================
class SemanticChecker {
public:
    // run —— 入口：顺序检查每条语句
    vector<Diagnostic> run(const Program& program) {
        for (const auto& stmt : program.statements) {
            checkStmt(*stmt);
        }
        return diagnostics;
    }

private:
    // 变量表：变量名 → 语义阶段的常量值
    // 注意：只支持常量绑定（LET 右侧在语义阶段就能求值）
    unordered_map<string, double> variables;

    // 收集到的诊断信息列表
    vector<Diagnostic> diagnostics;

    // 变换栈深度计数器，初始为 1（表示根层级）
    int transform_stack_depth = 1;

    // ★【语义错误收集函数】addDiagnostic —— 所有语义错误的统一入口
    // 不抛异常，收集到 diagnostics 列表，一次报出所有问题
    // 被 eval()、checkShape()、checkColorValues()、checkText()、checkTransform()、checkStmt() 调用
    void addDiagnostic(const string& message, SourceLocation location) {
        diagnostics.push_back({"semantic", message, location});  // 暂存，由 main.cpp 的 printDiagnostics 统一输出
    }

    // ================================================================
    // ★【语义错误检查函数】eval —— 表达式求值 + 错误检测
    // ================================================================
    // 使用 dynamic_cast 判断表达式节点类型，然后递归求值。
    // 如果求值过程中遇到语义错误（变量未定义、除零等），
    // 设置 EvalResult::ok=false，后续检查可据此跳过。
    // 检测：未定义变量、除零、结果非有限（NaN/∞）
    //
    // 注意：这里的求值结果只用于静态检查（如颜色范围、半径正负），
    // 不用于实际的图形渲染。实际渲染时 Interpreter 会重新求值。
    EvalResult eval(const Expr& expr) {
        // ---- 数字字面量：直接返回值 ----
        if (const auto* number = dynamic_cast<const NumberExpr*>(&expr)) {
            return {number->value, isfinite(number->value)};
        }
        // ---- 变量引用：从变量表中查找 ----
        if (const auto* variable = dynamic_cast<const VariableExpr*>(&expr)) {
            const auto it = variables.find(variable->name);
            if (it == variables.end()) {
                addDiagnostic("undefined variable: " + variable->name, expr.location);  // 【语义错误】变量未定义（从未 LET 赋值）
                return {0.0, false};
            }
            return {it->second, true};
        }
        // ---- 一元表达式（目前只有负号）----
        if (const auto* unary = dynamic_cast<const UnaryExpr*>(&expr)) {
            const auto operand = eval(*unary->operand);
            if (!operand.ok) return {0.0, false};
            if (unary->op == TokenKind::Minus) {
                return {-operand.value, isfinite(-operand.value)};
            }
            return {operand.value, operand.ok};
        }
        // ---- 二元表达式（加减乘除乘方）----
        if (const auto* binary = dynamic_cast<const BinaryExpr*>(&expr)) {
            const auto left = eval(*binary->left);
            const auto right = eval(*binary->right);
            if (!left.ok || !right.ok) return {0.0, false};

            double value = 0.0;
            switch (binary->op) {
                case TokenKind::Plus:  value = left.value + right.value; break;
                case TokenKind::Minus: value = left.value - right.value; break;
                case TokenKind::Star:  value = left.value * right.value; break;
                case TokenKind::Slash:
                    // 除零检查：|右操作数| < 1e-12 视为零
                    if (abs(right.value) < 1e-12) {
                        addDiagnostic("division by zero", binary->right->location);  // 【语义错误】除数为零
                        return {0.0, false};
                    }
                    value = left.value / right.value;
                    break;
                case TokenKind::Caret: value = pow(left.value, right.value); break;
                default:
                    addDiagnostic("unsupported operator in semantic evaluation", expr.location);
                    return {0.0, false};
            }
            // 结果必须是有限值（排除 NaN 和 ±∞）
            if (!isfinite(value)) {
                addDiagnostic("expression result is not finite", expr.location);  // 【语义错误】表达式结果为 NaN 或无穷大
                return {0.0, false};
            }
            return {value, true};
        }

        addDiagnostic("unknown expression node", expr.location);  // 【语义错误】未知的表达式节点类型（不应出现）
        return {0.0, false};
    }

    // evalArguments —— 批量计算参数列表，便于检查图形/变换语句
    vector<EvalResult> evalArguments(const vector<ExprPtr>& args) {
        vector<EvalResult> results;
        results.reserve(args.size());
        for (const auto& arg : args) {
            results.push_back(eval(*arg));
        }
        return results;
    }

    // ================================================================
    // ★【语义错误检查函数】checkShape —— 图形参数个数和取值范围的检测
    // ================================================================
    // 各类图形的规则：
    //   Line:      4 个参数
    //   Rect:      4 个参数，宽高 > 0
    //   RoundRect: 6 个参数，宽高 > 0，圆角半径 ≥ 0
    //   Circle:    3 个参数，半径 > 0
    //   Ellipse:   4 个参数，两个半径 > 0
    //   Polygon:   至少 6 个参数（≥3 对坐标），且为偶数个
    //   Arc:       5 个参数，半径 > 0，起始角≠终止角
    //   Bezier:    8 个参数（3阶贝塞尔曲线）
    //   Star:      5 个参数，两个半径 > 0，点数 ≥ 3 且为整数
    void checkShape(const ShapeStmt& stmt) {
        const auto values = evalArguments(stmt.args);
        for (const auto& result : values) {
            if (!result.ok) return;  // 有参数求值失败则跳过后续检查
        }

        switch (stmt.kind) {
            case ShapeKind::Line:
                if (stmt.args.size() != 4)
                    addDiagnostic("LINE expects 4 arguments", stmt.location);
                break;
            case ShapeKind::Rect:
                if (stmt.args.size() != 4) {
                    addDiagnostic("RECT expects 4 arguments", stmt.location);
                    break;
                }
                if (values[2].value <= 0.0 || values[3].value <= 0.0)
                    addDiagnostic("RECT width and height must be positive", stmt.location);
                break;
            case ShapeKind::RoundRect:
                if (stmt.args.size() != 6) {
                    addDiagnostic("ROUND_RECT expects 6 arguments", stmt.location);
                    break;
                }
                if (values[2].value <= 0.0 || values[3].value <= 0.0)
                    addDiagnostic("ROUND_RECT width and height must be positive", stmt.location);
                if (values[4].value < 0.0 || values[5].value < 0.0)
                    addDiagnostic("ROUND_RECT corner radii must be non-negative", stmt.location);
                break;
            case ShapeKind::Circle:
                if (stmt.args.size() != 3) {
                    addDiagnostic("CIRCLE expects 3 arguments", stmt.location);
                    break;
                }
                if (values[2].value <= 0.0)
                    addDiagnostic("CIRCLE radius must be positive", stmt.location);
                break;
            case ShapeKind::Ellipse:
                if (stmt.args.size() != 4) {
                    addDiagnostic("ELLIPSE expects 4 arguments", stmt.location);
                    break;
                }
                if (values[2].value <= 0.0 || values[3].value <= 0.0)
                    addDiagnostic("ELLIPSE radii must be positive", stmt.location);
                break;
            case ShapeKind::Polygon:
                if (stmt.args.size() < 6)
                    addDiagnostic("POLYGON needs at least 3 points", stmt.location);
                if (stmt.args.size() % 2 != 0)
                    addDiagnostic("POLYGON expects an even number of coordinates", stmt.location);
                break;
            case ShapeKind::Arc:
                if (stmt.args.size() != 5) {
                    addDiagnostic("ARC expects 5 arguments", stmt.location);
                    break;
                }
                if (values[2].value <= 0.0)
                    addDiagnostic("ARC radius must be positive", stmt.location);
                if (abs(values[3].value - values[4].value) < 1e-12)
                    addDiagnostic("ARC startAngle and endAngle must be different", stmt.location);
                break;
            case ShapeKind::Bezier:
                if (stmt.args.size() != 8)
                    addDiagnostic("BEZIER expects 8 arguments", stmt.location);
                break;
            case ShapeKind::Star:
                if (stmt.args.size() != 5) {
                    addDiagnostic("STAR expects 5 arguments", stmt.location);
                    break;
                }
                if (values[2].value <= 0.0 || values[3].value <= 0.0)
                    addDiagnostic("STAR radii must be positive", stmt.location);
                // 点数必须 ≥ 3 且为整数（lround 取整后对比）
                if (values[4].value < 3.0 || abs(values[4].value - lround(values[4].value)) > 1e-12)
                    addDiagnostic("STAR points must be an integer at least 3", stmt.location);
                break;
            case ShapeKind::Text:
                // TEXT 不由 ShapeStmt 表示，应由 TextStmt 处理
                addDiagnostic("TEXT must be represented by TextStmt", stmt.location);
                break;
        }
    }

    // ★【语义错误检查函数】checkText —— 文字语句参数个数和字号取值的检测
    void checkText(const TextStmt& stmt) {
        const auto values = evalArguments(stmt.args);
        for (const auto& result : values) {
            if (!result.ok) return;
        }
        if (stmt.args.size() != 3) {
            addDiagnostic("TEXT expects 3 numeric arguments and 1 string", stmt.location);
            return;
        }
        if (values[2].value <= 0.0)
            addDiagnostic("TEXT size must be positive", stmt.location);
    }

    // ★【语义错误检查函数】checkTransform —— 变换语句参数个数和有效性的检测
    void checkTransform(const TransformStmt& stmt) {
        const auto values = evalArguments(stmt.args);
        for (const auto& result : values) {
            if (!result.ok) return;
        }

        switch (stmt.kind) {
            case TransformKind::Translate:
                if (stmt.args.size() != 2)
                    addDiagnostic("TRANSLATE expects 2 arguments", stmt.location);
                break;
            case TransformKind::Rotate:
                if (stmt.args.size() != 1)
                    addDiagnostic("ROTATE expects 1 argument", stmt.location);
                break;
            case TransformKind::Scale:
                if (stmt.args.size() != 2)
                    addDiagnostic("SCALE expects 2 arguments", stmt.location);
                else if (abs(values[0].value) < 1e-12 || abs(values[1].value) < 1e-12)
                    addDiagnostic("SCALE factors must be non-zero", stmt.location);
                break;
        }
    }

    // ★【语义错误检查函数】checkColorValues —— RGB 颜色分量范围 [0,255] 的检测
    void checkColorValues(const Expr& red_expr, const Expr& green_expr, const Expr& blue_expr,
                          const string& stmt_name, SourceLocation location) {
        const auto red = eval(red_expr);
        const auto green = eval(green_expr);
        const auto blue = eval(blue_expr);
        if (!red.ok || !green.ok || !blue.ok) return;

        const double color_values[] = {red.value, green.value, blue.value};
        for (double value : color_values) {
            if (value < 0.0 || value > 255.0) {
                addDiagnostic(stmt_name + " values must be in [0, 255]", location);  // 【语义错误】颜色分量超出 [0,255] 范围
                break;  // 只报一次错（避免重复报同一个语句的多个分量问题）
            }
        }
    }

    // ================================================================
    // ★【语义错误检查函数】checkStmt —— 语句级别的语义分派入口
    // ================================================================
    // 使用 dynamic_cast 判断运行时类型，调用对应的检查函数。
    // LET 语句在此处维护变量表（记录变量到常量值的映射）。
    // PUSH/POP 在此处维护变换栈深度计数器。
    // 检测：颜色越界→checkColorValues、图形参数→checkShape、文字→checkText、变换→checkTransform、POP栈下溢
    void checkStmt(const Stmt& stmt) {
        // ---- LET：维护变量表 ----
        if (const auto* let_stmt = dynamic_cast<const LetStmt*>(&stmt)) {
            const auto value = eval(*let_stmt->value);
            if (value.ok) {
                variables[let_stmt->name] = value.value;
            }
            return;
        }
        // ---- SET_COLOR / SET_FILL：检查颜色分量 ----
        if (const auto* color_stmt = dynamic_cast<const SetColorStmt*>(&stmt)) {
            checkColorValues(*color_stmt->red, *color_stmt->green, *color_stmt->blue, "SET_COLOR", stmt.location);
            return;
        }
        if (const auto* fill_stmt = dynamic_cast<const SetFillStmt*>(&stmt)) {
            checkColorValues(*fill_stmt->red, *fill_stmt->green, *fill_stmt->blue, "SET_FILL", stmt.location);
            return;
        }
        // ---- 图形/文字/变换语句 ----
        if (const auto* shape_stmt = dynamic_cast<const ShapeStmt*>(&stmt)) {
            checkShape(*shape_stmt);
            return;
        }
        if (const auto* text_stmt = dynamic_cast<const TextStmt*>(&stmt)) {
            checkText(*text_stmt);
            return;
        }
        if (const auto* transform_stmt = dynamic_cast<const TransformStmt*>(&stmt)) {
            checkTransform(*transform_stmt);
            return;
        }
        // ---- PUSH/POP：管理变换栈深度 ----
        if (dynamic_cast<const PushStmt*>(&stmt)) {
            transform_stack_depth += 1;
            return;
        }
        if (dynamic_cast<const PopStmt*>(&stmt)) {
            transform_stack_depth -= 1;
            if (transform_stack_depth <= 0) {
                addDiagnostic("POP would underflow the transform stack", stmt.location);  // 【语义错误】POP 比 PUSH 多，变换栈下溢
                transform_stack_depth = 1;  // 恢复为安全值，避免后续误报
            }
        }
    }
};

// ============================================================================
// evalExpr —— 运行期表达式求值（语义检查通过后调用）因为用户不一定提供字面量
// ============================================================================
// 与 SemanticChecker::eval() 类似，但不产生错误信息（语义已通过），
// 遇到问题直接抛异常（因为这是 bug 而非用户错误）。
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
        if (unary->op == TokenKind::Minus) return -operand;
        return operand;
    }
    if (const auto* binary = dynamic_cast<const BinaryExpr*>(&expr)) {
        const double left = evalExpr(*binary->left, variables);
        const double right = evalExpr(*binary->right, variables);
        switch (binary->op) {
            case TokenKind::Plus:  return left + right;
            case TokenKind::Minus: return left - right;
            case TokenKind::Star:  return left * right;
            case TokenKind::Slash: return left / right;
            case TokenKind::Caret: return pow(left, right);
            default: break;
        }
    }
    throw runtime_error("unsupported expression during execution");
}

// evalRuntimeArgs —— 运行期批量计算语句参数（已求值的数值列表）
vector<double> evalRuntimeArgs(const vector<ExprPtr>& args,
                                const unordered_map<string, double>& variables) {
    vector<double> values;          // 保存每个表达式的运行期数值
    values.reserve(args.size());    // 预留容量，避免 push_back 反复扩容
    for (const auto& arg : args) values.push_back(evalExpr(*arg, variables));  // 逐个表达式求值
    return values;  // 返回纯数值参数列表，后续 SVG 渲染不再需要 AST
}

// ============================================================================
// 颜色转换工具
// ============================================================================

// toColor —— 将 RGB 表达式求值为整数颜色值（lround 四舍五入）
Color toColor(const ExprPtr& red_expr, const ExprPtr& green_expr, const ExprPtr& blue_expr,
              const unordered_map<string, double>& variables) {
    const int red = static_cast<int>(lround(evalExpr(*red_expr, variables)));      // 红色分量四舍五入
    const int green = static_cast<int>(lround(evalExpr(*green_expr, variables)));  // 绿色分量四舍五入
    const int blue = static_cast<int>(lround(evalExpr(*blue_expr, variables)));    // 蓝色分量四舍五入
    return {red, green, blue};  // 语义阶段已保证范围在 [0,255]
}

Color toColor(const SetColorStmt& stmt, const unordered_map<string, double>& variables) {
    return toColor(stmt.red, stmt.green, stmt.blue, variables);
}

Color toColor(const SetFillStmt& stmt, const unordered_map<string, double>& variables) {
    return toColor(stmt.red, stmt.green, stmt.blue, variables);
}

// colorToSvg —— 输出 SVG 格式颜色字符串 "rgb(r,g,b)"
string colorToSvg(const Color& color) {
    return "rgb(" + to_string(color.red) + "," + to_string(color.green) + "," + to_string(color.blue) + ")";  // SVG RGB 文本
}

// ============================================================================
// SVG 文本转义
// ============================================================================
// XML 中 & < > " 有特殊含义，需要转义为对应的实体引用。
string escapeSvgText(const string& text) {
    string escaped;  // 转义后的 XML 文本
    for (char ch : text) {
        switch (ch) {
            case '&': escaped += "&amp;"; break;  // & 必须最先处理（否则会转义其他实体中的 &）
            case '<': escaped += "&lt;"; break;
            case '>': escaped += "&gt;"; break;
            case '"': escaped += "&quot;"; break;
            default: escaped.push_back(ch); break;  // 普通字符直接保留
        }
    }
    return escaped;  // 可安全放入 <text>...</text>
}

// ============================================================================
// fillToSvg —— 决定 SVG fill 属性值
// ============================================================================
// 规则：只有封闭图形使用填充色，开放路径（Line/Arc/Bezier/Text）填 "none"
string fillToSvg(const DrawCommand& command) {
    if (!command.has_fill) return "none";  // 从未设置过填充色
    switch (command.kind) {
        case ShapeKind::Rect: case ShapeKind::RoundRect:
        case ShapeKind::Circle: case ShapeKind::Ellipse:
        case ShapeKind::Polygon: case ShapeKind::Star:
            return colorToSvg(command.fill_color);
        default: break;  // Line, Arc, Bezier, Text → none
    }
    return "none";
}

// ============================================================================
// 特殊图形的坐标计算
// ============================================================================

// renderStarPoints —— 计算星形的所有顶点坐标
// 星形有 points 个外顶点和 points 个内顶点（交替排列，共 2*points 个点）。
// 外顶点在 outer_radius，内顶点在 inner_radius。
// 从正上方（-90°）开始，每个点间隔 π/points 弧度。
string renderStarPoints(const vector<double>& args) {
    const double cx = args[0], cy = args[1];  // 星形中心点
    const double outer_radius = args[2], inner_radius = args[3];  // 外半径和内半径
    const int points = static_cast<int>(lround(args[4]));  // 顶点数，语义阶段已检查为整数

    ostringstream points_out;  // SVG polygon 的 points 属性
    for (int i = 0; i < points * 2; ++i) {
        if (i > 0) points_out << " ";  // 点之间用空格分隔
        const double radius = (i % 2 == 0) ? outer_radius : inner_radius;  // 外点/内点交替
        const double angle = -M_PI / 2.0 + i * M_PI / points;  // 从正上方顺时针
        points_out << cx + radius * cos(angle) << "," << cy + radius * sin(angle);
    }
    return points_out.str();  // 形如 "x1,y1 x2,y2 ..."
}

// renderArcPath —— 生成 SVG 圆弧的 path d 属性
// 使用 SVG 的椭圆弧命令：M start_x start_y A rx ry x-rotation large-arc sweep end_x end_y
// large_arc_flag: 弧度差 > 180° 时为 1
// sweep_flag: 角度递增（顺时针）为 1，递减为 0
string renderArcPath(const vector<double>& args) {
    const double cx = args[0], cy = args[1], radius = args[2];  // 圆心和半径
    // 角度制转弧度制
    const double start_angle = args[3] * M_PI / 180.0;  // 起始角弧度
    const double end_angle = args[4] * M_PI / 180.0;    // 终止角弧度
    const double start_x = cx + radius * cos(start_angle);  // 弧线起点 x
    const double start_y = cy + radius * sin(start_angle);  // 弧线起点 y
    const double end_x = cx + radius * cos(end_angle);      // 弧线终点 x
    const double end_y = cy + radius * sin(end_angle);      // 弧线终点 y
    const double delta = fmod(abs(args[4] - args[3]), 360.0);  // 归一化后的角度差
    const int large_arc_flag = delta > 180.0 ? 1 : 0;  // 是否使用大弧
    const int sweep_flag = args[4] >= args[3] ? 1 : 0;  // 角度递增方向

    ostringstream path;  // SVG path 的 d 属性
    path << "M " << start_x << " " << start_y
         << " A " << radius << " " << radius << " 0 "
         << large_arc_flag << " " << sweep_flag << " " << end_x << " " << end_y;
    return path.str();  // 返回完整路径命令
}

// renderBezierPath —— 生成三阶贝塞尔曲线的 SVG path d 属性
// 格式：M x1 y1 C cx1 cy1, cx2 cy2, x2 y2
string renderBezierPath(const vector<double>& args) {
    ostringstream path;  // SVG path 的 d 属性
    path << "M " << args[0] << " " << args[1]
         << " C " << args[2] << " " << args[3] << ", "
         << args[4] << " " << args[5] << ", "
         << args[6] << " " << args[7];
    return path.str();  // M 起点 + C 两个控制点和终点
}

// renderPolygonPoints —— 生成多边形 points 属性："x1,y1 x2,y2 ..."
string renderPolygonPoints(const vector<double>& args) {
    ostringstream points;  // SVG polygon 的 points 属性
    for (size_t i = 0; i + 1 < args.size(); i += 2) {
        if (i > 0) points << " ";  // 点之间用空格分隔
        points << args[i] << "," << args[i + 1];
    }
    return points.str();  // 形如 "x1,y1 x2,y2 ..."
}

// pathFillToSvg —— 决定 path 元素的 fill 属性（Arc/Bezier 用 none）
string pathFillToSvg(const DrawCommand& command) {
    if (command.kind == ShapeKind::Arc || command.kind == ShapeKind::Bezier) return "none";
    return fillToSvg(command);
}

// ============================================================================
// renderCommand —— 核心：将一条 DrawCommand 渲染为 SVG 元素字符串
// ============================================================================
// 根据 command.kind 选择不同的 SVG 元素标签和属性组合。
// 所有元素都应用 transform 属性（当前累积的变换矩阵）。
// SVG 坐标系：y 轴向下（与屏幕坐标系一致）。
string renderCommand(const DrawCommand& command) {
    const string stroke = colorToSvg(command.stroke_color);  // 当前描边颜色
    const string fill = fillToSvg(command);                  // 当前填充颜色或 none
    const string transform = command.transform.toSvg();      // 当前变换矩阵

    ostringstream out;  // 拼接单个 SVG 元素
    switch (command.kind) {
        case ShapeKind::Line:
            out << "<line x1=\"" << command.args[0] << "\" y1=\"" << command.args[1]
                << "\" x2=\"" << command.args[2] << "\" y2=\"" << command.args[3]
                << "\" stroke=\"" << stroke << "\" fill=\"none\" transform=\"" << transform << "\" />";
            break;  // line 是开放图形，fill 固定为 none
        case ShapeKind::Rect:
            out << "<rect x=\"" << command.args[0] << "\" y=\"" << command.args[1]
                << "\" width=\"" << command.args[2] << "\" height=\"" << command.args[3]
                << "\" stroke=\"" << stroke << "\" fill=\"" << fill << "\" transform=\"" << transform << "\" />";
            break;  // rect 使用 width/height 属性
        case ShapeKind::RoundRect:
            out << "<rect x=\"" << command.args[0] << "\" y=\"" << command.args[1]
                << "\" width=\"" << command.args[2] << "\" height=\"" << command.args[3]
                << "\" rx=\"" << command.args[4] << "\" ry=\"" << command.args[5]
                << "\" stroke=\"" << stroke << "\" fill=\"" << fill << "\" transform=\"" << transform << "\" />";
            break;  // 圆角矩形也是 rect，只是多 rx/ry
        case ShapeKind::Circle:
            out << "<circle cx=\"" << command.args[0] << "\" cy=\"" << command.args[1]
                << "\" r=\"" << command.args[2] << "\" stroke=\"" << stroke
                << "\" fill=\"" << fill << "\" transform=\"" << transform << "\" />";
            break;  // circle 使用圆心和半径
        case ShapeKind::Ellipse:
            out << "<ellipse cx=\"" << command.args[0] << "\" cy=\"" << command.args[1]
                << "\" rx=\"" << command.args[2] << "\" ry=\"" << command.args[3]
                << "\" stroke=\"" << stroke << "\" fill=\"" << fill << "\" transform=\"" << transform << "\" />";
            break;  // ellipse 使用圆心和两个半径
        case ShapeKind::Polygon:
            out << "<polygon points=\"" << renderPolygonPoints(command.args)
                << "\" stroke=\"" << stroke << "\" fill=\"" << fill << "\" transform=\"" << transform << "\" />";
            break;  // polygon 使用 points 属性
        case ShapeKind::Arc:
            out << "<path d=\"" << renderArcPath(command.args)
                << "\" stroke=\"" << stroke << "\" fill=\"" << pathFillToSvg(command)
                << "\" transform=\"" << transform << "\" />";
            break;  // arc 通过 path 的 A 命令表达
        case ShapeKind::Bezier:
            out << "<path d=\"" << renderBezierPath(command.args)
                << "\" stroke=\"" << stroke << "\" fill=\"" << pathFillToSvg(command)
                << "\" transform=\"" << transform << "\" />";
            break;  // bezier 通过 path 的 C 命令表达
        case ShapeKind::Star:
            out << "<polygon points=\"" << renderStarPoints(command.args)
                << "\" stroke=\"" << stroke << "\" fill=\"" << fill << "\" transform=\"" << transform << "\" />";
            break;  // star 先计算顶点，再按 polygon 输出
        case ShapeKind::Text:
            out << "<text x=\"" << command.args[0] << "\" y=\"" << command.args[1]
                << "\" font-size=\"" << command.args[2] << "\" fill=\"" << stroke
                << "\" stroke=\"none\" transform=\"" << transform << "\">"
                << escapeSvgText(command.text) << "</text>";
            break;  // text 内容必须经过 XML 转义
    }
    return out.str();  // 返回一行 SVG 元素
}

}  // namespace

// ============================================================================
// AST 节点 dump() 方法实现，以可读文本形式打印出来
// ============================================================================
// 每个节点输出缩进文本，格式如 "Number(42)"、"Binary(PLUS)"。
// 通过递归调用子节点的 dump() 输出完整子树。

NumberExpr::NumberExpr(double value_in, SourceLocation loc) : Expr(loc), value(value_in) {}
string NumberExpr::dump(int indent) const {
    return indentText(indent) + "Number(" + to_string(value) + ")";  // 数字节点无子节点
}

VariableExpr::VariableExpr(string name_in, SourceLocation loc) : Expr(loc), name(std::move(name_in)) {}
string VariableExpr::dump(int indent) const {
    return indentText(indent) + "Variable(" + name + ")";  // 变量节点无子节点
}

UnaryExpr::UnaryExpr(TokenKind op_in, ExprPtr operand_in, SourceLocation loc)
    : Expr(loc), op(op_in), operand(std::move(operand_in)) {}
string UnaryExpr::dump(int indent) const {
    ostringstream out;  // 一元表达式包含一个操作数子树
    out << indentText(indent) << "Unary(" << tokenKindName(op) << ")\n";
    out << operand->dump(indent + 2);  // 子表达式缩进一级
    return out.str();  // 返回一元表达式树文本
}

BinaryExpr::BinaryExpr(TokenKind op_in, ExprPtr left_in, ExprPtr right_in, SourceLocation loc)
    : Expr(loc), op(op_in), left(std::move(left_in)), right(std::move(right_in)) {}
string BinaryExpr::dump(int indent) const {
    ostringstream out;  // 二元表达式包含左右两个子树
    out << indentText(indent) << "Binary(" << tokenKindName(op) << ")\n";
    out << left->dump(indent + 2) << "\n";   // 左操作数
    out << right->dump(indent + 2);          // 右操作数
    return out.str();  // 返回二元表达式树文本
}

LetStmt::LetStmt(string name_in, ExprPtr value_in, SourceLocation loc)
    : Stmt(loc), name(std::move(name_in)), value(std::move(value_in)) {}
string LetStmt::dump(int indent) const {
    ostringstream out;  // LET 语句包含变量名和一个值表达式
    out << indentText(indent) << "Let(" << name << ")\n";
    out << value->dump(indent + 2);  // 右侧表达式缩进一级
    return out.str();  // 返回 LET 子树文本
}

SetColorStmt::SetColorStmt(ExprPtr red_in, ExprPtr green_in, ExprPtr blue_in, SourceLocation loc)
    : Stmt(loc), red(std::move(red_in)), green(std::move(green_in)), blue(std::move(blue_in)) {}
string SetColorStmt::dump(int indent) const {
    ostringstream out;
    out << indentText(indent) << "SetColor\n";
    out << red->dump(indent + 2) << "\n";
    out << green->dump(indent + 2) << "\n";
    out << blue->dump(indent + 2);
    return out.str();
}

SetFillStmt::SetFillStmt(ExprPtr red_in, ExprPtr green_in, ExprPtr blue_in, SourceLocation loc)
    : Stmt(loc), red(std::move(red_in)), green(std::move(green_in)), blue(std::move(blue_in)) {}
string SetFillStmt::dump(int indent) const {
    ostringstream out;
    out << indentText(indent) << "SetFill\n";
    out << red->dump(indent + 2) << "\n";
    out << green->dump(indent + 2) << "\n";
    out << blue->dump(indent + 2);
    return out.str();
}

ShapeStmt::ShapeStmt(ShapeKind kind_in, vector<ExprPtr> args_in, SourceLocation loc)
    : Stmt(loc), kind(kind_in), args(std::move(args_in)) {}
string ShapeStmt::dump(int indent) const {
    ostringstream out;  // 图形语句包含图形类型和参数表达式列表
    out << indentText(indent) << "Shape(" << shapeKindName(kind) << ")";
    if (!args.empty()) out << "\n" << dumpExpressionList(args, indent);  // 每个参数作为子节点输出
    return out.str();  // 返回图形语句树文本
}

TextStmt::TextStmt(vector<ExprPtr> args_in, string text_in, SourceLocation loc)
    : Stmt(loc), args(std::move(args_in)), text(std::move(text_in)) {}
string TextStmt::dump(int indent) const {
    ostringstream out;
    out << indentText(indent) << "Text(\"" << text << "\")";
    if (!args.empty()) out << "\n" << dumpExpressionList(args, indent);
    return out.str();
}

TransformStmt::TransformStmt(TransformKind kind_in, vector<ExprPtr> args_in, SourceLocation loc)
    : Stmt(loc), kind(kind_in), args(std::move(args_in)) {}
string TransformStmt::dump(int indent) const {
    ostringstream out;
    out << indentText(indent) << "Transform(" << transformKindName(kind) << ")";
    if (!args.empty()) out << "\n" << dumpExpressionList(args, indent);
    return out.str();
}

PushStmt::PushStmt(SourceLocation loc) : Stmt(loc) {}
string PushStmt::dump(int indent) const { return indentText(indent) + "Push"; }

PopStmt::PopStmt(SourceLocation loc) : Stmt(loc) {}
string PopStmt::dump(int indent) const { return indentText(indent) + "Pop"; }

// Program::dump —— 输出整棵 AST
string Program::dump() const {
    ostringstream out;  // 整棵 AST 的文本输出
    out << "Program\n";  // 根节点
    for (const auto& stmt : statements) out << stmt->dump(2) << "\n";  // 顶层语句缩进 2 个空格
    return out.str();  // 返回完整 AST dump
}

// ============================================================================
// 枚举转字符串函数
// ============================================================================

string shapeKindName(ShapeKind kind) {
    switch (kind) {
        case ShapeKind::Line: return "LINE";
        case ShapeKind::Rect: return "RECT";
        case ShapeKind::RoundRect: return "ROUND_RECT";
        case ShapeKind::Circle: return "CIRCLE";
        case ShapeKind::Ellipse: return "ELLIPSE";
        case ShapeKind::Polygon: return "POLYGON";
        case ShapeKind::Arc: return "ARC";
        case ShapeKind::Bezier: return "BEZIER";
        case ShapeKind::Star: return "STAR";
        case ShapeKind::Text: return "TEXT";
    }
    return "UNKNOWN_SHAPE";
}

string transformKindName(TransformKind kind) {
    switch (kind) {
        case TransformKind::Translate: return "TRANSLATE";
        case TransformKind::Rotate: return "ROTATE";
        case TransformKind::Scale: return "SCALE";
    }
    return "UNKNOWN_TRANSFORM";
}

string tokenKindName(TokenKind kind) {
    switch (kind) {
        case TokenKind::End: return "END";
        case TokenKind::Identifier: return "IDENTIFIER";
        case TokenKind::Number: return "NUMBER";
        case TokenKind::String: return "STRING";
        case TokenKind::Let: return "LET";
        case TokenKind::SetColor: return "SET_COLOR";
        case TokenKind::SetFill: return "SET_FILL";
        case TokenKind::Line: return "LINE";
        case TokenKind::Rect: return "RECT";
        case TokenKind::RoundRect: return "ROUND_RECT";
        case TokenKind::Circle: return "CIRCLE";
        case TokenKind::Ellipse: return "ELLIPSE";
        case TokenKind::Polygon: return "POLYGON";
        case TokenKind::Arc: return "ARC";
        case TokenKind::Bezier: return "BEZIER";
        case TokenKind::StarShape: return "STAR";
        case TokenKind::Text: return "TEXT";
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

// ============================================================================
// formatTokens —— token 序列格式化
// ============================================================================
// 每行格式：TOKEN_KIND|lexeme|line|column[|number_value]
// 用于 --dump-tokens 输出和测试中手写/Flex 的 output 对比（cmp -s）
string formatTokens(const vector<Token>& tokens) {
    ostringstream out;
    out << fixed << setprecision(6);  // 固定小数格式，6 位精度（避免浮点差异导致 cmp 失败）
    for (const auto& token : tokens) {
        out << tokenKindName(token.kind)
            << "|" << token.lexeme
            << "|" << token.location.line
            << "|" << token.location.column;
        if (token.kind == TokenKind::Number) out << "|" << token.number_value;
        out << "\n";
    }
    return out.str();
}

// ============================================================================
// ParseError、前端模式、统一入口
// ============================================================================

ParseError::ParseError(string message, SourceLocation location_in)
    : runtime_error(std::move(message)), location(location_in) {}  // 复用 runtime_error 保存消息，额外保存位置

FrontendMode parseFrontendMode(const string& mode) {
    if (mode == "manual") return FrontendMode::Manual;  // 手写前端
    if (mode == "bison") return FrontendMode::Bison;    // Flex/Bison 前端
    throw invalid_argument("unsupported mode: " + mode);  // 非法命令行模式
}

string frontendModeName(FrontendMode mode) {
    return mode == FrontendMode::Manual ? "manual" : "bison";  // 枚举转命令行可读字符串
}

Program parseFile(FrontendMode mode, const string& path) {
    return mode == FrontendMode::Manual ? parseManualFile(path) : parseBisonFile(path);  // 统一语法入口分发
}

vector<Token> tokenizeFile(FrontendMode mode, const string& path) {
    return mode == FrontendMode::Manual ? tokenizeManualFile(path) : tokenizeFlexFile(path);  // 统一词法入口分发
}

vector<Diagnostic> SemanticAnalyzer::check(const Program& program) {
    return SemanticChecker().run(program);  // 对外隐藏内部 SemanticChecker 实现
}

// ============================================================================
// Matrix —— 2D 仿射变换矩阵运算，坐标变化功能最后都会转换成仿射变换矩阵
// ============================================================================
// SVG matrix(a b c d e f) 的数学含义：
//   new_x = a*x + c*y + e
//   new_y = b*x + d*y + f
//
// 矩阵乘法（左乘）：result = left × right
// left 是新变换，right 是已有变换，左乘实现"先施加 left，再 right"
// ============================================================================

Matrix Matrix::identity() { return {}; }

Matrix Matrix::translation(double dx, double dy) {
    Matrix matrix;  // 从单位矩阵开始
    matrix.e = dx;  // x 方向平移量
    matrix.f = dy;  // y 方向平移量
    return matrix;  // 返回平移矩阵
}

Matrix Matrix::scale(double sx, double sy) {
    Matrix matrix;  // 从单位矩阵开始
    matrix.a = sx;  // x 方向缩放
    matrix.d = sy;  // y 方向缩放
    return matrix;  // 返回缩放矩阵
}

Matrix Matrix::rotationDegrees(double degrees) {
    const double radians = degrees * M_PI / 180.0;  // 角度转弧度
    Matrix matrix;  // 从单位矩阵开始
    matrix.a = cos(radians);   // cos θ
    matrix.b = sin(radians);   // sin θ
    matrix.c = -sin(radians);  // -sin θ
    matrix.d = cos(radians);   // cos θ
    return matrix;  // 返回旋转矩阵
}
//SVG 文件是纯文本的 XML 格式，它不认识 C++ 的 Matrix 结构体——它只认识字符串。
string Matrix::toSvg() const {
    return "matrix(" + to_string(a) + " " + to_string(b) + " " + to_string(c) + " " +
           to_string(d) + " " + to_string(e) + " " + to_string(f) + ")";//
}

// 二维仿射矩阵乘法（3x3 矩阵限于仿射形式，忽略底行 [0 0 1]）
Matrix multiply(const Matrix& left, const Matrix& right) {
    Matrix result;  // 保存 left × right 的结果
    result.a = left.a * right.a + left.c * right.b;  // 第一列第一行
    result.b = left.b * right.a + left.d * right.b;  // 第一列第二行
    result.c = left.a * right.c + left.c * right.d;  // 第二列第一行
    result.d = left.b * right.c + left.d * right.d;  // 第二列第二行
    result.e = left.a * right.e + left.c * right.f + left.e;  // 平移 x 分量
    result.f = left.b * right.e + left.d * right.f + left.f;  // 平移 y 分量
    return result;  // 返回复合矩阵
}

// ============================================================================
// Interpreter::execute —— AST → Scene（绘图命令列表）
// ============================================================================
// 顺序执行 Program 中的每条语句，维护运行期状态：
//   - variables:      变量名 → 数值映射
//   - stroke/fill:    当前描边/填充颜色
//   - has_fill:       是否设置过填充色
//   - transform_stack: 变换矩阵栈（PUSH 压栈，POP 出栈）
//   - current_transform: 当前累积的变换矩阵（栈顶）
//
// 对每条语句：
//   LetStmt → 更新变量表，需要把代码的数值记录下来 维护变量表
//   SetColor/SetFill → 更新当前颜色
//   ShapeStmt/TextStmt → 求值参数，生成 DrawCommand 追加到 scene，Scene的每条命令就是一条"已经准备好渲染的绘图指令"
//   TransformStmt → 计算增量矩阵，左乘到 current_transform
//   PushStmt → 当前矩阵压栈（保存副本）
//   PopStmt → 弹出恢复为上一层矩阵
//需要栈来保存和恢复变换状态。
//如果没有栈机制，TRANSLATE(50, 30) 之后所有图形都会被平移，而且无法撤销。
//PUSH 把当前的变换矩阵保存到栈顶，POP 从栈顶弹出，恢复成之前的矩阵。
Scene Interpreter::execute(const Program& program) const {
    Scene scene;  // 解释执行的输出场景
    unordered_map<string, double> variables;  // 运行期变量表
    Color current_stroke_color{0, 0, 0};  // 默认黑色描边
    Color current_fill{0, 0, 0};  // 当前填充色，只有 has_fill=true 时生效
    bool has_fill = false;  // 是否执行过 SET_FILL
    Matrix current_transform = Matrix::identity();  // 当前累积变换矩阵
    vector<Matrix> transform_stack;  // PUSH/POP 使用的矩阵栈
    transform_stack.push_back(current_transform);  // 根层级矩阵

    for (const auto& stmt_ptr : program.statements) {
        const Stmt& stmt = *stmt_ptr;  // 取出当前语句基类引用

        if (const auto* let_stmt = dynamic_cast<const LetStmt*>(&stmt)) {
            variables[let_stmt->name] = evalExpr(*let_stmt->value, variables);  // 计算右侧并绑定变量
            continue;  // LET 不产生绘图命令
        }
        if (const auto* color_stmt = dynamic_cast<const SetColorStmt*>(&stmt)) {
            current_stroke_color = toColor(*color_stmt, variables);  // 更新描边色状态
            continue;  // 颜色状态本身不产生绘图命令
        }
        if (const auto* fill_stmt = dynamic_cast<const SetFillStmt*>(&stmt)) {
            current_fill = toColor(*fill_stmt, variables);  // 更新填充色状态
            has_fill = true;  // 后续封闭图形开始使用 fill
            continue;  // 填充状态本身不产生绘图命令
        }
        if (const auto* shape_stmt = dynamic_cast<const ShapeStmt*>(&stmt)) {
            scene.commands.push_back({
                shape_stmt->kind,                           // 图形类型
                evalRuntimeArgs(shape_stmt->args, variables),  // 已求值参数
                "",                                         // 非 TEXT 图形没有文本内容
                current_stroke_color,                       // 使用当前描边色快照
                current_fill,                               // 使用当前填充色快照
                has_fill,                                   // 使用当前填充状态快照
                current_transform,                          // 使用当前变换矩阵快照
            });
            continue;  // 图形语句已转换为 DrawCommand
        }
        if (const auto* text_stmt = dynamic_cast<const TextStmt*>(&stmt)) {
            scene.commands.push_back({
                ShapeKind::Text,                              // TEXT 作为特殊图形命令输出
                evalRuntimeArgs(text_stmt->args, variables),   // x、y、size
                text_stmt->text,                               // 已解码文本
                current_stroke_color,                          // 文字使用当前描边色作为 fill
                current_fill,                                  // 保留状态但渲染 TEXT 时不使用
                has_fill,                                      // 保留状态但渲染 TEXT 时不使用
                current_transform,                             // 当前变换矩阵快照
            });
            continue;  // TEXT 语句已转换为 DrawCommand
        }
        if (const auto* transform_stmt = dynamic_cast<const TransformStmt*>(&stmt)) {
            const auto values = evalRuntimeArgs(transform_stmt->args, variables);  // 计算变换参数
            Matrix delta = Matrix::identity();  // 本条变换对应的增量矩阵
            switch (transform_stmt->kind) {
                case TransformKind::Translate: delta = Matrix::translation(values[0], values[1]); break;
                case TransformKind::Rotate:    delta = Matrix::rotationDegrees(values[0]); break;
                case TransformKind::Scale:     delta = Matrix::scale(values[0], values[1]); break;
            }
            // 左乘：新变换 × 当前矩阵 → 新累积矩阵
            current_transform = multiply(delta, current_transform);
            transform_stack.back() = current_transform;  // 同步更新当前栈顶
            continue;  // 变换只影响后续绘图，不产生 DrawCommand
        }
        if (dynamic_cast<const PushStmt*>(&stmt)) {
            transform_stack.push_back(current_transform);  // 保存当前矩阵副本
            continue;
        }
        if (dynamic_cast<const PopStmt*>(&stmt)) {
            if (transform_stack.size() > 1) {
                transform_stack.pop_back();  // 丢弃当前层
                current_transform = transform_stack.back();  // 恢复到上一层矩阵
            }
        }
    }
    return scene;  // 返回完整绘图命令列表
}

// ============================================================================
// SvgRenderer —— Scene → SVG 文件
// ============================================================================

// renderToString —— 将场景渲染为 SVG XML 字符串
string SvgRenderer::renderToString(const Scene& scene) const {
    ostringstream out;  // 拼接完整 SVG 文档
    out << "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"" << scene.width
        << "\" height=\"" << scene.height << "\" viewBox=\"0 0 " << scene.width
        << " " << scene.height << "\">\n";
    for (const auto& command : scene.commands) {
        out << "  " << renderCommand(command) << "\n";  // 每条命令输出一个 SVG 元素
    }
    out << "</svg>\n";  // 关闭根元素
    return out.str();  // 返回 SVG XML 字符串
}

// write —— 将 SVG 文本写入文件
void SvgRenderer::write(const Scene& scene, const string& path) const {
    ofstream out(path);  // 打开目标 SVG 文件
    if (!out) throw runtime_error("failed to open output file: " + path);  // 输出路径不可写
    out << renderToString(scene);  // 写入完整 SVG 文本
}

}  // namespace drawlang
