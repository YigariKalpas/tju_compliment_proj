#!/usr/bin/env python3
"""Build a local A-module defense deck as PPTX (hand-written OOXML) + HTML preview.

Only standard library is required. No PowerPoint/LibreOffice is needed.
"""
from __future__ import annotations

import base64
import datetime as _dt
import html
import struct
import zipfile
from pathlib import Path
from xml.sax.saxutils import escape as xesc

ROOT = Path(__file__).resolve().parents[1]
PPTX_PATH = ROOT / "A模块_答辩PPT.pptx"
HTML_PATH = ROOT / "A模块_答辩PPT.html"
ASSETS = ROOT / "assets"

EMU_IN = 914400
SW = 13.333
SH = 7.5

P_NS = "http://schemas.openxmlformats.org/presentationml/2006/main"
A_NS = "http://schemas.openxmlformats.org/drawingml/2006/main"
R_NS = "http://schemas.openxmlformats.org/officeDocument/2006/relationships"
REL_NS = "http://schemas.openxmlformats.org/package/2006/relationships"
CT_NS = "http://schemas.openxmlformats.org/package/2006/content-types"

INK = "1E3A8A"
PRIMARY = "315BE8"
TEXT = "27364B"
MUTED = "5B6B8C"
LIGHT = "EEF3FF"
BORDER = "D6E0F5"
GREEN = "047857"
GREEN_BG = "ECFDF5"
ORANGE = "B45309"
ORANGE_BG = "FFFBEB"
RED = "B91C1C"


def E(v: float) -> int:
    return int(round(v * EMU_IN))


def png_size(path: Path) -> tuple[int, int]:
    with path.open("rb") as f:
        head = f.read(24)
    if head[:8] != b"\x89PNG\r\n\x1a\n":
        raise ValueError(f"not png: {path}")
    return struct.unpack(">II", head[16:24])


def R(text: str, size: float = 16, color: str = TEXT, bold: bool = False) -> dict:
    return {"text": text, "size": size, "color": color, "bold": bold}


def P(*runs: dict, bullet: bool = False, space_after: float = 5, align: str = "l",
      line_spacing: float = 1.12) -> dict:
    return {
        "runs": list(runs),
        "bullet": bullet,
        "space_after": space_after,
        "align": align,
        "line_spacing": line_spacing,
    }


class Slide:
    def __init__(self, bg: str = "FFFFFF"):
        self.bg = bg
        self.ops: list[dict] = []

    def text(self, x: float, y: float, w: float, h: float, paragraphs: list[dict],
             fill: str | None = None, line: str | None = None, radius: bool = False,
             margin: float = 0.10, anchor: str = "t", name: str = "Text") -> None:
        self.ops.append({
            "type": "text", "x": x, "y": y, "w": w, "h": h, "paragraphs": paragraphs,
            "fill": fill, "line": line, "radius": radius, "margin": margin,
            "anchor": anchor, "name": name,
        })

    def image(self, path: Path, x: float, y: float, w: float, h: float, alt: str) -> None:
        self.ops.append({"type": "image", "path": path, "x": x, "y": y, "w": w, "h": h, "alt": alt})

    def card(self, x: float, y: float, w: float, h: float, paragraphs: list[dict],
             fill: str = LIGHT, line: str = BORDER, margin: float = 0.18, name: str = "Card") -> None:
        self.text(x, y, w, h, paragraphs, fill=fill, line=line, radius=True, margin=margin, name=name)


def add_title(slide: Slide, title: str, kicker: str, num: int) -> None:
    slide.text(0.70, 0.30, 11.8, 0.30, [P(R(kicker, 11.5, PRIMARY, True), space_after=0)], margin=0.0)
    slide.text(0.70, 0.55, 11.9, 0.62, [P(R(title, 27, INK, True), space_after=0)], margin=0.0)
    slide.text(0.70, 1.16, 0.95, 0.055, [P(R(" ", 1), space_after=0)], fill=PRIMARY, margin=0.0)
    add_footer(slide, num)


def add_footer(slide: Slide, num: int) -> None:
    slide.text(0.70, 7.12, 8.5, 0.22,
               [P(R("A 模块答辩 · mini-C 编译器 · 规则进，分析器出", 8.5, MUTED), space_after=0)],
               margin=0.0)
    slide.text(11.95, 7.12, 0.70, 0.22,
               [P(R(f"{num:02d}", 9, MUTED, True), align="r", space_after=0)], margin=0.0)


def bullet(runs: list[dict], size: float = 14, color: str = TEXT, space_after: float = 5) -> dict:
    rs = [R("• ", size=size, color=PRIMARY, bold=True)] + [
        R(x["text"], size=x.get("size", size), color=x.get("color", color), bold=x.get("bold", False))
        for x in runs
    ]
    return P(*rs, space_after=space_after, line_spacing=1.10)


# --------------------------- Deck content ---------------------------

