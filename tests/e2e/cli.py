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


def optimized():
    sample = ROOT / "samples/optimize.mc"
    plain = invoke(sample, "--dump-tac").stdout
    short = invoke(sample, "--optimize", "--dump-tac").stdout
    assert len(plain.splitlines()) == 10 and len(short.splitlines()) == 5
    assert b"3 * 4" not in short and b"+ 14" in short
    assert short.count(b"x + 1") == 1 and b"t3 * t3" in short and b"99" not in short
    p = invoke(sample, "--run", "--dump-tac", "--optimize", "--out", "opt", stdin=b"3")
    assert p.stdout == invoke(sample, stdin=b"3").stdout == b"30\n"
    assert Path("opt/tac.txt").read_bytes() == short
    assert Path("opt/tac.original.txt").read_bytes() == plain
    invoke(sample, "--dump-ast", "--optimize", status=2)

    src = Path("opt.mc")
    for source, data, expected in [
        ("write(2 + 3 * 4); write(-7 / 2); write(3 >= 2);", b"", b"14\n-3\n1\n"),
        ("int x; read(x); write(x+1); x=x+1; write(x+1);", b"2", b"3\n4\n"),
        ("int x; read(x); write(x+1); read(x); write(x+1);", b"4 9", b"5\n10\n"),
        ("int x; read(x); int y=5; if (x) y=6; write(y);", b"0", b"5\n"),
        ("int x; read(x); int y=5; if (x) y=6; write(y);", b"1", b"6\n"),
        ("int i=3; while(i>0){write(i); i=i-1;}", b"", b"3\n2\n1\n"),
        ("write(0 && 1/0); write(1 || 1/0);", b"", b"0\n1\n"),
        ("int x; read(x); write((x+1) + (x && 7));", b"4", b"6\n"),
        ("int x; read(x); write(x!=0 && 10/x>1);", b"0", b"0\n"),
        ("if(0) write(1/0); else write(5);", b"", b"5\n"),
        ("int x=1; x=2;", b"", b""),
    ]:
        src.write_text(source, encoding="utf-8")
        assert invoke(src, stdin=data).stdout == invoke(src, "--optimize", stdin=data).stdout == expected
    src.write_text("if(0) write(1/0); write(5);", encoding="utf-8")
    assert b"1 / 0" not in invoke(src, "--optimize", "--dump-tac").stdout
    for source, data, error in [
        ("int a=3; write(a); int x=5/0; x=1; write(x);", b"", "除零"),
        ("int x=2147483647+1; x=1; write(x);", b"", "溢出"),
        ("write((-2147483647-1)/-1);", b"", "溢出"),
        ("write(-(-2147483647-1));", b"", "溢出"),
        ("int x; int y=x; y=1; write(y);", b"", "未初始化"),
        ("int x; read(x); x=3; write(x);", b"", "输入失败"),
        ("int x; read(x); write(x);", b"2147483648", "超出"),
        ("write(0 && missing);", b"", "E2002"),
    ]:
        src.write_text(source, encoding="utf-8")
        before = invoke(src, stdin=data, status=1)
        after = invoke(src, "--optimize", stdin=data, status=1)
        assert before.stdout == after.stdout
        assert error.encode() in before.stderr and error.encode() in after.stderr, (source, after.stderr)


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


def llvm_ir():
    src = Path("source.mc")
    src.write_text("write(2+3*4);", encoding="ascii")
    for extra in ([], ["--optimize"]):
        out = Path("optimized" if extra else "original")
        invoke(src, "--emit-llvm", "--out", out, *extra)
        ir = (out / "program.ll").read_text(encoding="utf8")
        assert "define i32 @main()" in ir and "mc_write" in ir
    for index, source in enumerate(("write(2+*3);", "write(x);", "write(1); @")):
        src.write_text(source, encoding="ascii")
        out = Path("invalid-" + str(index))
        invoke(src, "--emit-llvm", "--out", out, status=1)
        assert not (out / "program.ll").exists()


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
        {"llvm_ir": llvm_ir, "smoke": smoke, "optimized": optimized, "pipeline": pipeline, "errors": errors, "svg": svg}[sys.argv[2]]()
    finally:
        os.chdir(previous)
