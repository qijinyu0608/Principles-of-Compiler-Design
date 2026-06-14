# 答辩手写代码速记

## 推荐背诵片段：表达式语法分析

这段代码体现了递归下降语法分析的核心：**按照文法读取 Token，并构造 AST**。

```cpp
ExprPtr parseExpression() {
    return parseAdditive();
}

ExprPtr parseAdditive() {
    ExprPtr expr = parsePrimary();

    while (match(TokenKind::Plus) || match(TokenKind::Minus)) {
        Token op = previous();
        ExprPtr right = parsePrimary();
        expr = make_unique<BinaryExpr>(
            op.kind, std::move(expr), std::move(right), op.location
        );
    }

    return expr;
}

ExprPtr parsePrimary() {
    if (match(TokenKind::Number))
        return make_unique<NumberExpr>(previous().number_value, previous().location);

    if (match(TokenKind::Identifier))
        return make_unique<VariableExpr>(previous().lexeme, previous().location);

    throw ParseError("expected expression", peek().location);
}
```

## 答辩解释

`parseExpression()` 是表达式解析入口。

`parseAdditive()` 负责解析加减表达式。它先解析一个基本表达式，然后用 `while` 循环继续识别后面的 `+` 或 `-`。每遇到一个运算符，就构造一个 `BinaryExpr` 节点。

`parsePrimary()` 负责解析最基本的表达式，包括数字和变量。

## 一句话总结

这段代码的作用是：**把 Token 序列转换成表达式 AST，是手写递归下降语法分析的核心部分。**