def build_slides() -> list[Slide]:
    slides: list[Slide] = []

    # 1. Cover
    s = Slide("F7FAFF")
    s.text(0.0, 0.0, 0.26, 7.5, [P(R(" ", 1), space_after=0)], fill=PRIMARY, margin=0.0)
    s.text(0.90, 1.05, 11.6, 0.45,
           [P(R("A 模块 · 词法生成器 / 自动机 / 统一 Token 体系", 14, PRIMARY, True), space_after=0)],
           margin=0.0)
    s.text(0.90, 1.65, 11.5, 1.35,
           [P(R("mini-C 编译器", 42, INK, True), space_after=4),
            P(R("规则进，分析器出", 28, PRIMARY, True), space_after=0)], margin=0.0)
    s.text(0.90, 3.35, 11.2, 0.85,
           [P(R("#6 词法验收与规则实验 · #12 自动机图与状态数", 15, TEXT), space_after=4),
            P(R("#23 自定义 Token 与统一编号 · #21 回归冻结", 15, TEXT), space_after=0)], margin=0.0)
    s.text(0.90, 5.55, 11.5, 0.35,
           [P(R("A（YigariKalpas） · 2026-12-19 · 只覆盖 A 实际负责的工作", 11, MUTED), space_after=0)],
           margin=0.0)
    s.card(0.90, 6.05, 11.5, 0.62,
           [P(R("本稿为 A 模块答辩材料，可与团队 PPT 的词法页替换/裁剪；完整依据见 A模块_设计与实现文档。",
                11, TEXT), space_after=0)], fill="FFFFFF", line=BORDER, margin=0.14)
    slides.append(s)

    # 2. Scope and deliverables
    s = Slide()
    add_title(s, "A 负责什么：三项核心交付 + 回归证据", "SCOPE · A 的职责与边界", 2)
    cards = [
        ("#6 词法生成与验收",
         [bullet([R("specs/mini-c.lex → RE AST → NFA → DFA → min → 生成表", 12.6)]),
          bullet([R("黄金 token、边界用例、6 个规则变化实验", 12.6)]),
          bullet([R("PR #35（cdf4695）、PR #31（a179ad1）", 12.6, MUTED)])]),
        ("#12 自动机图与状态数",
         [bullet([R("NFA 71 → DFA 28 → 最小化 26（mini-C 实测）", 12.6)]),
          bullet([R("真实 DOT/SVG 导出：--dump-nfa/dfa/min", 12.6)]),
          bullet([R("PR #37（9937cb6）；图与表共用 compile_spec", 12.6, MUTED)])]),
        ("#23 统一 Token 与 #21 回归",
         [bullet([R("内建 0–27；自定义从 28 起按 .lex 行列编号", 12.6)]),
          bullet([R("共享 TokenTable；lexgen / parsegen 同一套映射", 12.6)]),
          bullet([R("PR #47（4ea0227）；136/136 单测、CTest 10/10", 12.6, MUTED)])]),
    ]
    for i, (title, paras) in enumerate(cards):
        x = 0.70 + i * 4.08
        s.card(x, 1.55, 3.82, 3.95,
               [P(R(title, 17, INK, True), space_after=10)] + paras,
               fill="FFFFFF", line=BORDER, margin=0.22)
    s.card(0.70, 5.82, 11.93, 0.95,
           [P(R("边界：", 12.5, PRIMARY, True),
              R("不包含 B 的 LALR/解析驱动、C 的语义/TAC、D 的解释器与页面后续修复；A 参与 #7/#13/#14/#42 复核。",
                12.5, TEXT), space_after=0)], fill=LIGHT, line=BORDER, margin=0.16)
    slides.append(s)

    # 3. Pipeline
    s = Slide()
    add_title(s, "词法流水线：规则进，分析器出", "DATA FLOW · 生成期与运行期分离", 3)
    img = ASSETS / "pipeline.png"
    w, h = png_size(img)
    iw = 11.95
    ih = iw * h / w
    s.image(img, 0.69, 1.62, iw, ih, "词法生成与运行时数据流")
    s.card(0.70, 3.55, 5.85, 2.90,
           [P(R("生成期", 17, INK, True), space_after=8),
            bullet([R("parse_spec 保留每一条声明的源文件行列号", 12.8)]),
            bullet([R("一条路径构建 TokenTable，一条路径处理 RE AST", 12.8)]),
            bullet([R("NFA/DFA/最小化与 gen/lexer.gen.cpp 共用 compile_spec()", 12.8)])],
           fill="FFFFFF", line=BORDER, margin=0.22)
    s.card(6.78, 3.55, 5.85, 2.90,
           [P(R("运行期", 17, INK, True), space_after=8),
            bullet([R("TableScanner 只读生成的扁平转移表与关键字表", 12.8)]),
            bullet([R("生成物首行标注 GENERATED - DO NOT EDIT，只能由 mc-gen 重建", 12.8)]),
            bullet([R("同规则重复生成结果确定；测试逐字节比对防漂移", 12.8)])],
           fill="FFFFFF", line=BORDER, margin=0.22)
    slides.append(s)

    # 4. Algorithms 1
    s = Slide()
    add_title(s, "核心算法 1：Thompson NFA + 子集构造", "ALGORITHM · 从正规式到 DFA", 4)
    s.card(0.70, 1.55, 5.85, 4.35,
           [P(R("Thompson NFA", 18, INK, True), space_after=10),
            bullet([R("每个 RE 节点返回 Frag{start, accept}；空串/字符集/连接/选择/闭包各有一个构造分支", 12.8)]),
            bullet([R("每条规则有一个接受态，记录规则号；全局起点用 ε 边连向所有规则起点", 12.8)]),
            bullet([R("mini-C 实测：22 条规则（含 2 条 skip）", 12.8, MUTED)]),
            P(R("71 状态 · 22 接受态 · 76 条合并边", 22, PRIMARY, True), space_after=0)],
           fill="FFFFFF", line=BORDER, margin=0.24)
    s.card(6.78, 1.55, 5.85, 4.35,
           [P(R("子集构造 DFA", 18, INK, True), space_after=10),
            bullet([R("状态集合用 BitSet；ε-closure 用显式栈扩展到不动点", 12.8)]),
            bullet([R("状态集键用 BitSet::toHex()，unordered_map 去重", 12.8)]),
            bullet([R("接受规则取状态集中最小编号；只为实际出现的字符建转移", 12.8)]),
            P(R("28 状态 · 24 接受态 · 31 条边", 22, PRIMARY, True), space_after=0)],
           fill="FFFFFF", line=BORDER, margin=0.24)
    s.card(0.70, 6.08, 11.93, 0.70,
           [P(R("字母表为 256 字节；非 ASCII 字符不能作为标识符字符，扫描时报告 E1004；没有另做字符等价类压缩。",
                12.5, TEXT), space_after=0)], fill=ORANGE_BG, line="FDE68A", margin=0.16)
    slides.append(s)

    # 5. Moore + state counts
    s = Slide()
    add_title(s, "最小化与状态数：28 → 26", "ALGORITHM · Moore 划分与结果核对", 5)
    img = ASSETS / "automata-summary.png"
    w, h = png_size(img)
    iw = 11.2
    ih = iw * h / w
    s.image(img, 1.07, 1.55, iw, ih, "mini-C 自动机三阶段状态数")
    s.card(0.70, 3.55, 5.85, 2.85,
           [P(R("Moore 最小化", 17, INK, True), space_after=8),
            bullet([R("初始分组按接受规则（含无可接受规则的 -1）", 12.8)]),
            bullet([R("签名 = 当前组号 + 256 个转移目标组号；按签名重构分组直到稳定", 12.8)]),
            bullet([R("每组取代表状态，生成最小化 DFA", 12.8)])],
           fill="FFFFFF", line=BORDER, margin=0.22)
    s.card(6.78, 3.55, 5.85, 2.85,
           [P(R("与生成物对齐", 17, INK, True), space_after=8),
            bullet([R("最小化 DFA 26 状态，与 gen/lexer.gen.cpp 的 kStateCount = 26 一致", 12.8)]),
            bullet([R("测试独立重建三阶段，核对状态数、DOT 节点数、双圈接受态数", 12.8)]),
            bullet([R("完整图：docs/img/lexgen-{nfa,dfa,min}.{dot,svg}", 12.8, MUTED)])],
           fill="FFFFFF", line=BORDER, margin=0.22)
    slides.append(s)

    # 6. Scanner runtime
    s = Slide()
    add_title(s, "运行时扫描器：最长匹配、回退与诊断", "RUNTIME · src/front/scanner.cpp", 6)
    s.card(0.70, 1.55, 5.75, 4.55,
           [P(R("TableScanner.next() 的循环", 17, INK, True), space_after=8),
            bullet([R("从 startState 沿 256 列扁平表推进", 12.7)]),
            bullet([R("只要遇到可接受态，就记录当前位置、行、列和 token 类型", 12.7)]),
            bullet([R("无法继续时回退到最后接受点；skip 状态循环继续", 12.7)]),
            bullet([R("IDENT 扫描完后精确查关键字表；intx 保持 IDENT", 12.7)]),
            bullet([R("数字溢出饱和到 INT_MAX 并报 W1003", 12.7)]),
            bullet([R("E1001（ASCII 非法）/ E1004（非 ASCII）后产生 Error token 并继续", 12.7)])],
           fill="FFFFFF", line=BORDER, margin=0.24)
    s.card(6.70, 1.55, 5.93, 4.55,
           [P(R("最长匹配控制流（示意）", 15, INK, True), space_after=8),
            P(R("int state = startState;", 11.5, "1F2937"),
              R("int last_kind = kNoAcceptState;", 11.5, "1F2937"), space_after=3),
            P(R("while (canAdvance) {", 11.5, "1F2937"), space_after=3),
            P(R("    advance();", 11.5, "1F2937"), space_after=3),
            P(R("    state = transition[state][ch];", 11.5, "1F2937"), space_after=3),
            P(R("    if (kindByState[state] != kNoAcceptState)", 11.5, "1F2937"), space_after=3),
            P(R("        record(last_pos, last_kind);", 11.5, "1F2937"), space_after=3),
            P(R("}", 11.5, "1F2937"), space_after=9),
            P(R("if (last_kind != kNoAcceptState)", 11.5, "1F2937"), space_after=3),
            P(R("    rollbackToLastAccept();", 11.5, "1F2937"), space_after=0)],
           fill="F8FAFC", line=BORDER, margin=0.22)
    s.card(0.70, 6.25, 11.93, 0.55,
           [P(R("关键用例：<= vs <、== vs = 由最长匹配决定；等长规则（EQ/ASSIGN）才由 .lex 声明顺序决定。",
                12.3, TEXT), space_after=0)], fill=LIGHT, line=BORDER, margin=0.14)
    slides.append(s)

    # 7. Experiments
    s = Slide()
    add_title(s, "规则变化实验：6 个用例全部通过", "EVIDENCE · experiments/lexgen", 7)
    rows = [
        ("01-number-two-digits", "NUMBER [0-9][0-9]", "42 正常；123 → NUMBER 12，余下 3 报 E1001"),
        ("02-ident-baseline", "原 IDENT 规则", "abc / abc1 / _x / Abc 均为 IDENT"),
        ("03-ident-narrow", "IDENT [A-Za-z]+", "abc1 → IDENT abc + NUMBER 1；_x → E1001 + IDENT x"),
        ("04-longest-match-keywords", "原规则边界", "int 为关键字，intx 为 IDENT；< / <=、= / == 按最长匹配"),
        ("05-order-eq-first", "EQ 与 ASSIGN 均匹配 =，EQ 在前", "= → Eq"),
        ("06-order-assign-first", "同上，ASSIGN 在前", "= → Assign"),
    ]
    s.text(0.70, 1.42, 4.9, 0.32, [P(R("用例", 11.5, "FFFFFF", True), space_after=0)], fill=INK, margin=0.10)
    s.text(5.20, 1.42, 4.20, 0.32, [P(R("规则变化", 11.5, "FFFFFF", True), space_after=0)], fill=INK, margin=0.10)
    s.text(9.00, 1.42, 3.63, 0.32, [P(R("实际观察", 11.5, "FFFFFF", True), space_after=0)], fill=INK, margin=0.10)
    for i, (a, b, c) in enumerate(rows):
        y = 1.82 + i * 0.63
        fill = "FFFFFF" if i % 2 == 0 else "F8FAFC"
        s.text(0.70, y, 4.9, 0.59, [P(R(a, 10.7, INK, True), space_after=0)], fill=fill, line=BORDER, margin=0.09)
        s.text(5.20, y, 4.20, 0.59, [P(R(b, 10.7, TEXT), space_after=0)], fill=fill, line=BORDER, margin=0.09)
        s.text(9.00, y, 3.63, 0.59, [P(R(c, 10.7, TEXT), space_after=0)], fill=fill, line=BORDER, margin=0.09)
    s.card(0.70, 5.95, 11.93, 0.70,
           [P(R("复现：", 11.5, PRIMARY, True),
              R("powershell -NoProfile -ExecutionPolicy Bypass -File experiments\\lexgen\\run.ps1 -McGen build\\mc-gen.exe",
                10.5, TEXT), space_after=0)], fill=LIGHT, line=BORDER, margin=0.14)
    s.text(0.70, 6.75, 8.0, 0.25,
           [P(R("实测输出：experiments: 6 passed", 11, GREEN, True), space_after=0)], margin=0.0)
    slides.append(s)

    # 8. Custom tokens
    s = Slide()
    add_title(s, "自定义 Token：一张共享编号表 (#23)", "EXTENSION · 声明、编号、生成、扫描", 8)
    s.card(0.70, 1.55, 5.85, 4.15,
           [P(R("编号与校验规则", 17, INK, True), space_after=8),
            bullet([R("内建 0–27 保留；自定义从 28 起按 .lex 行、列稳定排序编号；skip 不编号", 12.6)]),
            bullet([R("名称合法性与保留名：Eof / Error 不可声明；内建名称位置必须正确", 12.6)]),
            bullet([R("重复、冲突、非法名、未知 skip、.y %token 未声明：E9001 + 行列", 12.6)]),
            bullet([R("lexgen 与 parsegen 共用 TokenTable；运行时查询来自生成表", 12.6)]),
            bullet([R("自定义枚举安全名 Custom28；原始名称保存在共享表", 12.6)])],
           fill="FFFFFF", line=BORDER, margin=0.24)
    s.card(6.78, 1.55, 5.85, 4.15,
           [P(R("验收夹具：PERCENT 与 times", 17, INK, True), space_after=8),
            P(R("%token NUMBER PERCENT times", 11.5, "1F2937"), space_after=3),
            P(R("Expr : NUMBER PERCENT NUMBER", 11.5, "1F2937"), space_after=3),
            P(R("     | NUMBER times NUMBER ;", 11.5, "1F2937"), space_after=8),
            bullet([R("PERCENT = 28，times = 29", 12.6)]),
            bullet([R("5%3 → 1:1 NUMBER 5 · 1:2 PERCENT · 1:3 NUMBER 3 · 1:4 <eof>", 12.6)]),
            bullet([R("5 times 3 被小文法接受；timesx 仍为 IDENT", 12.6)]),
            P(R("custom-tokens.exe: generation, scanning and small grammar accepted",
                10.5, GREEN, True), space_after=0)],
           fill="FFFFFF", line=BORDER, margin=0.24)
    s.card(0.70, 5.95, 11.93, 0.70,
           [P(R("边界：", 12.3, ORANGE, True),
              R("#23 只做到 token 声明/编号、生成、扫描和小文法识别；新增运算进入正式 AST/TAC/执行需要各阶段同步语义。",
                12.3, TEXT), space_after=0)], fill=ORANGE_BG, line="FDE68A", margin=0.14)
    slides.append(s)

    # 9. Failure-safe + evidence
    s = Slide()
    add_title(s, "失败写出保护与回归证据", "QUALITY · 临时生成、备份回滚与可复现验证", 9)
    s.card(0.70, 1.55, 5.85, 4.20,
           [P(R("A5：mc-gen 失败保护", 17, INK, True), space_after=8),
            bullet([R("先在目标目录同级 .mc-gen-tmp-* 完成全部生成", 12.6)]),
            bullet([R("成功后备份旧四份到 .backup，再逐文件 rename 替换", 12.6)]),
            bullet([R("任一替换失败逆序回滚；回滚不完整保留 .backup 并在 E9001 给出路径", 12.6)]),
            bullet([R("退出码：成功 0 · 可诊断错误 1 · 用法错误 2 · 未预期异常 3", 12.6)]),
            bullet([R("注意：逐文件替换不是跨文件原子事务，靠回滚保证最终一致", 12.6)])],
           fill="FFFFFF", line=BORDER, margin=0.24)
    s.card(6.78, 1.55, 5.85, 4.20,
           [P(R("当前快照实测（develop 1c03cc4）", 16, INK, True), space_after=8),
            bullet([R("mc_tests：136/136；CTest：10/10（默认）、12/12（教学工具）", 12.6)]),
            bullet([R("mc --selftest：7/7", 12.6)]),
            bullet([R("四份生成物重建与仓库逐字节一致", 12.6)]),
            bullet([R("规则实验 6/6；custom_tokens 集成验证通过", 12.6)]),
            bullet([R("PR #49 补充失败场景回归：lex 正则错误 / 文法错误 / 表冲突 / 成功替换", 12.6)]),
            bullet([R("CI 5/5 通过；当前等待 D/B 最终复审", 12.6, MUTED)])],
           fill="FFFFFF", line=BORDER, margin=0.24)
    s.card(0.70, 6.05, 11.93, 0.65,
           [P(R("测试夹具隔离：", 12.2, PRIMARY, True),
              R("词法正则错误用例使用仅声明 IDENT 的 good_y；避免完整 mini-c.y 缺 NUMBER 时假通过（PR #49 e1818d7）。",
                12.2, TEXT), space_after=0)], fill=GREEN_BG, line="A7F3D0", margin=0.14)
    slides.append(s)

    # 10. Limits + demo
    s = Slide()
    add_title(s, "边界、结论与现场演示入口", "WRAP-UP · 可复核、可复现、可讲解", 10)
    s.card(0.70, 1.55, 5.85, 4.35,
           [P(R("已知限制与边界", 17, INK, True), space_after=8),
            bullet([R("字母表 256 字节，非 ASCII 报 E1004；未做字符等价类压缩", 12.5)]),
            bullet([R("仅支持 // 行注释；块注释未实现，E1002 当前不可达", 12.5)]),
            bullet([R("扁平 stateCount × 256 转移表，未压缩；Moore 划分而非 Hopcroft", 12.5)]),
            bullet([R("自定义 token 尚未接入正式 AST/TAC/解释执行语义", 12.5)]),
            bullet([R("生成物替换为逐文件 rename + 回滚，不是跨文件原子事务", 12.5)])],
           fill="FFFFFF", line=BORDER, margin=0.24)
    s.card(6.78, 1.55, 5.85, 4.35,
           [P(R("现场演示入口", 17, INK, True), space_after=8),
            P(R("1. .\\build\\mc-gen.exe specs\\mini-c.lex specs\\mini-c.y --out gen", 10.8, "1F2937"), space_after=4),
            P(R("2. .\\build\\mc.exe --dump-nfa --dump-dfa --dump-min --out build\\graphs", 10.8, "1F2937"), space_after=4),
            P(R("   预期 stderr：NFA=71 DFA=28 MIN=26", 11, GREEN, True), space_after=8),
            P(R("3. .\\build\\custom-tokens.exe", 10.8, "1F2937"), space_after=4),
            P(R("   输出：generation, scanning and small grammar accepted", 11, GREEN, True), space_after=8),
            P(R("4. .\\build\\mc_tests.exe  /  ctest --test-dir build --output-on-failure", 10.8, "1F2937"), space_after=0)],
           fill="F8FAFC", line=BORDER, margin=0.22)
    s.text(0.70, 6.30, 11.93, 0.60,
           [P(R("规则进，分析器出；A 模块的每个结论都有可复现的代码、图和数据。", 18, INK, True), space_after=0)],
           margin=0.0)
    slides.append(s)

    return slides


