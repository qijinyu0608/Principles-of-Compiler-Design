// ============================================================================
// manual_frontend.cpp — 手写前端实现（词法分析 + 递归下降语法分析）
// ============================================================================
//
// 本文件完整实现了不依赖 Flex/Bison 的纯手写编译器前端。
// 与 Bison 版解析同一套 CFG（上下文无关文法），输出完全一致的 AST。
//
// 递归下降分析法原理（自顶向下预测性解析）：
//   为文法中的每个非终结符写一个 C++ 函数，函数之间互相递归调用，
//   模拟从 Program 开始的最左推导过程。
//   每个函数根据当前 Token 种类就能唯一确定走哪个分支，无需回溯。
//
// 处理左递归的方案：
//   左递归（如 additive → additive + multiplicative）会导致无限递归，
//   本文件用 while 循环消解：先解析第一个操作数，再循环处理后续运算符，
//   逐步构建左结合的 AST 树。
//
// 运算符优先级实现：
//   通过函数的调用层级隐式表达。从低到高：
//   parseExpression → parseAdditive(±) → parseMultiplicative(*/)
//     → parseUnary(-) → parsePower(^) → parsePrimary(数字/变量/括号)
//   高优先级的运算符在更内层的函数中先被解析。
//
// 包含两个核心类：
//   1. ManualLexer  —— 手写词法分析器（字符流 → token 序列）
//      基于有限状态自动机，逐字符扫描，按最长匹配原则识别 token。
//   2. ManualParser —— 手写递归下降语法分析器（token 序列 → AST）
//      预测性解析（LL(1)风格）：语句部分根据首关键字分派 18 种情况，
//      表达式部分按优先级分 6 层嵌套。
//
// 对外入口：
//   tokenizeManualFile() → ManualLexer.tokenize()
//   parseManualFile()    → ManualParser.parseProgram()
// ============================================================================

#include "frontend.hpp"

#include <cctype>
#include <fstream>
#include <sstream>
#include <unordered_map>

using namespace std;

namespace drawlang {
namespace {

// readFile —— 将整个源文件读入一个 string
string readFile(const string& path) {
    ifstream input(path);  // 以文本方式打开 .dsl 源文件
    if (!input) {
        throw runtime_error("failed to open input file: " + path);  // 打不开文件时交给 main 的异常处理
    }
    ostringstream buffer;       // 用字符串流一次性收集文件内容
    buffer << input.rdbuf();    // 将整个文件缓冲区写入字符串流
    return buffer.str();        // 返回源码全文
}

// decodeStringLiteral —— 将源码中的字符串字面量转换成实际文本，支持常见转义字符。
// 输入：带双引号的源码字符串，如 "\"Hello\\nWorld\""
// 输出：解码后的实际文本，如 "Hello\nWorld"
string decodeStringLiteral(const string& literal) {
    string value;  // 解码后的真实字符串内容
    for (size_t i = 1; i + 1 < literal.size(); ++i) {
        if (literal[i] == '\\' && i + 1 < literal.size() - 1) {
            const char escaped = literal[++i];  // 跳过反斜杠，读取被转义的字符
            switch (escaped) {
                case 'n': value.push_back('\n'); break;
                case 't': value.push_back('\t'); break;
                case '"': value.push_back('"'); break;
                case '\\': value.push_back('\\'); break;
                default: value.push_back(escaped); break;
            }
            continue;  // 转义序列已处理，进入下一个字符
        }
        value.push_back(literal[i]);  // 普通字符直接保留
    }
    return value;  // 不包含最外层双引号
}

// ============================================================================
// ManualLexer —— 手写词法分析器：字符流 → token 序列
//
// 原理：基于有限状态自动机，带 1 个字符的前瞻（peek）。
// 逐字符扫描源码，按"先跳过无关内容，再识别有效 token"的策略工作。
//
// 工作流程：
//   1. skipTrivia() —— 跳过空白和注释（不产生 token，只更新行列号）
//   2. readToken()  —— 根据首字符用 switch 分派到具体识别函数
//   3. 识别完成后补一个 End token 标记文件结束
//
// 识别规则（按优先级）：
//   1. 空白字符 → 跳过，更新行列号
//   2. 注释（#... 和 //...）→ 跳过直到行尾
//   3. 单字符标点 → 直接返回对应 token
//   4. 双引号字符串 → 读取直到配对的引号
//   5. 数字 [0-9]+(\.[0-9]+)? → 识别整数或小数
//   6. 标识符 [A-Za-z_][A-Za-z0-9_]* → 查关键字表区分
//
// 位置追踪：每消耗一个字符都更新 location（line/column），
// 确保每个 token 都能精确定位，供语义分析的错误报告使用。
// ============================================================================
class ManualLexer {
public:
    // 构造时接收完整源码；std::move 避免复制大字符串。
    explicit ManualLexer(string source_in) : source(std::move(source_in)) {}

