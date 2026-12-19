#!/usr/bin/env python3
"""#23/#41 mc-gen 写出/失败回滚端到端验证。"""
import subprocess
import sys
import tempfile
from pathlib import Path

ARTIFACTS = ["lexer.gen.cpp", "parser.gen.cpp", "token_kinds.gen.h", "token_table.gen.cpp"]


def run(mcgen, *args):
    return subprocess.run([str(mcgen), *map(str, args)], capture_output=True)


def expect(condition, message, result=None):
    if condition:
        return
    print(f"FAIL: {message}", file=sys.stderr)
    if result is not None:
        sys.stdout.write(result.stdout.decode("utf-8", errors="replace"))
        sys.stderr.write(result.stderr.decode("utf-8", errors="replace"))
    raise SystemExit(1)


def write_sentinels(directory):
    for name in ARTIFACTS:
        (directory / name).write_bytes(("old-" + name).encode("ascii"))


def assert_sentinels(directory):
    for name in ARTIFACTS:
        expect((directory / name).read_bytes() == ("old-" + name).encode("ascii"),
               f"旧生成物被改动: {name}")


def assert_no_staging(parent):
    leftovers = list(parent.glob(".mc-gen-tmp-*"))
    expect(not leftovers, f"临时目录残留: {leftovers}")


def main():
    mcgen = Path(sys.argv[1]).resolve()
    source = Path(sys.argv[2]).resolve()
    with tempfile.TemporaryDirectory(prefix="mc-gen-e2e-") as tmp:
        work = Path(tmp)

        out = work / "gen"
        out.mkdir()
        result = run(mcgen, source / "specs/mini-c.lex", source / "specs/mini-c.y", "--out", out)
        expect(result.returncode == 0, f"mini-C 生成失败: exit={result.returncode}", result)
        for name in ARTIFACTS:
            expect((out / name).is_file(), f"缺少生成物: {name}", result)
            expect((out / name).read_bytes() == (source / "gen" / name).read_bytes(),
                   f"生成物与仓库不一致: {name}", result)
            expect((out / name).read_bytes().startswith(b"// GENERATED - DO NOT EDIT"),
                   f"生成物缺少 generated 头: {name}", result)
        assert_no_staging(work)

        old = work / "old"
        old.mkdir()
        write_sentinels(old)
        bad_y = work / "bad.y"
        bad_y.write_text("%start Expr\n%token NUMBER PERCENT NOPE\nExpr : NUMBER PERCENT NUMBER ;\n",
                         encoding="utf-8")
        result = run(mcgen, source / "tests/fixtures/custom-tokens/rules.lex", bad_y, "--out", old)
        expect(result.returncode == 1, f".y 未知 token 应退出 1，实际 {result.returncode}", result)
        expect(b"E9001" in result.stdout + result.stderr, "缺少 E9001 诊断", result)
        assert_sentinels(old)
        assert_no_staging(work)

        bad_lex = work / "bad.lex"
        bad_lex.write_text("%keyword int\nIDENT [a-z]+\nPERCENT %\nPERCENT %\n", encoding="utf-8")
        good_y = work / "good.y"
        good_y.write_text("%start S\n%token IDENT\nS : IDENT ;\n", encoding="utf-8")
        result = run(mcgen, bad_lex, good_y, "--out", old)
        expect(result.returncode == 1, f"重复 PERCENT 应退出 1，实际 {result.returncode}", result)
        expect(b"E9001" in result.stdout + result.stderr, "重复声明缺少 E9001 诊断", result)
        assert_sentinels(old)
        assert_no_staging(work)

        bad_regex = work / "bad.lex"
        bad_regex.write_text("IDENT [A-Za-z\n", encoding="utf-8")
        result = run(mcgen, bad_regex, source / "specs/mini-c.y", "--out", old)
        expect(result.returncode == 1, f"lex 正则错误应退出 1，实际 {result.returncode}", result)
        expect(b"E9001" in result.stdout + result.stderr, "lex 正则错误缺少 E9001 诊断", result)
        assert_sentinels(old)
        assert_no_staging(work)

        bad_grammar = work / "bad_grammar.y"
        bad_grammar.write_text("%start S\n%token IDENT\nS : IDENT\n", encoding="utf-8")
        result = run(mcgen, source / "specs/mini-c.lex", bad_grammar, "--out", old)
        expect(result.returncode == 1, f"文法读取错误应退出 1，实际 {result.returncode}", result)
        expect(b"E9001" in result.stdout + result.stderr, "文法读取错误缺少 E9001 诊断", result)
        assert_sentinels(old)
        assert_no_staging(work)

        conflict_lex = work / "conflict.lex"
        conflict_lex.write_text("%skip WS\nid [a-z]+\nPLUS \\+\nWS [ \\t\\r\\n]+\n", encoding="utf-8")
        result = run(mcgen, conflict_lex, source / "tests/fixtures/lr/shift-conflict.y", "--out", old)
        expect(result.returncode == 1, f"分析表冲突应退出 1，实际 {result.returncode}", result)
        expect(b"E9001" in result.stdout + result.stderr, "分析表冲突缺少 E9001 诊断", result)
        expect("冲突".encode("utf-8") in result.stdout + result.stderr, "分析表冲突缺少冲突说明", result)
        assert_sentinels(old)
        assert_no_staging(work)

        replacement = work / "replacement"
        replacement.mkdir()
        write_sentinels(replacement)
        result = run(mcgen, source / "specs/mini-c.lex", source / "specs/mini-c.y", "--out", replacement)
        expect(result.returncode == 0, f"替换旧生成物失败，退出 {result.returncode}", result)
        for name in ARTIFACTS:
            expect((replacement / name).read_bytes() == (source / "gen" / name).read_bytes(),
                   f"成功替换后与仓库不一致: {name}", result)
        assert_no_staging(work)

        # 目标文件是目录时应拒绝替换且不破坏其余旧生成物。
        target_dir = work / "target-dir"
        target_dir.mkdir()
        write_sentinels(target_dir)
        (target_dir / "token_table.gen.cpp").unlink()
        (target_dir / "token_table.gen.cpp").mkdir()
        result = run(mcgen, source / "specs/mini-c.lex", source / "specs/mini-c.y", "--out", target_dir)
        expect(result.returncode == 1, f"目标为目录应退出 1，实际 {result.returncode}", result)
        for name in ["lexer.gen.cpp", "parser.gen.cpp", "token_kinds.gen.h"]:
            expect((target_dir / name).read_bytes() == ("old-" + name).encode("ascii"),
                   f"目标目录失败时改动了旧文件: {name}", result)
        expect((target_dir / "token_table.gen.cpp").is_dir(), "目标目录被替换", result)
        assert_no_staging(work)

    print("mc-gen generated artifacts, failure guards and rollback checks passed")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
