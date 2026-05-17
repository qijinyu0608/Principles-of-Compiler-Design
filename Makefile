# 编译器和生成器配置。
CXX := g++
FLEX := flex
BISON := bison
CXXFLAGS := -std=c++17 -Wall -Wextra -pedantic -Iinclude -Ibuild/generated
LDFLAGS :=

# Flex/Bison 相关源码和项目总源码。
FLEX_BISON_SOURCES := src/flex_bison/adapter.cpp build/generated/fb_parser.cpp build/generated/fb_lexer.cpp
SOURCES := src/core.cpp src/manual_frontend.cpp $(FLEX_BISON_SOURCES) src/main.cpp
OBJECTS := $(patsubst %.cpp,build/obj/%.o,$(SOURCES))

# 默认目标：生成可执行文件。
all: drawlang

# 链接所有目标文件。
drawlang: $(OBJECTS)
	$(CXX) $(CXXFLAGS) -o $@ $(OBJECTS) $(LDFLAGS)

# 编译普通 C++ 源文件。
build/obj/%.o: %.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -c $< -o $@

# 使用 Bison 生成语法分析器。
build/generated/fb_parser.cpp build/generated/fb_parser.hpp: src/flex_bison/parser.y
	@mkdir -p build/generated
	$(BISON) --defines=build/generated/fb_parser.hpp -o build/generated/fb_parser.cpp src/flex_bison/parser.y

# 使用 Flex 生成词法分析器。
build/generated/fb_lexer.cpp: src/flex_bison/lexer.l build/generated/fb_parser.hpp
	@mkdir -p build/generated
	$(FLEX) -o build/generated/fb_lexer.cpp src/flex_bison/lexer.l

# 运行测试脚本。
test: drawlang
	@zsh tests/run_tests.sh

# 生成演示 SVG。
demo: drawlang
	@mkdir -p build/out/demo
	./drawlang --mode manual examples/ok/basic_shapes.dsl build/out/demo/basic_manual.svg
	./drawlang --mode bison examples/ok/basic_shapes.dsl build/out/demo/basic_bison.svg
	./drawlang --mode manual examples/ok/transform_stack.dsl build/out/demo/transform_manual.svg
	./drawlang --mode bison examples/ok/variables.dsl build/out/demo/variables_bison.svg

# 清理构建产物。
clean:
	rm -rf build drawlang