    vector<Token> tokenize() {
        vector<Token> tokens;  // 最终返回的 token 序列
        while (!isAtEnd()) {
            skipTrivia();                         // 跳过空白和注释
            if (isAtEnd()) break;                 // 跳过 trivia 后可能已经到文件末尾
            tokens.push_back(readToken());        // 读取一个有效 token
        }
        tokens.push_back(Token{TokenKind::End, "", 0.0, location});  // 手动补 EOF token
        return tokens;  // 返回完整 token 序列
    }

private:
    string source;              // 源码全文
    size_t index = 0;           // 当前读取到 source 的下标
    SourceLocation location;    // 当前下标对应的行列号

    bool isAtEnd() const { return index >= source.size(); }  // 是否已经读完源码
    char peek() const { return isAtEnd() ? '\0' : source[index]; }  // 查看当前字符但不消耗
    char peekNext() const { return (index + 1 >= source.size()) ? '\0' : source[index + 1]; }  // 查看下一个字符

    char advance() {
        const char current = source[index++];  // 消耗当前字符并移动下标
        if (current == '\n') { location.line += 1; location.column = 1; }  // 换行：行号+1，列回到 1
        else { location.column += 1; }  // 普通字符：列号+1
        return current;  // 返回刚刚消耗的字符
    }

    void skipTrivia() {
        while (!isAtEnd()) {
            if (isspace(static_cast<unsigned char>(peek())) != 0) { advance(); continue; }  // 空白字符不产生 token
            if (peek() == '#') { while (!isAtEnd() && peek() != '\n') advance(); continue; }  // # 注释跳到行尾
            if (peek() == '/' && peekNext() == '/') {
                advance(); advance();  // 消耗两个斜杠
                while (!isAtEnd() && peek() != '\n') advance();  // // 注释跳到行尾
                continue;  // 继续检查后续空白/注释
            }
            break;  // 当前字符不是 trivia，交给 readToken()
        }
    }

    Token makeSimpleToken(TokenKind kind, SourceLocation start, string lexeme) {
        return Token{kind, std::move(lexeme), 0.0, start};  // 单字符 token 没有数值
    }

    Token readIdentifierOrKeyword() {
        const SourceLocation start = location;  // 记录 token 起始位置
        string lexeme;  // 收集标识符/关键字原文
        while (!isAtEnd() && (isalnum(static_cast<unsigned char>(peek())) != 0 || peek() == '_'))
            lexeme.push_back(advance());  // 标识符可包含字母、数字、下划线

        static const unordered_map<string, TokenKind> keywords = {
            {"LET", TokenKind::Let}, {"SET_COLOR", TokenKind::SetColor},
            {"SET_FILL", TokenKind::SetFill}, {"LINE", TokenKind::Line},
            {"RECT", TokenKind::Rect}, {"ROUND_RECT", TokenKind::RoundRect},
            {"CIRCLE", TokenKind::Circle}, {"ELLIPSE", TokenKind::Ellipse},
            {"POLYGON", TokenKind::Polygon}, {"ARC", TokenKind::Arc},
            {"BEZIER", TokenKind::Bezier}, {"STAR", TokenKind::StarShape},
            {"TEXT", TokenKind::Text}, {"TRANSLATE", TokenKind::Translate},
            {"ROTATE", TokenKind::Rotate}, {"SCALE", TokenKind::Scale},
            {"PUSH", TokenKind::Push}, {"POP", TokenKind::Pop},
        };
        const auto it = keywords.find(lexeme);  // 查表判断是否为保留字
        if (it != keywords.end()) return Token{it->second, lexeme, 0.0, start};  // 保留字 token
        return Token{TokenKind::Identifier, lexeme, 0.0, start};  // 普通变量名 token
    }