# --------------------------- PPTX package ---------------------------

def rpr(r: dict) -> str:
    size = int(round(r["size"] * 100))
    b = ' b="1"' if r["bold"] else ' b="0"'
    return (
        f'<a:rPr lang="zh-CN" altLang="en-US" sz="{size}"{b}>'
        f'<a:solidFill><a:srgbClr val="{r["color"]}"/></a:solidFill>'
        '<a:latin typeface="Microsoft YaHei"/><a:ea typeface="Microsoft YaHei"/></a:rPr>'
    )


def paragraph_xml(p: dict) -> str:
    algn = p.get("align", "l")
    line_pct = int(p.get("line_spacing", 1.12) * 100000)
    after = int(p.get("space_after", 5) * 100)
    ppr_inner = (
        f'<a:lnSpc><a:spcPct val="{line_pct}"/></a:lnSpc>'
        f'<a:spcAft><a:spcPts val="{after}"/></a:spcAft><a:buNone/>'
    )
    runs = "".join(
        f'<a:r>{rpr(r)}<a:t xml:space="preserve">{xesc(r["text"])}</a:t></a:r>'
        for r in p["runs"]
    )
    if not runs:
        runs = '<a:endParaRPr lang="zh-CN"/>'
    return f'<a:p><a:pPr algn="{algn}">{ppr_inner}</a:pPr>{runs}</a:p>'


