const fs = require("fs");
const path = require("path");
const pptxgen = require("pptxgenjs");

const ROOT = path.join(__dirname, "..");
const OUT = path.join(__dirname, "DrawLang-答辩PPT.pptx");
const IMG = path.join(__dirname, "images");

const pptx = new pptxgen();
pptx.defineLayout({ name: "DRAWLANG_WIDE", width: 13.333, height: 7.5 });
pptx.layout = "DRAWLANG_WIDE";
pptx.author = "戚晋瑜";
pptx.company = "北京林业大学";
pptx.subject = "编译原理课程设计答辩";
pptx.title = "DrawLang 绘图语言编译器/解释器";
pptx.lang = "zh-CN";
pptx.theme = {
  headFontFace: "Microsoft YaHei UI",
  bodyFontFace: "Microsoft YaHei UI",
  lang: "zh-CN",
};
pptx.margin = 0;

const W = 13.333;
const H = 7.5;
const M = 0.48;
const TOTAL = 12;

const C = {
  ink: "0B1F3A",
  muted: "536173",
  light: "F5F7FA",
  paper: "FFFFFF",
  line: "D8E0EA",
  dark: "0B1F3A",
  dark2: "183659",
  green: "0B1F3A",
  green2: "EEF3F8",
  amber: "0B1F3A",
  amber2: "F5F7FA",
  red: "0B1F3A",
  red2: "EEF3F8",
  blue: "0B1F3A",
  blue2: "EEF3F8",
  white: "FFFFFF",
  codeBg: "F8FAFC",
};

function exists(name) {
  return fs.existsSync(path.join(IMG, name));
}

function slideBg(slide, color = C.paper) {
  slide.background = { color };
}

function rect(slide, x, y, w, h, fill, line = fill, width = 0) {
  slide.addShape(pptx.ShapeType.rect, {
    x, y, w, h,
    fill: { color: fill },
    line: { color: line, width },
  });
}

function roundRect(slide, x, y, w, h, fill, line = fill, width = 0) {
  slide.addShape(pptx.ShapeType.roundRect, {
    x, y, w, h,
    fill: { color: fill },
    line: { color: line, width },
    radius: 0.08,
  });
}

function text(slide, str, x, y, w, h, opt = {}) {
  const baseSize = opt.fontSize || 13;
  slide.addText(str, {
    x, y, w, h,
    margin: opt.margin ?? 0,
    fontFace: opt.fontFace || "Microsoft YaHei UI",
    fontSize: baseSize + 1,
    bold: !!opt.bold,
    italic: !!opt.italic,
    color: opt.color || C.ink,
    align: opt.align || "left",
    valign: opt.valign || "top",
    fit: opt.fit || "shrink",
    breakLine: false,
    charSpacing: opt.charSpacing,
    paraSpaceAfterPt: opt.paraSpaceAfterPt,
  });
}

function mono(slide, str, x, y, w, h, opt = {}) {
  text(slide, str, x, y, w, h, {
    ...opt,
    fontFace: "Consolas",
    fontSize: opt.fontSize || 10.5,
  });
}

function footer(slide, page, dark = false) {
  const color = C.muted;
  mono(slide, "DrawLang · Compiler Design", M, H - 0.42, 3.2, 0.18, { color, fontSize: 8.3, charSpacing: 0.8 });
  mono(slide, `戚晋瑜 · 231002208 · 计算机232`, 4.0, H - 0.42, 3.7, 0.18, { color, fontSize: 8.3, align: "center" });
  mono(slide, `${String(page).padStart(2, "0")} / ${TOTAL}`, W - M - 0.9, H - 0.42, 0.9, 0.18, { color, fontSize: 8.3, align: "right" });
}

function title(slide, page, label, heading, sub = "", opt = {}) {
  slideBg(slide, C.paper);
  const color = C.ink;
  const muted = C.muted;
  mono(slide, label.toUpperCase(), M, 0.35, 4.8, 0.24, { color: muted, fontSize: 8.6, charSpacing: 1.3 });
  text(slide, heading, M, 0.86, opt.w || 8.5, opt.h || 0.58, { color, fontSize: opt.size || 30, bold: true, fit: "shrink" });
  if (sub) text(slide, sub, M, 1.52, opt.sw || 7.7, 0.38, { color: muted, fontSize: 12.5, fit: "shrink" });
  footer(slide, page, false);
}

function pill(slide, str, x, y, w, fill = C.green2, color = C.green) {
  roundRect(slide, x, y, w, 0.3, fill, fill, 0);
  mono(slide, str, x + 0.12, y + 0.08, w - 0.24, 0.11, { color, fontSize: 7.8, bold: true, align: "center", fit: "shrink" });
}

