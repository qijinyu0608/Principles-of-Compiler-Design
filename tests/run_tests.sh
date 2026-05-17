#!/bin/zsh
set -euo pipefail

ROOT_DIR=$(cd "$(dirname "$0")/.." && pwd)
BIN="$ROOT_DIR/drawlang"

# 确认可执行文件已生成。
if [[ ! -x "$BIN" ]]; then
  echo "missing binary: $BIN" >&2
  exit 1
fi

# 基础命令行冒烟测试：两种前端输出应一致。
run_cli_smoke_test() {
  local out_dir="$ROOT_DIR/build/out/test_cli"
  rm -rf "$out_dir"
  mkdir -p "$out_dir"

  "$BIN" --mode manual "$ROOT_DIR/examples/ok/basic_shapes.dsl" "$out_dir/manual.svg"
  "$BIN" --mode bison "$ROOT_DIR/examples/ok/basic_shapes.dsl" "$out_dir/bison.svg"

  [[ -f "$out_dir/manual.svg" ]]
  [[ -f "$out_dir/bison.svg" ]]
  grep -q "<svg" "$out_dir/manual.svg"
  grep -q "<svg" "$out_dir/bison.svg"
  cmp -s "$out_dir/manual.svg" "$out_dir/bison.svg"
  echo "cli smoke test passed"
}

# 比较手写词法和 Flex 词法的 token 输出。
run_token_parity_test() {
  local out_dir="$ROOT_DIR/build/out/test_tokens"
  rm -rf "$out_dir"
  mkdir -p "$out_dir"

  "$BIN" --dump-tokens --mode manual "$ROOT_DIR/examples/ok/variables.dsl" "$out_dir/unused.svg" > "$out_dir/manual.tokens"
  "$BIN" --dump-tokens --mode bison "$ROOT_DIR/examples/ok/variables.dsl" "$out_dir/unused.svg" > "$out_dir/bison.tokens"

  cmp -s "$out_dir/manual.tokens" "$out_dir/bison.tokens"
  echo "token parity test passed"
}

# 比较手写语法和 Bison 语法的 AST 输出。
run_ast_parity_test() {
  local out_dir="$ROOT_DIR/build/out/test_ast"
  rm -rf "$out_dir"
  mkdir -p "$out_dir"

  "$BIN" --dump-ast --mode manual "$ROOT_DIR/examples/ok/transform_stack.dsl" "$out_dir/unused.svg" > "$out_dir/manual.ast"
  "$BIN" --dump-ast --mode bison "$ROOT_DIR/examples/ok/transform_stack.dsl" "$out_dir/unused.svg" > "$out_dir/bison.ast"

  cmp -s "$out_dir/manual.ast" "$out_dir/bison.ast"
  grep -q "Transform(ROTATE)" "$out_dir/manual.ast"
  grep -q "Shape(RECT)" "$out_dir/manual.ast"
  echo "ast parity test passed"
}

# 检查某个错误样例是否按预期失败。
check_semantic_error() {
  local mode=$1
  local input=$2
  local pattern=$3
  local name=$4
  local out_dir="$ROOT_DIR/build/out/test_errors"
  local log="$out_dir/${name}_${mode}.log"

  if "$BIN" --mode "$mode" "$ROOT_DIR/$input" "$out_dir/${name}_${mode}.svg" > /dev/null 2> "$log"; then
    echo "expected failure for $name ($mode)" >&2
    exit 1
  fi
  grep -qi "$pattern" "$log"
}

# 覆盖语义错误和语法错误路径。
run_error_path_tests() {
  local out_dir="$ROOT_DIR/build/out/test_errors"
  rm -rf "$out_dir"
  mkdir -p "$out_dir"

  for mode in manual bison; do
    check_semantic_error "$mode" "examples/error/undefined_variable.dsl" "undefined variable" "undefined_variable"
    check_semantic_error "$mode" "examples/error/invalid_color.dsl" "set_color values" "invalid_color"
    check_semantic_error "$mode" "examples/error/negative_radius.dsl" "radius must be positive" "negative_radius"
    check_semantic_error "$mode" "examples/error/polygon_too_few_points.dsl" "at least 3 points" "polygon_points"
    check_semantic_error "$mode" "examples/error/pop_underflow.dsl" "underflow" "pop_underflow"
  done

  if "$BIN" --mode manual "$ROOT_DIR/examples/error/syntax_error.dsl" "$out_dir/syntax_manual.svg" > /dev/null 2> "$out_dir/syntax_manual.log"; then
    echo "expected syntax error in manual mode" >&2
    exit 1
  fi
  grep -qi "parse error" "$out_dir/syntax_manual.log"

  if "$BIN" --mode bison "$ROOT_DIR/examples/error/syntax_error.dsl" "$out_dir/syntax_bison.svg" > /dev/null 2> "$out_dir/syntax_bison.log"; then
    echo "expected syntax error in bison mode" >&2
    exit 1
  fi
  grep -qi "parse error" "$out_dir/syntax_bison.log"

  echo "error path tests passed"
}

# 覆盖命令行参数错误路径。
run_cli_error_tests() {
  local out_dir="$ROOT_DIR/build/out/test_cli_errors"
  rm -rf "$out_dir"
  mkdir -p "$out_dir"

  if "$BIN" --mode invalid "$ROOT_DIR/examples/ok/basic_shapes.dsl" "$out_dir/x.svg" > /dev/null 2> "$out_dir/invalid_mode.log"; then
    echo "invalid mode should fail" >&2
    exit 1
  fi
  grep -qi "unsupported mode" "$out_dir/invalid_mode.log"

  if "$BIN" --mode manual "$ROOT_DIR/examples/ok/missing.dsl" "$out_dir/x.svg" > /dev/null 2> "$out_dir/missing_input.log"; then
    echo "missing input should fail" >&2
    exit 1
  fi
  grep -qi "does not exist" "$out_dir/missing_input.log"

  if "$BIN" > /dev/null 2> "$out_dir/usage.log"; then
    echo "usage without args should fail" >&2
    exit 1
  fi
  grep -qi "usage" "$out_dir/usage.log"

  echo "cli error tests passed"
}

# 顺序执行全部测试。
run_cli_smoke_test
run_token_parity_test
run_ast_parity_test
run_error_path_tests
run_cli_error_tests