def shape_fill_line(fill: str | None, line: str | None) -> str:
    out = ""
    if fill:
        out += f'<a:solidFill><a:srgbClr val="{fill}"/></a:solidFill>'
    else:
        out += '<a:noFill/>'
    if line:
        out += f'<a:ln w="12700"><a:solidFill><a:srgbClr val="{line}"/></a:solidFill></a:ln>'
    else:
        out += '<a:ln><a:noFill/></a:ln>'
    return out


def text_shape_xml(sid: int, op: dict) -> str:
    x, y, w, h = op["x"], op["y"], op["w"], op["h"]
    m = E(op.get("margin", 0.10))
    geom = "roundRect" if op.get("radius") else "rect"
    paras = "".join(paragraph_xml(p) for p in op["paragraphs"])
    body = (
        f'<p:txBody><a:bodyPr wrap="square" lIns="{m}" tIns="{m}" rIns="{m}" bIns="{m}" '
        f'anchor="{op.get("anchor", "t")}"/><a:lstStyle/>{paras}</p:txBody>'
    )
    return (
        '<p:sp><p:nvSpPr>'
        f'<p:cNvPr id="{sid}" name="{xesc(op.get("name", "Text"))} {sid}"/>'
        '<p:cNvSpPr txBox="1"/><p:nvPr/></p:nvSpPr>'
        '<p:spPr>'
        f'<a:xfrm><a:off x="{E(x)}" y="{E(y)}"/><a:ext cx="{E(w)}" cy="{E(h)}"/></a:xfrm>'
        f'<a:prstGeom prst="{geom}"><a:avLst/></a:prstGeom>'
        f'{shape_fill_line(op.get("fill"), op.get("line"))}'
        '</p:spPr>'
        f'{body}</p:sp>'
    )