    Token readNumber() {
        const SourceLocation start = location;  // 数字 token 的起始位置
        string lexeme;                          // 数字原文
        bool seen_dot = false;                  // 防止出现多个小数点
        while (!isAtEnd()) {
            const char ch = peek();  // 查看当前字符决定是否属于数字
            if (isdigit(static_cast<unsigned char>(ch)) != 0) lexeme.push_back(advance());  // 数字位
            else if (ch == '.' && !seen_dot) { seen_dot = true; lexeme.push_back(advance()); }  // 第一个小数点
            else break;  // 非数字字符：数字 token 结束
        }
        return Token{TokenKind::Number, lexeme, stod(lexeme), start};  // 同时保存原文和 double 值
    }

    // ★【词法错误检查函数】readString —— 检查字符串是否合法闭合
    // 检测：字符串跨行（遇到 \n 无闭合引号）、文件末尾未闭合引号
    Token readString() {
        const SourceLocation start = location;  // 字符串起始引号的位置
        string lexeme;                          // 包含双引号的字符串原文
        lexeme.push_back(advance());            // 消耗开头的 "
        bool escaped = false;                   // 标记上一个字符是否为反斜杠
        while (!isAtEnd()) {
            const char ch = advance();  // 消耗字符串中的一个字符
            lexeme.push_back(ch);       // 保留原文，用于后续解码
            if (ch == '\n') throw ParseError("unterminated string literal", start);  // 【词法错误】字符串跨行（遇到换行仍无闭合引号）→ 抛异常，精确到起始引号位置
            if (escaped) { escaped = false; continue; }  // 被转义字符不具备特殊含义
            if (ch == '\\') { escaped = true; continue; }  // 下一个字符会被转义
            if (ch == '"') return Token{TokenKind::String, lexeme, 0.0, start};  // 找到闭合引号
        }
        throw ParseError("unterminated string literal", start);  // 【词法错误】文件末尾仍未找到闭合引号 → 抛异常
    }

    // ★【词法错误检查函数】readToken —— 非法字符兜底检测
    // 根据首字符分派到具体识别函数，default 分支捕获所有不属于合法 token 的字符（如 @ ~）
    Token readToken() {
        const SourceLocation start = location;  // 当前 token 的起始位置
        const char ch = peek();                 // 根据首字符决定 token 类型
        switch (ch) {
            case '(': advance(); return makeSimpleToken(TokenKind::LParen, start, "(");
            case ')': advance(); return makeSimpleToken(TokenKind::RParen, start, ")");
            case ',': advance(); return makeSimpleToken(TokenKind::Comma, start, ",");
            case ';': advance(); return makeSimpleToken(TokenKind::Semicolon, start, ";");
            case '=': advance(); return makeSimpleToken(TokenKind::Assign, start, "=");
            case '+': advance(); return makeSimpleToken(TokenKind::Plus, start, "+");
            case '-': advance(); return makeSimpleToken(TokenKind::Minus, start, "-");
            case '*': advance(); return makeSimpleToken(TokenKind::Star, start, "*");
            case '/': advance(); return makeSimpleToken(TokenKind::Slash, start, "/");
            case '^': advance(); return makeSimpleToken(TokenKind::Caret, start, "^");
            case '"': return readString();
            default:
                if (isalpha(static_cast<unsigned char>(ch)) != 0 || ch == '_')
                    return readIdentifierOrKeyword();
                if (isdigit(static_cast<unsigned char>(ch)) != 0 || ch == '.')
                    return readNumber();
                throw ParseError("unexpected character: " + string(1, ch), start);  // 【词法错误】非法字符兜底：不属于任何合法 token（如 @ ~）→ 抛异常
        }
    }
};

// ============================================================================
// ManualParser —— 手写递归下降语法分析器：token 序列 → AST
//
// 递归下降原理（自顶向下分析）：
//   为 CFG 文法中的每个非终结符写一个 C++ 解析函数。
//   从 parseProgram()（对应起始符号）开始，逐层向下调用，
//   最终在 parsePrimary() 中匹配具体的 Token（叶子节点），
//   然后逐层返回并组装 AST 节点。
//
// 左递归消解（以 parseAdditive 为例）：
//   文法：additive → additive (+|-) multiplicative
//   实现：先调 parseMultiplicative() 获取左操作数，
//         再用 while 循环处理后续的 (+|-) 和右操作数，
//         逐步构建左结合的 BinaryExpr 树。
//   效果：a+b+c 解析为 ((a+b)+c)
//
// 优先级实现（通过函数层级）：
//   低优先级 ← 外层的函数先被调用，但最后才完成归约
//   高优先级 ← 内层的函数后被调用，但先完成归约（先成为子树）
//
//   parseExpression       入口
//     parseAdditive       + -       外层，最低优先级
//       parseMultiplicative * /     中层
//         parseUnary      - x       内层（一元负号）
//           parsePower    ^         内层（乘方）
//             parsePrimary NUM/ID/() 最内层，最高优先级
//
// 预测性分派（语句部分）：
//   每种 DSL 关键字唯一对应一种语句类型。
//   parseStatement() 通过一系列 if(match(...)) 判断首 Token，
//   直接确定语句种类并调用对应的解析函数，无需回溯。
//   覆盖 18 种语句：LET、SET_COLOR、SET_FILL、10种图形、
//   3种变换、PUSH、POP。
// ============================================================================
class ManualParser {
public:
    // 构造时接收词法分析结果；语法分析只在 token 序列上移动 current 指针。
    explicit ManualParser(vector<Token> tokens_in) : tokens(std::move(tokens_in)) {}

