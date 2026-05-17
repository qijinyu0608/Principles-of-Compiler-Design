# 变量和表达式示例。
LET base = 90;
LET half = base / 2;
LET offset = 60 + 15;
# 基准线。
SET_COLOR(60, 60, 60);
LINE(20, 260, 320, 260);
PUSH;
# 使用变量控制矩形和圆。
TRANSLATE(120, 120);
SET_COLOR(30, 144, 255);
RECT(0, 0, base, half);
SET_COLOR(220, 20, 60);
CIRCLE(base + 20, half, half ^ 0.5 * 10);
POP;
# 使用表达式计算多边形坐标。
SET_COLOR(34, 139, 34);
POLYGON(offset, 50, offset + 40, 90, offset, 130, offset - 40, 90);
