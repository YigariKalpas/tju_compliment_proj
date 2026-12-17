"""从教学程序的文本输出读取表，独立走表，不链接项目解析器。"""
from pathlib import Path
import argparse
import subprocess
import tempfile
import re

args_parser = argparse.ArgumentParser(description=__doc__)
args_parser.add_argument("--reference", required=True, type=Path, help="lr-reference 程序路径")
args_parser.add_argument("--scanner", required=True, type=Path, help="scan-tokens 程序路径")
args = args_parser.parse_args()
reference = args.reference.resolve()
scanner = args.scanner.resolve()
repo = Path(__file__).resolve().parents[2]
fixtures = Path("tests/fixtures/lr")
cases = 0

def read_table(file, counts, errors=0):
    result = subprocess.run([reference, file, "verbose"], cwd=repo,
                            capture_output=True, encoding="utf-8", timeout=15)
    assert result.returncode == (2 if errors else 0), result.stderr
    lines = result.stdout.splitlines()
    if counts is None:
        counts = tuple(map(int, next(s for s in lines if s.startswith("LR1 ")).split()[1::2]))
    assert "LR1 %d LALR %d" % counts in lines
    assert sum(" -> reject" in line for line in lines) == errors
    rules = []
    text = (repo / file).read_text(encoding="utf-8-sig")
    text = re.sub(r"#.*|%.*|/\* empty \*/", "", text)
    for group in text.split(";"):
        if group.strip():
            lhs, rhs = group.split(":")
            rules.extend((lhs.strip(), len(option.split())) for option in rhs.split("|"))
    rows = {}
    for line in lines:
        if re.fullmatch(r"I\d+", line):
            row = rows[int(line[1:])] = {}
        elif line.startswith(("  ACTION ", "  GOTO ")):
            _, symbol, value = line.split()
            assert symbol not in row
            row[symbol] = value
    assert len(rows) == counts[1]
    print(file, counts, lines[-1])
    return rules, rows, lines

def parse(table, text, expected):
    global cases
    rules, rows, _ = table
    stack = [0]
    tokens = text.split() + ["$"]
    reductions = []
    for _ in range(2000):
        action = rows[stack[-1]].get(tokens[0])
        if action is None or action == "acc":
            assert (action == "acc") == expected, (text, stack, tokens)
            cases += 1
            return reductions
        if action.startswith("s"):
            tokens.pop(0)
            stack.append(int(action[1:]))
        else:
            assert action.startswith("r")
            rule = int(action[1:])
            lhs, length = rules[rule]
            if length:
                del stack[-length:]
            stack.append(int(rows[stack[-1]][lhs]))
            reductions.append(rule)
    raise RuntimeError("未终止")

a = read_table(fixtures/"nullable.y", (5,5))
assert "FIRST S a b" in a[2] and "FIRST A a ε" in a[2]
assert a[1][0]["b"] == "r2" and "$" not in a[1][0]
assert parse(a, "b", True) == [2,0]
assert parse(a, "a b", True) == [1,0]
for s in ["", "a", "a a b", "b b"]:
    parse(a,s,False)
b = read_table(fixtures/"suffix.y", (6,6))
assert b[1][0]["$"] == b[1][0]["b"] == "r2"
for s in ["", "a", "b", "a b", "b a", "a a"]:
    parse(b,s,s in ["", "a", "b", "a b"])
c = read_table(fixtures/"merge.y", (10,7))
for s in ["d d", "c d d", "d c d", "c c d c d", "d", "c c", "d d d"]:
    parse(c,s,s.count("d") == 2)
cycle = read_table(fixtures/"cycle.y", (5,5),1)
for symbol in "SAB":
    assert "FIRST "+symbol+" x ε" in cycle[2]
rr = read_table(fixtures/"reduce-conflict.y", (14,13),2)
assert all(any(" "+x+" r4 r5 -> reject" in line for line in rr[2]) for x in ["d","e"])
sr = read_table(fixtures/"shift-conflict.y", (5,5),1)
assert any(" PLUS r0 s" in line for line in sr[2])
mini = read_table(Path("specs/mini-c.y"), (283,84))
assert mini[2][-1]=="conflicts 1" and any(" else r14 s" in line and line.endswith("-> shift") for line in mini[2])
for s in ["", "int IDENT SEMI", "IDENT ASSIGN MINUS NUMBER PLUS IDENT STAR NUMBER SEMI",
          "while LPAREN IDENT LE NUMBER RPAREN LBRACE read LPAREN IDENT RPAREN SEMI RBRACE",
          "write LPAREN NUMBER RPAREN SEMI"]:
    parse(mini,s,True)
nested = "if LPAREN IDENT RPAREN if LPAREN IDENT RPAREN LBRACE RBRACE else LBRACE RBRACE"
assert [i for i in parse(mini,nested,True) if i in [14,15]] == [15,14]
for s in ["int IDENT", "else LBRACE RBRACE", "IDENT ASSIGN SEMI", "if LPAREN IDENT LT NUMBER LT NUMBER RPAREN LBRACE RBRACE"]:
    parse(mini,s,False)
print(cases, "input checks passed")

# 单独生成实验文法，仓库原始规格保持不变。
original = (repo / "specs/mini-c.y").read_text(encoding="utf-8")
rule = "write LPAREN Expr RPAREN SEMI"
assert original.count(rule) == 1
changed = original.replace(rule, "write LPAREN IDENT RPAREN SEMI")
with tempfile.TemporaryDirectory(prefix="mini-c-learning-") as temporary:
    variant = Path(temporary) / "write-ident.y"
    variant.write_text(changed, encoding="utf-8")
    restricted = read_table(variant, None)
assert restricted[2][-1] == "conflicts 1"
demo = (repo / "samples/demo.mc").read_text(encoding="utf-8")
for source, before, after in [(demo, True, False), ("write(x);", True, True),
                              ("write(1 + x);", True, False), ("int x", False, False),
                              ("int x; // comment\n x = -2; write(x);", True, True)]:
    scanned = subprocess.run([scanner], input=source, encoding="utf-8",
                             capture_output=True, timeout=10, check=True)
    parse(mini, scanned.stdout, before)
    parse(restricted, scanned.stdout, after)
    label = "demo.mc" if source == demo else source.replace("\n"," ")
    print(label, len(scanned.stdout.split()), "tokens", before, "=>", after)
print(cases, "total input checks passed")
