#!/usr/bin/env python3
"""本地页面桥接服务的实跑冒烟测试（#19）。"""
from __future__ import annotations

import json
import sys
import threading
from concurrent.futures import ThreadPoolExecutor
import urllib.error
import urllib.request

BASE = "http://127.0.0.1:18765"
PASSED = 0
FAILED = 0


def check(condition: bool, name: str, detail: str = "") -> None:
    global PASSED, FAILED
    if condition:
        PASSED += 1
        print(f"PASS {name}")
    else:
        FAILED += 1
        print(f"FAIL {name} {detail}")


def request(method: str, path: str, body: dict | None = None) -> tuple[int, bytes]:
    data = None
    headers = {}
    if body is not None:
        data = json.dumps(body, ensure_ascii=False).encode("utf-8")
        headers["Content-Type"] = "application/json"
    req = urllib.request.Request(BASE + path, data=data, headers=headers, method=method)
    try:
        with urllib.request.urlopen(req, timeout=40) as response:
            return response.status, response.read()
    except urllib.error.HTTPError as error:
        return error.code, error.read()


def get_json(path: str) -> tuple[int, dict]:
    status, raw = request("GET", path)
    return status, json.loads(raw.decode("utf-8"))


def post_run(source: str, input_text: str) -> tuple[int, dict]:
    status, raw = request("POST", "/api/run", {"source": source, "input": input_text})
    return status, json.loads(raw.decode("utf-8"))


