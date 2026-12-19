#!/usr/bin/env python3
"""#19 本地演示页的本地桥接服务（仅监听本机回环地址）。

启动示例：
  python3 web/server.py --port 18765 --mc build/mc.exe

服务只监听 127.0.0.1，调用真实 mc / lr-debug / dot，并读写仓库已有样例与规则实验产物。
每次运行使用独立临时目录，编译产物不回写仓库。
"""
from __future__ import annotations

import argparse
import json
import os
import re
import shutil
import subprocess
import tempfile
import urllib.parse
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from typing import Any

WEB_DIR = Path(__file__).resolve().parent
REPO = WEB_DIR.parent
DEFAULT_FLOW = """int n;
read(n);
int sum = 0;
while (n > 0) {
    sum = sum + n;
    n = n - 1;
}
if (n != 0 && 10 / n > 1)
    write(0);
else
    write(sum);
write(n == 0 || 10 / n > 1);
"""
ERROR_SAMPLES = [
    ("normal-demo", "正常样例：demo.mc", "samples/demo.mc", "14\n"),
    ("normal-flow", "正常样例：flow.mc", "tests/e2e/flow.mc", "tests/e2e/flow.in"),
    ("error-E1001", "错误样例：E1001 词法错误", "write(1); @", ""),
    ("error-E3001", "错误样例：E3001 语法错误", "write(1); write();", ""),
    ("error-E3002", "错误样例：E3002 意外 EOF", "write(1); if(1){", ""),
    ("error-E2002", "错误样例：E2002 未声明变量", "write(1); write(x);", ""),
    ("runtime-divide", "运行时错误：常量除零", "write(7/0);", ""),
]
DIAG_RE = re.compile(r"^(\d+):(\d+) (error|warning) ([EW]\d+): (.*)$")


class Config:
    mc = Path("build/mc.exe")
    dot_path: str | None = None
    timeout = 15
    repo = REPO


def resolve_mc(explicit: str) -> Path:
    if explicit:
        return Path(explicit).expanduser().resolve()
    env = os.environ.get("MC_BIN")
    if env:
        return Path(env).expanduser().resolve()
    candidates = [
        REPO / "build/mc.exe",
        REPO / "build/mc",
        REPO / "build/Release/mc.exe",
    ]
    for candidate in candidates:
        if candidate.is_file():
            return candidate.resolve()
    return candidates[0]


def resolve_dot(explicit: str) -> str | None:
    if explicit:
        return explicit
    return shutil.which("dot")


def resolve_lr_debug(mc: Path) -> Path | None:
    names = ["lr-debug.exe", "lr-debug"] if mc.suffix.lower() == ".exe" else ["lr-debug"]
    for name in names:
        candidate = mc.parent / name
        if candidate.is_file():
            return candidate
    for candidate in [REPO / "build/lr-debug.exe", REPO / "build/lr-debug",
                      REPO / "build/Release/lr-debug.exe"]:
        if candidate.is_file():
            return candidate
    return None


def run_command(args: list[str], timeout: int | None = None) -> dict[str, Any]:
    try:
        proc = subprocess.run(
            args,
            cwd=str(REPO),
            stdout=subprocess.PIPE,
            stderr=subprocess.PIPE,
            timeout=timeout or Config.timeout,
        )
        return {
            "exitCode": proc.returncode,
            "stdout": proc.stdout.decode("utf-8", errors="replace"),
            "stderr": proc.stderr.decode("utf-8", errors="replace"),
            "timedOut": False,
        }
    except FileNotFoundError as exc:
        return {
            "exitCode": None,
            "stdout": "",
            "stderr": f"无法启动程序: {exc}",
            "timedOut": False,
            "startupError": True,
        }
    except PermissionError as exc:
        return {
            "exitCode": None,
            "stdout": "",
            "stderr": f"无权限执行程序: {exc}",
            "timedOut": False,
            "startupError": True,
        }
    except subprocess.TimeoutExpired as exc:
        out = exc.stdout.decode("utf-8", errors="replace") if isinstance(exc.stdout, bytes) else (exc.stdout or "")
        err = exc.stderr.decode("utf-8", errors="replace") if isinstance(exc.stderr, bytes) else (exc.stderr or "")
        return {
            "exitCode": None,
            "stdout": out,
            "stderr": err + f"\n[页面] 运行超时（>{timeout or Config.timeout} 秒），已终止子进程",
            "timedOut": True,
        }