function card(slide, x, y, w, h, head, body, opt = {}) {
  rect(slide, x, y, w, h, opt.fill || C.white, opt.line || C.line, opt.lineWidth ?? 0.5);
  text(slide, head, x + 0.18, y + 0.16, w - 0.36, 0.28, { fontSize: opt.headSize || 13.2, bold: true, color: opt.headColor || C.ink, fit: "shrink" });
  text(slide, body, x + 0.18, y + 0.52, w - 0.36, h - 0.62, { fontSize: opt.bodySize || 10.7, color: opt.bodyColor || C.muted, fit: "shrink" });
}

function codeBox(slide, code, x, y, w, h, opt = {}) {
  rect(slide, x, y, w, h, opt.fill || C.codeBg, opt.line || C.line, opt.lineWidth ?? 0.5);
  mono(slide, code, x + 0.16, y + 0.15, w - 0.32, h - 0.3, {
    color: opt.color || C.ink,
    fontSize: opt.fontSize || 9.5,
    fit: "shrink",
    breakLine: false,
  });
}

function image(slide, name, x, y, w, h) {
  const p = path.join(IMG, name);
  if (fs.existsSync(p)) {
    slide.addImage({ path: p, x, y, w, h, sizing: { type: "contain", x, y, w, h } });
  } else {
    rect(slide, x, y, w, h, C.blue2, C.blue2, 0);
    text(slide, name, x + 0.15, y + h / 2 - 0.12, w - 0.3, 0.24, { color: C.blue, fontSize: 10, align: "center" });
  }
}

function arrow(slide, x1, y1, x2, y2, color = C.ink) {
  slide.addShape(pptx.ShapeType.line, {
    x: x1, y: y1, w: x2 - x1, h: y2 - y1,
    line: { color, width: 1.4, beginArrowType: "none", endArrowType: "triangle" },
  });
}

function row(slide, cols, x, y, widths, h, fills = []) {
  let cx = x;
  cols.forEach((v, i) => {
    rect(slide, cx, y, widths[i], h, fills[i] || C.white, C.line, 0.45);
    text(slide, v, cx + 0.08, y + 0.06, widths[i] - 0.16, h - 0.12, { fontSize: 8.8, fit: "shrink" });
    cx += widths[i];
  });
}

function slide1() {
  const s = pptx.addSlide();
  slideBg(s, C.paper);
  rect(s, 0, 0, W, 0.62, C.green2, C.green2);
  rect(s, 0, 6.72, W, 0.78, C.light, C.light);
  mono(s, "SOURCE → TOKEN → AST → SEMANTIC → SCENE → SVG", M, 0.36, 7.2, 0.18, { color: C.green, fontSize: 8.8, charSpacing: 1.2 });
  text(s, "DrawLang", M, 1.22, 6.8, 0.72, { color: C.ink, fontSize: 48, bold: true });
  text(s, "绘图语言编译器 / 解释器", M, 1.98, 6.4, 0.38, { color: C.green, fontSize: 19, bold: true });
  text(s, "用一套轻量 DSL 描述二维图形，完成词法分析、语法分析、AST 构建、语义检查、解释执行和 SVG 渲染。", M, 2.62, 6.7, 0.72, { color: C.muted, fontSize: 13.5 });
  codeBox(s, [
    "LET r = 50;",
    "SET_FILL(255, 230, 120);",
    "CIRCLE(120, 120, r);",
    "TEXT(90, 310, 24, \"DrawLang\");",
  ].join("\n"), 8.0, 1.28, 4.25, 1.55, { fontSize: 11.4, fill: C.white });
  image(s, "09-demo.png", 7.65, 3.22, 4.9, 2.75);
  text(s, "成员：戚晋瑜 · 231002208 · 计算机232\n日期：2026-05-24", M, 6.74, 5.5, 0.38, { color: C.muted, fontSize: 10.8 });
}

