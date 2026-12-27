# mini-C 本地演示页（#19）

本目录是 #19 的本地单页与桥接服务：页面只调用真实的 `mc`、`lr-debug` 与 Graphviz，不手写模拟编译结果。页面通过只监听 `127.0.0.1` 的 Python 标准库服务提供静态文件与 API，不引入第三方依赖。

## 依赖与构建

- 已构建的 `mc` 与同目录 `lr-debug`（`#18` CLI 与 #13 分析表工具）；`mc-gen` 生成的四份 `gen/` 文件保持仓库版本即可。
- PATH 中可找到 Graphviz `dot`，或使用 `--dot` 指定路径（生成 AST SVG 与自动机 SVG；无 dot 时页面显示 DOT 与错误）。
- Windows 使用便携 MinGW 工具链时，启动服务的进程 PATH 需要包含 `.toolchain\msys64\ucrt64\bin`（含运行库与 `dot`）。
- Python 3.8 及以上（只用标准库）。

在仓库根目录构建（示例）：

```powershell
cmake -S . -B build -G "MinGW Makefiles" -DMC_WERROR=ON
cmake --build build -j 4
```

Visual Studio 多配置构建的可执行文件在 `build\Release\`，启动页面时传 `--mc build\Release\mc.exe`。

## 本地启动

在仓库根目录执行：

```powershell
python3 -X utf8 web\server.py --mc build\mc.exe
```

浏览器打开 `http://127.0.0.1:18765/`。不传 `--mc` 时服务会依次查找 `build/mc.exe`、`build/mc`、`build/Release/mc.exe`，也支持环境变量 `MC_BIN`。

其他参数：

- `--port`：监听端口，默认 `18765`；
- `--mc`：`mc` 可执行文件路径；
- `--timeout`：单次编译/运行超时秒数，默认 15；
- `--dot`：指定 Graphviz 的 `dot` 或 `dot.exe` 文件。该路径同时用于 AST 和三种自动机图，无需修改系统 PATH。

## TAC 优化对照

选择“优化对照：三地址代码”，保留标准输入 3，点击“编译运行”。页面会勾选“优化 TAC”，打开“四元式 TAC”页签。左侧为原始 10 条，右侧为实际执行的 5 条，结果为 30。取消勾选并重新运行可验证原始版本。其他样例默认关闭优化，也可以手动开启。

`POST /api/run` 接受可选布尔字段 `optimize`，默认值为 `false`。`artifacts.tac` 对应本次执行版本，`artifacts.originalTac` 仅在开启优化并生成 TAC 时有值。详见[优化说明](../docs/tac-optimization.md)。

## 演示步骤

1. 打开页面后查看右上角的连接状态。鼠标悬停可查看工具路径，页面自动运行一次仓库中的 `demo.mc`。
2. 默认输入为 `14`，应看到退出码 0、输出 `105` 和六个通过标记。切换产物标签查看 Token、AST 图、文本、DOT 和 TAC。用图右下角的加减按钮缩放，点击“适应”恢复全图。改为 `3` 后点击“编译运行”或按 Ctrl+Enter，输出应为 `-6`。修改源码、修改输入和切换样例都会清空旧结果，点击“重置”可恢复当前样例。
3. 从“示例程序”选择 `flow.mc`，输入 `4` 后运行，应输出两行 `10` 和 `1`（短路分支跳过除零）。
4. 依次加载 E1001、E3001、E3002、E2002 与运行时除零样例：观察错误阶段标红、后续阶段标为“未执行”，并核对真实 stderr 诊断位置与产物（E2002 保留 AST 文本/SVG，不生成 TAC）。
5. 生成器详情区加载后核对 NFA/DFA/最小化图、状态数 `71/28/26` 与 `lr-debug` 输出的 LR 摘要（`LR1 283 LALR 84`、`conflicts 1`）。
6. 规则变化实验区选择已保存用例，查看规则、输入、实际输出与解释；页面会注明这些是仓库保存产物，不是现场重算。

自动化冒烟测试可以由 CTest 启动临时服务，也可以直接访问手动启动的页面。前者使用系统分配的端口，并单独验证无输出死循环的超时处理。缺少 Graphviz 时 CTest 将 `web_smoke` 标为跳过。

```powershell
ctest --test-dir build -C Release -R web_smoke --output-on-failure
# 或使用已启动的服务
python3 -X utf8 web\smoke_test.py http://127.0.0.1:18765
```

## 页面功能

- **源码与输入**：可编辑源码、填写 `read` 输入，提供 7 个正常/错误样例。
- **运行调用**：每次请求在系统临时目录创建独立输出目录，调用真实 `mc`，参数为 `--dump-tokens --dump-ast --ast-svg --dump-tac --run --input <file> --out <per-request-dir>`；不修改仓库中的生成物或用户文件。
- **结果展示**：真实 token、AST 文本、AST DOT/SVG、TAC、stdout、stderr 诊断、程序输入、退出码与词法/语法/AST 图/语义/TAC/执行阶段状态；错误后明确标出哪些阶段未执行。
- **生成器详情**：调用真实 `mc --dump-nfa --dump-dfa --dump-min` 与 `lr-debug specs/mini-c.y --summary`，在页面内展示自动机 DOT/SVG、状态数与 LR 表摘要。
- **规则变化实验**：读取 `experiments/lexgen/cases/` 中保存的真实规则、输入、输出和解释。
- **安全展示**：用户输入和工具文本统一通过 `textContent` 展示；实际生成的 SVG 以 Blob URL 加载，不把用户输入拼入页面 HTML。

## 文件

| 文件 | 作用 |
|---|---|
| `server.py` | 本地静态服务与 `/api/run`、`/api/generator`、`/api/samples`、`/api/experiments` 桥接 |
| `index.html` | 单页界面 |
| `app.js` | 前端交互与结果渲染 |
| `style.css` | 页面样式 |
| `smoke_test.py` | HTTP 冒烟测试，可由 CTest 自动启动服务 |
| `TEST-RECORD.md` | 本 PR 实际测试记录、限制与未验证项 |

## 已知限制

- 页面只监听 `127.0.0.1`，没有账号、权限或远程访问控制，仅供本机演示。
- 本地验证覆盖 Windows MinGW 与 MSVC，浏览器交互复核见 [测试记录](TEST-RECORD.md)。CTest 检查 HTTP 接口和静态入口，不执行浏览器操作。
- `/api/run` 仅接受本地 JSON 请求，请求体上限 2 MiB。单次运行的 stdout 和 stderr 各限 256 KiB，超过上限会终止进程并提示截断。
- `--ast-svg` 依赖 Graphviz；缺少 `dot` 时保留 DOT 并显示错误，不会伪造 SVG。
- 页面尚未实现 #24 的解析步骤表；规则实验区只读取仓库已保存产物，不现场重跑生成器实验。
- 生成器详情与运行产物为每次请求实时调用真实工具生成；规则实验区是历史保存产物，二者在页面上已区分。