def parse_diagnostics(text: str) -> list[dict[str, Any]]:
    diags: list[dict[str, Any]] = []
    for line in text.splitlines():
        match = DIAG_RE.match(line)
        if not match:
            continue
        line_no, col_no, level, code, message = match.groups()
        diags.append(
            {
                "line": int(line_no),
                "col": int(col_no),
                "level": level,
                "code": code,
                "message": message,
            }
        )
    return diags


def read_optional(path: Path) -> str | None:
    try:
        if path.is_file():
            return path.read_text(encoding="utf-8", errors="replace")
    except OSError:
        return None
    return None


def derive_stages(result: dict[str, Any], artifacts: dict[str, str | None]) -> dict[str, str]:
    stderr = result.get("stderr", "")
    codes = [item["code"] for item in parse_diagnostics(stderr)]
    errors = [code for code in codes if code.startswith("E")]
    has_e1 = any(code.startswith("E1") for code in errors)
    has_e3 = any(code.startswith("E3") for code in errors)
    sema_errors = [code for code in errors if code.startswith("E2") and code != "E2004"]
    tac_errors = [code for code in errors if code == "E2004"]
    has_ast = bool(artifacts.get("astText"))
    has_tokens = bool(artifacts.get("tokens"))
    has_tac = bool(artifacts.get("tac"))
    has_svg = bool(artifacts.get("astSvg"))
    has_dot = bool(artifacts.get("astDot"))
    graph_failed = has_dot and not has_svg and ("Graphviz" in stderr or "SVG" in stderr)

    if has_e1:
        return {
            "lexer": "error",
            "syntax": "skipped",
            "sema": "skipped",
            "astGraph": "skipped",
            "tac": "skipped",
            "run": "skipped",
        }
    if has_e3:
        return {
            "lexer": "pass",
            "syntax": "error",
            "sema": "skipped",
            "astGraph": "skipped",
            "tac": "skipped",
            "run": "skipped",
        }
    if sema_errors:
        return {
            "lexer": "pass",
            "syntax": "pass",
            "sema": "error",
            "astGraph": "pass" if has_svg else ("skipped" if not has_ast else "error"),
            "tac": "skipped",
            "run": "skipped",
        }
    if tac_errors:
        return {
            "lexer": "pass",
            "syntax": "pass",
            "sema": "pass",
            "astGraph": "pass" if has_svg else "skipped",
            "tac": "error",
            "run": "skipped",
        }
    if graph_failed:
        return {
            "lexer": "pass",
            "syntax": "pass",
            "sema": "skipped",
            "astGraph": "error",
            "tac": "skipped",
            "run": "skipped",
        }
    if result.get("timedOut"):
        return {
            "lexer": "pass",
            "syntax": "pass",
            "sema": "pass",
            "astGraph": "pass" if has_svg else "skipped",
            "tac": "pass" if has_tac else "skipped",
            "run": "error",
        }
    if result.get("exitCode") == 0:
        return {
            "lexer": "pass",
            "syntax": "pass",
            "sema": "pass",
            "astGraph": "pass" if has_svg else "skipped",
            "tac": "pass" if has_tac else "skipped",
            "run": "pass",
        }
    if has_tac:
        return {
            "lexer": "pass",
            "syntax": "pass",
            "sema": "pass",
            "astGraph": "pass" if has_svg else "skipped",
            "tac": "pass",
            "run": "error",
        }
    # 编译/写出错误但未被诊断正则覆盖：尽量保留实际产物事实，不假装后续阶段执行过。
    return {
        "lexer": "pass" if has_tokens else "skipped",
        "syntax": "pass" if has_ast else "error",
        "sema": "skipped",
        "astGraph": "pass" if has_svg else "skipped",
        "tac": "skipped",
        "run": "skipped",
    }