function slide2() {
  const s = pptx.addSlide();
  title(s, 2, "system overview", "系统总览：一条完整流水线", "每个阶段只做一件事，两套前端共用同一套 AST、语义分析、解释器和 SVG 后端。");
  const steps = [
    ["01", ".dsl 源码", "readFile()"],
    ["02", "词法分析", "ManualLexer::tokenize() / fb_lex()"],
    ["03", "语法分析", "ManualParser::parseProgram() / fb_parse()"],
    ["04", "AST", "Program / Stmt / Expr"],
    ["05", "语义分析", "SemanticAnalyzer::check()"],
    ["06", "解释执行", "Interpreter::execute()"],
    ["07", "SVG 输出", "SvgRenderer::write()"],
  ];
  const y = 2.28;
  const w = 1.62;
  steps.forEach((st, i) => {
    const x = M + i * 1.78;
    rect(s, x, y, w, 1.12, i === 0 || i === 6 ? C.amber2 : i === 4 ? C.red2 : C.green2, C.line, 0.3);
    mono(s, st[0], x + 0.13, y + 0.12, 0.34, 0.16, { color: C.muted, fontSize: 7.6, bold: true });
    text(s, st[1], x + 0.13, y + 0.37, w - 0.26, 0.22, { fontSize: 11.3, bold: true, fit: "shrink" });
    mono(s, st[2], x + 0.13, y + 0.74, w - 0.26, 0.18, { color: i === 4 ? C.red : C.green, fontSize: 7.7, fit: "shrink" });
    if (i < steps.length - 1) arrow(s, x + w + 0.06, y + 0.56, x + 1.73, y + 0.56, C.muted);
  });
  card(s, M, 4.1, 3.65, 1.45, "双前端", "manual 模式：手写词法 + 递归下降。\nbison 模式：Flex DFA + Bison LALR(1)。两者最后都输出 Program AST。", { fill: C.white });
  card(s, 4.85, 4.1, 3.65, 1.45, "共享后端", "AST 之后不再区分来源。语义分析先拦截非法程序，解释器再把语句求值成 DrawCommand。", { fill: C.white });
  card(s, 9.02, 4.1, 3.55, 1.45, "可展示产物", "支持 --dump-tokens、--dump-ast 和 SVG 输出；课程报告可直接展示 token、AST、错误诊断和图形结果。", { fill: C.white });
}

function slide3() {
  const s = pptx.addSlide();
  title(s, 3, "project structure", "项目目录结构", "可以按“接口定义 → 前端分析 → 后端执行 → 样例测试”的顺序理解整个工程。");
  codeBox(s, [
    ".",
    "├── Makefile              # 一键编译、测试、清理",
    "├── include/              # 先看这里：公共数据结构和接口",
    "│   ├── ast.hpp           # Token、表达式节点、语句节点、Program",
    "│   ├── frontend.hpp      # manual / bison 两套前端的统一入口",
    "│   └── runtime.hpp       # 语义检查、Scene、Interpreter、SvgRenderer",
    "├── src/                  # 真正实现逻辑的地方",
    "│   ├── main.cpp          # 读命令行参数，串起完整流水线",
    "│   ├── manual_frontend.cpp # 手写词法分析 + 手写递归下降语法分析",
    "│   ├── core.cpp          # AST 打印、语义检查、解释执行、SVG 渲染",
    "│   └── flex_bison/       # 自动生成前端相关文件",
    "│       ├── lexer.l       # 用正则写词法规则，交给 Flex 生成扫描器",
    "│       ├── parser.y      # 用文法写语法规则，交给 Bison 生成解析器",
    "│       └── adapter.cpp   # 把生成器的 C 风格接口接回 C++ AST",
    "├── examples/ok/          # 正确 DSL：用来展示能画什么",
    "├── examples/error/       # 错误 DSL：用来展示能检查什么",
    "└── tests/run_tests.sh    # 批量跑 token、AST、SVG 和错误样例",
  ].join("\n"), M, 1.9, 6.05, 4.95, { fontSize: 7.2 });
  const blocks = [
    ["先看 include/", "这里像“说明书”：规定 token 长什么样、AST 有哪些节点、后端对外提供哪些类。"],
    ["再看两个前端", "manual_frontend.cpp 是自己写的分析器；flex_bison/ 是用工具生成的分析器。两者目标都是生成同一种 Program AST。"],
    ["重点看 core.cpp", "AST 之后的流程都在这里：先检查语义，再把语句解释成绘图命令，最后写成 SVG。"],
    ["最后跑 examples 和 tests", "ok 样例证明功能能跑通；error 样例证明错误能被发现；测试脚本把这些检查串起来。"],
  ];
  blocks.forEach((b, i) => card(s, 6.9, 1.9 + i * 1.18, 5.35, 0.92, b[0], b[1], { bodySize: 9.2, headSize: 12.0 }));
}