def pic_xml(sid: int, op: dict, rid: str) -> str:
    x, y, w, h = op["x"], op["y"], op["w"], op["h"]
    alt = xesc(op.get("alt", "Picture"))
    return (
        '<p:pic><p:nvPicPr>'
        f'<p:cNvPr id="{sid}" name="Picture {sid}" descr="{alt}"/>'
        '<p:cNvPicPr><a:picLocks noChangeAspect="1"/></p:cNvPicPr><p:nvPr/></p:nvPicPr>'
        f'<p:blipFill><a:blip r:embed="{rid}"/><a:stretch><a:fillRect/></a:stretch></p:blipFill>'
        '<p:spPr><a:xfrm>'
        f'<a:off x="{E(x)}" y="{E(y)}"/><a:ext cx="{E(w)}" cy="{E(h)}"/></a:xfrm>'
        '<a:prstGeom prst="rect"><a:avLst/></a:prstGeom><a:ln><a:noFill/></a:ln></p:spPr>'
        '</p:pic>'
    )


def slide_xml(slide: Slide, image_rids: list[str]) -> str:
    shapes = []
    sid = 2
    img_i = 0
    for op in slide.ops:
        if op["type"] == "text":
            shapes.append(text_shape_xml(sid, op))
        else:
            shapes.append(pic_xml(sid, op, image_rids[img_i]))
            img_i += 1
        sid += 1
    bg = (
        f'<p:bg><p:bgPr><a:solidFill><a:srgbClr val="{slide.bg}"/></a:solidFill>'
        '<a:effectLst/></p:bgPr></p:bg>'
    )
    return (
        '<?xml version="1.0" encoding="UTF-8" standalone="yes"?>'
        f'<p:sld xmlns:a="{A_NS}" xmlns:r="{R_NS}" xmlns:p="{P_NS}">'
        f'<p:cSld>{bg}<p:spTree>'
        '<p:nvGrpSpPr><p:cNvPr id="1" name=""/><p:cNvGrpSpPr/><p:nvPr/></p:nvGrpSpPr>'
        '<p:grpSpPr><a:xfrm><a:off x="0" y="0"/><a:ext cx="0" cy="0"/>'
        '<a:chOff x="0" y="0"/><a:chExt cx="0" cy="0"/></a:xfrm></p:grpSpPr>'
        f'{"".join(shapes)}</p:spTree></p:cSld>'
        '<p:clrMapOvr><a:masterClrMapping/></p:clrMapOvr></p:sld>'
    )


def theme_xml() -> str:
    return f'''<?xml version="1.0" encoding="UTF-8" standalone="yes"?>
<a:theme xmlns:a="{A_NS}" name="mini-C-defense">
  <a:themeElements>
    <a:clrScheme name="mini-C">
      <a:dk1><a:sysClr val="windowText" lastClr="000000"/></a:dk1>
      <a:lt1><a:sysClr val="window" lastClr="FFFFFF"/></a:lt1>
      <a:dk2><a:srgbClr val="1E3A8A"/></a:dk2>
      <a:lt2><a:srgbClr val="E8EFFF"/></a:lt2>
      <a:accent1><a:srgbClr val="315BE8"/></a:accent1>
      <a:accent2><a:srgbClr val="0EA5E9"/></a:accent2>
      <a:accent3><a:srgbClr val="10B981"/></a:accent3>
      <a:accent4><a:srgbClr val="F59E0B"/></a:accent4>
      <a:accent5><a:srgbClr val="8B5CF6"/></a:accent5>
      <a:accent6><a:srgbClr val="EF4444"/></a:accent6>
      <a:hlink><a:srgbClr val="2563EB"/></a:hlink>
      <a:folHlink><a:srgbClr val="7C3AED"/></a:folHlink>
    </a:clrScheme>
    <a:fontScheme name="mini-C">
      <a:majorFont><a:latin typeface="Calibri"/><a:ea typeface="Microsoft YaHei"/><a:cs typeface="Calibri"/><a:font script="Hans" typeface="Microsoft YaHei"/></a:majorFont>
      <a:minorFont><a:latin typeface="Calibri"/><a:ea typeface="Microsoft YaHei"/><a:cs typeface="Calibri"/><a:font script="Hans" typeface="Microsoft YaHei"/></a:minorFont>
    </a:fontScheme>
    <a:fmtScheme name="mini-C">
      <a:fillStyleLst>
        <a:solidFill><a:schemeClr val="phClr"/></a:solidFill>
        <a:solidFill><a:schemeClr val="phClr"><a:tint val="50000"/></a:schemeClr></a:solidFill>
        <a:solidFill><a:schemeClr val="phClr"><a:shade val="50000"/></a:schemeClr></a:solidFill>
      </a:fillStyleLst>
      <a:lnStyleLst>
        <a:ln w="6350" cap="flat" cmpd="sng" algn="ctr"><a:solidFill><a:schemeClr val="phClr"/></a:solidFill><a:prstDash val="solid"/><a:miter lim="800000"/></a:ln>
        <a:ln w="12700" cap="flat" cmpd="sng" algn="ctr"><a:solidFill><a:schemeClr val="phClr"/></a:solidFill><a:prstDash val="solid"/><a:miter lim="800000"/></a:ln>
        <a:ln w="19050" cap="flat" cmpd="sng" algn="ctr"><a:solidFill><a:schemeClr val="phClr"/></a:solidFill><a:prstDash val="solid"/><a:miter lim="800000"/></a:ln>
      </a:lnStyleLst>
      <a:effectStyleLst>
        <a:effectStyle><a:effectLst/></a:effectStyle>
        <a:effectStyle><a:effectLst/></a:effectStyle>
        <a:effectStyle><a:effectLst/></a:effectStyle>
      </a:effectStyleLst>
      <a:bgFillStyleLst>
        <a:solidFill><a:schemeClr val="phClr"/></a:solidFill>
        <a:solidFill><a:schemeClr val="phClr"><a:tint val="95000"/></a:schemeClr></a:solidFill>
        <a:solidFill><a:schemeClr val="phClr"><a:shade val="95000"/></a:schemeClr></a:solidFill>
      </a:bgFillStyleLst>
    </a:fmtScheme>
  </a:themeElements>
  <a:objectDefaults/><a:extraClrSchemeLst/>
</a:theme>
'''