def run_compile(source: str, input_text: str) -> tuple[int, dict[str, Any]]:
    mc = Config.mc
    if not mc.is_file():
        return 503, {
            "startup": True,
            "error": f"找不到 mc 可执行文件: {mc}。请先构建 #18 CLI，或在启动时传入 --mc 路径。",
        }
    with tempfile.TemporaryDirectory(prefix="mc-page-run-") as temporary:
        root = Path(temporary)
        source_path = root / "source.mc"
        input_path = root / "input.txt"
        out_dir = root / "out"
        source_path.write_text(source, encoding="utf-8")
        input_path.write_text(input_text, encoding="utf-8")
        args = [
            str(mc),
            str(source_path),
            "--dump-tokens",
            "--dump-ast",
            "--ast-svg",
            "--dump-tac",
            "--run",
            "--input",
            str(input_path),
            "--out",
            str(out_dir),
        ]
        result = run_command(args)
        artifacts = {
            "tokens": read_optional(out_dir / "tokens.txt"),
            "astText": read_optional(out_dir / "ast.txt"),
            "astDot": read_optional(out_dir / "ast.dot"),
            "astSvg": read_optional(out_dir / "ast.svg"),
            "tac": read_optional(out_dir / "tac.txt"),
        }
        stages = derive_stages(result, artifacts)
        diagnostics = parse_diagnostics(result.get("stderr", ""))
        payload = {
            "startup": False,
            "input": input_text,
            "exitCode": result.get("exitCode"),
            "timedOut": result.get("timedOut", False),
            "stdout": result.get("stdout", ""),
            "stderr": result.get("stderr", ""),
            "diagnostics": diagnostics,
            "artifacts": artifacts,
            "stages": stages,
            "command": [str(mc), "<source.mc>", "--dump-tokens", "--dump-ast", "--ast-svg",
                         "--dump-tac", "--run", "--input", "<input.txt>", "--out", "<per-request-out>"],
        }
        return 200, payload


def generator_info() -> dict[str, Any]:
    mc = Config.mc
    if not mc.is_file():
        return {"startup": True, "error": f"找不到 mc 可执行文件: {mc}"}
    with tempfile.TemporaryDirectory(prefix="mc-page-graphs-") as temporary:
        out_dir = Path(temporary) / "out"
        result = run_command([str(mc), "--dump-nfa", "--dump-dfa", "--dump-min", "--out", str(out_dir)])
        dots: dict[str, str | None] = {}
        svgs: dict[str, str | None] = {}
        svg_errors: dict[str, str] = {}
        for name in ["nfa", "dfa", "min"]:
            dot_text = read_optional(out_dir / f"{name}.dot")
            dots[name] = dot_text
            svgs[name] = None
            if dot_text is None:
                continue
            if not Config.dot_path:
                svg_errors[name] = "PATH 中未找到 Graphviz dot，仅显示 DOT 文本"
                continue
            # dot 从 stdin 读取 DOT 文本，避免临时文件路径问题。
            try:
                proc = subprocess.run(
                    [Config.dot_path, "-Tsvg"],
                    input=dot_text.encode("utf-8"),
                    stdout=subprocess.PIPE,
                    stderr=subprocess.PIPE,
                    timeout=10,
                )
                if proc.returncode == 0:
                    svgs[name] = proc.stdout.decode("utf-8", errors="replace")
                else:
                    svg_errors[name] = proc.stderr.decode("utf-8", errors="replace")
            except (OSError, subprocess.SubprocessError) as exc:
                svg_errors[name] = str(exc)
        match = re.search(r"NFA=(\d+)\s+DFA=(\d+)\s+MIN=(\d+)", result.get("stderr", ""))
        counts = None
        if match:
            counts = {"nfa": int(match.group(1)), "dfa": int(match.group(2)), "min": int(match.group(3))}
        lr_summary = ""
        lr_error = ""
        lr = resolve_lr_debug(mc)
        if lr is not None:
            lr_result = run_command([str(lr), str(REPO / "specs/mini-c.y"), "--summary"])
            lr_summary = (lr_result.get("stdout") or "") + (lr_result.get("stderr") or "")
            if lr_result.get("exitCode") not in (0, None):
                lr_error = f"lr-debug 退出码 {lr_result.get('exitCode')}"
            if lr_result.get("startupError"):
                lr_error = lr_result.get("stderr", "")
        else:
            lr_error = "未找到 lr-debug 可执行文件"
        return {
            "startup": False,
            "exitCode": result.get("exitCode"),
            "stderr": result.get("stderr", ""),
            "timedOut": result.get("timedOut", False),
            "counts": counts,
            "dots": dots,
            "svgs": svgs,
            "svgErrors": svg_errors,
            "lrSummary": lr_summary,
            "lrError": lr_error,
        }


