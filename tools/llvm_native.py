"""调用预编译 LLVM 工具，将项目生成的 IR 验证、优化、编译并链接。"""
from pathlib import Path
import hashlib
import os
import shutil
import subprocess
import threading
import tempfile

ROOT = Path(__file__).resolve().parents[1]
LOCK = threading.Lock()


def execute(args, log):
    log.append(subprocess.list2cmdline([str(a) for a in args]))
    process = subprocess.run([str(a) for a in args], cwd=ROOT, capture_output=True,
                             timeout=60, encoding="utf-8", errors="replace")
    if process.stdout:
        log.append(process.stdout)
    if process.stderr:
        log.append(process.stderr)
    if process.returncode:
        raise RuntimeError("LLVM 工具失败：\n" + "\n".join(log))


def build_native(ir, out, llvm_bin=None, optimize=True):
    if os.name != "nt":
        raise RuntimeError("本机链接当前仅支持 Windows x64")
    directory = llvm_bin or os.environ.get("LLVM_BIN")
    if not directory:
        assembler = shutil.which("llvm-as")
        if not assembler:
            raise RuntimeError("请通过 --llvm-bin 或 LLVM_BIN 指定 LLVM 的 bin 目录")
        directory = Path(assembler).parent
    llvm = Path(directory).resolve()
    suffix = ".exe" if os.name == "nt" else ""
    def tool(name):
        path = llvm / (name + suffix)
        if not path.is_file():
            raise RuntimeError("找不到 LLVM 工具：" + str(path))
        return path
    clang, opt, llc, assembler = (tool(n) for n in ("clang++", "opt", "llc", "llvm-as"))
    out = Path(out).resolve()
    ir = Path(ir).resolve()
    log = []
    version = subprocess.run([str(clang), "--version"], capture_output=True,
                             encoding="utf-8", errors="replace", timeout=10)
    if version.returncode:
        raise RuntimeError(version.stderr)
    sources = [ROOT / "runtime/llvm_runtime.cpp", ROOT / "src/ir/arithmetic.cpp"]
    key = hashlib.sha256((str(clang) + version.stdout).encode() +
                         b"".join(p.read_bytes() for p in sources) +
                         (ROOT / "src/ir/arithmetic.h").read_bytes()).hexdigest()[:16]
    cache = ROOT / "build/llvm-runtime" / key
    with LOCK:
        cache.mkdir(parents=True, exist_ok=True)
        for source, name in zip(sources, ("runtime.obj", "arithmetic.obj")):
            target = cache / name
            if not target.is_file():
                # 每个进程独占临时目录，编译完成后原子发布，已有缓存直接复用。
                with tempfile.TemporaryDirectory(prefix="compile-", dir=cache) as directory:
                    temporary = Path(directory) / name
                    execute([clang, "-c", "-O2", "-std=c++17", "-fexceptions", "-fcxx-exceptions",
                             "-I", ROOT / "src", "-finput-charset=UTF-8", "-fexec-charset=UTF-8",
                             source, "-o", temporary], log)
                    try:
                        os.link(temporary, target)
                    except FileExistsError:
                        pass
    execute([assembler, ir, "-o", out / "program.bc"], log)
    optimized = out / "program.optimized.ll"
    execute([opt, "-S", "-passes=" + ("default<O2>" if optimize else "verify"),
             ir, "-o", optimized], log)
    execute([llc, "-mtriple=x86_64-pc-windows-msvc", "-filetype=asm", "-O=2" if optimize else "-O=0",
             optimized, "-o", out / "program.s"], log)
    execute([llc, "-mtriple=x86_64-pc-windows-msvc", "-filetype=obj", "-O=2" if optimize else "-O=0",
             optimized, "-o", out / "program.obj"], log)
    exe = out / ("program" + suffix)
    execute([clang, "-fuse-ld=lld", out / "program.obj", cache / "runtime.obj",
             cache / "arithmetic.obj", "-o", exe], log)
    return {"executable": exe, "optimized": optimized, "assembly": out / "program.s",
            "log": "\n".join(log), "version": version.stdout.splitlines()[0]}


if __name__ == "__main__":
    import argparse
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("ir", type=Path)
    parser.add_argument("--llvm-bin")
    parser.add_argument("--no-optimize", action="store_true")
    args = parser.parse_args()
    result = build_native(args.ir, args.ir.parent, args.llvm_bin, not args.no_optimize)
    print(result["log"])
    print("可执行文件：", result["executable"])
