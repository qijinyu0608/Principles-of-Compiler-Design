# ============================================================
# learn_dsl.dsl — DrawLang 语法全面学习示例
# 本文件覆盖所有图形、变换、变量、表达式、颜色等语法特性
# 按功能分区，每段配有中文注释说明
# ============================================================


# =============================================================================
# 第一部分：基础 — 变量与表达式
# =============================================================================
# LET 定义变量，右侧可以是数字、变量引用、四则运算、乘方和括号
# 支持的运算符：+  -  *  /  ^（乘方）

LET pi = 3.14159;
LET half_pi = pi / 2;
LET two = 2;
LET ten = 5 + 5;
LET zero = 0;

# 变量参与运算
LET width = 800;
LET height = 600;
LET cx = width / 2;
LET cy = height / 2;

# 乘方运算
LET squared = 4 ^ 2;          # 4² = 16
LET cube = 2 ^ 3;             # 2³ = 8

# 复杂表达式：混合运算 + 括号
LET big_number = (10 + 20) * (30 - 5) / 2 ^ 2;  # = 30 * 25 / 4 = 187.5

# 一元负号
LET negative = -42;
LET neg_expr = -(10 + 20);


# =============================================================================
# 第二部分：颜色设置
# =============================================================================
# SET_COLOR(r, g, b)  — 设置描边/线条颜色，各分量 0-255
# SET_FILL(r, g, b)   — 设置填充颜色，仅对封闭图形有效

# 纯黑描边
SET_COLOR(0, 0, 0);

# 使用变量设置颜色
LET red = 220;
LET green = 50;
LET blue = 50;
SET_COLOR(red, green, blue);

# 填充色：浅蓝
SET_FILL(200, 220, 255);


# =============================================================================
# 第三部分：基本图形
# =============================================================================

# ---------- LINE (直线) ----------
# LINE(x1, y1, x2, y2)
# 从 (x1,y1) 到 (x2,y2) 画一条线段

SET_COLOR(180, 40, 40);
LINE(50, 50, 200, 50);       # 水平线
LINE(50, 50, 50, 200);       # 垂直线
LINE(50, 200, 200, 50);      # 对角线

# 使用变量画线
LET x1 = 50;
LET y1 = 250;
LET x2 = 200;
LET y2 = 400;
LINE(x1, y1, x2, y2);

# ---------- RECT (矩形) ----------
# RECT(x, y, w, h)    — x,y 为左上角，w/h > 0

SET_COLOR(40, 90, 160);
SET_FILL(180, 210, 240);
RECT(250, 50, 120, 80);       # 普通矩形

# 正方形：宽高相等
SET_COLOR(60, 140, 60);
SET_FILL(180, 230, 180);
RECT(400, 50, 80, 80);

# 使用变量定义矩形
LET rect_x = 250;
LET rect_y = 160;
LET rect_w = ten * 15;        # 10 * 15 = 150
LET rect_h = 100;
RECT(rect_x, rect_y, rect_w, rect_h);

# ---------- ROUND_RECT (圆角矩形) ----------
# ROUND_RECT(x, y, w, h, rx, ry)
# rx, ry 为圆角半径，必须 >= 0

SET_COLOR(120, 60, 160);
SET_FILL(210, 180, 230);
ROUND_RECT(450, 50, 160, 90, 20, 20);   # 均匀圆角
ROUND_RECT(450, 160, 160, 90, 40, 15);  # 不同圆角半径
ROUND_RECT(450, 270, 160, 90, 0, 0);    # rx=ry=0 等效于普通 RECT

# ---------- CIRCLE (圆形) ----------
# CIRCLE(cx, cy, r)   — 圆心 (cx,cy)，半径 r > 0

SET_COLOR(200, 100, 30);
SET_FILL(255, 210, 160);
CIRCLE(100, 350, 50);                   # 普通圆

# 用变量定义圆
LET circle_r = 35;
CIRCLE(220, 350, circle_r);
CIRCLE(220 + circle_r * 2, 350, circle_r);

# ---------- ELLIPSE (椭圆) ----------
# ELLIPSE(cx, cy, rx, ry)  — 圆心 (cx,cy)，x/y 半径 > 0

SET_COLOR(30, 120, 180);
SET_FILL(180, 220, 245);
ELLIPSE(400, 350, 80, 40);              # 横向椭圆
ELLIPSE(530, 350, 30, 60);              # 纵向椭圆
ELLIPSE(650, 350, 50, 50);              # rx=ry 等效于圆

# ---------- POLYGON (多边形) ----------
# POLYGON(x1, y1, x2, y2, x3, y3, ...)
# 至少 3 个点（6 个参数），参数需为偶数

SET_COLOR(30, 100, 30);
SET_FILL(160, 220, 160);

# 三角形
POLYGON(50, 450, 150, 420, 100, 500);

# 四边形（梯形）
POLYGON(180, 460, 280, 460, 250, 530, 150, 530);

