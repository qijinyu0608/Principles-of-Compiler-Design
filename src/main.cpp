// ============================================================================
// main.cpp — DrawLang 编译器的主入口
// ============================================================================
//
// 本文件是 DrawLang 绘图语言编译器的 main() 函数所在文件。
// 它负责：
//   1. 解析命令行参数（前端模式、调试选项、输入文件、输出文件）
//   2. 协调整个编译流水线的执行顺序
//   3. 异常捕获和用户友好的错误报告
//
// 完整的处理流水线：
//   命令行参数解析
//     → [--dump-tokens] 词法分析 → 输出 token 序列 → 程序结束
//     → 语法分析 → AST
//     → [--dump-ast] 输出 AST 树 → 程序结束
//     → 语义分析 → 错误检查（非空则结束）
//     → 解释执行 → Scene（绘图命令列表）
//     → SVG 渲染 → 输出 .svg 文件
//
// 依赖关系：
//   frontend.hpp → 词法/语法分析入口
//   runtime.hpp  → 语义分析、解释执行、SVG 渲染
// ============================================================================

#include <sys/stat.h>

#include <exception>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

#include "frontend.hpp"
#include "runtime.hpp"

using namespace std;

namespace {

// CommandLine —— 解析后的命令行参数结构体。
// 由 parseCommandLine() 填充，main() 根据各字段决定执行路径。
struct CommandLine {
    string mode;           // 前端模式："manual" 或 "bison"
    bool dump_tokens = false;  // --dump-tokens：只做词法分析，输出 token 序列
    bool dump_ast = false;     // --dump-ast：只做词法+语法分析，输出 AST 树
    string input_path;     // 输入 .dsl 文件路径
    string output_path;    // 输出 .svg 文件路径（--dump-* 模式下不使用）
};

// printUsage —— 输出命令行用法说明。
// 当参数不足或格式错误时打印，提示正确的调用方式。
void printUsage() {
    cerr << "Usage: drawlang --mode manual|bison [--dump-tokens] [--dump-ast] input.dsl output.svg\n";
}

// parseCommandLine —— 逐项解析命令行参数。
// 参数：
//   argc, argv — 来自 main() 的原始参数
//   command     — 输出参数，填充解析结果
// 返回：解析成功返回 true，失败返回 false（并打印用法）
//
// 支持的参数格式：
//   --mode manual|bison    必需，选择前端模式
//   --dump-tokens          可选，进入 token dump 模式
//   --dump-ast             可选，进入 AST dump 模式
//   input.dsl              必需，输入文件路径（位置参数1）
//   output.svg             必需，输出文件路径（位置参数2）
bool parseCommandLine(int argc, char** argv, CommandLine& command) {
    vector<string> positional;  // 收集位置参数（非 --开头的参数）

    for (int i = 1; i < argc; ++i) {
        const string arg = argv[i];
        if (arg == "--mode") {
            // --mode 需要跟随一个值（manual 或 bison）
            if (i + 1 >= argc) {
                cerr << "--mode requires a value\n";
                printUsage();
                return false;
            }
            command.mode = argv[++i];  // 消耗下一个参数作为值
        } else if (arg == "--dump-tokens") {
            command.dump_tokens = true;
        } else if (arg == "--dump-ast") {
            command.dump_ast = true;
        } else {
            // 非选项参数：应该是输入文件和输出文件
            positional.push_back(arg);
        }
    }

    // 验证：必须提供 mode 和恰好两个位置参数
    if (command.mode.empty() || positional.size() != 2) {
        printUsage();
        return false;
    }

    command.input_path = positional[0];
    command.output_path = positional[1];
    return true;
}

// printDiagnostics —— 统一输出语义错误信息到 stderr。
// 【语义错误输出】遍历所有收集到的 Diagnostic，逐条打印 "阶段 error at 行:列 - 描述"
void printDiagnostics(const vector<drawlang::Diagnostic>& diagnostics) {
    for (const auto& diag : diagnostics) {
        cerr << diag.stage << " error at " << diag.location.line << ":" << diag.location.column
             << " - " << diag.message << "\n";  // 一次输出所有语义错误，不像词法/语法错误只报第一个
    }
}

}  // namespace