function slide4() {
  const s = pptx.addSlide();
  title(s, 4, "dsl features", "DSL 语言功能", "语法保持小而完整：变量、颜色、图形、文字、坐标变换、变换栈和算术表达式。");
  const x = M, y = 1.95;
  const widths = [1.2, 3.15, 2.75, 5.1];
  row(s, ["", "", "", ""], x, y, widths, 0.36, [C.green2, C.green2, C.green2, C.green2]);
  text(s, "类别", x + 0.08, y + 0.08, widths[0] - 0.16, 0.13, { color: C.green, fontSize: 8.8, bold: true });
  text(s, "指令", x + widths[0] + 0.08, y + 0.08, widths[1] - 0.16, 0.13, { color: C.green, fontSize: 8.8, bold: true });
  text(s, "例子", x + widths[0] + widths[1] + 0.08, y + 0.08, widths[2] - 0.16, 0.13, { color: C.green, fontSize: 8.8, bold: true });
  text(s, "说明", x + widths[0] + widths[1] + widths[2] + 0.08, y + 0.08, widths[3] - 0.16, 0.13, { color: C.green, fontSize: 8.8, bold: true });
  const rows = [
    ["变量", "LET x = expr;", "LET r = 50;", "定义数值变量，后续表达式可直接引用。"],
    ["颜色", "SET_COLOR / SET_FILL", "SET_FILL(255,230,120);", "描边色与填充色分开维护，开放曲线不使用 fill。"],
    ["基本图形", "LINE / RECT / CIRCLE / ELLIPSE", "CIRCLE(cx,cy,r);", "覆盖直线、矩形、圆、椭圆。"],
    ["扩展图形", "ROUND_RECT / ARC / BEZIER / STAR / POLYGON", "BEZIER(...);", "支持圆角、圆弧、三阶贝塞尔、星形和多边形。"],
    ["文字", "TEXT(x,y,size,\"内容\");", "TEXT(90,310,24,\"DrawLang\");", "字符串字面量单独进入 TextStmt。"],
    ["变换", "TRANSLATE / ROTATE / SCALE", "ROTATE(30);", "用矩阵累积影响后续绘图。"],
    ["栈", "PUSH / POP", "PUSH; ... POP;", "保存和恢复当前变换状态。"],
    ["表达式", "+ - * / ^ 括号 变量 一元负号", "x + 5 * 2", "语法层处理优先级，语义层检查除零和有限值。"],
  ];
  rows.forEach((r, i) => row(s, r, x, y + 0.36 + i * 0.48, widths, 0.48, i % 2 ? [C.paper, C.paper, C.paper, C.paper] : [C.white, C.white, C.white, C.white]));
  card(s, M, 6.05, 5.8, 0.55, "设计取舍", "DSL 不追求通用编程语言能力，只保留绘图任务需要的表达式、状态和命令。语法越小，词法、语法、语义、解释各阶段越容易展示。", { bodySize: 9.2 });
  pill(s, "18 statement forms", 6.55, 6.18, 1.55, C.green2, C.green);
  pill(s, "10 shape/text commands", 8.35, 6.18, 1.75, C.amber2, C.amber);
  pill(s, "shared AST backend", 10.35, 6.18, 1.75, C.blue2, C.blue);
}

function slide5() {
  const s = pptx.addSlide();
  title(s, 5, "lexical analysis", "词法分析：先把源码切成 Token", "词法分析不理解整句话的结构，只负责把字符分组：这是关键字、这是数字、这是括号、这是分号。");
  card(s, M, 2.0, 3.2, 1.08, "输入 / 输出", "输入是一整段 .dsl 文本。\n输出是一串 Token，每个 Token 带类型、原文、数值和行列号。", { fill: C.green2, bodySize: 9.8 });
  card(s, M, 3.28, 3.2, 1.1, "tokenize()", "主循环很简单：先跳过空白和注释，再调用 readToken() 读一个有效词法单元，最后补一个 End。", { bodySize: 9.6 });
  card(s, M, 4.58, 3.2, 1.12, "readToken()", "看当前字符决定怎么读：数字读成 Number；字母读成关键字或变量名；双引号读成字符串；括号逗号分号直接返回。", { bodySize: 9.2 });
  const x = 4.15;
  codeBox(s, "CIRCLE(120, 120, 50);", x, 2.0, 3.15, 0.62, { fontSize: 13 });
  const toks = ["CIRCLE", "(", "120", ",", "120", ",", "50", ")", ";", "End"];
  toks.forEach((t, i) => {
    const tx = x + (i % 5) * 0.62;
    const ty = 3.0 + Math.floor(i / 5) * 0.64;
    rect(s, tx, ty, 0.52, 0.34, i === 0 ? C.amber2 : C.white, i === 0 ? C.amber : C.line, 0.5);
    mono(s, t, tx + 0.04, ty + 0.11, 0.44, 0.1, { color: i === 0 ? C.amber : C.ink, fontSize: 7.2, align: "center", fit: "shrink" });
  });
  card(s, 7.85, 2.0, 4.7, 1.0, "关键字表", "变量名和关键字长得都像单词，所以先读完整单词，再查表。查到 CIRCLE 就是图形命令；查不到就是普通变量名。", { bodySize: 9.4 });
  card(s, 7.85, 3.3, 4.7, 1.0, "位置追踪", "每读走一个字符就更新 line / column。这样后面报错时可以告诉用户：错误在第几行第几列。", { bodySize: 9.6 });
  codeBox(s, [
    "NUMBER|120|1|8|120.000000",
    "COMMA|,|1|11",
    "NUMBER|120|1|13|120.000000",
    "SEMICOLON|;|1|21",
  ].join("\n"), 7.85, 4.75, 4.7, 0.9, { fontSize: 9 });
}

