# 绘图语言编译器 / 解释器

本项目是编译原理课程设计的代码部分，实现了一个简单绘图语言的解释执行系统。程序可以读取 `.dsl` 源程序，完成词法分析、语法分析、语义检查，并在程序合法时输出 SVG 图形文件。

项目同时实现了两种分析方案：

1. 手工编写词法分析器和递归下降语法分析器。
2. 使用 Flex / Bison 生成词法分析器和语法分析器。

两种方案共用 AST、语义分析、解释执行和 SVG 渲染模块，便于对比两种前端的分析结果。

## 功能概述

- 支持变量定义：`LET`
- 支持算术表达式：`+`、`-`、`*`、`/`、`^`
- 支持描边颜色和填充颜色设置：`SET_COLOR`、`SET_FILL`
- 支持基本和扩展图形绘制：`LINE`、`RECT`、`ROUND_RECT`、`CIRCLE`、`ELLIPSE`、`POLYGON`、`ARC`、`BEZIER`、`STAR`、`TEXT`
- 支持坐标变换：`TRANSLATE`、`ROTATE`、`SCALE`
- 支持变换栈：`PUSH`、`POP`
- 支持语义错误检查：未定义变量、除零、颜色越界、半径或尺寸非法、多边形点数不足、星形角数非法、文字字号非法、变换栈下溢等
- 支持输出 token 序列和 AST，便于课程报告展示词法和语法分析结果

常用绘图语句格式如下：

```text
LINE(x1, y1, x2, y2);
RECT(x, y, width, height);
ROUND_RECT(x, y, width, height, rx, ry);
CIRCLE(cx, cy, r);
ELLIPSE(cx, cy, rx, ry);
POLYGON(x1, y1, x2, y2, ...);
ARC(cx, cy, r, startAngle, endAngle);
BEZIER(x1, y1, x2, y2, x3, y3, x4, y4);
STAR(cx, cy, outerR, innerR, points);
TEXT(x, y, size, "content");
```

说明：`BEZIER` 使用三阶贝塞尔曲线；`TEXT` 的内容必须写成双引号字符串。`SET_FILL` 只影响 `RECT`、`ROUND_RECT`、`CIRCLE`、`ELLIPSE`、`POLYGON`、`STAR` 等封闭图形；`LINE`、`ARC`、`BEZIER` 和 `TEXT` 不使用图形填充色。

参数含义说明：

- `LINE(x1, y1, x2, y2)`：绘制直线。`x1, y1` 是起点坐标，`x2, y2` 是终点坐标。直线只使用当前 `SET_COLOR` 设置的描边颜色，不使用 `SET_FILL`。
- `RECT(x, y, width, height)`：绘制矩形。`x, y` 是矩形左上角坐标，`width` 是宽度，`height` 是高度。`width` 和 `height` 必须大于 0。
- `ROUND_RECT(x, y, width, height, rx, ry)`：绘制圆角矩形。`x, y` 是左上角坐标，`width, height` 是宽和高，`rx` 是水平方向圆角半径，`ry` 是垂直方向圆角半径。`width` 和 `height` 必须大于 0，`rx` 和 `ry` 不能为负数。
- `CIRCLE(cx, cy, r)`：绘制圆。`cx, cy` 是圆心坐标，`r` 是半径。`r` 必须大于 0。
- `ELLIPSE(cx, cy, rx, ry)`：绘制椭圆。`cx, cy` 是椭圆中心坐标，`rx` 是水平方向半径，`ry` 是垂直方向半径。`rx` 和 `ry` 都必须大于 0。
- `POLYGON(x1, y1, x2, y2, ...)`：绘制多边形。每两个参数组成一个点，例如 `(x1, y1)`、`(x2, y2)`。至少需要 3 个点，也就是至少 6 个数字；参数总数必须是偶数。程序会按点的顺序连线，并自动从最后一个点连回第一个点。
- `ARC(cx, cy, r, startAngle, endAngle)`：绘制圆弧。`cx, cy` 是圆心坐标，`r` 是半径，`startAngle` 是起始角度，`endAngle` 是结束角度。角度单位是度，0 度在圆心右侧，角度增大时按 SVG 坐标系方向绘制。`r` 必须大于 0，起始角度和结束角度不能相同。
- `BEZIER(x1, y1, x2, y2, x3, y3, x4, y4)`：绘制三阶贝塞尔曲线。`x1, y1` 是起点，`x2, y2` 是第一个控制点，`x3, y3` 是第二个控制点，`x4, y4` 是终点。两个控制点不一定在曲线上，主要用来控制曲线的弯曲方向和弯曲程度。
- `STAR(cx, cy, outerR, innerR, points)`：绘制星形。`cx, cy` 是星形中心坐标，`outerR` 是外半径，控制星形尖角到中心的距离；`innerR` 是内半径，控制凹进去的点到中心的距离；`points` 是星形角数，必须是至少 3 的整数。常见五角星可以写 `STAR(cx, cy, outerR, innerR, 5)`。
- `TEXT(x, y, size, "content")`：绘制文字。`x, y` 是文字基线起点位置，不是文字外框左上角；`size` 是字号，必须大于 0；`content` 是文字内容，必须放在英文双引号中。文字颜色使用当前 `SET_COLOR`，不使用 `SET_FILL`。

