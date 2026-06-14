#!/bin/zsh
# ============================================================================
# run_tests.sh — DrawLang 测试脚本
# ============================================================================
#
# 本脚本验证编译器在各种场景下的正确性，包括：
#   1. 冒烟测试：两种前端模式输出 SVG 一致
#   2. token 一致性：手写词法 vs Flex 词法输出完全一致
#   3. AST 一致性：手写语法 vs Bison 语法输出完全一致
#   4. 渲染正确性：填充颜色、高级图形正确渲染
#   5. 错误路径：各类语义错误和语法错误被正确检测
#   6. CLI 错误：非法命令行参数被正确拒绝
#
# 所有测试通过则脚本正常退出；任何失败则 exit 1。
# 使用 set -euo pipefail 确保任何命令失败立即终止。
# ============================================================================
set -euo pipefail

# ROOT_DIR: 项目根目录（脚本所在位置的上一级）
ROOT_DIR=$(cd "$(dirname "$0")/.." && pwd)
BIN="$ROOT_DIR/drawlang"  # 可执行文件路径

# 检查可执行文件是否存在且可执行
if [[ ! -x "$BIN" ]]; then
  echo "missing binary: $BIN" >&2
  exit 1
fi

# ========================================================================
# 测试 1：CLI 冒烟测试
# ========================================================================
# 验证：两种前端模式对同一 DSL 文件生成完全相同的 SVG
run_cli_smoke_test() {
  local out_dir="$ROOT_DIR/build/out/test_cli"
  rm -rf "$out_dir"
  mkdir -p "$out_dir"

  "$BIN" --mode manual "$ROOT_DIR/examples/ok/basic_shapes.dsl" "$out_dir/manual.svg"
  "$BIN" --mode bison "$ROOT_DIR/examples/ok/basic_shapes.dsl" "$out_dir/bison.svg"

  # 验证文件存在且包含 <svg 标签
  [[ -f "$out_dir/manual.svg" ]]
  [[ -f "$out_dir/bison.svg" ]]
  grep -q "<svg" "$out_dir/manual.svg"
  grep -q "<svg" "$out_dir/bison.svg"
  # 验证两个文件字节级完全一致
  cmp -s "$out_dir/manual.svg" "$out_dir/bison.svg"
  echo "cli smoke test passed"
}

# ========================================================================
# 测试 2：Token 一致性测试
# ========================================================================
# 验证：手写词法分析器和 Flex 词法分析器对同一文件输出完全相同的 token 序列
run_token_parity_test() {
  local out_dir="$ROOT_DIR/build/out/test_tokens"
  rm -rf "$out_dir"
  mkdir -p "$out_dir"

  "$BIN" --dump-tokens --mode manual "$ROOT_DIR/examples/ok/advanced_shapes.dsl" "$out_dir/unused.svg" > "$out_dir/manual.tokens"
  "$BIN" --dump-tokens --mode bison "$ROOT_DIR/examples/ok/advanced_shapes.dsl" "$out_dir/unused.svg" > "$out_dir/bison.tokens"

  cmp -s "$out_dir/manual.tokens" "$out_dir/bison.tokens"
  grep -q 'STRING|"DrawLang"' "$out_dir/manual.tokens"  # 验证字符串 token 存在
  echo "token parity test passed"
}

# ========================================================================
# 测试 3：AST 一致性测试
# ========================================================================
# 验证：手写语法分析器和 Bison 语法分析器输出完全相同的 AST
run_ast_parity_test() {
  local out_dir="$ROOT_DIR/build/out/test_ast"
  rm -rf "$out_dir"
  mkdir -p "$out_dir"

  "$BIN" --dump-ast --mode manual "$ROOT_DIR/examples/ok/advanced_shapes.dsl" "$out_dir/unused.svg" > "$out_dir/manual.ast"
  "$BIN" --dump-ast --mode bison "$ROOT_DIR/examples/ok/advanced_shapes.dsl" "$out_dir/unused.svg" > "$out_dir/bison.ast"

  cmp -s "$out_dir/manual.ast" "$out_dir/bison.ast"
  # 验证 AST 中包含预期的节点类型
  grep -q "Shape(ROUND_RECT)" "$out_dir/manual.ast"
  grep -q "Shape(BEZIER)" "$out_dir/manual.ast"
  grep -q 'Text("DrawLang")' "$out_dir/manual.ast"
  echo "ast parity test passed"
}

