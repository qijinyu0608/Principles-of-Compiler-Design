from docx import Document
from docx.enum.section import WD_SECTION
from docx.enum.style import WD_STYLE_TYPE
from docx.enum.text import WD_ALIGN_PARAGRAPH, WD_BREAK
from docx.oxml import OxmlElement
from docx.oxml.ns import qn
from docx.shared import Inches, Pt, RGBColor


OUT_PATH = "/Users/qijinyu/Documents/Principles-of-Compiler-Design/DrawLang项目流程与实现梳理.docx"


def set_run_font(run, size=None, bold=None, color=None, font_name="Arial"):
    run.font.name = font_name
    run._element.rPr.rFonts.set(qn("w:ascii"), font_name)
    run._element.rPr.rFonts.set(qn("w:hAnsi"), font_name)
    if size is not None:
        run.font.size = Pt(size)
    if bold is not None:
        run.bold = bold
    if color is not None:
        run.font.color.rgb = color


def set_paragraph_spacing(paragraph, before=0, after=8, line=1.15):
    fmt = paragraph.paragraph_format
    fmt.space_before = Pt(before)
    fmt.space_after = Pt(after)
    fmt.line_spacing = line


def add_text_paragraph(doc, text, style=None, bold_prefix=None):
    p = doc.add_paragraph(style=style)
    set_paragraph_spacing(p)
    if bold_prefix and text.startswith(bold_prefix):
        first = p.add_run(bold_prefix)
        set_run_font(first, size=11, bold=True)
        rest = p.add_run(text[len(bold_prefix):])
        set_run_font(rest, size=11)
    else:
        r = p.add_run(text)
        set_run_font(r, size=11)
    return p


def add_bullet(doc, text):
    p = doc.add_paragraph(style="List Bullet")
    set_paragraph_spacing(p, after=4)
    r = p.add_run(text)
    set_run_font(r, size=11)
    return p


def add_number(doc, text):
    p = doc.add_paragraph(style="List Number")
    set_paragraph_spacing(p, after=4)
    r = p.add_run(text)
    set_run_font(r, size=11)
    return p


def add_code_block(doc, lines):
    for idx, line in enumerate(lines):
        p = doc.add_paragraph()
        if idx == 0:
            set_paragraph_spacing(p, before=2, after=0, line=1.05)
        elif idx == len(lines) - 1:
            set_paragraph_spacing(p, before=0, after=8, line=1.05)
        else:
            set_paragraph_spacing(p, before=0, after=0, line=1.05)
        fmt = p.paragraph_format
        fmt.left_indent = Inches(0.45)
        r = p.add_run(line)
        set_run_font(r, size=10, font_name="Courier New")


def configure_styles(doc):
    normal = doc.styles["Normal"]
    normal.font.name = "Arial"
    normal.font.size = Pt(11)
    normal.font.bold = False

    for style_id, size in [("Heading 1", 20), ("Heading 2", 16), ("Heading 3", 14)]:
        style = doc.styles[style_id]
        style.font.name = "Arial"
        style._element.rPr.rFonts.set(qn("w:ascii"), "Arial")
        style._element.rPr.rFonts.set(qn("w:hAnsi"), "Arial")
        style.font.size = Pt(size)
        style.font.bold = False
        if style_id == "Heading 3":
            style.font.color.rgb = RGBColor(67, 67, 67)
        else:
            style.font.color.rgb = RGBColor(0, 0, 0)


def set_page(doc):
    section = doc.sections[0]
    section.page_width = Inches(8.5)
    section.page_height = Inches(11)
    section.top_margin = Inches(1)
    section.bottom_margin = Inches(1)
    section.left_margin = Inches(1)
    section.right_margin = Inches(1)
    section.header_distance = Inches(0.49)
    section.footer_distance = Inches(0.49)