    // parseProgram —— 解析整个程序：statement* END
    Program parseProgram() {
        Program program;  // 最终输出的 AST 根节点
        while (!check(TokenKind::End))
            program.statements.push_back(parseStatement());  // 每次解析一条顶层语句
        return program;  // End token 不进入 AST
    }

private:
    vector<Token> tokens;  // 词法分析产出的 token 序列
    size_t current = 0;    // 当前待匹配 token 的下标

    // ---- Token 流基本操作 ----
    bool check(TokenKind kind) const { return peek().kind == kind; }  // 判断当前 token 是否为指定类型
    const Token& peek() const { return tokens[current]; }             // 查看当前 token
    const Token& previous() const { return tokens[current - 1]; }     // 查看刚刚消耗的 token

    // match —— 条件消耗：匹配则前进并返回 true
    bool match(TokenKind kind) {
        if (check(kind)) { current += 1; return true; }  // 匹配成功：消费当前 token
        return false;  // 匹配失败：不移动 current
    }

    // ★【语法错误检查函数】consume —— 缺少必需分隔符/括号的检测
    // 强制消耗指定类型的 token，不匹配则抛异常（缺 ; , ( ) = 等都会经过这里）
    // 所有 parseLet/parseShape/parseSetColor 等语句解析函数的分隔符检查都委托给它
    const Token& consume(TokenKind kind, const string& message) {
        // 【语法错误】当前 token 不是期望类型（缺少 ; , ( ) = 等）→ 抛异常，报告位置和期望内容
        if (!check(kind))
            throw ParseError(message + ", got " + tokenKindName(peek().kind), peek().location);
        current += 1;       // 匹配成功后向前推进
        return previous();  // 返回刚刚消耗的 token，便于读取 lexeme/location
    }