# ========================================================================
# 测试 4：填充颜色渲染测试
# ========================================================================
# 验证：填充颜色正确渲染到 SVG，且两种模式输出一致
run_fill_render_test() {
  local out_dir="$ROOT_DIR/build/out/test_fill"
  rm -rf "$out_dir"
  mkdir -p "$out_dir"

  "$BIN" --mode manual "$ROOT_DIR/examples/ok/fill_shapes.dsl" "$out_dir/manual.svg"
  "$BIN" --mode bison "$ROOT_DIR/examples/ok/fill_shapes.dsl" "$out_dir/bison.svg"

  cmp -s "$out_dir/manual.svg" "$out_dir/bison.svg"
  grep -q 'fill="rgb(180,220,255)"' "$out_dir/manual.svg"  # 验证特定填充色
  grep -q '<line .*fill="none"' "$out_dir/manual.svg"        # 验证线条不填充
  echo "fill render test passed"
}

# ========================================================================
# 测试 5：高级图形渲染测试
# ========================================================================
# 验证：圆角矩形、圆弧、贝塞尔曲线、星形、文字正确渲染
run_advanced_shape_render_test() {
  local out_dir="$ROOT_DIR/build/out/test_advanced_shapes"
  rm -rf "$out_dir"
  mkdir -p "$out_dir"

  "$BIN" --mode manual "$ROOT_DIR/examples/ok/advanced_shapes.dsl" "$out_dir/manual.svg"
  "$BIN" --mode bison "$ROOT_DIR/examples/ok/advanced_shapes.dsl" "$out_dir/bison.svg"

  cmp -s "$out_dir/manual.svg" "$out_dir/bison.svg"
  grep -q '<rect .*rx="18".*ry="18"' "$out_dir/manual.svg"      # 圆角矩形
  grep -q '<path d="M .* A ' "$out_dir/manual.svg"               # 圆弧 path
  grep -q '<path d="M 60 260 C 180 150, 300 360, 420 240"' "$out_dir/manual.svg"  # 贝塞尔
  grep -q '<polygon .*fill="rgb(255,230,120)"' "$out_dir/manual.svg"  # 填充星形
  grep -q '<text .*DrawLang</text>' "$out_dir/manual.svg"         # 文字
  echo "advanced shape render test passed"
}

# ========================================================================
# check_semantic_error —— 辅助函数：验证某个 DSL 文件在指定模式下报错
# ========================================================================
# 参数：
#   $1 mode     — 前端模式（manual/bison）
#   $2 input    — DSL 文件路径（相对于项目根目录）
#   $3 pattern  — 错误信息中应包含的文本（用于 grep）
#   $4 name     — 测试名称（用于日志文件命名）
#
# 如果程序返回 0（成功）或错误信息不包含 pattern，则测试失败。
check_semantic_error() {
  local mode=$1
  local input=$2
  local pattern=$3
  local name=$4
  local out_dir="$ROOT_DIR/build/out/test_errors"
  local log="$out_dir/${name}_${mode}.log"

  # 程序应返回非零（表示出错）
  if "$BIN" --mode "$mode" "$ROOT_DIR/$input" "$out_dir/${name}_${mode}.svg" > /dev/null 2> "$log"; then
    echo "expected failure for $name ($mode)" >&2
    exit 1
  fi
  # 错误信息应包含预期的模式（-i 忽略大小写）
  grep -qi "$pattern" "$log"
}