function slide6() {
  const s = pptx.addSlide();
  title(s, 6, "manual frontend", "手工前端：递归下降生成 AST", "这一页讲自己写的前端：ManualLexer 负责切 Token，ManualParser 负责把 Token 组织成树。");
  card(s, M, 1.95, 3.45, 1.02, "输入 / 输出", "输入是 Token 流。\n输出是 Program 根节点，里面按顺序保存每条语句和表达式子树。", { fill: C.green2, bodySize: 9.8 });
  card(s, M, 3.18, 3.45, 1.18, "语句解析", "parseStatement() 先看开头的 token。开头是 LET 就解析变量定义；开头是 CIRCLE 就解析圆；开头是 PUSH/POP 就解析栈操作。", { bodySize: 9.2 });
  card(s, M, 4.56, 3.45, 1.1, "左递归消解", "表达式不能直接写成“表达式 + 表达式”那样递归调用自己，否则会死循环。所以代码用 while 循环逐个接住后面的 + / -。", { bodySize: 9.2 });
  const x = 4.25;
  codeBox(s, [
    "parseExpression()",
    "  → parseAdditive()        + -",
    "    → parseMultiplicative() * /",
    "      → parseUnary()        -x",
    "        → parsePower()      ^",
    "          → parsePrimary()  NUM ID ()",
  ].join("\n"), x, 1.95, 4.05, 1.95, { fontSize: 10.8 });
  text(s, "调用深度决定优先级", x, 4.25, 3.6, 0.24, { color: C.green, fontSize: 13.5, bold: true });
  text(s, "讲 3 + 5 * 2 时可以这样说：外层先看到加法，但右边的 5 * 2 会先在更内层解析完成，所以 AST 里先形成乘法子树，再挂到加法右边。", x, 4.62, 3.95, 0.74, { color: C.muted, fontSize: 10.5 });
  rect(s, 8.85, 2.0, 3.55, 0.52, C.amber2, C.amber, 0.6);
  mono(s, "3 + 5 * 2", 9.1, 2.18, 3.0, 0.12, { color: C.amber, fontSize: 11.5, align: "center" });
  rect(s, 9.45, 3.1, 1.0, 0.36, C.white, C.line, 0.5);
  mono(s, "+", 9.86, 3.21, 0.16, 0.1, { fontSize: 10, align: "center" });
  rect(s, 8.85, 4.02, 1.0, 0.36, C.white, C.line, 0.5);
  mono(s, "3", 9.28, 4.13, 0.12, 0.1, { fontSize: 10, align: "center" });
  rect(s, 10.15, 4.02, 1.0, 0.36, C.white, C.line, 0.5);
  mono(s, "*", 10.58, 4.13, 0.12, 0.1, { fontSize: 10, align: "center" });
  rect(s, 9.85, 4.95, 0.8, 0.34, C.green2, C.green, 0.5);
  mono(s, "5", 10.18, 5.06, 0.12, 0.1, { fontSize: 9.5, align: "center" });
  rect(s, 10.95, 4.95, 0.8, 0.34, C.green2, C.green, 0.5);
  mono(s, "2", 11.28, 5.06, 0.12, 0.1, { fontSize: 9.5, align: "center" });
  arrow(s, 9.95, 3.47, 9.35, 4.0, C.muted);
  arrow(s, 10.05, 3.47, 10.65, 4.0, C.muted);
  arrow(s, 10.55, 4.39, 10.25, 4.92, C.muted);
  arrow(s, 10.65, 4.39, 11.35, 4.92, C.muted);
}

