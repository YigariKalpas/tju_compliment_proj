"""两个独立进程在空缓存下构建，验证临时文件和缓存发布互不干扰。"""
import argparse
import importlib.util
import multiprocessing as mp
from pathlib import Path
import shutil
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]


def worker(root, ir, llvm_bin, barrier):
    spec = importlib.util.spec_from_file_location("builder", ROOT / "tools/llvm_native.py")
    builder = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(builder)
    builder.ROOT = Path(root)
    original = builder.execute

    def execute(args, log):
        if "-c" in args:
            # 两个进程均已通过缓存存在性检查，再一起编译同一运行库。
            barrier.wait(timeout=40)
        original(args, log)

    builder.execute = execute
    built = builder.build_native(ir, Path(ir).parent, llvm_bin)
    result = subprocess.run([str(built["executable"])], input="14",
                            capture_output=True, text=True, timeout=10)
    assert (result.returncode, result.stdout, result.stderr) == (0, "239\n", ""), result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--mc", required=True, type=Path)
    parser.add_argument("--llvm-bin")
    args = parser.parse_args()
    with tempfile.TemporaryDirectory(prefix="llvm-cold-cache-") as directory:
        root = Path(directory)
        for name in ("runtime/llvm_runtime.cpp", "src/ir/arithmetic.cpp", "src/ir/arithmetic.h"):
            target = root / name
            target.parent.mkdir(parents=True, exist_ok=True)
            shutil.copy2(ROOT / name, target)
        barrier = mp.Barrier(2)
        processes = []
        for index in range(2):
            out = root / str(index)
            result = subprocess.run([str(args.mc.resolve()), str(ROOT / "samples/optimize.mc"),
                                     "--emit-llvm", "--out", str(out)],
                                    capture_output=True, timeout=10)
            assert result.returncode == 0, result.stderr
            processes.append(mp.Process(target=worker, args=(root, out / "program.ll",
                                                            args.llvm_bin, barrier)))
        for process in processes:
            process.start()
        try:
            for process in processes:
                process.join(timeout=80)
            assert all(p.exitcode == 0 for p in processes), [p.exitcode for p in processes]
        finally:
            for process in processes:
                if process.is_alive():
                    process.terminate()
                process.join()
        cache = root / "build/llvm-runtime"
        assert len(list(cache.glob("*/runtime.obj"))) == 1
        assert len(list(cache.glob("*/arithmetic.obj"))) == 1
        assert not list(cache.glob("*/compile-*"))
    print("PASS two independent builds, cold cache, distinct outputs, identical execution")


if __name__ == "__main__":
    main()