坐标系说明：画布默认大小是 `800 x 600`，原点 `(0, 0)` 在左上角，`x` 轴向右增大，`y` 轴向下增大。例如 `(100, 50)` 表示距离左边 100、距离上边 50 的位置。

## 目录结构

```text
.
├── Makefile                         # 构建脚本，负责编译、测试、生成演示结果和清理生成物
├── README.md                        # 项目说明文档
├── include                          # 头文件目录，放公共数据结构和接口声明
│   ├── ast.hpp                      # Token、源码位置、AST 表达式和语句节点定义
│   ├── frontend.hpp                 # 手写前端、Flex/Bison 前端和统一解析接口声明
│   └── runtime.hpp                  # 语义分析、解释执行、矩阵变换和 SVG 渲染接口
├── src                              # 源码目录，放主要 C++ 实现
│   ├── main.cpp                     # 命令行入口，解析参数并串联分析、检查、绘图流程
│   ├── core.cpp                     # AST 打印、语义分析、解释执行、SVG 输出等共享核心实现
│   ├── manual_frontend.cpp          # 手写词法分析器和递归下降语法分析器
│   └── flex_bison                   # Flex/Bison 自动生成方案相关文件
│       ├── lexer.l                  # Flex 词法规则，识别关键字、数字、标识符和符号
│       ├── parser.y                 # Bison 语法规则，描述绘图语言文法并构造 AST
│       └── adapter.cpp              # Flex/Bison 与项目 AST、统一前端接口之间的适配层
├── examples                         # 示例绘图语言源程序
│   ├── ok                           # 正确样例，可生成 SVG 图形
│   │   ├── advanced_shapes.dsl      # 扩展图形示例：圆角矩形、圆弧、贝塞尔曲线、星形、文字
│   │   ├── basic_shapes.dsl         # 基本图形示例：圆、矩形、直线、椭圆、多边形
│   │   ├── fill_shapes.dsl          # 填充颜色示例：封闭图形填充和直线无填充
│   │   ├── transform_stack.dsl      # 变换栈示例：PUSH、POP、平移、旋转、缩放
│   │   └── variables.dsl            # 变量和算术表达式示例
│   └── error                        # 错误样例，用于测试语法和语义错误处理
│       ├── invalid_color.dsl        # 描边颜色值越界错误
│       ├── invalid_fill.dsl         # 填充颜色值越界错误
│       ├── invalid_star.dsl         # 星形角数非法错误
│       ├── invalid_text_size.dsl    # 文字字号非法错误
│       ├── negative_radius.dsl      # 圆半径为负数错误
│       ├── polygon_too_few_points.dsl # 多边形点数不足错误
│       ├── pop_underflow.dsl        # 变换栈 POP 下溢错误
│       ├── syntax_error.dsl         # 缺少分号等语法错误
│       └── undefined_variable.dsl   # 使用未定义变量错误
└── tests                            # 测试脚本目录
    └── run_tests.sh                 # 一键测试脚本，检查运行、token、AST、错误处理等功能
```