def main() -> int:
    status, html = request("GET", "/")
    html_text = html.decode("utf-8")
    check(status == 200, "GET / 返回 200")
    for marker in ('id="source"', 'id="input"', 'id="run-button"', 'id="ast-svg-box"',
                   'id="generator-graphs"', 'id="experiment-select"'):
        check(marker in html_text, f"静态页面包含 {marker}")
    status, js = request("GET", "/app.js")
    check(status == 200 and b"/api/run" in js, "GET /app.js 返回 200 且包含 /api/run")
    status, css = request("GET", "/style.css")
    check(status == 200 and b".stage-badge" in css, "GET /style.css 返回 200")

    status, health = get_json("/api/health")
    check(status == 200 and health.get("mcExists") is True, "健康检查 mc 存在", str(health))
    check(bool(health.get("dot")), "健康检查 dot 可用", str(health))

    status, samples = get_json("/api/samples")
    sample_map = {item["id"]: item for item in samples.get("samples", [])}
    check(status == 200 and len(sample_map) >= 7, "样例接口返回正常/错误样例", str(sample_map.keys()))

    sample = sample_map["normal-optimize"]
    status, raw = request("POST", "/api/run", {"source": sample["source"], "input": "3", "optimize": True})
    data = json.loads(raw)
    check(status == 200 and data["stdout"] == "30\n" and "--optimize" in data["command"]
          and len(data["artifacts"]["originalTac"].splitlines()) == 10
          and len(data["artifacts"]["tac"].splitlines()) == 5, "优化前后对照与执行结果")
    check(request("POST", "/api/run", {"source": "", "optimize": "false"})[0] == 400,
          "拒绝非布尔优化开关")
    demo_source = sample_map["normal-demo"]["source"]
    status, data = post_run(demo_source, "14\n")
    artifacts = data.get("artifacts", {})
    check(status == 200 and data.get("exitCode") == 0, "demo 输入 14 退出码 0", str(data.get("stderr")))
    check(data.get("stdout", "").strip() == "105", "demo 输入 14 输出 105", repr(data.get("stdout")))
    check(all(data["stages"][k] == "pass" for k in ["lexer", "syntax", "sema", "astGraph", "tac", "run"]),
          "demo 全阶段通过", str(data.get("stages")))
    check(artifacts.get("originalTac") is None and "--optimize" not in data["command"], "默认保留原始 TAC")
    check(bool(artifacts.get("tokens")) and "NUMBER 100" in artifacts.get("tokens", ""), "demo 生成 token 输出")
    check(bool(artifacts.get("astText")) and "Program" in artifacts.get("astText", ""), "demo 生成 AST 文本")
    check(bool(artifacts.get("astSvg")) and "<svg" in artifacts.get("astSvg", ""), "demo 生成真实 AST SVG")
    check("Program" in artifacts.get("astSvg", "") and "VarDecl sum" in artifacts.get("astSvg", ""),
          "AST SVG 包含真实节点文本")
    check(bool(artifacts.get("astDot")) and 'digraph "ast"' in artifacts.get("astDot", ""), "demo 生成 AST DOT")
    check(bool(artifacts.get("tac")) and "write" in artifacts.get("tac", ""), "demo 生成 TAC")

    flow_source = sample_map["normal-flow"]["source"]
    status, data = post_run(flow_source, "4\n")
    check(status == 200 and data.get("exitCode") == 0, "flow 输入 4 退出码 0", str(data.get("stderr")))
    check(data.get("stdout", "").split() == ["10", "1"], "flow 输入 4 输出 10 和 1", repr(data.get("stdout")))
    check(data.get("stages", {}).get("run") == "pass", "flow 执行阶段通过")

    error_expectations = [
        ("error-E1001", "E1001", "lexer", "error", "skipped", None, None),
        ("error-E3001", "E3001", "syntax", "error", "skipped", "pass", None),
        ("error-E3002", "E3002", "syntax", "error", "skipped", "pass", None),
        ("error-E2002", "E2002", "sema", "error", "skipped", "pass", "pass"),
    ]
    for sample_id, code, error_stage, error_status, run_status, expected_lexer, expected_syntax in error_expectations:
        sample = sample_map[sample_id]
        status, data = post_run(sample["source"], sample["input"])
        artifacts = data.get("artifacts", {})
        check(status == 200 and data.get("exitCode") == 1, f"{code} 退出码 1", str(data.get("exitCode")))
        check(code in data.get("stderr", ""), f"{code} 出现在真实 stderr", data.get("stderr", ""))
        check(data.get("stdout", "") == "", f"{code} 不产生程序 stdout")
        check(data.get("stages", {}).get(error_stage) == error_status, f"{code} 对应阶段标记 error", str(data.get("stages")))
        check(data.get("stages", {}).get("run") == run_status, f"{code} 跳过执行", str(data.get("stages")))
        check(artifacts.get("tac") is None, f"{code} 未生成 TAC/旧 TAC 未泄漏")
        if expected_lexer:
            check(data.get("stages", {}).get("lexer") == expected_lexer, f"{code} 词法阶段通过")
        if expected_syntax:
            check(data.get("stages", {}).get("syntax") == expected_syntax, f"{code} 语法阶段通过")
        if code in ("E1001", "E3001", "E3002"):
            check(artifacts.get("tokens") is not None, f"{code} 保留 token 输出")
            check(artifacts.get("astText") is None, f"{code} 未生成 AST 文本")
        if code == "E2002":
            check(artifacts.get("astText") is not None and artifacts.get("astSvg") is not None,
                  "E2002 保留 AST 文本和 SVG")
            check(data.get("stages", {}).get("astGraph") == "pass", "E2002 AST 图阶段保留")

    status, data = post_run("write(7/0);", "")
    artifacts = data.get("artifacts", {})
    check(status == 200 and data.get("exitCode") == 1, "运行时除零退出码 1", str(data.get("exitCode")))
    check("W2002" in data.get("stderr", "") and "运行时错误" in data.get("stderr", ""),
          "运行时除零产生真实警告/错误", data.get("stderr", ""))
    check(data.get("stdout", "") == "", "运行时除零没有 stdout")
    check(data.get("stages", {}).get("run") == "error", "运行时除零执行阶段 error", str(data.get("stages")))
    check(data.get("stages", {}).get("tac") == "pass" and artifacts.get("tac") is not None,
          "运行时除零前编译/TAC 通过")
    check(data.get("stages", {}).get("sema") == "pass" and data.get("stages", {}).get("syntax") == "pass",
          "运行时除零语义/语法阶段通过")

    # 连续运行后检查隔离：错误请求不应携带上一次 demo 的 TAC/AST 产物。
    status, data = post_run(sample_map["error-E3001"]["source"], "")
    check(data.get("artifacts", {}).get("tac") is None and data.get("artifacts", {}).get("astSvg") is None,
          "连续请求产物隔离（错误请求无上一次 TAC/AST）")

    status, data = post_run("int x;", "")
    check(status == 200 and data["exitCode"] == 0 and data["artifacts"]["tac"] == ""
          and data["stages"]["tac"] == "pass" and "W2003" in data["stderr"], "合法空 TAC 与警告")
    with ThreadPoolExecutor(max_workers=3) as pool:
        results = list(pool.map(lambda n: post_run("int x; read(x); write(x);", str(n)), range(3)))
    for n, (status, data) in enumerate(results):
        check(status == 200 and data["stdout"].strip() == data["input"] == str(n), f"并发请求 {n} 输入输出隔离")
    status, data = post_run("while (1) write(42);", "")
    check(status == 200 and data["outputLimited"] and data["exitCode"] is None
          and data["stages"]["run"] == "error" and len(data["stdout"]) <= 256 * 1024, "限制无限输出")
    check(request("POST", "/api/run", [1])[0] == 400, "拒绝非对象 JSON")
    check(request("POST", "/api/run", {"source": 1})[0] == 400, "拒绝非文本源码")

    status, generator = get_json("/api/generator")
    check(status == 200 and generator.get("exitCode") == 0, "生成器接口退出码 0", str(generator.get("stderr")))
    check(generator.get("counts") == {"nfa": 71, "dfa": 28, "min": 26}, "自动机状态数 71/28/26",
          str(generator.get("counts")))
    for name in ["nfa", "dfa", "min"]:
        check(bool(generator.get("svgs", {}).get(name)) and "<svg" in generator.get("svgs", {}).get(name, ""),
              f"{name.upper()} 生成真实 SVG")
        check(bool(generator.get("dots", {}).get(name)), f"{name.upper()} DOT 非空")
    check("LR1 283 LALR 84" in generator.get("lrSummary", "") and "conflicts 1" in generator.get("lrSummary", ""),
          "LR 表摘要来自 lr-debug 真实输出", generator.get("lrSummary", ""))
    check("NFA=71 DFA=28 MIN=26" in generator.get("stderr", ""), "生成器状态数来自真实 stderr",
          generator.get("stderr", ""))

    status, experiments = get_json("/api/experiments")
    cases = [item["id"] for item in experiments.get("cases", [])]
    check(status == 200 and len(cases) >= 6, "规则实验列表至少 6 项", str(cases))
    if cases:
        status, detail = get_json("/api/experiments/" + cases[0])
        check(status == 200 and bool(detail.get("rules")) and bool(detail.get("output")) and bool(detail.get("input")),
              "规则实验详情返回真实保存产物", str(detail.get("id")))
        check("真实" in detail.get("note", ""), "规则实验说明标注为保存产物")
        if "05-order-eq-first" in cases:
            _, detail05 = get_json("/api/experiments/05-order-eq-first")
            check("EQ" in detail05.get("rules", "") and "=" in detail05.get("output", ""),
                  "实验 05 真实产物可读取")

    check(FAILED == 0, f"冒烟测试全部通过（{PASSED} 通过，{FAILED} 失败）")
    print(f"RESULT passed={PASSED} failed={FAILED}")
    return 0 if FAILED == 0 else 1


def local_suite(mc: str) -> int:
    # CTest 使用系统分配的端口，与手动启动的页面互不影响。
    global BASE
    import server

    server.Config.mc = server.resolve_mc(mc)
    server.Config.dot_path = server.resolve_dot("")
    if not server.Config.dot_path:
        print("Graphviz dot unavailable")
        return 77
    with server.ThreadingHTTPServer(("127.0.0.1", 0), server.Handler) as httpd:
        BASE = f"http://127.0.0.1:{httpd.server_port}"
        worker = threading.Thread(target=httpd.serve_forever)
        worker.start()
        try:
            server.Config.timeout = 2
            status, data = post_run("while (1) { }", "")
            check(status == 200 and data["timedOut"] and data["stages"]["run"] == "error",
                  "无输出死循环触发执行超时", data.get("stderr", ""))
            server.Config.timeout = 15
            return main()
        finally:
            httpd.shutdown()
            worker.join()


if __name__ == "__main__":
    if len(sys.argv) == 3 and sys.argv[1] == "--mc":
        raise SystemExit(local_suite(sys.argv[2]))
    if len(sys.argv) > 1:
        BASE = sys.argv[1].rstrip("/")
    raise SystemExit(main())
