"""Run the built CLI in a fresh directory. No shell or source tree outputs."""
import os
import shutil
import subprocess
import sys
import tempfile
import xml.etree.ElementTree as ET
from pathlib import Path

MC = Path(sys.argv[1]).resolve()
CASES = Path(__file__).resolve().parent
ROOT = CASES.parents[1]
DEMO = ROOT / "samples/demo.mc"


def invoke(*args, stdin=b"", status=0, env=None):
    p = subprocess.run([MC, *args], input=stdin, capture_output=True, timeout=15, env=env)
    assert p.returncode == status, (args, p.returncode, p.stdout, p.stderr)
    return p


def smoke():
    for flag, expected in [("--help", b"--dump-ast"), ("-h", b"--run"),
                           ("--version", b"mc "), ("-v", b"mc "),
                           ("--selftest", b"selftest: 7")]:
        assert expected in invoke(flag).stdout
    for args in [(), ("--unknown",), ("--out",), ("--run",), (DEMO, DEMO),
                 (DEMO, "--input", "--run")]:
        invoke(*args, status=2)
    assert invoke("missing.mc", status=1).stderr
    golden = ROOT / "tests/golden/cases/demo.mc"
    expected = golden.with_suffix(".expected.tokens").read_text(encoding="utf-8-sig")
    assert invoke(golden, "--dump-tokens").stdout == expected.encode()
    rules = ROOT / "specs/mini-c.lex"
    p = invoke("--lex", rules, "--dump-nfa", "--dump-dfa", "--dump-min", "--out", "graphs")
    assert b"NFA=71 DFA=28 MIN=26" in p.stderr and not p.stdout
    for stage in ("nfa", "dfa", "min"):
        assert ('digraph "' + stage + '"') in Path("graphs", stage + ".dot").read_text(encoding="utf-8")
    p = invoke("--lex", "missing.lex", "--dump-min", status=1)
    assert b"E9001" in p.stderr

    # Both tools consume UTF-8 paths, including native Windows wide arguments.
    folder = Path("生成 测试")
    folder.mkdir()
    grammar = folder / "文法.y"
    shutil.copyfile(ROOT / "specs/mini-c.y", grammar)
    subprocess.run([sys.argv[3], rules, grammar, "--out", folder], timeout=15, check=True)
    for name in ("lexer.gen.cpp", "parser.gen.cpp"):
        assert (folder / name).read_bytes() == (ROOT / "gen" / name).read_bytes()
    subprocess.run([sys.argv[4], grammar, "--summary"], timeout=15, check=True)


def path_without_dot():
    """Hide dot only in the child process, preserving MinGW runtime lookup order."""
    entries = []
    for directory in os.get_exec_path():
        if not directory:
            continue
        if not shutil.which("dot", path=directory):
            entries.append(directory)
        elif os.name == "nt":
            # MSYS2 installs Graphviz and the compiler runtime in the same bin.
            runtime = Path(tempfile.mkdtemp(dir=Path.cwd()))
            for pattern in ("libgcc_s_*-1.dll", "libstdc++-6.dll", "libwinpthread-1.dll"):
                for dll in Path(directory).glob(pattern):
                    shutil.copyfile(dll, runtime / dll.name)
            entries.append(str(runtime))
    return os.pathsep.join(entries)


def pipeline():
    for src in sorted(CASES.glob("*.mc")):
        data = src.with_suffix(".in")
        stdin = data.read_bytes() if data.exists() else b""
        expected = src.with_suffix(".out").read_bytes()
        assert invoke(src, stdin=stdin).stdout == expected
        if data.exists():
            assert invoke(src, "--run", "--input", data).stdout == expected
    for n, expected in [(0, 0), (3, -6), (14, 105), (20, 210)]:
        assert invoke(DEMO, stdin=str(n).encode()).stdout == f"{expected}\n".encode()
    assert b"read" in invoke(DEMO, status=1).stderr
    assert invoke(DEMO, "--input", "missing.in", status=1).stderr
    src = Path("测试 源码.mc")
    src.write_text("int x;\nread(x);\nif (x) write(-x);", encoding="utf-8-sig")
    out = Path("结果 & files")
    p = invoke(src, "--run", "--dump-tokens", "--dump-ast", "--dump-tac",
               "--ast-dot", "--out", out, stdin=b"5\n")
    assert p.stdout == b"-5\n" and not p.stderr
    assert (out / "tokens.txt").read_bytes().endswith(b"3:18 <eof>\n")
    ast = (out / "ast.txt").read_bytes()
    tac = (out / "tac.txt").read_bytes()
    assert ast == invoke(src, "--dump-ast").stdout and b"Unary - (3:14)" in ast
    assert tac == invoke(src, "--dump-tac").stdout and b"read x\n" in tac
    dot = (out / "ast.dot").read_text(encoding="utf-8")
    assert 'label="Unary -\\n3:14"' in dot
    assert dot.count(" -> ") == len(ast.splitlines()) - 1
    assert '"n0" -> "n1" [label="1"]' in dot and "nullptr" not in dot
    env = {**os.environ, "PATH": path_without_dot()}
    assert not shutil.which("dot", path=env["PATH"])
    p = invoke(src, "--ast-svg", "--out", "no-dot", env=env, status=1)
    assert b"Graphviz" in p.stderr and not p.stdout
    assert Path("no-dot/ast.dot").is_file() and not Path("no-dot/ast.svg").exists()


def errors():
    for code, text in [("E1001", "write(1); @"), ("E3001", "write(1); write();"),
                       ("E3002", "write(1); if(1){"), ("E2002", "write(1); write(x);")]:
        src = Path(code + ".mc")
        src.write_text(text, encoding="utf-8")
        p = invoke(src, "--dump-tokens", "--dump-ast", "--dump-tac", "--run", "--out", code, status=1)
        assert code.encode() in p.stderr and not p.stdout
        assert not Path(code, "tac.txt").exists()
        assert Path(code, "ast.txt").exists() == (code == "E2002")
    src = Path("runtime.mc")
    src.write_text("write(7/0);", encoding="ascii")
    p = invoke(src, status=1)
    assert b"W2002" in p.stderr and b"TAC #" in p.stderr and not p.stdout
    src.write_text("int x; write(2);", encoding="ascii")
    p = invoke(src, "--dump-tokens", "--run")
    assert p.stderr.count(b"W2003") == 1 and p.stdout == b"2\n"
    invoke(src, "--dump-ast", "--out", src, status=1)
    Path("ast.txt").write_bytes(src.read_bytes())
    invoke("ast.txt", "--dump-ast", "--out", ".", status=1)
    assert Path("ast.txt").read_bytes() == src.read_bytes()


def svg():
    if not shutil.which("dot"):
        print("Graphviz dot unavailable")
        sys.exit(77)
    out = Path("svg & files")
    invoke(DEMO, "--ast-svg", "--out", out)
    root = ET.parse(out / "ast.svg").getroot()
    assert root.tag.endswith("}svg")
    text = "".join(root.itertext())
    assert "Program" in text and "While" in text and "VarDecl sum" in text


with tempfile.TemporaryDirectory() as temp:
    previous = Path.cwd()
    try:
        os.chdir(temp)
        {"smoke": smoke, "pipeline": pipeline, "errors": errors, "svg": svg}[sys.argv[2]]()
    finally:
        os.chdir(previous)
