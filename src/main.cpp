#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

#include "frontend.hpp"
#include "runtime.hpp"

using namespace std;

namespace {

void printUsage() {
    cerr << "Usage: drawlang --mode manual|bison [--dump-tokens] [--dump-ast] input.dsl output.svg\n";
}

}  // namespace

int main(int argc, char** argv) {
    try {
        string mode_arg;
        bool dump_tokens = false;
        bool dump_ast = false;
        vector<string> positional;

        for (int i = 1; i < argc; ++i) {
            const string arg = argv[i];
            if (arg == "--mode") {
                if (i + 1 >= argc) {
                    cerr << "--mode requires a value\n";
                    printUsage();
                    return 1;
                }
                mode_arg = argv[++i];
            } else if (arg == "--dump-tokens") {
                dump_tokens = true;
            } else if (arg == "--dump-ast") {
                dump_ast = true;
            } else {
                positional.push_back(arg);
            }
        }

        if (mode_arg.empty() || positional.size() != 2) {
            printUsage();
            return 1;
        }

        const drawlang::FrontendMode mode = drawlang::parseFrontendMode(mode_arg);
        const string input_path = positional[0];
        const string output_path = positional[1];

        if (!filesystem::exists(input_path)) {
            cerr << "input file does not exist: " << input_path << "\n";
            return 1;
        }

        if (dump_tokens) {
            cout << drawlang::formatTokens(drawlang::tokenizeFile(mode, input_path));
            return 0;
        }

        const drawlang::Program program = drawlang::parseFile(mode, input_path);
        if (dump_ast) {
            cout << program.dump();
            return 0;
        }

        drawlang::SemanticAnalyzer analyzer;
        const auto diagnostics = analyzer.check(program);
        if (!diagnostics.empty()) {
            for (const auto& diag : diagnostics) {
                cerr << diag.stage << " error at " << diag.location.line << ":" << diag.location.column
                     << " - " << diag.message << "\n";
            }
            return 1;
        }

        drawlang::Interpreter interpreter;
        const auto scene = interpreter.execute(program);
        drawlang::SvgRenderer renderer;
        renderer.write(scene, output_path);
        return 0;
    } catch (const drawlang::ParseError& error) {
        cerr << "parse error at " << error.location.line << ":" << error.location.column
             << " - " << error.what() << "\n";
        return 1;
    } catch (const invalid_argument& error) {
        cerr << error.what() << "\n";
        printUsage();
        return 1;
    } catch (const exception& error) {
        cerr << error.what() << "\n";
        return 1;
    }
}