## 文件说明

### 根目录

- `Makefile`：项目构建脚本，负责调用 `g++`、`flex`、`bison` 完成编译，也提供测试、演示和清理命令。
- `README.md`：项目说明文档，介绍目录结构、运行方式和主要文件作用。

### include 目录

- `include/ast.hpp`：定义源代码位置、Token 类型、AST 节点、表达式节点、语句节点和 AST 打印接口。
- `include/frontend.hpp`：定义前端统一接口，包括手写前端、Flex/Bison 前端、tokenize、parse，以及 Flex/Bison 桥接函数声明。
- `include/runtime.hpp`：定义语义诊断信息、颜色、矩阵变换、绘图命令、场景、语义分析器、解释器和 SVG 渲染器。

### src 目录

- `src/main.cpp`：命令行入口，解析参数，选择 `manual` 或 `bison` 模式，执行词法分析、语法分析、语义检查和 SVG 输出。
- `src/core.cpp`：核心实现文件，包含 AST 打印、Token 格式化、前端分发、语义分析、解释执行、矩阵变换和 SVG 渲染。
- `src/manual_frontend.cpp`：手工实现的词法分析器和递归下降语法分析器，对应课程设计中的手写解释器方案。

### src/flex_bison 目录

- `src/flex_bison/lexer.l`：Flex 词法规则文件，用于识别关键字、标识符、数字、运算符、界符和注释。
- `src/flex_bison/parser.y`：Bison 语法规则文件，用于描述绘图语言的语法结构，并构造 AST。
- `src/flex_bison/adapter.cpp`：Flex/Bison 前端与项目 AST 结构之间的适配层，负责启动扫描器、调用 Bison 解析器，并把解析结果转换为统一的 `Program`。

### examples/ok 目录

- `examples/ok/basic_shapes.dsl`：正确样例，展示圆、矩形、直线、椭圆和多边形等基本图形绘制。
- `examples/ok/advanced_shapes.dsl`：正确样例，展示圆角矩形、圆弧、三阶贝塞尔曲线、星形和文字。
- `examples/ok/fill_shapes.dsl`：正确样例，展示 `SET_FILL` 填充封闭图形，以及直线仍然不参与填充。
- `examples/ok/transform_stack.dsl`：正确样例，展示 `PUSH`、`POP`、平移、旋转和缩放等变换功能。
- `examples/ok/variables.dsl`：正确样例，展示变量定义和表达式计算。

### examples/error 目录

- `examples/error/invalid_color.dsl`：错误样例，测试描边颜色值越界。
- `examples/error/invalid_fill.dsl`：错误样例，测试填充颜色值越界。
- `examples/error/invalid_star.dsl`：错误样例，测试星形角数必须是至少 3 的整数。
- `examples/error/invalid_text_size.dsl`：错误样例，测试文字字号必须为正数。
- `examples/error/negative_radius.dsl`：错误样例，测试圆半径为负数。
- `examples/error/polygon_too_few_points.dsl`：错误样例，测试多边形点数不足。
- `examples/error/pop_underflow.dsl`：错误样例，测试变换栈下溢。
- `examples/error/syntax_error.dsl`：错误样例，测试语法错误。
- `examples/error/undefined_variable.dsl`：错误样例，测试使用未定义变量。

### tests 目录

- `tests/run_tests.sh`：一键测试脚本，检查命令行运行、手写前端与 Flex/Bison 前端的 token 一致性、AST 一致性、语义错误处理和命令行错误处理。

## 生成文件说明

以下内容不是手写源码，而是在构建或测试时自动生成：