// ============================================================================
// main —— 程序入口
// ============================================================================
//
// 异常处理策略（由外到内）：
//   1. ParseError       — 词法/语法错误，打印 "parse error at line:col - msg"
//   2. invalid_argument — 参数错误（如无效的 mode），打印消息 + 用法
//   3. std::exception   — 其他所有运行时异常的兜底处理
//
// 返回值：
//   0 — 成功（生成了 SVG 或完成了 dump）
//   1 — 失败（任何错误）
// ============================================================================
int main(int argc, char** argv) {
    try {
        // ---- 第一步：解析命令行参数 ----
        CommandLine command;
        if (!parseCommandLine(argc, argv, command)) {
            return 1;
        }

        // ---- 第二步：验证前端模式 ----
        // parseFrontendMode 会在 mode 不是 "manual"/"bison" 时抛出 invalid_argument
        const drawlang::FrontendMode mode = drawlang::parseFrontendMode(command.mode);

        // ---- 第三步：检查输入文件是否存在 ----
        // 使用 stat() 系统调用检查文件，避免 fopen 失败时信息不够友好
        struct stat buffer;
        if (stat(command.input_path.c_str(), &buffer) != 0) {
            cerr << "input file does not exist: " << command.input_path << "\n";
            return 1;
        }

        // ---- 第四步：根据选项进入不同模式 ----

        // 模式 A：--dump-tokens —— 只做词法分析
        if (command.dump_tokens) {
            // tokenizeFile 根据 mode 分发给手写或 Flex 词法分析器
            // formatTokens 将 token 序列格式化为可读文本
            cout << drawlang::formatTokens(drawlang::tokenizeFile(mode, command.input_path));
            return 0;  // 任务完成，不继续后续步骤
        }

        // 模式 B：正常路径 —— 先做语法分析生成 AST
        // parseFile 根据 mode 分发给手写递归下降或 Bison 语法分析器
        const drawlang::Program program = drawlang::parseFile(mode, command.input_path);

        // 模式 B-1：--dump-ast —— 只输出 AST 文本
        if (command.dump_ast) {
            cout << program.dump();
            return 0;
        }

        // ---- 第五步：语义分析 ----
        // 检查变量定义、参数范围、颜色合法性、变换栈等
        drawlang::SemanticAnalyzer analyzer;
        const auto diagnostics = analyzer.check(program);  // 【语义检查入口】遍历 AST 收集所有语义错误
        if (!diagnostics.empty()) {
            printDiagnostics(diagnostics);  // 一次输出所有语义错误
            return 1;  // 有语义错误，不执行
        }

        // ---- 第六步：解释执行 —— AST → Scene ----
        // 逐条执行语句，生成绘图命令列表（包含已求值的参数和颜色）
        drawlang::Interpreter interpreter;
        const auto scene = interpreter.execute(program);

        // ---- 第七步：SVG 渲染并写入文件 ----
        // 将绘图命令列表转换为 SVG XML 并写入输出路径
        drawlang::SvgRenderer renderer;
        renderer.write(scene, command.output_path);

        return 0;  // 成功

    } catch (const drawlang::ParseError& error) {
        // 【错误最终出口】词法/语法错误统一在此捕获，打印 "parse error at 行:列 - 描述"
        cerr << "parse error at " << error.location.line << ":" << error.location.column
             << " - " << error.what() << "\n";
        return 1;
    } catch (const invalid_argument& error) {
        // 【命令行错误】mode 值非法等参数错误
        cerr << error.what() << "\n";
        printUsage();
        return 1;
    } catch (const exception& error) {
        // 【兜底异常】其他未预期的运行时错误
        cerr << error.what() << "\n";
        return 1;
    }
}