function slide7() {
  const s = pptx.addSlide();
  title(s, 7, "auto frontend", "自动生成前端：Flex + Bison", "这一页讲工具生成的前端：我们写规则，Flex/Bison 生成扫描器和解析器，最后也得到同一种 AST。");
  card(s, M, 1.9, 3.45, 1.36, "Flex：lexer.l", "lexer.l 里写的是词法规则。可以理解成“遇到什么字符模式，就返回什么 token”。Flex 会把这些规则生成 fb_lexer.cpp。", { fill: C.green2, bodySize: 9.1 });
  card(s, M, 3.55, 3.45, 1.38, "Bison：parser.y", "parser.y 里写的是语法规则。Bison 运行时维护一个分析栈，看到 token 后决定是继续读入，还是把一段内容归约成更大的语法结构。", { fill: C.blue2, bodySize: 9.0 });
  card(s, M, 5.22, 3.45, 0.78, "adapter.cpp", "生成器接口偏 C 风格；adapter.cpp 负责把裸指针和全局状态接回项目里的 C++ AST。", { bodySize: 8.9 });
  codeBox(s, [
    "state 47",
    "",
    "26 expression: additive .",
    "27 additive: additive . PLUS multiplicative",
    "28         | additive . MINUS multiplicative",
    "",
    "PLUS   shift, and go to state 72",
    "MINUS  shift, and go to state 73",
    "$default  reduce using rule 26 (expression)",
  ].join("\n"), 4.25, 1.9, 4.0, 2.28, { fontSize: 8.4 });
  text(s, "state 47 怎么讲", 4.25, 4.48, 3.6, 0.22, { color: C.green, fontSize: 13, bold: true });
  text(s, "已经识别出一个 additive。如果后面还有 + 或 -，说明表达式还没结束，就继续读入；如果后面不是加减号，就把 additive 当成 expression。", 4.25, 4.84, 3.9, 0.74, { color: C.muted, fontSize: 9.8 });
  const flow = [
    ["lexer.l", "写正则规则"],
    ["fb_lexer.cpp", "生成扫描器"],
    ["parser.y", "写语法规则"],
    ["fb_parser.cpp", "生成解析器"],
    ["adapter.cpp", "接回 AST"],
  ];
  flow.forEach((f, i) => {
    const x = 8.75;
    const yy = 1.9 + i * 0.72;
    rect(s, x, yy, 3.45, 0.43, i === 4 ? C.amber2 : C.white, i === 4 ? C.amber : C.line, 0.5);
    mono(s, f[0], x + 0.14, yy + 0.14, 1.2, 0.1, { color: i === 4 ? C.amber : C.ink, fontSize: 8.3, bold: true });
    text(s, f[1], x + 1.52, yy + 0.1, 1.7, 0.14, { color: C.muted, fontSize: 8.7 });
    if (i < flow.length - 1) arrow(s, x + 1.72, yy + 0.45, x + 1.72, yy + 0.7, C.muted);
  });
  card(s, 8.75, 5.74, 3.45, 0.62, "和手写版的关系", "手写版和自动版只是在 AST 之前不同；AST 之后的语义检查、解释执行、SVG 渲染完全共用。", { bodySize: 8.8 });
}

function slide8() {
  const s = pptx.addSlide();
  title(s, 8, "abstract syntax tree", "AST：把扁平 Token 变成树形程序结构", "定义位置：include/ast.hpp。AST 可以理解成“程序结构图”，后面的语义检查和解释执行都读它。");
  card(s, M, 2.0, 3.0, 1.15, "Token 流", "Token 是一长串词法单元，只说明“这是什么词”。\n它还看不出哪个表达式属于哪个图形参数。", { fill: C.amber2, bodySize: 9.7 });
  card(s, M, 3.55, 3.0, 1.15, "AST", "AST 是树形结构，能表达父子关系。\n比如 CIRCLE 有 3 个参数，x+10 又是一个加法子树。", { fill: C.green2, bodySize: 9.7 });
  codeBox(s, "CIRCLE(x + 10, y, r);", 4.1, 2.0, 3.35, 0.55, { fontSize: 12.5 });
  codeBox(s, [
    "CIRCLE | ( | x | + | 10 | , | y | , | r | ) | ;",
    "Token 只知道每个片段是什么，不知道谁属于谁。",
  ].join("\n"), 4.1, 2.85, 3.35, 0.78, { fontSize: 8.4, fill: C.white });
  const tx = 8.15;
  rect(s, tx + 1.1, 1.92, 1.35, 0.36, C.amber2, C.amber, 0.5);
  mono(s, "Shape(CIRCLE)", tx + 1.2, 2.04, 1.15, 0.1, { color: C.amber, fontSize: 8.2, align: "center" });
  rect(s, tx, 3.0, 1.35, 0.36, C.green2, C.green, 0.5);
  mono(s, "Binary(+)", tx + 0.26, 3.12, 0.8, 0.1, { color: C.green, fontSize: 8.5, align: "center" });
  rect(s, tx + 1.75, 3.0, 0.85, 0.36, C.white, C.line, 0.5);
  mono(s, "Var(y)", tx + 1.95, 3.12, 0.45, 0.1, { fontSize: 8.5, align: "center" });
  rect(s, tx + 3.0, 3.0, 0.85, 0.36, C.white, C.line, 0.5);
  mono(s, "Var(r)", tx + 3.2, 3.12, 0.45, 0.1, { fontSize: 8.5, align: "center" });
  rect(s, tx - 0.2, 4.15, 0.85, 0.36, C.white, C.line, 0.5);
  mono(s, "Var(x)", tx, 4.27, 0.45, 0.1, { fontSize: 8.5, align: "center" });
  rect(s, tx + 0.95, 4.15, 0.9, 0.36, C.white, C.line, 0.5);
  mono(s, "Num(10)", tx + 1.1, 4.27, 0.6, 0.1, { fontSize: 8.5, align: "center" });
  [[tx + 1.78, 2.28, tx + 0.68, 3.0], [tx + 1.78, 2.28, tx + 2.18, 3.0], [tx + 1.78, 2.28, tx + 3.42, 3.0], [tx + 0.68, 3.36, tx + 0.22, 4.15], [tx + 0.68, 3.36, tx + 1.4, 4.15]].forEach(a => arrow(s, ...a, C.muted));
  card(s, 4.1, 4.35, 3.35, 1.0, "节点体系", "Expr：NumberExpr、VariableExpr、UnaryExpr、BinaryExpr。\nStmt：LetStmt、ShapeStmt、TextStmt、TransformStmt、PushStmt、PopStmt。", { bodySize: 9.2 });
  card(s, 8.15, 5.05, 4.1, 0.7, "为什么需要 AST", "有了 AST，后端不用再看原始源码。它只需要遍历 Program，就能检查变量、计算表达式、生成绘图命令。", { bodySize: 9.2 });
}