def samples_info() -> dict[str, Any]:
    samples = []
    for sample_id, label, source_spec, input_spec in ERROR_SAMPLES:
        source: str
        if source_spec.startswith("samples/") or source_spec.startswith("tests/"):
            if source_spec == "tests/e2e/flow.mc":
                source = read_optional(REPO / source_spec) or DEFAULT_FLOW
            else:
                source = read_optional(REPO / source_spec) or ""
        else:
            source = source_spec
        if input_spec.startswith("tests/"):
            input_text = read_optional(REPO / input_spec) or "4\n"
        else:
            input_text = input_spec
        samples.append({"id": sample_id, "label": label, "source": source, "input": input_text})
    return {"samples": samples}


def experiments_list() -> dict[str, Any]:
    root = REPO / "experiments" / "lexgen" / "cases"
    cases = []
    if root.is_dir():
        for directory in sorted(p for p in root.iterdir() if p.is_dir()):
            if (directory / "rules.lex").is_file() and (directory / "output.txt").is_file():
                cases.append({"id": directory.name, "label": directory.name})
    return {"cases": cases}


def experiment_detail(case_id: str) -> dict[str, Any]:
    cases = {item["id"] for item in experiments_list()["cases"]}
    if case_id not in cases:
        return {"error": f"未知规则实验: {case_id}"}
    directory = REPO / "experiments" / "lexgen" / "cases" / case_id
    return {
        "id": case_id,
        "rules": read_optional(directory / "rules.lex") or "",
        "input": read_optional(directory / "input.mc") or "",
        "output": read_optional(directory / "output.txt") or "",
        "explain": read_optional(directory / "explain.md") or "",
        "note": "以上为仓库保存的真实验产物，不是页面现场重算的结果。",
    }