# ========================================================================
# 测试 6：错误路径测试
# ========================================================================
# 验证所有已知的语义错误和语法错误都被正确检测。
# 两种前端模式都应产生相同的错误。
run_error_path_tests() {
  local out_dir="$ROOT_DIR/build/out/test_errors"
  rm -rf "$out_dir"
  mkdir -p "$out_dir"

  for mode in manual bison; do
    # 语义错误：变量未定义
    check_semantic_error "$mode" "examples/error/undefined_variable.dsl" "undefined variable" "undefined_variable"
    # 语义错误：SET_COLOR 颜色值超出 [0,255]
    check_semantic_error "$mode" "examples/error/invalid_color.dsl" "set_color values" "invalid_color"
    # 语义错误：SET_FILL 颜色值超出 [0,255]
    check_semantic_error "$mode" "examples/error/invalid_fill.dsl" "set_fill values" "invalid_fill"
    # 语义错误：圆形半径必须为正
    check_semantic_error "$mode" "examples/error/negative_radius.dsl" "radius must be positive" "negative_radius"
    # 语义错误：星形点数必须为 >=3 的整数
    check_semantic_error "$mode" "examples/error/invalid_star.dsl" "points must be an integer" "invalid_star"
    # 语义错误：TEXT 字号必须为正
    check_semantic_error "$mode" "examples/error/invalid_text_size.dsl" "text size must be positive" "invalid_text_size"
    # 语义错误：多边形至少需要 3 个点（6 个参数）
    check_semantic_error "$mode" "examples/error/polygon_too_few_points.dsl" "at least 3 points" "polygon_points"
    # 语义错误：POP 次数超过 PUSH 次数
    check_semantic_error "$mode" "examples/error/pop_underflow.dsl" "underflow" "pop_underflow"
  done

  # 语法错误测试：手写模式
  if "$BIN" --mode manual "$ROOT_DIR/examples/error/syntax_error.dsl" "$out_dir/syntax_manual.svg" > /dev/null 2> "$out_dir/syntax_manual.log"; then
    echo "expected syntax error in manual mode" >&2
    exit 1
  fi
  grep -qi "parse error" "$out_dir/syntax_manual.log"

  # 语法错误测试：Bison 模式
  if "$BIN" --mode bison "$ROOT_DIR/examples/error/syntax_error.dsl" "$out_dir/syntax_bison.svg" > /dev/null 2> "$out_dir/syntax_bison.log"; then
    echo "expected syntax error in bison mode" >&2
    exit 1
  fi
  grep -qi "parse error" "$out_dir/syntax_bison.log"

  echo "error path tests passed"
}

# ========================================================================
# 测试 7：CLI 错误路径测试
# ========================================================================
# 验证非法命令行参数被正确拒绝：
#   1. 无效的前端模式
#   2. 不存在的输入文件
#   3. 缺少所有参数（应打印用法）
run_cli_error_tests() {
  local out_dir="$ROOT_DIR/build/out/test_cli_errors"
  rm -rf "$out_dir"
  mkdir -p "$out_dir"

  # 非法 mode 值
  if "$BIN" --mode invalid "$ROOT_DIR/examples/ok/basic_shapes.dsl" "$out_dir/x.svg" > /dev/null 2> "$out_dir/invalid_mode.log"; then
    echo "invalid mode should fail" >&2
    exit 1
  fi
  grep -qi "unsupported mode" "$out_dir/invalid_mode.log"

  # 不存在的输入文件
  if "$BIN" --mode manual "$ROOT_DIR/examples/ok/missing.dsl" "$out_dir/x.svg" > /dev/null 2> "$out_dir/missing_input.log"; then
    echo "missing input should fail" >&2
    exit 1
  fi
  grep -qi "does not exist" "$out_dir/missing_input.log"

  # 无参数运行：应打印用法并退出
  if "$BIN" > /dev/null 2> "$out_dir/usage.log"; then
    echo "usage without args should fail" >&2
    exit 1
  fi
  grep -qi "usage" "$out_dir/usage.log"

  echo "cli error tests passed"
}

# ========================================================================
# 顺序执行全部测试（共 7 组）
# ========================================================================
run_cli_smoke_test
run_token_parity_test
run_ast_parity_test
run_fill_render_test
run_advanced_shape_render_test
run_error_path_tests
run_cli_error_tests
