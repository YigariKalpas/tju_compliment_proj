"""对照 TAC 解释器与 LLVM 本机程序，验证正常、边界和错误行为。"""
import argparse
import importlib.util
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]
spec = importlib.util.spec_from_file_location("llvm_builder", ROOT / "tools/llvm_native.py")
builder = importlib.util.module_from_spec(spec)
spec.loader.exec_module(builder)

CASES = [
    ("precedence", "write(2 + 3 * 4);", "", "14\n", 0),
    ("parentheses", "write((2 + 3) * 4);", "", "20\n", 0),
    ("left-associative", "write(10 - 3 - 2);", "", "5\n", 0),
    ("arithmetic", "write(-7 / 3); write(8 - 10); write(-5 * -6);", "", "-2\n-2\n30\n", 0),
    ("comparisons", "write(2<3);write(3>2);write(3<=3);write(4>=5);write(2==2);write(2!=2);", "", "1\n1\n1\n0\n1\n0\n", 0),
    ("read-loop", "int n;read(n);int s=0;while(n>0){s=s+n;n=n-1;}write(s);", "5", "15\n", 0),
    ("zero-loop", "int n;read(n);while(n){write(n);n=n-1;}write(8);", "0", "8\n", 0),
    ("empty-loop", "int n=3;while(n>0){n=n-1;}write(n);", "", "0\n", 0),
    ("if-true", "int a=0;if(1){a=7;}else{a=9;}write(a);", "", "7\n", 0),
    ("if-false", "int a=0;if(0){a=7;}else{a=9;}write(a);", "", "9\n", 0),
    ("dangling-else", "if(1)if(0)write(1);else write(2);", "", "2\n", 0),
    ("and-short", "int x;read(x);write(x!=0 && 10/x>1);", "0", "0\n", 0),
    ("and-evaluate", "int x;read(x);write(x!=0 && 10/x>1);", "2", "1\n", 0),
    ("or-short", "int x;read(x);write(x==0 || 10/x>1);", "0", "1\n", 0),
    ("or-evaluate", "int x;read(x);write(x==0 || 10/x>1);", "10", "0\n", 0),
    ("logical-condition", "int n=0;while(n<3 && 1){if(n==1 || n==2)write(n);n=n+1;}", "", "1\n2\n", 0),
    ("empty", "", "", "", 0),
    ("decl-only", "int x;", "", "", 0),
    ("int-min", "write(-2147483647-1);", "", "-2147483648\n", 0),
    ("input-int-min", "int x;read(x);write(x);", "-2147483648", "-2147483648\n", 0),
    ("large-literal", "write(-2147483648);", "", "", 1),
    ("unexecuted-large-literal", "if(0)write(2147483648);write(3);", "", "3\n", 0),
    ("divide-zero", "write(10/0);", "", "", 1),
    ("add-overflow", "write(2147483647+1);", "", "", 1),
    ("multiply-overflow", "write(50000*50000);", "", "", 1),
    ("negative-overflow", "int x=-2147483647-1;write(-x);", "", "", 1),
    ("division-overflow", "int x=-2147483647-1;write(x/-1);", "", "", 1),
    ("sub-overflow", "int x=-2147483647-1;write(x-1);", "", "", 1),
    ("input-empty", "int x;read(x);write(x);", "", "", 1),
    ("input-invalid", "int x;read(x);write(x);", "12abc", "", 1),
    ("input-overflow", "int x;read(x);write(x);", "2147483648", "", 1),
    ("input-plus", "int x;read(x);write(x);", "+5", "5\n", 0),
    ("uninitialized", "int n;read(n);int x;if(n)x=7;write(x);", "0", "", 1),
    ("initialized", "int n;read(n);int x;if(n)x=7;write(x);", "1", "7\n", 0),
    ("partial-output", "write(42);int x;read(x);write(10/x);", "0", "42\n", 1),
]


def run(args, stdin=""):
    return subprocess.run([str(a) for a in args], input=stdin, capture_output=True,
                          encoding="utf-8", errors="replace", timeout=10, cwd=ROOT)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--mc", type=Path, default=ROOT / "build/Release/mc.exe")
    parser.add_argument("--llvm-bin", type=Path)
    args = parser.parse_args()
    total = 0
    for name, source, stdin, expected, code in CASES:
        with tempfile.TemporaryDirectory(prefix="mc-llvm-test-") as directory:
            temp = Path(directory)
            src = temp / "source.mc"
            src.write_text(source, encoding="utf-8")
            interpreted = run([args.mc, src, "--run"], stdin)
            assert (interpreted.returncode, interpreted.stdout) == (code, expected), (name, interpreted)
            emitted = run([args.mc, src, "--emit-llvm", "--out", temp])
            assert emitted.returncode == 0, (name, emitted.stderr)
            for optimize in (False, True):
                built = builder.build_native(temp / "program.ll", temp, args.llvm_bin, optimize)
                native = run([built["executable"]], stdin)
                assert (native.returncode, native.stdout) == (code, expected), (name, optimize, native)
                assert emitted.stderr + native.stderr == interpreted.stderr, (name, optimize, native.stderr, interpreted.stderr)
                assert built["executable"].read_bytes().startswith(b"MZ"), name
                total += 1
            print("PASS", name, "LLVM O0/O2", flush=True)
    for source in ("write(2 + * 3);", "write(x);", "write(1); @"):
        with tempfile.TemporaryDirectory() as directory:
            temp = Path(directory)
            src = temp / "bad.mc"
            src.write_text(source, encoding="utf-8")
            result = run([args.mc, src, "--emit-llvm", "--out", temp])
            assert result.returncode != 0 and not (temp / "program.ll").exists()
    print("RESULT", total, "native executions matched; 3 invalid sources rejected")


if __name__ == "__main__":
    main()