    // ★【语法错误检查函数】parseStatement —— 未知语句开头的检测
    // 预测性分派：根据首 token 关键字匹配 18 种语句，全部不匹配则抛异常
    //
    // 【语句级 vs 表达式级语法检查的分工】
    // 本函数及下方的 parseLet/parseShape/parseSetColor 等属于"语句级语法检查"：
    //   - 验证语句的固定骨架结构（关键字 → 参数列表 → 分隔符 → 结束符）
    //   - 核心手段是 consume() 强制匹配固定 token，缺失则报语法错误
    //   - 中间嵌套调用 parseExpression() 进入"表达式级语法检查"
    // 表达式级语法检查（parseAdditive 等）负责：
    //   - 验证算式内部的递归嵌套结构（优先级、结合性、括号）
    //   - 核心手段是 match() + 循环/递归，同时构建 AST 子树
    // 两者合在一起才是完整的语法分析：一个管"语句长什么样"，一个管"表达式长什么样"
    StmtPtr parseStatement() {
        if (match(TokenKind::Let))        return parseLet(previous().location);
        if (match(TokenKind::SetColor))   return parseSetColor(previous().location);
        if (match(TokenKind::SetFill))    return parseSetFill(previous().location);
        if (match(TokenKind::Line))       return parseShape(ShapeKind::Line, 4, previous().location);
        if (match(TokenKind::Rect))       return parseShape(ShapeKind::Rect, 4, previous().location);
        if (match(TokenKind::RoundRect))  return parseShape(ShapeKind::RoundRect, 6, previous().location);
        if (match(TokenKind::Circle))     return parseShape(ShapeKind::Circle, 3, previous().location);
        if (match(TokenKind::Ellipse))    return parseShape(ShapeKind::Ellipse, 4, previous().location);
        if (match(TokenKind::Polygon))    return parsePolygon(previous().location);
        if (match(TokenKind::Arc))        return parseShape(ShapeKind::Arc, 5, previous().location);
        if (match(TokenKind::Bezier))     return parseShape(ShapeKind::Bezier, 8, previous().location);
        if (match(TokenKind::StarShape))  return parseShape(ShapeKind::Star, 5, previous().location);
        if (match(TokenKind::Text))       return parseText(previous().location);
        if (match(TokenKind::Translate))  return parseTransform(TransformKind::Translate, 2, previous().location);
        if (match(TokenKind::Rotate))     return parseTransform(TransformKind::Rotate, 1, previous().location);
        if (match(TokenKind::Scale))      return parseTransform(TransformKind::Scale, 2, previous().location);
        if (match(TokenKind::Push)) {
            consume(TokenKind::Semicolon, "expected ';' after PUSH");
            return make_unique<PushStmt>(previous().location);
        }
        if (match(TokenKind::Pop)) {
            consume(TokenKind::Semicolon, "expected ';' after POP");
            return make_unique<PopStmt>(previous().location);
        }
        throw ParseError("unexpected statement start: " + tokenKindName(peek().kind), peek().location);  // 【语法错误】首 token 不属于任何 18 种语句关键字 → 抛异常
    }

    // parseLet —— LET name = expr;
    StmtPtr parseLet(SourceLocation location) {
        const Token& identifier = consume(TokenKind::Identifier, "expected identifier after LET");  // 变量名
        consume(TokenKind::Assign, "expected '=' in LET statement");  // 等号
        ExprPtr value = parseExpression();  // 右侧表达式
        consume(TokenKind::Semicolon, "expected ';' after LET statement");  // 语句结束
        return make_unique<LetStmt>(identifier.lexeme, std::move(value), location);  // 构造 AST 节点
    }

    // parseSetColor —— SET_COLOR(r, g, b);
    StmtPtr parseSetColor(SourceLocation location) {
        consume(TokenKind::LParen, "expected '(' after SET_COLOR");  // 参数列表开始
        auto red = parseExpression();   consume(TokenKind::Comma, "expected ',' after red");
        auto green = parseExpression(); consume(TokenKind::Comma, "expected ',' after green");
        auto blue = parseExpression();  // 第三个颜色分量
        consume(TokenKind::RParen, "expected ')' after SET_COLOR arguments");  // 参数列表结束
        consume(TokenKind::Semicolon, "expected ';' after SET_COLOR");  // 语句结束
        return make_unique<SetColorStmt>(std::move(red), std::move(green), std::move(blue), location);  // 构造颜色语句
    }

    // parseSetFill —— SET_FILL(r, g, b);
    StmtPtr parseSetFill(SourceLocation location) {
        consume(TokenKind::LParen, "expected '(' after SET_FILL");  // 参数列表开始
        auto red = parseExpression();   consume(TokenKind::Comma, "expected ',' after red");
        auto green = parseExpression(); consume(TokenKind::Comma, "expected ',' after green");
        auto blue = parseExpression();  // 第三个颜色分量
        consume(TokenKind::RParen, "expected ')' after SET_FILL arguments");  // 参数列表结束
        consume(TokenKind::Semicolon, "expected ';' after SET_FILL");  // 语句结束
        return make_unique<SetFillStmt>(std::move(red), std::move(green), std::move(blue), location);  // 构造填充色语句
    }