def add_title_block(doc):
    p = doc.add_paragraph()
    p.alignment = WD_ALIGN_PARAGRAPH.LEFT
    set_paragraph_spacing(p, before=0, after=3)
    r = p.add_run("DrawLang 项目流程与实现梳理")
    set_run_font(r, size=26, bold=False)

    p2 = doc.add_paragraph()
    set_paragraph_spacing(p2, before=0, after=12)
    r2 = p2.add_run("按 1-13 的逻辑整合，尽量保留原有表述，方便阅读、复习和答辩使用。")
    set_run_font(r2, size=11, color=RGBColor(85, 85, 85))


def add_section(doc, title, paragraphs=None, bullets=None, numbers=None, code=None):
    h = doc.add_paragraph(style="Heading 1")
    set_paragraph_spacing(h, before=20, after=6)
    r = h.add_run(title)
    set_run_font(r, size=20, bold=False)

    for para in paragraphs or []:
        add_text_paragraph(doc, para)
    for item in bullets or []:
        add_bullet(doc, item)
    for item in numbers or []:
        add_number(doc, item)
    if code:
        add_code_block(doc, code)


def build_document():
    doc = Document()
    set_page(doc)
    configure_styles(doc)
    add_title_block(doc)

    add_section(
        doc,
        "一、整体流程",
        paragraphs=[
            "整个 DrawLang 可以按四段来理解：前端、语义检查、运行时、输出渲染。",
            "源码先经过前端被变成 AST；AST 再经过语义检查确认是否合法；合法的 AST 再被解释执行成具体的 Scene / DrawCommand；最后由 SVG 渲染器把 Scene 写成 .svg 文件。",
            "如果用最短的话概括，就是：.dsl 源码 -> Token -> AST -> 语义检查 -> Scene / DrawCommand -> SVG 文件。"
        ],
    )

    add_section(
        doc,
        "二、前端：把源码变成 AST",
        paragraphs=[
            "前端负责把源码文本变成程序结构。",
            "第一步是词法分析：源码字符 -> Token。第二步是语法分析：Token -> AST。到这一步，程序已经从一串文本变成了一棵抽象语法树。"
        ],
    )

    add_section(
        doc,
        "三、手写前端：ManualLexer + ManualParser",
        paragraphs=[
            "这个项目里有一套手写前端。",
            "手写词法分析器 ManualLexer 的作用，是把源码字符串转换为 Token 序列。它的工作方式就是“一看、二跳、三读”的循环：先看当前字符是不是空白或注释，是就跳过；再根据首字符判断当前 token 属于哪一类；然后一直读取，直到遇到不属于这个 token 的字符，按最长匹配收集完整内容；最后打包成 Token {kind, lexeme, number_value, location} 放进列表。重复这个过程直到文件结束，再补一个 End token。",
            "手写语法分析器 ManualParser 采用递归下降法，把 Token 序列转换为 AST。语句部分根据首 Token 关键字直接分派到对应语句解析函数。表达式部分按运算符优先级分层解析，整体调用链是："
        ],
        code=[
            "parseExpression",
            "  -> parseAdditive",
            "      -> parseMultiplicative",
            "          -> parseUnary",
            "              -> parsePower",
            "                  -> parsePrimary",
        ],
    )

    add_section(
        doc,
        "四、递归和 while 的分工",
        paragraphs=[
            "优先级越高，处理层数越深，每一层只处理自己这一层认识的运算符。",
            "递归负责往更深层钻，也就是先把一个操作数本身解析完整，直到读到最基本的数字、变量或括号表达式。",
            "while 负责在同一层横着扫。比如加减层只处理 + -，乘除层只处理 * /，只要后面还有同级运算符，就继续把新的右操作数接到当前左边结果上。"
        ],
        bullets=[
            "递归：先把当前运算符左右两边该算作一个整体的东西读完整。",
            "while：如果后面还有同级运算符，就继续往后接。",
            "左结合运算符通常用 while 实现，右结合运算符通常用递归实现。这样就能保证高优先级运算先结合成子树。"
        ],
    )

    add_section(
        doc,
        "五、Flex/Bison 前端：另一套实现路径",
        paragraphs=[
            "这个项目还有一套 Flex/Bison 前端，但目标和手写前端一样，也是把源码变成 AST。",
            "Flex 本质上是“正则 -> DFA”的代码生成器。你写好正则规则和匹配动作，它会生成 fb_lex()。运行时，fb_lex() 自动扫描输入，匹配到什么模式，就执行对应动作并返回对应 token。生成出来的 DFA，本质上可以理解成一个大 switch + 查表 的扫描器。",
            "Bison 的作用是把文法规则编译成分析表和解析函数。它读取 parser.y 中的 BNF 产生式，构造 LALR(1) 分析表，生成 fb_parse()，并把这些内容写进普通的 C++ 文件 fb_parser.cpp。所以 Bison 只是编译期帮你生成代码，不是运行时现算文法。"
        ],
    )

    add_section(
        doc,
        "六、Bison 版运行时怎么工作",
        paragraphs=[
            "运行 ./drawlang 时，真正工作的其实是生成后的 fb_parse()。",
            "它会反复调用 fb_lex() 获取下一个 token，然后查分析表决定是移进、归约、接受还是报错。移进就是把 token 和状态压栈；归约就是按某条产生式把栈顶符号弹出，执行语义动作，构造 AST 节点，再查 goto 表压入新状态。",
            "也就是说，Bison 版的核心逻辑就是：反复取 token -> 查表 -> 移进或归约 -> 最终构造 AST。"
        ],
    )

    add_section(
        doc,
        "七、为什么两套前端结果能一致",
        paragraphs=[
            "关键在于共享同一套 AST 数据结构。",
            "无论是手写递归下降，还是 Flex/Bison 查表归约，最终构造出来的都是同一套 AST 节点类型，比如 LetStmt、ShapeStmt、BinaryExpr。而且 dump() 输出逻辑也是共享的。",
            "所以只要两边构造出来的 AST 结构相同，最终的 AST dump 文本就一定相同，比较输出文件就能验证一致性。"
        ],
    )

    add_section(
        doc,
        "八、AST 本身怎么理解",
        paragraphs=[
            "Program 就是整个 DSL 源文件解析出来的 AST 根节点。",
            "树不是额外维护出来的，而是天然活在节点之间的指针关系里：make_unique 创建节点，std::move 把子树交给父节点持有，unique_ptr 成员把父子节点串起来。",
            "每个节点实现自己的 dump() 方法，父节点递归调用子节点的 dump()，并把缩进一层层传下去，于是就得到树形文本输出。"
        ],
    )

    add_section(
        doc,
        "九、中间检查：语义分析",
        paragraphs=[
            "前端完成后，进入语义分析阶段，也就是对 AST 做静态检查。",
            "SemanticChecker 会遍历整棵 AST，在不真正执行程序的前提下检查几类问题：变量是否先定义后使用，表达式里是否有除零或无穷大，颜色分量是否在合法范围内，图形参数数量和取值是否合法，以及 PUSH/POP 变换栈是否平衡。",
            "如果发现问题，就收集成诊断列表；如果有错误，就阻止继续执行。所以这一阶段的作用不是画图，而是先判断程序在语义上是否成立。"
        ],
    )

    add_section(
        doc,
        "十、后端：解释执行与 SVG 渲染",
        paragraphs=[
            "语义检查通过后，进入解释执行阶段。",
            "Interpreter 顺序遍历 AST 语句，维护变量表、当前颜色、当前变换矩阵和矩阵栈这些运行状态。LET 语句会先计算表达式，再把结果写入变量表；图形语句会把参数表达式都求值成具体数字，再生成一条 DrawCommand；变换语句会把变换累积到当前矩阵；PUSH/POP 用来管理矩阵栈。",
            "所有语句执行完以后，得到的是一个 Scene 对象。这个 Scene 里面装的是画布信息和一组已经完全求值好的绘图命令。",
            "最后一步是 SVG 渲染。SvgRenderer 遍历 Scene 中的 DrawCommand，把每条绘图命令翻译成对应的 SVG XML 标签。比如圆变成 <circle>，矩形变成 <rect>，再把颜色、变换矩阵等属性写成标签参数，最后输出成完整的 .svg 文件。"
        ],
    )

    add_section(
        doc,
        "十一、手写前端的错误检查",
        paragraphs=[
            "手写前端的错误检查分布在 manual_frontend.cpp 和 core.cpp 两个文件中，按词法、语法、语义三层流水线顺序执行。"
        ],
        bullets=[
            "词法分析：由 ManualLexer 类完成。readToken() 的 default 分支捕获非法字符，比如出现不属于任何合法 token 的字符时直接报错；readString() 检测字符串未闭合，包括跨行未闭合和文件末尾未闭合两种情况。词法阶段遇到第一个错误就立即抛出 ParseError，后续语法分析和语义分析都不会执行。",
            "语法分析：由 ManualParser 类完成。它在词法分析全部通过、拿到完整 Token 序列之后才开始工作。consume() 是统一的分隔符检查入口，用来检测缺少分号、括号、逗号、等号等情况；当前 token 不是期望类型时，consume() 会报错，并说明期望什么、实际拿到了什么。parseStatement() 末尾负责检测未知语句开头，parsePrimary() 末尾负责检测表达式缺失。语法阶段同样是遇到第一个错误就停止，并抛出 ParseError。",
            "语义分析：由 core.cpp 中的 SemanticChecker 类完成。它在 AST 构建成功之后才开始遍历检查。和前两阶段不同，语义错误不抛异常，而是通过 addDiagnostic() 收集到列表中，最后一次性报出。eval() 检测未定义变量、除零和结果非有限；checkShape() 检测图形参数个数和取值范围；checkColorValues() 检测颜色分量是否在 0 到 255 范围内；checkTransform() 检测变换参数和缩放因子；checkText() 检测文字参数和字号；checkStmt() 作为语句分派入口，还单独检测 POP 栈下溢。",
            "错误输出格式：词法错误和语法错误统一输出为 parse error at 行:列 - 描述；语义错误统一输出为 semantic error at 行:列 - 描述。"
        ],
    )

    add_section(
        doc,
        "十二、Flex/Bison 前端的错误检查",
        bullets=[
            "词法错误：由 lexer.l 的兜底规则 . 检测非法字符。当匹配到非法字符时，会调用 recordParseError()，把错误信息和位置信息暂存到全局 ParseContext 结构体中，然后返回 0，通知 Bison 停止解析。",
            "语法错误：由 Bison 自动生成的 LALR 分析表检测。当当前 token 既不能移进也不能归约时，Bison 会自动调用 parser.y 中定义的 fb_error() 回调函数。fb_error() 同样调用 recordParseError()，把 Bison 给出的错误信息和当前位置写入 ParseContext。Bison 这里给出的通常是固定字符串 syntax error，所以信息会比较笼统。",
            "适配层中转：adapter.cpp 中的 parseBisonFile() 会在 fb_parse() 返回非零后，从 ParseContext 取出暂存的错误信息，然后把它转换成统一的 ParseError 抛出，最终由 main.cpp 的 catch 块输出成项目统一格式。",
            "语义分析：和手写版完全相同，复用 core.cpp 中的 SemanticChecker，输出格式仍然是 semantic error at 行:列 - 描述。",
            "和手写版的区别：手写版语法错误更具体，因为 consume() 能明确指出缺什么、实际读到了什么；Flex/Bison 版语法错误通常只有 syntax error，定位可以有，但描述不够细。"
        ],
    )

    add_section(
        doc,
        "十三、两套错误处理机制的整体区别",
        bullets=[
            "手写前端：词法错误、语法错误都在本地代码里显式判断，一旦出错，立即抛出 ParseError 停止，语法错误信息更具体。",
            "Flex/Bison 前端：词法错误由 Flex 规则兜底，语法错误由 Bison 分析表自动发现，错误先写入 ParseContext，再由适配层统一转成 ParseError，语法错误信息通常更笼统。",
            "两者共同点：词法和语法错误都属于解析阶段错误，都会阻止继续构建 AST；只有 AST 成功构建后，才会进入语义分析阶段；语义分析都复用同一套 SemanticChecker，并一次性输出所有语义错误。"
        ],
    )

    doc.save(OUT_PATH)


if __name__ == "__main__":
    build_document()
