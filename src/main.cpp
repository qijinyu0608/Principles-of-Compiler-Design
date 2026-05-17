#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

#include "frontend.hpp"
#include "runtime.hpp"

using namespace std;

namespace {

struct CommandLine {
    string mode;
    bool dump_tokens = false;
    bool dump_ast = false;
    string input_path;
    string output_path;
};

// 输出命令行用法。
void printUsage() {
    cerr << "Usage: drawlang --mode manual|bison [--dump-tokens] [--dump-ast] input.dsl output.svg\n";
}

// 逐项解析命令行参数，保留原来的参数格式和错误处理方式。
bool parseCommandLine(int argc, char** argv, CommandLine& command) {
    vector<string> positional;

    for (int i = 1; i < argc; ++i) {
        const string arg = argv[i];
        if (arg == "--mode") {
            if (i + 1 >= argc) {
                cerr << "--mode requires a value\n";
                printUsage();
                return false;
            }
            command.mode = argv[++i];
        } else if (arg == "--dump-tokens") {
            command.dump_tokens = true;
        } else if (arg == "--dump-ast") {
            command.dump_ast = true;
        } else {
            positional.push_back(arg);
        }
    }

    if (command.mode.empty() || positional.size() != 2) {
        printUsage();
        return false;
    }

    command.input_path = positional[0];
    command.output_path = positional[1];
    return true;
}

// 统一输出语义错误，语义检查失败时不生成 SVG。
void printDiagnostics(const vector<drawlang::Diagnostic>& diagnostics) {
    for (const auto& diag : diagnostics) {
        cerr << diag.stage << " error at " << diag.location.line << ":" << diag.location.column
             << " - " << diag.message << "\n";
    }
}

}  // namespace

// 程序入口：解析参数并串起词法/语法分析、语义检查、解释执行和 SVG 输出。
int main(int argc, char** argv) {
    try {
        CommandLine command;
        if (!parseCommandLine(argc, argv, command)) {
            return 1;
        }

        const drawlang::FrontendMode mode = drawlang::parseFrontendMode(command.mode);
        if (!filesystem::exists(command.input_path)) {
            cerr << "input file does not exist: " << command.input_path << "\n";
            return 1;
        }

        if (command.dump_tokens) {
            // dump token 时只做词法分析。
            cout << drawlang::formatTokens(drawlang::tokenizeFile(mode, command.input_path));
            return 0;
        }

        // 正常路径先解析成 AST。
        const drawlang::Program program = drawlang::parseFile(mode, command.input_path);
        if (command.dump_ast) {
            cout << program.dump();
            return 0;
        }

        drawlang::SemanticAnalyzer analyzer;
        const auto diagnostics = analyzer.check(program);
        if (!diagnostics.empty()) {
            printDiagnostics(diagnostics);
            return 1;
        }

        // 语法和语义都正确后，解释执行并渲染 SVG。
        drawlang::Interpreter interpreter;
        const auto scene = interpreter.execute(program);
        drawlang::SvgRenderer renderer;
        renderer.write(scene, command.output_path);
        return 0;
    } catch (const drawlang::ParseError& error) {
        // 词法/语法错误。
        cerr << "parse error at " << error.location.line << ":" << error.location.column
             << " - " << error.what() << "\n";
        return 1;
    } catch (const invalid_argument& error) {
        // 参数错误。
        cerr << error.what() << "\n";
        printUsage();
        return 1;
    } catch (const exception& error) {
        // 兜底处理运行期异常。
        cerr << error.what() << "\n";
        return 1;
    }
}
