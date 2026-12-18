# mc 端到端测试

构建后在仓库根目录运行以下命令。需要 Python 3.8 或更高版本。

```powershell
ctest --test-dir build -C Release -R "^cli_" --output-on-failure
```

[cli.py](cli.py) 启动构建生成的 mc，使用独立临时目录，检查退出码、标准输出、标准错误和导出文件。

- `cli_smoke` 检查帮助、版本、自检、错误参数、token 黄金文件和真实自动机图，还会用中文路径调用 mc-gen 和 lr-debug 并核对生成物。
- `cli_pipeline` 遍历同目录下的 `*.mc`，将同名可选 `.in` 文件作为标准输入，再用 `--input` 复跑。执行结果与同名 `.out` 文件逐字节比较，行尾为 LF。[flow.mc](flow.mc) 包含声明、赋值、循环、条件、读写和短路求值。另检验 demo 的四组输入、中文路径、AST 位置和边数、TAC、缺失输入及找不到 dot 的处理。
- `cli_errors` 验证词法、语法、语义错误不会进入执行阶段，检查警告、除零、写文件失败和输入文件保护。
- `cli_svg` 调用 Graphviz 并解析 SVG，检查根元素及真实节点文本。PATH 中没有 dot 时 CTest 将此项标为跳过，完整验收需要安装 Graphviz 并确认该项通过。

在 Windows 模拟缺少 dot 时，测试会把同目录的 MinGW 运行库复制到临时目录，只替换子进程 PATH 中的对应条目。Linux GCC 的 CI 会检查或安装 Graphviz，直接执行 SVG 用例，缺少 dot 时该步骤失败。

命令示例和输出目录约定见 [CLI 说明](../../docs/cli.md)。