class Handler(BaseHTTPRequestHandler):
    server_version = "mini-c-page/0.1"

    def log_message(self, fmt: str, *args: Any) -> None:
        print("[page] " + fmt % args, flush=True)

    def send_bytes(self, status: int, content_type: str, data: bytes) -> None:
        self.send_response(status)
        self.send_header("Content-Type", content_type)
        self.send_header("Content-Length", str(len(data)))
        self.send_header("Cache-Control", "no-store")
        self.end_headers()
        self.wfile.write(data)

    def send_json(self, status: int, payload: Any) -> None:
        data = json.dumps(payload, ensure_ascii=False).encode("utf-8")
        self.send_bytes(status, "application/json; charset=utf-8", data)

    def send_file(self, path: Path) -> None:
        if not path.is_file():
            self.send_json(404, {"error": "文件不存在"})
            return
        content_types = {
            ".html": "text/html; charset=utf-8",
            ".js": "text/javascript; charset=utf-8",
            ".css": "text/css; charset=utf-8",
            ".svg": "image/svg+xml",
            ".md": "text/markdown; charset=utf-8",
            ".json": "application/json; charset=utf-8",
        }
        self.send_bytes(200, content_types.get(path.suffix, "application/octet-stream"), path.read_bytes())

    def do_GET(self) -> None:  # noqa: N802
        path = urllib.parse.unquote(urllib.parse.urlparse(self.path).path)
        try:
            if path == "/api/health":
                self.send_json(
                    200,
                    {
                        "mc": str(Config.mc),
                        "mcExists": Config.mc.is_file(),
                        "dot": Config.dot_path,
                        "repo": str(REPO),
                    },
                )
                return
            if path == "/api/samples":
                self.send_json(200, samples_info())
                return
            if path == "/api/generator":
                self.send_json(200, generator_info())
                return
            if path == "/api/experiments":
                self.send_json(200, experiments_list())
                return
            if path.startswith("/api/experiments/"):
                case_id = path[len("/api/experiments/"):]
                self.send_json(200, experiment_detail(case_id))
                return
            if path == "/":
                self.send_file(WEB_DIR / "index.html")
                return
            requested = (WEB_DIR / path.lstrip("/")).resolve()
            if WEB_DIR not in requested.parents and requested != WEB_DIR:
                self.send_json(403, {"error": "路径越界"})
                return
            self.send_file(requested)
        except Exception as exc:  # noqa: BLE001 - 页面桥接需把错误反馈给调用方
            self.send_json(500, {"error": f"服务内部错误: {exc}"})

    def do_POST(self) -> None:  # noqa: N802
        path = urllib.parse.unquote(urllib.parse.urlparse(self.path).path)
        if path != "/api/run":
            self.send_json(404, {"error": "未知接口"})
            return
        try:
            length = int(self.headers.get("Content-Length", "0"))
        except ValueError:
            length = 0
        if length < 0 or length > 2 * 1024 * 1024:
            self.send_json(413, {"error": "请求体过大"})
            return
        try:
            body = self.rfile.read(length)
            data = json.loads(body.decode("utf-8"))
            source = data.get("source")
            input_text = data.get("input", "")
            if not isinstance(source, str) or not isinstance(input_text, str):
                raise ValueError("source/input 必须是字符串")
        except (UnicodeDecodeError, json.JSONDecodeError, ValueError) as exc:
            self.send_json(400, {"error": f"请求格式错误: {exc}"})
            return
        try:
            status, payload = run_compile(source, input_text)
            self.send_json(status, payload)
        except Exception as exc:  # noqa: BLE001
            self.send_json(500, {"error": f"运行请求处理失败: {exc}"})


def main() -> int:
    parser = argparse.ArgumentParser(description="mini-C 本地演示页桥接服务")
    parser.add_argument("--host", default="127.0.0.1")
    parser.add_argument("--port", type=int, default=18765)
    parser.add_argument("--mc", default="", help="mc 可执行文件路径")
    parser.add_argument("--dot", default="", help="Graphviz dot 路径")
    parser.add_argument("--timeout", type=int, default=15, help="单次编译/运行超时秒数")
    args = parser.parse_args()
    Config.mc = resolve_mc(args.mc)
    Config.dot_path = resolve_dot(args.dot)
    Config.timeout = args.timeout
    server = ThreadingHTTPServer((args.host, args.port), Handler)
    print(f"[page] repo: {REPO}", flush=True)
    print(f"[page] mc:   {Config.mc} (exists={Config.mc.is_file()})", flush=True)
    print(f"[page] dot:  {Config.dot_path}", flush=True)
    print(f"[page] open: http://{args.host}:{args.port}/", flush=True)
    try:
        server.serve_forever()
    except KeyboardInterrupt:
        pass
    finally:
        server.server_close()
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