- `drawlang`：编译生成的可执行文件。
- `build/generated/fb_parser.cpp`：Bison 根据 `parser.y` 生成的语法分析器源码。
- `build/generated/fb_parser.hpp`：Bison 生成的语法分析器头文件。
- `build/generated/fb_lexer.cpp`：Flex 根据 `lexer.l` 生成的词法分析器源码。
- `build/obj/`：编译产生的目标文件。
- `build/out/`：测试和演示输出目录，包括 SVG、token、AST 和错误日志。

如果需要提交干净源码，可以运行：

```bash
make clean
```

## 环境要求

本项目需要以下工具：

- `g++`，支持 C++17
- `flex`
- `bison`
- `zsh`

## 编译

在项目根目录执行：

```bash
make
```

编译成功后会生成可执行文件：

```text
drawlang
```

## 运行方式

基本命令格式：

```bash
./drawlang --mode manual|bison [--dump-tokens] [--dump-ast] 输入文件.dsl 输出文件.svg
```

例如：

```bash
./drawlang --mode manual examples/ok/basic_shapes.dsl basic_manual.svg
./drawlang --mode bison examples/ok/basic_shapes.dsl basic_bison.svg
- 以下的svg都是占位符
./drawlang --dump-tokens --mode bison examples/ok/variables.dsl unused.svg 
./drawlang --dump-ast --mode bison examples/ok/variables.dsl unused.svg
```

其中：

- `--mode manual`：使用手写词法分析器和手写递归下降语法分析器。
- `--mode bison`：使用 Flex 词法分析器和 Bison 语法分析器。
- `--dump-tokens`：只输出词法分析结果，也就是 token 序列，不生成 SVG。
- `--dump-ast`：输出语法分析后的 AST 抽象语法树，不生成 SVG。
- `输入文件.dsl`：输入的绘图语言源程序。
- `输出文件.svg`：正常运行时生成的 SVG 图片；在 `--dump-tokens` 或 `--dump-ast` 模式下只是占位参数。

## 完整运行案例

下面以在项目根目录新建 `my_picture.dsl` 为例，演示从写绘图脚本到生成 SVG 图片的完整步骤。

### 第一步：进入项目目录

```bash
cd "/Users/qijinyu.0608/Documents/Principles of Compiler Design"
```

说明：先进入项目根目录，后面的 `make` 和 `./drawlang` 都需要在这个目录下执行。

### 第二步：新建绘图语言源程序

```bash
nano my_picture.dsl
```

在文件中写入下面内容：

```text
SET_COLOR(255, 0, 0);
SET_FILL(255, 220, 220);
CIRCLE(120, 120, 50);

SET_COLOR(0, 120, 255);
SET_FILL(220, 240, 255);
RECT(220, 80, 140, 90);

SET_COLOR(0, 180, 80);
LINE(40, 250, 360, 250);

SET_COLOR(30, 30, 30);
TEXT(90, 310, 24, "DrawLang");
```

说明：

- `SET_COLOR(255, 0, 0);` 设置当前描边颜色为红色。
- `SET_FILL(255, 220, 220);` 设置当前填充颜色，后续封闭图形会使用该颜色填充。
- `CIRCLE(120, 120, 50);` 画一个圆心为 `(120, 120)`、半径为 `50` 的圆。
- `RECT(220, 80, 140, 90);` 画一个左上角为 `(220, 80)`、宽 `140`、高 `90` 的矩形。
- `LINE(40, 250, 360, 250);` 画一条从 `(40, 250)` 到 `(360, 250)` 的直线。
- `TEXT(90, 310, 24, "DrawLang");` 在 `(90, 310)` 位置绘制字号为 `24` 的文字。

### 第三步：编译解释器

```bash
make
```

说明：`make` 会编译 C++ 源码，并调用 Flex / Bison 生成词法分析器和语法分析器，最终生成可执行文件 `drawlang`。

如果终端中出现 `warning`，但没有出现 `error`，并且最终生成了 `drawlang`，一般说明编译成功。Flex 自动生成代码中可能会有少量 warning，不影响运行。

