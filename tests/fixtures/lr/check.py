"""用手算结果检查分阶段的调试输出。只依赖 Python 3 标准库。"""
import argparse
from pathlib import Path
import re
import subprocess

ROOT = Path(__file__).resolve().parents[3]
STAGES = ("first", "lr1", "lalr", "table")
STATEMENT = "IDENT int if while read write LBRACE"
EXPRESSION = "IDENT NUMBER MINUS LPAREN"
# 每一行给出 FIRST、规范 LR(1) 状态数和合并后状态数。
CASES = {
    "nullable": ({"S": "a b", "A": "a ε"}, 5, 5),
    "suffix": ({"S": "a b ε", "A": "a ε", "B": "b ε"}, 6, 6),
    "cycle": ({"S": "x ε", "A": "x ε", "B": "x ε"}, 5, 5),
    "merge": ({"S": "c d", "C": "c d"}, 10, 7),
    "reduce-conflict": ({"S": "a b", "A": "c", "B": "c"}, 14, 13),
    "shift-conflict": ({"E": "id"}, 5, 5),
    "mini-c": ({"Program": STATEMENT + " ε", "StatementList": STATEMENT + " ε",
                "Statement": STATEMENT, "VarDecl": "int", "AssignStmt": "IDENT",
                "CompoundStmt": "LBRACE", "IfStmt": "if", "WhileStmt": "while",
                "ReadStmt": "read", "WriteStmt": "write", "Expr": EXPRESSION,
                "OrExpr": EXPRESSION, "AndExpr": EXPRESSION, "RelExpr": EXPRESSION,
                "AddExpr": EXPRESSION, "Term": EXPRESSION, "Factor": EXPRESSION}, 283, 84),
}
# 只检查集合与可空性，不假定这些文法能成功建表。
FIRST_ONLY = {
    "prefix": {"S": "a b c", "A": "a ε", "B": "b ε", "C": "c"},
    "only-empty": {"S": "ε", "A": "ε", "B": "ε"},
    "no-base": {"S": "x", "A": "", "B": ""},
}


def expect(label, actual, expected):
    if actual != expected:
        raise ValueError(f"{label} 应为 {expected}，实际得到 {actual}")


def check_first(name, lines):
    actual = {}
    for line in lines:
        if line.startswith("FIRST "):
            _, symbol, *values = line.split()
            if symbol in actual or len(set(values)) != len(values):
                raise ValueError(f"重复的 FIRST 行或元素 {line}")
            actual[symbol] = set(values)
    expected = FIRST_ONLY[name] if name in FIRST_ONLY else CASES[name][0]
    expect("非终结符列表", sorted(actual), sorted(expected))
    for symbol, tokens in expected.items():
        wanted = set(tokens.split())
        missing = sorted(wanted - actual[symbol])
        extra = sorted(actual[symbol] - wanted)
        if missing or extra:
            raise ValueError(f"FIRST({symbol}) 缺少 {missing}，多出 {extra}")


def read_states(lines, count):
    items, edges, actions = {}, {}, {}
    state = None
    for line in lines:
        line = line.strip()
        if re.fullmatch(r"I[0-9]+", line):
            state = int(line[1:])
            if state in items:
                raise ValueError(f"状态重复 {line}")
            items[state], edges[state], actions[state] = set(), {}, {}
        elif line.startswith(("EDGE ", "GOTO ", "ACTION ")):
            kind, symbol, value = line.split()
            row = actions[state] if kind == "ACTION" else edges[state]
            if symbol in row:
                raise ValueError(f"I{state} 重复写入 {symbol}")
            row[symbol] = value if kind == "ACTION" else int(value)
        elif " -> " in line and not line.startswith("conflict "):
            if line in items[state]:
                raise ValueError(f"I{state} 项重复 {line}")
            items[state].add(line)
    expect("实际输出状态数", len(items), count)
    if 0 not in items:
        raise ValueError("缺少初态 I0")
    for state, group in items.items():
        if not group:
            raise ValueError(f"I{state} 没有项目")
        for dest in edges[state].values():
            if dest not in items:
                raise ValueError(f"I{state} 指向不存在的 I{dest}")
        for symbol, value in actions[state].items():
            if not re.fullmatch(r"s[0-9]+|r[0-9]+|acc", value):
                raise ValueError(f"I{state} 的 {symbol} 列动作非法 {value}")
            if value.startswith("s") and int(value[1:]) not in items:
                raise ValueError(f"I{state} 的 {symbol} 列移进目标不存在 {value}")
    return items, edges, actions