function slide9() {
  const s = pptx.addSlide();
  title(s, 9, "semantic analysis", "语义分析：合法程序才进入执行", "语法正确不代表程序一定能画图。语义分析负责检查变量、颜色、尺寸、除零、栈下溢这些运行前能发现的问题。");
  const x = M, y = 1.92;
  const widths = [2.0, 4.9, 4.9];
  row(s, ["", "", ""], x, y, widths, 0.38, [C.red2, C.red2, C.red2]);
  text(s, "检查项", x + 0.08, y + 0.09, 1.8, 0.12, { color: C.red, fontSize: 8.5, bold: true });
  text(s, "规则", x + 2.08, y + 0.09, 4.6, 0.12, { color: C.red, fontSize: 8.5, bold: true });
  text(s, "对应错误示例", x + 6.98, y + 0.09, 4.4, 0.12, { color: C.red, fontSize: 8.5, bold: true });
  const rows = [
    ["变量引用", "变量必须先通过 LET 定义", "undefined variable: x"],
    ["表达式", "除零检查；结果不能是 NaN / ±∞", "division by zero"],
    ["颜色分量", "RGB 均在 [0, 255]", "SET_COLOR values must be in [0, 255]"],
    ["半径/宽高", "圆、椭圆、矩形尺寸必须 > 0", "CIRCLE radius must be positive"],
    ["多边形", "点数 ≥ 3，坐标数为偶数", "POLYGON needs at least 3 points"],
    ["星形", "角数 ≥ 3 且为整数", "STAR points must be an integer at least 3"],
    ["变换栈", "POP 不能把根层弹掉", "POP would underflow the transform stack"],
    ["缩放", "sx / sy 不能为 0", "SCALE factors must be non-zero"],
  ];
  rows.forEach((r, i) => row(s, r, x, y + 0.38 + i * 0.43, widths, 0.43, i % 2 ? [C.paper, C.paper, C.paper] : [C.white, C.white, C.white]));
  codeBox(s, [
    "examples/error/invalid_star.dsl",
    "STAR(100, 100, 50, 20, 2.5);",
    "",
    "semantic error at 2:1",
    "STAR points must be an integer at least 3",
  ].join("\n"), M, 5.82, 5.35, 0.95, { fontSize: 8.8 });
  card(s, 6.25, 5.82, 6.15, 0.95, "实现方式", "SemanticChecker 顺序遍历 AST。遇到 LET 就记变量；遇到图形就检查参数；遇到 PUSH/POP 就模拟栈深度。只要发现错误，就返回 Diagnostic，后面不再执行绘图。", { bodySize: 8.9, fill: C.red2 });
}

function slide10() {
  const s = pptx.addSlide();
  title(s, 10, "interpreter & svg", "解释执行与 SVG 渲染", "语义检查通过后，解释器才真正“执行”这段 DSL：维护状态、计算参数、生成绘图命令。");
  card(s, M, 1.95, 3.6, 1.28, "运行时状态", "解释器会记住当前变量表、描边色、填充色、变换矩阵和变换栈。这些状态会影响后面的图形。", { fill: C.green2, bodySize: 9.5 });
  card(s, M, 3.45, 3.6, 1.25, "语句到命令", "LET 只更新变量，不画图；SET_COLOR 只改颜色；真正的图形语句会变成一条 DrawCommand，放进 Scene。", { bodySize: 9.3 });
  card(s, M, 4.92, 3.6, 1.0, "SVG 输出", "SvgRenderer 根据 ShapeKind 拼出对应 XML 标签，比如 circle、rect、path、polygon、text。", { bodySize: 9.5 });
  codeBox(s, [
    "SET_FILL(255, 230, 120);",
    "STAR(560, 140, 70, 32, 5);",
    "TEXT(455, 270, 28, \"DrawLang\");",
  ].join("\n"), 4.45, 1.95, 3.55, 0.95, { fontSize: 9.7 });
  codeBox(s, [
    "Scene.commands[0]",
    "kind = Star",
    "args = [560,140,70,32,5]",
    "stroke = rgb(170,120,20)",
    "fill = rgb(255,230,120)",
    "transform = matrix(...)",
  ].join("\n"), 4.45, 3.25, 3.55, 1.35, { fontSize: 8.7, fill: C.white });
  codeBox(s, [
    "<polygon",
    "  points=\"560,70 578.8,114.1 ...\"",
    "  stroke=\"rgb(170,120,20)\"",
    "  fill=\"rgb(255,230,120)\" />",
    "<text x=\"455\" y=\"270\">DrawLang</text>",
  ].join("\n"), 4.45, 4.95, 3.55, 1.12, { fontSize: 8.1, fill: C.white });
  image(s, "09-advanced.svg", 8.65, 1.93, 3.75, 2.65);
  card(s, 8.65, 4.9, 3.75, 0.85, "实现特点", "这里没有调用第三方绘图库，只是把 Scene 拼成 SVG 文本。浏览器能直接打开 .svg，所以展示和验收都很方便。", { bodySize: 9.0, fill: C.amber2 });
}