# 五边形（使用变量）
LET p_cx = 350;
LET p_cy = 490;
LET p_r = 45;
# 用数值近似五边形顶点
POLYGON(
    p_cx, p_cy - p_r,
    p_cx + p_r * 0.95, p_cy - p_r * 0.31,
    p_cx + p_r * 0.59, p_cy + p_r * 0.81,
    p_cx - p_r * 0.59, p_cy + p_r * 0.81,
    p_cx - p_r * 0.95, p_cy - p_r * 0.31
);

# ---------- ARC (圆弧) ----------
# ARC(cx, cy, r, startAngle, endAngle)
# 圆心 (cx,cy)，半径 r > 0，起止角度（度），startAngle != endAngle

SET_COLOR(200, 60, 60);
ARC(520, 480, 50, 0, 180);              # 上半圆弧（180°）
ARC(630, 480, 50, 180, 360);            # 下半圆弧

# 用变量和表达式
LET arc_angle = 90;
ARC(100, 580, 40, 0, arc_angle);        # 四分之一圆弧
ARC(200, 580, 40, arc_angle, arc_angle * 2);

# ---------- BEZIER (三阶贝塞尔曲线) ----------
# BEZIER(x1,y1, x2,y2, x3,y3, x4,y4)
# P1 起点, P2/P3 控制点, P4 终点

SET_COLOR(40, 80, 180);
BEZIER(300, 560, 360, 500, 420, 620, 480, 560);   # S 形曲线

SET_COLOR(180, 40, 160);
BEZIER(500, 580, 550, 520, 580, 600, 650, 560);   # 另一条曲线

# ---------- STAR (星形) ----------
# STAR(cx, cy, outerR, innerR, points)
# 圆心 (cx,cy)，外/内半径 > 0，顶点数 >= 3

SET_COLOR(180, 160, 20);
SET_FILL(255, 240, 120);

STAR(700, 90, 30, 14, 5);                # 五角星
STAR(700, 200, 25, 10, 6);               # 六角星
STAR(700, 310, 20, 8, 4);                # 四角星

# 使用变量定义星形
LET star_cx = 700;
LET star_cy = 420;
LET outer = 25;
LET inner = 12;
STAR(star_cx, star_cy, outer, inner, 8);  # 八角星

# ---------- TEXT (文字) ----------
# TEXT(x, y, size, "string")
# 在 (x,y) 处绘制文字，字号 size > 0，内容为字符串

SET_COLOR(30, 30, 30);
TEXT(30, 30, 24, "DrawLang 语法学习示例");

SET_COLOR(60, 60, 180);
TEXT(30, 620, 16, "LINE | RECT | ROUND_RECT | CIRCLE | ELLIPSE | POLYGON | ARC | BEZIER | STAR | TEXT");

# 字号也可以用变量
LET font_size = 14;
SET_COLOR(100, 100, 100);
TEXT(450, 590, font_size, "变量定义 + 四则运算 + 乘方 + 括号");


# =============================================================================
# 第四部分：变换 — PUSH/POP  +  TRANSLATE / ROTATE / SCALE
# =============================================================================
# PUSH   — 保存当前变换矩阵
# POP    — 恢复上一级变换矩阵
# TRANSLATE(dx, dy)  — 平移
# ROTATE(deg)        — 旋转（度）
# SCALE(sx, sy)      — 缩放（sx, sy != 0）

# 在变换前先重置为黑色描边
SET_COLOR(0, 0, 0);
SET_FILL(255, 200, 150);

# --- 示例 1：平移 ---
PUSH;
TRANSLATE(50, 100);           # 整体向右下偏移
RECT(0, 0, 60, 40);           # 在平移后的坐标系画矩形
POP;

# --- 示例 2：旋转 ---
PUSH;
TRANSLATE(150, 120);          # 先平移到旋转中心
ROTATE(45);                   # 然后旋转 45°
RECT(-30, -15, 60, 30);       # 在原点周围画矩形（旋转后）
POP;

# --- 示例 3：缩放 ---
PUSH;
TRANSLATE(250, 120);
SCALE(1.5, 0.8);              # x 方向放大 1.5 倍，y 方向缩小 0.8 倍
RECT(-20, -20, 40, 40);
POP;

# --- 示例 4：平移 + 旋转 + 缩放 复合变换 ---
PUSH;
TRANSLATE(360, 120);
ROTATE(30);
SCALE(1.2, 1.2);
SET_COLOR(200, 50, 50);
SET_FILL(255, 180, 180);
ROUND_RECT(-30, -20, 60, 40, 10, 10);
POP;

# --- 示例 5：多次平移绘画（绘制一排图形）---
LET offset_x = 480;

PUSH;
TRANSLATE(offset_x + 0 * 45, 110);
CIRCLE(0, 0, 18);
POP;

PUSH;
TRANSLATE(offset_x + 1 * 45, 110);
CIRCLE(0, 0, 18);
POP;

