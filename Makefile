# ============================================================================
# Makefile — DrawLang 项目构建系统
# ============================================================================
#
# 本文件定义了项目的编译、生成和测试规则。
# 工作流程：
#   1. Bison 读取 parser.y  → 生成 fb_parser.cpp + fb_parser.hpp
#   2. Flex  读取 lexer.l   → 生成 fb_lexer.cpp（依赖 fb_parser.hpp）
#   3. g++   编译所有 .cpp  → 链接生成 drawlang 可执行文件
#
# 目标说明：
#   make          — 构建可执行文件（默认目标 all）
#   make test     — 运行测试脚本
#   make demo     — 生成演示 SVG（用两种模式对比输出）
#   make clean    — 删除 build/ 目录和可执行文件
# ============================================================================

# ---- 编译器配置 ----
CXX := g++                               # C++ 编译器
FLEX := flex                             # 词法分析器生成器
BISON := bison                           # 语法分析器生成器
CXXFLAGS := -std=c++17 -Wall -Wextra -pedantic -Iinclude -Ibuild/generated
#           C++17标准   全部警告  额外警告  严格标准  include路径（含Bison生成的头文件）
LDFLAGS :=                               # 链接选项（当前为空）

# ---- 源文件列表 ----
# Flex/Bison 相关源文件（自动生成 + 适配层）
FLEX_BISON_SOURCES := src/flex_bison/adapter.cpp build/generated/fb_parser.cpp build/generated/fb_lexer.cpp
# 所有源文件
SOURCES := src/core.cpp src/manual_frontend.cpp $(FLEX_BISON_SOURCES) src/main.cpp
# 将 .cpp 路径转为 build/obj/ 下的 .o 路径
OBJECTS := $(patsubst %.cpp,build/obj/%.o,$(SOURCES))
#   patsubst: 模式替换函数，例如 src/core.cpp → build/obj/src/core.o

# ---- 目标 ----

# all —— 默认目标，构建可执行文件
all: drawlang

# drawlang —— 链接所有目标文件生成可执行文件
drawlang: $(OBJECTS)
	$(CXX) $(CXXFLAGS) -o $@ $(OBJECTS) $(LDFLAGS)

# ---- 编译规则 ----

# 通用规则：编译 .cpp → .o（自动创建目标目录）
# $< : 第一个依赖（.cpp文件）
# $@ : 目标（.o文件）
build/obj/%.o: %.cpp
	@mkdir -p $(dir $@)          # @前缀：不打印命令本身
	$(CXX) $(CXXFLAGS) -c $< -o $@   # -c: 只编译不链接

# ---- 代码生成规则 ----

# Bison: 从 parser.y 生成语法分析器
# --defines: 生成头文件（token 编号定义）
# -o:        指定输出 .cpp 文件路径
build/generated/fb_parser.cpp build/generated/fb_parser.hpp: src/flex_bison/parser.y
	@mkdir -p build/generated
	$(BISON) --defines=build/generated/fb_parser.hpp -o build/generated/fb_parser.cpp src/flex_bison/parser.y

# Flex: 从 lexer.l 生成词法分析器
# 依赖 fb_parser.hpp（因为 lexer 需要知道 token 编号）
# -o: 指定输出 .cpp 文件路径
build/generated/fb_lexer.cpp: src/flex_bison/lexer.l build/generated/fb_parser.hpp
	@mkdir -p build/generated
	$(FLEX) -o build/generated/fb_lexer.cpp src/flex_bison/lexer.l

# ---- 辅助目标 ----

# test —— 运行测试脚本（依赖 drawlang 已构建）
test: drawlang
	@zsh tests/run_tests.sh

# demo —— 生成演示 SVG 文件（对比 manual 和 bison 两种模式）
# 每种 DSL 示例用两种模式分别生成 SVG，验证输出一致性
demo: drawlang
	@mkdir -p build/out/demo
	./drawlang --mode manual examples/ok/basic_shapes.dsl build/out/demo/basic_manual.svg
	./drawlang --mode bison examples/ok/basic_shapes.dsl build/out/demo/basic_bison.svg
	./drawlang --mode manual examples/ok/fill_shapes.dsl build/out/demo/fill_manual.svg
	./drawlang --mode bison examples/ok/fill_shapes.dsl build/out/demo/fill_bison.svg
	./drawlang --mode manual examples/ok/advanced_shapes.dsl build/out/demo/advanced_manual.svg
	./drawlang --mode bison examples/ok/advanced_shapes.dsl build/out/demo/advanced_bison.svg
	./drawlang --mode manual examples/ok/transform_stack.dsl build/out/demo/transform_manual.svg
	./drawlang --mode bison examples/ok/variables.dsl build/out/demo/variables_bison.svg

# clean —— 清理所有构建产物（build 目录和可执行文件）
clean:
	rm -rf build drawlang

# .PHONY —— 声明这些目标不是文件，每次都执行（即使有同名文件存在）
.PHONY: all test demo clean