function slide11() {
  const s = pptx.addSlide();
  title(s, 11, "results", "成果展示：DSL 源码生成 SVG 图形", "这一页主要证明语言功能真的能组合使用：颜色、填充、扩展图形、文字、变换都能落到最终 SVG。");
  image(s, "09-demo.png", M, 1.78, 5.25, 3.95);
  codeBox(s, [
    "# 天空渐变",
    "SET_FILL(6, 14, 45);",
    "RECT(0, 0, W, 40);",
    "SET_FILL(252, 195, 125);",
    "RECT(0, 302, W, 36);",
    "",
    "# 星空与山脉",
    "STAR(70, 45, 6, 3, 4);",
    "BEZIER(270,110,285,92,305,92,320,110);",
    "POLYGON(230,460,320,460,298,482,252,482);",
  ].join("\n"), 6.15, 1.78, 3.15, 2.4, { fontSize: 7.8 });
  card(s, 9.65, 1.78, 2.75, 0.95, "masterpiece.svg", "讲解时可以说：天空由多层矩形叠出渐变，星空用 STAR，山脉和细节用 BEZIER、POLYGON 等图形组合。", { fill: C.amber2, bodySize: 8.8 });
  image(s, "09-basic.png", 6.15, 4.55, 1.85, 1.38);
  image(s, "09-fill.png", 8.23, 4.55, 1.85, 1.38);
  image(s, "09-transform.png", 10.31, 4.55, 1.85, 1.38);
  pill(s, "basic_shapes.dsl", 6.15, 6.12, 1.85, C.blue2, C.blue);
  pill(s, "fill_shapes.dsl", 8.23, 6.12, 1.85, C.green2, C.green);
  pill(s, "transform_stack.dsl", 10.31, 6.12, 1.85, C.amber2, C.amber);
}

function slide12() {
  const s = pptx.addSlide();
  title(s, 12, "summary", "总结：小语言，完整编译链路", "这套项目的重点不是图形有多复杂，而是把编译器前端、AST、语义检查、解释执行这些概念串成了可运行流程。", { w: 8.5 });
  const stages = ["源码", "词法", "语法", "AST", "语义", "解释", "SVG"];
  stages.forEach((st, i) => {
    const x = M + i * 1.7;
    rect(s, x, 2.2, 1.18, 0.52, i === 6 ? C.amber2 : C.green2, i === 6 ? C.amber : C.green, 0.5);
    text(s, st, x, 2.38, 1.18, 0.12, { color: i === 6 ? C.amber : C.green, fontSize: 10.5, align: "center", bold: true });
    if (i < stages.length - 1) arrow(s, x + 1.22, 2.46, x + 1.62, 2.46, C.muted);
  });
  card(s, M, 3.35, 3.65, 1.42, "核心概念", "源码先变成 Token，再变成 AST；AST 通过语义检查后，解释器才生成绘图命令。", { fill: C.white, line: C.line, bodySize: 10.2 });
  card(s, 4.85, 3.35, 3.65, 1.42, "两套前端", "手写前端方便讲清递归下降；Flex/Bison 前端方便展示自动生成工具。两者最后接到同一个后端。", { fill: C.white, line: C.line, bodySize: 10.2 });
  card(s, 9.02, 3.35, 3.55, 1.42, "工程成果", "能输出 token、AST、错误诊断和 SVG 图形；既能展示正确样例，也能展示错误处理。", { fill: C.white, line: C.line, bodySize: 10.2 });
  text(s, "答辩重点：不是只展示图能画出来，而是说明每个编译阶段的输入、输出、核心数据结构和函数入口。", M, 5.72, 8.1, 0.38, { color: C.ink, fontSize: 13, bold: true });
}

[
  slide1,
  slide2,
  slide3,
  slide4,
  slide5,
  slide6,
  slide7,
  slide8,
  slide9,
  slide10,
  slide11,
  slide12,
].forEach(fn => fn());

(async () => {
  if (fs.existsSync(OUT)) fs.unlinkSync(OUT);
  await pptx.writeFile({ fileName: OUT });
})().catch((err) => {
  console.error(err);
  process.exit(1);
});