def empty_tree() -> str:
    return (
        '<p:nvGrpSpPr><p:cNvPr id="1" name=""/><p:cNvGrpSpPr/><p:nvPr/></p:nvGrpSpPr>'
        '<p:grpSpPr><a:xfrm><a:off x="0" y="0"/><a:ext cx="0" cy="0"/>'
        '<a:chOff x="0" y="0"/><a:chExt cx="0" cy="0"/></a:xfrm></p:grpSpPr>'
    )


def slide_master_xml() -> str:
    return (
        '<?xml version="1.0" encoding="UTF-8" standalone="yes"?>'
        f'<p:sldMaster xmlns:a="{A_NS}" xmlns:r="{R_NS}" xmlns:p="{P_NS}">'
        '<p:cSld name="mini-C Master"><p:spTree>'
        f'{empty_tree()}'
        '</p:spTree></p:cSld>'
        '<p:clrMap bg1="lt1" tx1="dk1" bg2="lt2" tx2="dk2" accent1="accent1" '
        'accent2="accent2" accent3="accent3" accent4="accent4" accent5="accent5" '
        'accent6="accent6" hlink="hlink" folHlink="folHlink"/>'
        '<p:sldLayoutIdLst><p:sldLayoutId id="2147483649" r:id="rId1"/></p:sldLayoutIdLst>'
        '<p:txStyles>'
        '<p:titleStyle><a:lvl1pPr algn="l"><a:defRPr sz="3200"/></a:lvl1pPr></p:titleStyle>'
        '<p:bodyStyle><a:lvl1pPr marL="0"><a:defRPr sz="1800"/></a:lvl1pPr></p:bodyStyle>'
        '<p:otherStyle><a:defRPr sz="1800"/></p:otherStyle>'
        '</p:txStyles>'
        '</p:sldMaster>'
    )


def slide_layout_xml() -> str:
    return (
        '<?xml version="1.0" encoding="UTF-8" standalone="yes"?>'
        f'<p:sldLayout xmlns:a="{A_NS}" xmlns:r="{R_NS}" xmlns:p="{P_NS}" type="blank" preserve="1">'
        '<p:cSld name="Blank"><p:spTree>'
        f'{empty_tree()}'
        '</p:spTree></p:cSld>'
        '<p:clrMapOvr><a:masterClrMapping/></p:clrMapOvr>'
        '</p:sldLayout>'
    )


def presentation_xml(nslides: int) -> str:
    sld_ids = "".join(
        f'<p:sldId id="{256 + i}" r:id="rId{6 + i}"/>' for i in range(nslides)
    )
    return (
        '<?xml version="1.0" encoding="UTF-8" standalone="yes"?>'
        f'<p:presentation xmlns:a="{A_NS}" xmlns:r="{R_NS}" xmlns:p="{P_NS}">'
        '<p:sldMasterIdLst><p:sldMasterId id="2147483648" r:id="rId1"/></p:sldMasterIdLst>'
        f'<p:sldIdLst>{sld_ids}</p:sldIdLst>'
        '<p:sldSz cx="12192000" cy="6858000"/>'
        '<p:notesSz cx="6858000" cy="9144000"/>'
        '<p:defaultTextStyle>'
        '<a:defPPr><a:defRPr lang="zh-CN"/></a:defPPr>'
        '</p:defaultTextStyle>'
        '</p:presentation>'
    )


def rels_xml(items: list[tuple[str, str, str]]) -> str:
    body = "".join(
        f'<Relationship Id="{rid}" Type="{typ}" Target="{target}"/>'
        for rid, typ, target in items
    )
    return (
        '<?xml version="1.0" encoding="UTF-8" standalone="yes"?>'
        f'<Relationships xmlns="{REL_NS}">{body}</Relationships>'
    )