def check_machine(name, stage, items, edges):
    # 沿边找状态，允许不同实现采用不同的状态编号。
    if name == "nullable":
        expect("初态闭包", items[0], {"S' -> . S, $", "S -> . A b, $", "A -> . a, b", "A -> ., b"})
        expect("初态转移", set(edges[0]), {"S", "A", "a"})
        for symbol, item in [("S", "S' -> S ., $"), ("A", "S -> A . b, $"), ("a", "A -> a ., b")]:
            expect(f"GOTO(I0,{symbol})", items[edges[0][symbol]], {item})
        after_a = edges[0]["A"]
        expect("A b 到达的项目", items[edges[after_a]["b"]], {"S -> A b ., $"})
    if name == "suffix":
        expect("可空后缀的展望符", {x for x in items[0] if x.startswith("A -> .,")},
               {"A -> ., b", "A -> ., $"})
    if name == "merge":
        left, right = edges[0]["d"], edges[edges[0]["C"]]["d"]
        expect("两个 d 的目标是否合并", left == right, stage == "lalr")
        cd = {"C -> d ., c", "C -> d ., d"}
        end = {"C -> d ., $"}
        expect("第一个 C 的展望符", items[left], cd if stage == "lr1" else cd | end)
        expect("第二个 C 的展望符", items[right], end if stage == "lr1" else cd | end)


def check_table(name, lines, goto, action):
    conflicts = [line.split() for line in lines if line.startswith("conflict ")]
    expected = {"cycle": ["$"], "reduce-conflict": ["d", "e"],
                "shift-conflict": ["PLUS"], "mini-c": ["else"]}.get(name, [])
    expect("冲突列", sorted(row[2] for row in conflicts), expected)
    expect("冲突统计", [x for x in lines if x.startswith("conflicts ")], [f"conflicts {len(expected)}"])
    if not expected or name == "mini-c":
        accept = [sym for row in action.values() for sym, act in row.items() if act == "acc"]
        expect("接受动作", accept, ["$"])
    for row in conflicts:
        if int(row[1][1:]) not in action:
            raise ValueError(f"冲突状态不存在 {row[1]}")
        choices = set(row[3:-2])
        if name in ("cycle", "reduce-conflict"):
            expect("归约冲突候选", choices, {"r0", "r3"} if name == "cycle" else {"r4", "r5"})
        else:
            reduction = "r14" if name == "mini-c" else "r0"
            if len(choices) != 2 or reduction not in choices or not any(re.fullmatch(r"s\d+", x) for x in choices):
                raise ValueError(f"移进/归约候选有误 {choices}")
        if name == "mini-c":
            expect("悬空 else", row[-1], "shift")
            shift = action[int(row[1][1:])]["else"]
            if not shift.startswith("s") or shift not in row or "r14" not in row:
                raise ValueError(f"else 的实际动作 {shift} 与冲突记录不符")
        else:
            expect("非法冲突", row[-1], "reject")
    if name == "nullable":
        a = int(action[0]["a"][1:])
        start, branch = goto[0]["S"], goto[0]["A"]
        b = int(action[branch]["b"][1:])
        expect("五个不同的状态", len({0, a, start, branch, b}), 5)
        expect("手算 ACTION", action, {0: {"a": f"s{a}", "b": "r2"}, a: {"b": "r1"},
                                    start: {"$": "acc"}, branch: {"b": f"s{b}"}, b: {"$": "r0"}})
        expect("手算 GOTO", {k: v for k, v in goto.items() if v}, {0: {"S": start, "A": branch}})
    if name == "suffix":
        expect("可空后缀归约", [action[0].get(x) for x in ("b", "$")], ["r2", "r2"])
    if name == "merge":
        expect("C → d 的归约列", [row for row in action.values() if "r2" in row.values()],
               [{"c": "r2", "d": "r2", "$": "r2"}])


def run(exe, name, stage):
    grammar = "specs/mini-c.y" if name == "mini-c" else f"tests/fixtures/lr/{name}.y"
    mode = "verbose" if stage == "table" else "--" + stage
    result = subprocess.run([exe, grammar, mode], cwd=ROOT, timeout=20,
                            capture_output=True, encoding="utf-8")
    reject = stage == "table" and name in ("cycle", "reduce-conflict", "shift-conflict")
    expect("退出码 " + result.stderr[:200], result.returncode, 2 if reject else 0)
    lines = result.stdout.splitlines()
    check_first(name, lines)
    if stage == "first":
        return
    _, lr, lalr = CASES[name]
    summary = f"LR1 {lr}" if stage == "lr1" else f"LR1 {lr} LALR {lalr}"
    expect("状态摘要", [line for line in lines if line.startswith("LR1 ")], [summary])
    items, edges, action = read_states(lines, lr if stage == "lr1" else lalr)
    if stage == "table":
        check_table(name, lines, edges, action)
    else:
        check_machine(name, stage, items, edges)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("exe", type=Path, help="提供分阶段调试输出的可执行程序")
    parser.add_argument("--stage", choices=STAGES, help="只检查指定阶段，默认全部")
    args = parser.parse_args()
    for stage in ([args.stage] if args.stage else STAGES):
        names = list(CASES)
        if stage == "first":
            names.extend(FIRST_ONLY)
        for name in names:
            try:
                run(args.exe.resolve(), name, stage)
            except (OSError, subprocess.TimeoutExpired, KeyError, ValueError, IndexError) as exc:
                raise SystemExit(f"{name}.y [{stage}] 检查失败，{exc}") from exc
        print(f"{stage} OK ({len(names)} grammars)")
