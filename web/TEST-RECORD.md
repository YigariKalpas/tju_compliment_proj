# #19 本地演示页测试记录（2026-12-19）

第 1 至 4 节对应 PR #48 提交 `38cf84d` 的 `web/` 单页与桥接服务。页面通过真实 `mc`、`lr-debug` 与 Graphviz 工作，使用当时的 `develop` 基线 `f9f580f` 构建的 `build/issue21-final/mc.exe`（同目录含 `lr-debug.exe`）做本地验证。

## 1. 环境与静态检查

- Windows，MinGW g++ **16.2.0**，CMake **4.5.1**，Graphviz **16.1.2**。
- 桥接服务使用工具链 Python **3.14.10**；冒烟客户端使用默认 Python **3.13.14**（只用标准库）。
- `python3 -m py_compile web/server.py web/smoke_test.py`：退出 0。
- `node --check web/app.js`：退出 0（只验证 JS 语法）。
- 服务启动命令：

```powershell
$env:PATH = "$PWD\.toolchain\msys64\ucrt64\bin;$env:PATH"
python3 -X utf8 web\server.py --mc build\issue21-final\mc.exe
```

## 2. 主服务实测（端口 18765）

`GET /api/health` 返回 `mcExists=true`，`dot` 解析为 `.toolchain\msys64\ucrt64\bin\dot.EXE`。

运行：

```powershell
python3 -X utf8 web\smoke_test.py http://127.0.0.1:18765
```

结果：**82 项检查通过，0 项失败**（`RESULT passed=82 failed=0`）。

- 静态资源：`GET /`、`/app.js`、`/style.css` 均返回 200；HTML 含源码输入、`read` 输入、运行按钮、AST SVG、生成器详情、规则实验控件。
- 样例：接口返回 7 个正常/错误样例。
- `demo.mc` 输入 14：退出码 0，stdout 为 `105`，六个阶段（词法、语法、语义、AST 图、TAC、执行）均为 `pass`；生成 token、AST 文本、AST DOT、真实 Graphviz AST SVG、TAC；SVG 含 `Program`、`VarDecl sum`。
- `flow.mc` 输入 4：退出码 0，stdout 两行 `10`、`1`，执行阶段通过。
- 错误样例（均退出 1、stdout 为空，错误与未执行阶段正确）：
  - E1001：lexer error，其余后续阶段 skipped；保留 `tokens.txt`，无 AST/TAC。
  - E3001/E3002：lexer pass、syntax error，后续 skipped；保留 `tokens.txt`，无 AST/TAC。
  - E2002：lexer/syntax pass、sema error，TAC/执行 skipped；保留 `tokens.txt`、AST 文本、AST DOT/SVG，无 TAC。
- 运行时错误 `write(7/0);`：退出 1，stdout 为空，编译/语义/TAC 阶段通过、执行阶段 error；真实 stderr 含 `W2002` 与 `运行时错误 (TAC #1, /): 除零`。
- 请求隔离：先运行 demo 再运行 E3001，E3001 响应中没有上一次的 TAC 或 AST SVG。
- 生成器接口：真实状态数 **NFA=71 DFA=28 MIN=26**；NFA/DFA/最小化三个 DOT 均成功转换为真实 SVG；`lr-debug specs/mini-c.y --summary` 输出含 `LR1 283 LALR 84`、`conflicts 1`。
- 规则实验：列表返回 6 个用例；详情可读取真实保存的规则、输入、输出和解释；`05-order-eq-first` 规则含 `EQ`、输出含 `=`，页面注明为仓库保存产物，不是现场重算。

### 测试中修正的断言

开发期间首次运行冒烟脚本时为 `80 passed / 2 failed`：断言误以为 demo 源码 token 中会出现 `NUMBER 14`，但 demo 源码本身没有字面量 14；改为实际存在的 `NUMBER 100` 后重跑为 `82 passed / 0 failed`。页面/桥接逻辑未因此次断言修改。

## 3. 启动与 Graphviz 错误实测

- **缺失 `mc`**（端口 18766，`--mc build\does-not-exist.exe`）：
  - `GET /api/health`：200，`"mcExists": false`；
  - `POST /api/run`：**503**，返回 `{"startup": true, "error": "找不到 mc 可执行文件: ..."}`。
- **缺少 Graphviz `dot`**（端口 18767，PATH 使用不含 `dot.exe` 的 `build\pr45-dotless-bin` 运行库目录）：
  - health 返回 `dot=null`；
  - `POST /api/run` `write(1);`：退出 1，stderr 给出真实 Graphviz 失败信息并说明保留 `ast.dot`；
  - 阶段：lexer/syntax pass，astGraph error，sema/TAC/执行 skipped；
  - 产物：tokens、AST 文本、AST DOT 存在；无 AST SVG、无 TAC；
  - `GET /api/generator`：DOT 生成、状态数仍为 71/28/26，SVG 为 null 并标明缺少 dot；LR 摘要仍可读取。

## 4. 未验证 / 已知限制

- 未执行真实浏览器点击/视觉渲染或自动化 DOM 验证；本次覆盖静态资源、JS 语法、全部 HTTP API、真实 CLI 与 Graphviz 输出。
- 未在 MSVC、Linux、macOS 上实测页面；本记录环境为 Windows MinGW 与 Graphviz 16.1.2。CLI 的平台 CI 由仓库既有工作流覆盖。
- 页面服务仅面向 `127.0.0.1` 本地演示，无认证和远程访问控制。
- `--ast-svg` 依赖 Graphviz；缺少 dot 时保留 DOT 并显示错误，不伪造 SVG。
- 尚未实现 #24 的解析步骤表；规则实验区读取仓库已保存的真实产物，不现场重算。

## 5. D 侧集成复验（2026-12-19）

基于 PR #48 的 `38cf84d` 补充页面交互、进程限制和 CTest。使用 Windows、MSVC 19.44 x64、CMake 4.1.1、Python 3.12.7、Graphviz 12.2.1。下列命令从仓库根目录执行，CTest 运行前把 Graphviz 的 bin 目录加入当前进程 PATH。

```powershell
cmake -S . -B build/issue19 -G "Visual Studio 17 2022" -A x64 -DMC_WERROR=ON -DPython3_EXECUTABLE=D:/Anaconda/python.exe
cmake --build build/issue19 --config Release -j 5
ctest --test-dir build/issue19 -C Release --output-on-failure -j 3
./build/issue19/Release/mc.exe --selftest
node --check web/app.js
git diff --check
```

- 单测 136/136，CTest 11/11（含实际 SVG 和 `web_smoke`，无跳过），自检 7/7。JS 语法检查与差异检查通过。
- `web_smoke` 记录 90 项检查通过、0 失败。包括三个并发请求的输入输出隔离、仅声明变量时的空 TAC、错误请求格式、无输出死循环超时和无限输出截断。
- 浏览器复验通过 `--mc build/issue19/Release/mc.exe --dot <dot.exe 的完整路径> --port 18769` 启动。核对窄屏单列与 1265 × 712 双列。默认样例输入 14 输出 105，修改为 3 输出 -6。手动输入 `int x; read(x); write(x*2 + 1);`，输入 3 输出 7。
- 点击 AST 放大、切换 TAC，再选择 E2002。旧输出清空，运行后显示 1:17 语义诊断，AST 图通过，TAC 与执行均未执行。生成器页显示 71、28、26 个状态，LR1 283、LALR 84、冲突 1。实验 05 的保存结果为 `1:1 == [kind=Eq]`。
- 这些数据对应本次本地集成复验。#20 联合验收及 #21 冻结版本另行记录。