def build_pptx(slides: list[Slide]) -> None:
    slide_rels_list: list[tuple[list[tuple[str, str, str]], list[str]]] = []
    image_media: dict[str, bytes] = {}
    media_index = 0
    for slide in slides:
        rel_items: list[tuple[str, str, str]] = [
            ("rId1", "http://schemas.openxmlformats.org/officeDocument/2006/relationships/slideLayout",
             "../slideLayouts/slideLayout1.xml")
        ]
        image_rids: list[str] = []
        rid = 2
        for op in slide.ops:
            if op["type"] == "image":
                media_index += 1
                ext = op["path"].suffix.lower()
                name = f"image{media_index}{ext}"
                image_media[name] = op["path"].read_bytes()
                rid_str = f"rId{rid}"
                rid += 1
                image_rids.append(rid_str)
                rel_items.append((rid_str, "http://schemas.openxmlformats.org/officeDocument/2006/relationships/image",
                                  f"../media/{name}"))
        slide_rels_list.append((rel_items, image_rids))

    content_overrides = [
        '/ppt/presentation.xml|application/vnd.openxmlformats-officedocument.presentationml.presentation.main+xml',
        '/ppt/slideMasters/slideMaster1.xml|application/vnd.openxmlformats-officedocument.presentationml.slideMaster+xml',
        '/ppt/slideLayouts/slideLayout1.xml|application/vnd.openxmlformats-officedocument.presentationml.slideLayout+xml',
        '/ppt/theme/theme1.xml|application/vnd.openxmlformats-officedocument.theme+xml',
        '/ppt/presProps.xml|application/vnd.openxmlformats-officedocument.presentationml.presProps+xml',
        '/ppt/viewProps.xml|application/vnd.openxmlformats-officedocument.presentationml.viewProps+xml',
        '/ppt/tableStyles.xml|application/vnd.openxmlformats-officedocument.presentationml.tableStyles+xml',
        '/docProps/core.xml|application/vnd.openxmlformats-package.core-properties+xml',
        '/docProps/app.xml|application/vnd.openxmlformats-officedocument.extended-properties+xml',
    ]
    for i in range(1, len(slides) + 1):
        content_overrides.append(
            f'/ppt/slides/slide{i}.xml|application/vnd.openxmlformats-officedocument.presentationml.slide+xml'
        )
    content_types = (
        '<?xml version="1.0" encoding="UTF-8" standalone="yes"?>'
        f'<Types xmlns="{CT_NS}">'
        '<Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/>'
        '<Default Extension="xml" ContentType="application/xml"/>'
        '<Default Extension="png" ContentType="image/png"/>'
        + "".join(f'<Override PartName="{p}" ContentType="{c}"/>' for p, c in (x.split("|") for x in content_overrides))
        + '</Types>'
    )
    pkg_rels = rels_xml([
        ("rId1", "http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument", "ppt/presentation.xml"),
        ("rId2", "http://schemas.openxmlformats.org/package/2006/relationships/metadata/core-properties", "docProps/core.xml"),
        ("rId3", "http://schemas.openxmlformats.org/officeDocument/2006/relationships/extended-properties", "docProps/app.xml"),
    ])
    pres_rels = [
        ("rId1", "http://schemas.openxmlformats.org/officeDocument/2006/relationships/slideMaster",
         "slideMasters/slideMaster1.xml"),
        ("rId2", "http://schemas.openxmlformats.org/officeDocument/2006/relationships/presProps", "presProps.xml"),
        ("rId3", "http://schemas.openxmlformats.org/officeDocument/2006/relationships/viewProps", "viewProps.xml"),
        ("rId4", "http://schemas.openxmlformats.org/officeDocument/2006/relationships/theme", "theme/theme1.xml"),
        ("rId5", "http://schemas.openxmlformats.org/officeDocument/2006/relationships/tableStyles", "tableStyles.xml"),
    ]
    for i in range(len(slides)):
        pres_rels.append((f"rId{6 + i}",
                          "http://schemas.openxmlformats.org/officeDocument/2006/relationships/slide",
                          f"slides/slide{i + 1}.xml"))
    master_rels = rels_xml([
        ("rId1", "http://schemas.openxmlformats.org/officeDocument/2006/relationships/slideLayout",
         "../slideLayouts/slideLayout1.xml"),
        ("rId2", "http://schemas.openxmlformats.org/officeDocument/2006/relationships/theme",
         "../theme/theme1.xml"),
    ])
    layout_rels = rels_xml([
        ("rId1", "http://schemas.openxmlformats.org/officeDocument/2006/relationships/slideMaster",
         "../slideMasters/slideMaster1.xml"),
    ])
    pres_props = (
        '<?xml version="1.0" encoding="UTF-8" standalone="yes"?>'
        f'<p:presentationPr xmlns:a="{A_NS}" xmlns:r="{R_NS}" xmlns:p="{P_NS}"/>'
    )
    view_props = (
        '<?xml version="1.0" encoding="UTF-8" standalone="yes"?>'
        f'<p:viewPr xmlns:a="{A_NS}" xmlns:r="{R_NS}" xmlns:p="{P_NS}">'
        '<p:normalViewPr><p:restoredLeft sz="15620"/><p:restoredTop sz="94660"/></p:normalViewPr>'
        '<p:slideViewPr><p:cSldViewPr><p:cViewPr varScale="1">'
        '<p:scale><a:sx n="100" d="100"/><a:sy n="100" d="100"/></p:scale>'
        '<p:origin x="0" y="0"/></p:cViewPr><p:guideLst/></p:cSldViewPr></p:slideViewPr>'
        '<p:notesTextViewPr><p:cViewPr><p:scale><a:sx n="100" d="100"/><a:sy n="100" d="100"/></p:scale>'
        '<p:origin x="0" y="0"/></p:cViewPr></p:notesTextViewPr>'
        '<p:gridSpacing cx="72008" cy="72008"/></p:viewPr>'
    )
    table_styles = (
        '<?xml version="1.0" encoding="UTF-8" standalone="yes"?>'
        f'<a:tblStyleLst xmlns:a="{A_NS}" def="{{5C22544A-7EE6-4342-B048-85BDC9FD1C3A}}"/>'
    )
    now = _dt.datetime.now(_dt.timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ")
    core = (
        '<?xml version="1.0" encoding="UTF-8" standalone="yes"?>'
        '<cp:coreProperties xmlns:cp="http://schemas.openxmlformats.org/package/2006/metadata/core-properties" '
        'xmlns:dc="http://purl.org/dc/elements/1.1/" xmlns:dcterms="http://purl.org/dc/terms/" '
        'xmlns:dcmitype="http://purl.org/dc/dcmitype/" xmlns:xsi="http://www.w3.org/2001/XMLSchema-instance">'
        '<dc:title>mini-C 编译器 A 模块答辩</dc:title><dc:creator>YigariKalpas</dc:creator>'
        '<cp:lastModifiedBy>YigariKalpas</cp:lastModifiedBy>'
        f'<dcterms:created xsi:type="dcterms:W3CDTF">{now}</dcterms:created>'
        f'<dcterms:modified xsi:type="dcterms:W3CDTF">{now}</dcterms:modified>'
        '</cp:coreProperties>'
    )
    app = (
        '<?xml version="1.0" encoding="UTF-8" standalone="yes"?>'
        '<Properties xmlns="http://schemas.openxmlformats.org/officeDocument/2006/extended-properties" '
        'xmlns:vt="http://schemas.openxmlformats.org/officeDocument/2006/docPropsVTypes">'
        '<Application>Local OOXML Builder</Application><PresentationFormat>On-screen Show (16:9)</PresentationFormat>'
        '<Slides>' + str(len(slides)) + '</Slides><ScaleCrop>false</ScaleCrop>'
        '<LinksUpToDate>false</LinksUpToDate><SharedDoc>false</SharedDoc>'
        '<HyperlinksChanged>false</HyperlinksChanged><AppVersion>1.0</AppVersion></Properties>'
    )

    with zipfile.ZipFile(PPTX_PATH, "w", zipfile.ZIP_DEFLATED) as zf:
        zf.writestr("[Content_Types].xml", content_types.encode("utf-8"))
        zf.writestr("_rels/.rels", pkg_rels.encode("utf-8"))
        zf.writestr("docProps/core.xml", core.encode("utf-8"))
        zf.writestr("docProps/app.xml", app.encode("utf-8"))
        zf.writestr("ppt/presentation.xml", presentation_xml(len(slides)).encode("utf-8"))
        zf.writestr("ppt/_rels/presentation.xml.rels", rels_xml(pres_rels).encode("utf-8"))
        zf.writestr("ppt/slideMasters/slideMaster1.xml", slide_master_xml().encode("utf-8"))
        zf.writestr("ppt/slideMasters/_rels/slideMaster1.xml.rels", master_rels.encode("utf-8"))
        zf.writestr("ppt/slideLayouts/slideLayout1.xml", slide_layout_xml().encode("utf-8"))
        zf.writestr("ppt/slideLayouts/_rels/slideLayout1.xml.rels", layout_rels.encode("utf-8"))
        zf.writestr("ppt/theme/theme1.xml", theme_xml().encode("utf-8"))
        zf.writestr("ppt/presProps.xml", pres_props.encode("utf-8"))
        zf.writestr("ppt/viewProps.xml", view_props.encode("utf-8"))
        zf.writestr("ppt/tableStyles.xml", table_styles.encode("utf-8"))
        for i, (slide, (rel_items, image_rids)) in enumerate(zip(slides, slide_rels_list), start=1):
            zf.writestr(f"ppt/slides/slide{i}.xml", slide_xml(slide, image_rids).encode("utf-8"))
            zf.writestr(f"ppt/slides/_rels/slide{i}.xml.rels", rels_xml(rel_items).encode("utf-8"))
        for name, data in image_media.items():
            zf.writestr(f"ppt/media/{name}", data)


def validate_pptx() -> None:
    import xml.etree.ElementTree as ET
    with zipfile.ZipFile(PPTX_PATH) as zf:
        bad = zf.testzip()
        if bad:
            raise RuntimeError(f"corrupt zip entry: {bad}")
        names = set(zf.namelist())
        required = [
            "[Content_Types].xml", "_rels/.rels", "ppt/presentation.xml",
            "ppt/_rels/presentation.xml.rels", "ppt/slideMasters/slideMaster1.xml",
            "ppt/slideLayouts/slideLayout1.xml", "ppt/theme/theme1.xml",
            "ppt/presProps.xml", "ppt/viewProps.xml", "ppt/tableStyles.xml",
            "docProps/core.xml", "docProps/app.xml",
        ]
        for req in required:
            if req not in names:
                raise RuntimeError(f"missing part: {req}")
        for name in names:
            if name.endswith(".xml") or name.endswith(".rels"):
                ET.fromstring(zf.read(name))
        pres = ET.fromstring(zf.read("ppt/presentation.xml"))
        ns = {"p": P_NS, "r": R_NS, "a": A_NS}
        ids = pres.findall("p:sldIdLst/p:sldId", ns)
        rels = ET.fromstring(zf.read("ppt/_rels/presentation.xml.rels"))
        rel_map = {r.attrib["Id"]: r.attrib["Target"] for r in rels}
        for sid in ids:
            rid = sid.attrib[f"{{{R_NS}}}id"]
            target = rel_map.get(rid)
            if not target or f"ppt/{target}" not in names:
                raise RuntimeError(f"broken slide rel {rid} -> {target}")
            rel_name = f"ppt/slides/_rels/{Path(target).name}.rels"
            if rel_name not in names:
                raise RuntimeError(f"missing slide rels: {rel_name}")
            srels = ET.fromstring(zf.read(rel_name))
            for r in srels:
                tgt = r.attrib["Target"]
                if tgt.startswith("../media/"):
                    media = "ppt/" + tgt[3:]
                    if media not in names:
                        raise RuntimeError(f"missing media: {media}")
    print(f"PPTX validated: {PPTX_PATH} ({PPTX_PATH.stat().st_size} bytes), slides={len(ids)}")


# --------------------------- HTML preview ---------------------------

def html_preview(slides: list[Slide]) -> str:
    css = """
    * { box-sizing: border-box; }
    body { margin: 0; padding: 28px 0 50px; background: #e9eef8;
           font-family: "Microsoft YaHei", "PingFang SC", "Noto Sans CJK SC", sans-serif; }
    .deck { width: 1280px; margin: 0 auto; }
    .slide { position: relative; width: 1280px; height: 720px; background: #fff;
             margin: 0 auto 28px; overflow: hidden; box-shadow: 0 10px 30px rgba(30,58,138,.18); }
    .op { position: absolute; white-space: pre-wrap; overflow: hidden; }
    .op.card { display: flex; flex-direction: column; justify-content: flex-start; }
    .p { margin: 0; }
    .r { white-space: pre-wrap; }
    .slide img { width: 100%; height: 100%; object-fit: contain; display: block; }
    .note { text-align: center; color: #64748b; margin: 24px auto; font-size: 14px; }
    @media print { body { background: #fff; padding: 0; } .slide { box-shadow: none; page-break-after: always; margin: 0 auto; } .note { display: none; } }
    """
    out = [f"<!doctype html><html lang='zh-CN'><head><meta charset='utf-8'><title>mini-C A 模块答辩 PPT 预览</title><style>{css}</style></head><body><div class='deck'>"]
    for si, slide in enumerate(slides, start=1):
        out.append(f"<section class='slide' id='slide{si}' style='background:#{slide.bg}'>")
        for op in slide.ops:
            x, y, w, h = op["x"], op["y"], op["w"], op["h"]
            style = (
                f"left:{x / SW * 100:.3f}%;top:{y / SH * 100:.3f}%;"
                f"width:{w / SW * 100:.3f}%;height:{h / SH * 100:.3f}%;"
            )
            if op["type"] == "image":
                path = op["path"]
                data = base64.b64encode(path.read_bytes()).decode("ascii")
                out.append(
                    f"<div class='op' style='{style}'><img src='data:image/png;base64,{data}' alt='{html.escape(op['alt'])}'></div>"
                )
            else:
                m = op.get("margin", 0.1)
                pad = m / max(w, 0.01) * 100
                bg = f"background:#{op['fill']};" if op.get("fill") else ""
                border = f"border:1.2px solid #{op['line']};" if op.get("line") else "border:0;"
                radius = "border-radius:12px;" if op.get("radius") else ""
                style += bg + border + radius + f"{'padding:' + f'{pad:.2f}%' if False else ''}"
                # Use pixel padding based on 96 px/in for the 1280px preview.
                px = m * 96
                style += f"padding:{px:.1f}px;"
                out.append(f"<div class='op' style='{style}'>")
                for p in op["paragraphs"]:
                    align = p.get("align", "l")
                    line_pct = p.get("line_spacing", 1.12)
                    sa = p.get("space_after", 5) * 96 / 72
                    out.append(f"<p class='p' style='text-align:{align};line-height:{line_pct};margin:0 0 {sa:.1f}px 0;'>")
                    for r in p["runs"]:
                        color = "#" + r["color"]
                        bold = "font-weight:700;" if r["bold"] else ""
                        size = r["size"] * 96 / 72
                        out.append(
                            f"<span class='r' style='font-size:{size:.1f}px;color:{color};{bold}'>{html.escape(r['text'])}</span>"
                        )
                    out.append("</p>")
                out.append("</div>")
        out.append("</section>")
    out.append("<div class='note'>以上为 A 模块答辩 PPT 的 HTML 预览；正式放映请打开同名 .pptx。浏览器 Ctrl+P 可保存为 PDF 预览。</div>")
    out.append("</div></body></html>")
    return "\n".join(out)


def main() -> int:
    slides = build_slides()
    build_pptx(slides)
    validate_pptx()
    HTML_PATH.write_text(html_preview(slides), encoding="utf-8", newline="\n")
    print(f"HTML preview written: {HTML_PATH} ({HTML_PATH.stat().st_size} bytes)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