### 第四步：运行绘图脚本

使用手写解释器方案运行：

```bash
./drawlang --mode manual my_picture.dsl my_picture.svg
```

或者使用 Flex/Bison 方案运行：

```bash
./drawlang --mode bison my_picture.dsl my_picture.svg
```

说明：`my_picture.dsl` 是输入的绘图语言源程序，`my_picture.svg` 是输出的 SVG 图片。

### 第五步：打开生成的图片

```bash
open my_picture.svg
```

说明：该命令会用 macOS 默认程序打开 SVG 文件，可以直接查看绘制结果。

### 常见操作说明

- 如果只修改 `.dsl` 脚本文件，不需要重新 `make`，直接重新运行 `./drawlang ...` 即可。
- 如果修改了 `src/`、`include/`、`lexer.l` 或 `parser.y` 中的源码，需要重新执行 `make`。
- 如果想清理编译生成物，可以执行 `make clean`。
- 如果想查看编译原理中的中间过程，可以先用 `--dump-tokens` 查看词法分析结果，再用 `--dump-ast` 查看语法分析结果。

## 常用命令详解

### `cd`

```bash
cd "/Users/qijinyu.0608/Documents/Principles of Compiler Design"
```

作用：进入项目根目录。因为 `Makefile`、`drawlang`、`examples/`、`src/` 都在这个目录下，所以编译和运行命令通常都在这里执行。

### `nano`

```bash
nano my_picture.dsl
```

作用：用终端文本编辑器新建或编辑绘图语言源程序。`.dsl` 是本项目约定的绘图脚本文件后缀，里面写 `SET_COLOR`、`SET_FILL`、`CIRCLE`、`RECT`、`BEZIER`、`TEXT` 等绘图命令。

### `make`

```bash
make
```

作用：根据 `Makefile` 编译整个项目。它会完成以下工作：

1. 调用 `bison`，把 `src/flex_bison/parser.y` 生成 Bison 语法分析器代码。
2. 调用 `flex`，把 `src/flex_bison/lexer.l` 生成 Flex 词法分析器代码。
3. 调用 `g++`，编译 C++ 源文件和生成文件。
4. 链接生成最终可执行文件 `drawlang`。

简单理解：`make` 是用来把项目源码编译成解释器程序 `drawlang` 的。

### `./drawlang`

```bash
./drawlang --mode manual my_picture.dsl my_picture.svg
```

作用：运行当前目录下的 `drawlang` 解释器。

命令拆解：

- `./drawlang`：运行当前目录中的 `drawlang` 可执行文件。
- `--mode manual`：使用手写词法分析器和手写递归下降语法分析器。
- `my_picture.dsl`：输入文件，即你写的绘图语言源程序。
- `my_picture.svg`：输出文件，即解释器生成的 SVG 图形文件。

执行流程可以理解为：

```text
my_picture.dsl  ->  drawlang 解释执行  ->  my_picture.svg
```

### `--mode manual`

```bash
./drawlang --mode manual my_picture.dsl my_picture.svg
```

作用：选择手写解释器方案。该模式使用 `src/manual_frontend.cpp` 中手工编写的词法分析器和递归下降语法分析器。

### `--mode bison`

```bash
./drawlang --mode bison my_picture.dsl my_picture.svg
```

作用：选择 Flex/Bison 自动生成方案。该模式使用 `lexer.l` 生成的词法分析器和 `parser.y` 生成的语法分析器。

### 输入文件和输出文件

```bash
./drawlang --mode manual 输入文件.dsl 输出文件.svg
```

说明：

- `输入文件.dsl` 是源程序，里面写绘图语言代码。
- `输出文件.svg` 是结果图片，由解释器自动生成。
- 输出文件名可以自己取，例如 `house.svg`、`scene.svg`、`test.svg`。

例如：

```bash
./drawlang --mode manual scene.dsl scene.svg
```