PUSH;
TRANSLATE(offset_x + 2 * 45, 110);
CIRCLE(0, 0, 18);
POP;

PUSH;
TRANSLATE(offset_x + 3 * 45, 110);
CIRCLE(0, 0, 18);
POP;

PUSH;
TRANSLATE(offset_x + 4 * 45, 110);
CIRCLE(0, 0, 18);
POP;


# =============================================================================
# 第五部分：综合示例 — 组合所有元素绘制一幅小画
# =============================================================================

# 天空
SET_COLOR(50, 130, 200);
SET_FILL(180, 220, 250);
RECT(0, 0, width, 350);

# 草地
SET_COLOR(30, 140, 40);
SET_FILL(100, 200, 100);
RECT(0, 350, width, height - 350);

# 太阳（使用变量）
SET_COLOR(240, 180, 20);
SET_FILL(255, 230, 100);
LET sun_x = 700;
LET sun_y = 80;
CIRCLE(sun_x, sun_y, 40);

# 太阳光芒 — 用 LINE 从太阳中心向外辐射
SET_COLOR(240, 200, 40);
LINE(sun_x - 55, sun_y, sun_x - 65, sun_y);
LINE(sun_x + 55, sun_y, sun_x + 65, sun_y);
LINE(sun_x, sun_y - 55, sun_x, sun_y - 65);
LINE(sun_x, sun_y + 55, sun_x, sun_y + 65);
LINE(sun_x - 40, sun_y - 40, sun_x - 48, sun_y - 48);
LINE(sun_x + 40, sun_y + 40, sun_x + 48, sun_y + 48);
LINE(sun_x - 40, sun_y + 40, sun_x - 48, sun_y + 48);
LINE(sun_x + 40, sun_y - 40, sun_x + 48, sun_y - 48);

# 云朵
SET_COLOR(180, 200, 220);
SET_FILL(220, 235, 250);
CIRCLE(120, 80, 28);
CIRCLE(155, 65, 35);
CIRCLE(195, 80, 28);
ELLIPSE(158, 90, 90, 20);

# 第二朵云（使用平移）
PUSH;
TRANSLATE(300, -10);
SCALE(0.8, 0.8);
CIRCLE(120, 80, 28);
CIRCLE(155, 65, 35);
CIRCLE(195, 80, 28);
ELLIPSE(158, 90, 90, 20);
POP;

# 房子 — 墙体
SET_COLOR(160, 70, 30);
SET_FILL(200, 150, 100);
RECT(250, 250, 160, 120);

# 房子 — 屋顶（三角形多边形）
SET_COLOR(140, 40, 30);
SET_FILL(180, 80, 50);
POLYGON(230, 250, 330, 170, 430, 250);

# 房子 — 门
SET_COLOR(80, 50, 20);
SET_FILL(130, 90, 40);
ROUND_RECT(305, 290, 50, 80, 8, 8);

# 房子 — 窗户
SET_COLOR(50, 120, 200);
SET_FILL(150, 200, 250);
RECT(265, 270, 40, 35);
RECT(365, 270, 40, 35);

# 房子 — 烟囱（用矩形 + 平移旋转画冒烟）
SET_COLOR(120, 60, 40);
RECT(380, 180, 25, 60);

# 烟囱的烟（用 ARC 画烟雾效果）
SET_COLOR(140, 140, 140);
ARC(393, 170, 15, 0, 180);
ARC(400, 155, 12, 180, 360);
ARC(408, 140, 10, 0, 180);

# 树 — 树干
SET_COLOR(100, 65, 30);
SET_FILL(140, 100, 50);
RECT(580, 270, 30, 100);

# 树 — 树冠（用多个圆形叠加）
SET_COLOR(20, 130, 40);
SET_FILL(60, 180, 70);
CIRCLE(595, 230, 55);
CIRCLE(550, 260, 35);
CIRCLE(642, 260, 35);

# 小路（用多边形画梯形）
SET_COLOR(150, 120, 70);
SET_FILL(180, 150, 90);
POLYGON(345, 370, 385, 370, 460, 600, 280, 600);

# 栅栏（用 LINE 和 RECT 组合）
SET_COLOR(160, 130, 80);
# 横梁
LINE(30, 420, 200, 420);
LINE(30, 450, 200, 450);
# 竖桩
LINE(40, 400, 40, 470);
LINE(70, 400, 70, 470);
LINE(100, 400, 100, 470);
LINE(130, 400, 130, 470);
LINE(160, 400, 160, 470);
LINE(190, 400, 190, 470);

# 星星装饰（用 STAR）
SET_COLOR(240, 200, 30);
SET_FILL(255, 240, 80);
STAR(80, 180, 18, 8, 5);
STAR(200, 140, 14, 6, 5);

# 文字标注
SET_COLOR(50, 50, 80);
TEXT(320, 580, 16, "DrawLang — 绘图语言语法学习示例");
TEXT(30, 560, 14, "综合示例: 天空 草地 太阳 云朵 房子 树 小路 栅栏");