    // parseShape —— 固定参数个数的图形语句：SHAPE_KIND(expr, expr, ...);
    StmtPtr parseShape(ShapeKind kind, int arity, SourceLocation location) {
        consume(TokenKind::LParen, "expected '(' after shape");  // 图形参数列表开始
        vector<ExprPtr> args;  // 收集图形参数表达式
        for (int i = 0; i < arity; ++i) {
            args.push_back(parseExpression());  // 解析第 i 个参数
            if (i + 1 < arity) consume(TokenKind::Comma, "expected ',' between shape arguments");  // 参数间逗号
        }
        consume(TokenKind::RParen, "expected ')' after shape arguments");  // 参数列表结束
        consume(TokenKind::Semicolon, "expected ';' after shape statement");  // 语句结束
        return make_unique<ShapeStmt>(kind, std::move(args), location);  // 构造统一图形语句
    }

    // parsePolygon —— POLYGON(x1,y1, x2,y2, ...); 变长参数
    StmtPtr parsePolygon(SourceLocation location) {
        consume(TokenKind::LParen, "expected '(' after POLYGON");  // 多边形参数列表开始
        vector<ExprPtr> args;  // POLYGON 参数个数不固定
        if (!check(TokenKind::RParen)) {
            args.push_back(parseExpression());  // 至少先解析一个参数
            while (match(TokenKind::Comma)) args.push_back(parseExpression());  // 逗号后继续解析参数
        }
        consume(TokenKind::RParen, "expected ')' after POLYGON arguments");  // 参数列表结束
        consume(TokenKind::Semicolon, "expected ';' after POLYGON");  // 语句结束
        return make_unique<ShapeStmt>(ShapeKind::Polygon, std::move(args), location);  // 合法性留给语义阶段检查
    }

    // parseText —— TEXT(x, y, size, "content");
    StmtPtr parseText(SourceLocation location) {
        consume(TokenKind::LParen, "expected '(' after TEXT");  // 文字参数列表开始
        vector<ExprPtr> args;  // 前三个参数是 x、y、字号
        for (int i = 0; i < 3; ++i) {
            args.push_back(parseExpression());  // 解析 x/y/size
            consume(TokenKind::Comma, "expected ',' in TEXT arguments");  // 数值参数后必须有逗号
        }
        const Token& text = consume(TokenKind::String, "expected string content in TEXT");  // 第四个参数是字符串
        consume(TokenKind::RParen, "expected ')' after TEXT arguments");  // 参数列表结束
        consume(TokenKind::Semicolon, "expected ';' after TEXT");  // 语句结束
        return make_unique<TextStmt>(std::move(args), decodeStringLiteral(text.lexeme), location);  // 字符串在 AST 中存解码值
    }

    // parseTransform —— 固定参数个数的变换语句
    StmtPtr parseTransform(TransformKind kind, int arity, SourceLocation location) {
        consume(TokenKind::LParen, "expected '(' after transform");  // 变换参数列表开始
        vector<ExprPtr> args;  // 收集变换参数表达式
        for (int i = 0; i < arity; ++i) {
            args.push_back(parseExpression());  // 解析第 i 个变换参数
            if (i + 1 < arity) consume(TokenKind::Comma, "expected ',' between transform arguments");  // 参数间逗号
        }
        consume(TokenKind::RParen, "expected ')' after transform arguments");  // 参数列表结束
        consume(TokenKind::Semicolon, "expected ';' after transform");  // 语句结束
        return make_unique<TransformStmt>(kind, std::move(args), location);  // 构造变换 AST 节点
    }

    // ====================================================================
    // 表达式解析（递归下降，按优先级分层）—— "表达式级语法检查"
    //
    // 与上方语句级解析的关系：
    //   语句级（parseLet/parseShape等）用 consume() 验证固定骨架（; , ( ) =）
    //   表达式级（下方函数）用 match()+循环/递归 验证算式结构并构建 AST 子树
    //   语句级函数通过 parseExpression() 调用进入表达式级，两者嵌套协作
    //
    // 核心机制：每个非终结符对应一个函数，函数调用栈深度体现优先级。深度越深优先级越高。
    // 以解析 -3 + 5 * 2 为例：
    //   parseExpression()
    //     → parseAdditive()
    //       → parseMultiplicative() → parseUnary()
    //         → 匹配 '-' → parseUnary() → parsePower() → parsePrimary()
    //           → NUMBER(3) → 返回 Unary(-, 3) → ... → 返回 Unary(-,3)
    //       → 匹配 '+' → parseMultiplicative()
    //         → parseUnary() → NUMBER(5) → 返回 5
    //         → 匹配 '*' → parseUnary() → NUMBER(2) → 返回 2
    //         → 返回 Binary(*, 5, 2)
    //       → 返回 Binary(+, Unary(-,3), Binary(*,5,2))
    // 结果：-3 + 5 * 2 = (-3) + (5 * 2)，乘号优先级正确体现
    //
    // 左结合用 while 循环实现（a+b+c = (a+b)+c）
    // 右结合用递归实现（parseUnary 调自身支持 --x）
    // 括号不产生 AST 节点，只改变解析路径
    //
    // 优先级：+(低) → * → 一元- → ^ → primary(高)
    // ====================================================================