表示读取 `scene.dsl`，生成 `scene.svg`。

### `open`

```bash
open my_picture.svg
```

作用：用 macOS 默认程序打开 SVG 文件。通常系统会用浏览器或预览程序打开 `.svg`，所以可以直接看到绘图结果。

### `make test`

```bash
make test
```

作用：先确保 `drawlang` 已编译，然后运行 `tests/run_tests.sh`。测试会检查正常绘图、token 输出、AST 输出、语义错误和命令行错误。

### `make demo`

```bash
make demo
```

作用：使用 `examples/ok/` 中的正确样例生成多张演示 SVG，输出到 `build/out/demo/`，适合用于报告截图或答辩展示。

### `make clean`

```bash
make clean
```

作用：删除编译生成物，包括 `drawlang` 和 `build/` 目录。清理后只保留手写源码、示例、测试脚本和文档。

## 查看词法分析结果

```bash
./drawlang --dump-tokens --mode manual examples/ok/variables.dsl unused.svg
./drawlang --dump-tokens --mode bison examples/ok/variables.dsl unused.svg
```

该命令会把 `.dsl` 源程序拆成 token 序列并输出到终端，用来展示词法分析结果。输出中会包含 token 类型、原始文本、行号、列号，数字 token 还会显示数值。

例如 `SET_COLOR(255, 0, 0);` 会被拆成 `SET_COLOR`、`LPAREN`、`NUMBER`、`COMMA`、`NUMBER`、`COMMA`、`NUMBER`、`RPAREN`、`SEMICOLON` 等 token。

说明：

- `--dump-tokens`：只查看词法分析结果。
- `--mode manual`：使用手写词法分析器。
- `--mode bison`：使用 Flex 生成的词法分析器。
- `unused.svg`：占位输出文件名。因为该模式只打印 token，不会真正生成 SVG，所以这里可以写任意文件名。

## 查看语法分析结果

```bash
./drawlang --dump-ast --mode manual examples/ok/transform_stack.dsl unused.svg
./drawlang --dump-ast --mode bison examples/ok/transform_stack.dsl unused.svg
```

该命令会把语法分析后得到的 AST 抽象语法树输出到终端，可用于课程报告中的语法分析结果展示。AST 会省略括号、逗号、分号等辅助符号，只保留程序真正的结构，例如变量定义、描边/填充颜色设置、图形绘制、坐标变换和表达式运算。

例如：

```text
SET_COLOR(255, 0, 0);
SET_FILL(255, 220, 220);
CIRCLE(120, 120, 50);
```

会被组织成类似下面的树形结构：

```text
Program
  SetColor
    Number(255)
    Number(0)
    Number(0)
  SetFill
    Number(255)
    Number(220)
    Number(220)
  Shape(CIRCLE)
    Number(120)
    Number(120)
    Number(50)
```

说明：

- `--dump-ast`：执行词法分析和语法分析，并打印 AST，不进入最终 SVG 绘制流程。
- `--mode manual`：使用手写递归下降语法分析器生成 AST。
- `--mode bison`：使用 Bison 生成的语法分析器生成 AST。
- `unused.svg`：占位输出文件名。因为该模式只打印 AST，不会真正生成 SVG，所以这里可以写任意文件名。
- 如果想看自己写的绘图脚本，可以把示例路径替换成 `my_picture.dsl`。

## 测试

执行：

```bash
make test
```

测试内容包括：

- CLI 是否能正常生成 SVG。
- 手写前端和 Flex/Bison 前端的 token 输出是否一致。
- 手写前端和 Flex/Bison 前端的 AST 输出是否一致。
- 语义错误是否能正确识别并报错。
- 命令行参数错误是否能正确处理。

## 生成演示 SVG

执行：

```bash
make demo
```

输出文件会生成在：

```text
build/out/demo/
```

## 清理

执行：

```bash
make clean
```

该命令会删除：

- `drawlang`
- `build/`

清理后项目只保留手写源码、示例、测试脚本和构建脚本。
