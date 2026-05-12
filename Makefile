CXX := g++
FLEX := flex
BISON := bison
CXXFLAGS := -std=c++17 -Wall -Wextra -pedantic -Iinclude -Ibuild/generated
LDFLAGS :=

FLEX_BISON_SOURCES := src/flex_bison/adapter.cpp build/generated/fb_parser.cpp build/generated/fb_lexer.cpp
SOURCES := src/core.cpp src/manual_frontend.cpp $(FLEX_BISON_SOURCES) src/main.cpp
OBJECTS := $(patsubst %.cpp,build/obj/%.o,$(SOURCES))

all: drawlang

drawlang: $(OBJECTS)
	$(CXX) $(CXXFLAGS) -o $@ $(OBJECTS) $(LDFLAGS)

build/obj/%.o: %.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -c $< -o $@

build/generated/fb_parser.cpp build/generated/fb_parser.hpp: src/flex_bison/parser.y
	@mkdir -p build/generated
	$(BISON) --defines=build/generated/fb_parser.hpp -o build/generated/fb_parser.cpp src/flex_bison/parser.y

build/generated/fb_lexer.cpp: src/flex_bison/lexer.l build/generated/fb_parser.hpp
	@mkdir -p build/generated
	$(FLEX) -o build/generated/fb_lexer.cpp src/flex_bison/lexer.l

test: drawlang
	@zsh tests/run_tests.sh

demo: drawlang
	@mkdir -p build/out/demo
	./drawlang --mode manual examples/ok/basic_shapes.dsl build/out/demo/basic_manual.svg
	./drawlang --mode bison examples/ok/basic_shapes.dsl build/out/demo/basic_bison.svg
	./drawlang --mode manual examples/ok/transform_stack.dsl build/out/demo/transform_manual.svg
	./drawlang --mode bison examples/ok/variables.dsl build/out/demo/variables_bison.svg

clean:
	rm -rf build drawlang