    // parseExpression —— 入口，委托给最低优先级的 parseAdditive
    ExprPtr parseExpression() { return parseAdditive(); }

    // parseAdditive —— + 和 -，左结合
    // 文法：additive → additive (+|-) multiplicative
    // 实现：先调 parseMultiplicative 获取左操作数，while 循环消化后续 (+|-)
    ExprPtr parseAdditive() {
        ExprPtr expr = parseMultiplicative();
        while (match(TokenKind::Plus) || match(TokenKind::Minus)) {
            const Token op = previous();
            auto right = parseMultiplicative();
            expr = make_unique<BinaryExpr>(op.kind, std::move(expr), std::move(right), op.location);
        }
        return expr;
    }

    // parseMultiplicative —— * 和 /，左结合
    // 文法：multiplicative → multiplicative (*|/) unary
    // 比 parseAdditive 低一层，所以乘除优先于加减
    ExprPtr parseMultiplicative() {
        ExprPtr expr = parseUnary();
        while (match(TokenKind::Star) || match(TokenKind::Slash)) {
            const Token op = previous();
            auto right = parseUnary();
            expr = make_unique<BinaryExpr>(op.kind, std::move(expr), std::move(right), op.location);
        }
        return expr;
    }

    // parseUnary —— 一元负号，右结合
    // 文法：unary → (-) unary | power
    // 递归调用自身：--x 解析为 Unary(-, Unary(-, x))
    // %prec UMINUS：优先级高于乘除，低于乘方
    ExprPtr parseUnary() {
        if (match(TokenKind::Minus)) {
            const Token op = previous();
            return make_unique<UnaryExpr>(TokenKind::Minus, parseUnary(), op.location);
        }
        return parsePower();
    }

    // parsePower —— 乘方 ^，右结合
    // 文法：power → primary (^ unary)?
    // 右侧调 parseUnary 而非 parsePower，支持 a^-b 写法
    // 右结合：a^b^c = a^(b^c) 通过递归嵌套实现
    ExprPtr parsePower() {
        ExprPtr left = parsePrimary();
        if (match(TokenKind::Caret)) {
            const Token op = previous();
            auto right = parseUnary();
            left = make_unique<BinaryExpr>(op.kind, std::move(left), std::move(right), op.location);
        }
        return left;
    }

    // ★【语法错误检查函数】parsePrimary —— 表达式缺失的检测
    // 文法：primary → NUMBER | IDENTIFIER | ( expression )
    // 括号不产生额外 AST 节点，只改变解析路径
    // 当前 token 既不是数字、也不是变量、也不是左括号 → 说明该有表达式的地方是空的
    ExprPtr parsePrimary() {
        if (match(TokenKind::Number))
            return make_unique<NumberExpr>(previous().number_value, previous().location);
        if (match(TokenKind::Identifier))
            return make_unique<VariableExpr>(previous().lexeme, previous().location);
        if (match(TokenKind::LParen)) {
            auto expr = parseExpression();
            consume(TokenKind::RParen, "expected ')' after expression");
            return expr;
        }
        throw ParseError("expected expression", peek().location);  // 【语法错误】该有表达式的地方什么都没有（如 LET x = ;）→ 抛异常
    }
};

}  // namespace

// 对外：手写词法入口
vector<Token> tokenizeManualFile(const string& path) {
    return ManualLexer(readFile(path)).tokenize();  // 文件 → 源码字符串 → token 序列
}

// 对外：手写语法入口（先词法分析，再语法分析）
Program parseManualFile(const string& path) {
    return ManualParser(tokenizeManualFile(path)).parseProgram();  // token 序列 → AST Program
}

}  // namespace drawlang
