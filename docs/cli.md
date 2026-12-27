# mc 命令行与 AST 图（#18）

在仓库根目录运行以下命令。示例使用单配置构建目录。Visual Studio 的 Release 程序路径为 `./build/Release/mc.exe`。只有生成 SVG 需要在 PATH 中提供 Graphviz 的 `dot`。

## 编译和运行

```powershell
cmake -S . -B build
cmake --build build --config Release -j 4
'3' | ./build/mc samples/demo.mc
./build/mc tests/e2e/flow.mc --run --input tests/e2e/flow.in
'14' | ./build/mc samples/demo.mc --run --dump-tokens --dump-ast --ast-svg --dump-tac --out out/demo
```

三次运行依次输出 `-6`、两行 `10` 和 `1`、`105`。最后一次还会在 `out/demo/` 生成 `tokens.txt`、`ast.txt`、`ast.dot`、`ast.svg` 和 `tac.txt`。源码按 UTF-8 读取，兼容文件开头的 BOM。Windows 支持带中文和空格的路径。

只给源文件时默认执行。指定任何导出项后，只处理到最后一个请求的阶段，显式添加 `--run` 才会执行。解释器的 `read` 读取标准输入或 `--input 文件` 中按空白分隔的整数。程序的 `write` 每行输出一个值，行尾为 LF。

| 参数 | 行为 |
| --- | --- |
| `--optimize` | [优化 TAC](tac-optimization.md) 后执行或导出。搭配 `--dump-tac` 写文件时，`tac.original.txt` 保留原始指令，`tac.txt` 对应执行版本 |
| `--dump-tokens` | 用 Scanner 逐项调用 `format(Token)`，正常时包含 EOF，遇到词法错误保留到首个错误 token |
| `--dump-ast` | 用 `dump(*root)` 输出带行列的 AST 文本 |
| `--ast-dot` | 生成 `ast.dot`，无需安装 Graphviz |
| `--ast-svg` | 生成并保留 DOT，再启动 `dot -Tsvg` 写出 `ast.svg` |
| `--dump-tac` | 解析、语义检查、翻译成功后用 `format(TacProgram)` 输出四元式，不消费输入 |
| `--out 目录` | 按需创建目录。图文件默认在 `out/`。文本默认按阶段顺序写 stdout，指定目录或同时执行时改写对应文件，执行时 stdout 仅含程序输出 |
| `--dump-nfa`、`--dump-dfa`、`--dump-min` | 按需导出自动机 DOT，可省略源文件，状态数写入 stderr |
| `--lex 文件` | 指定绘制自动机所用的词法规则，默认 `specs/mini-c.lex`。编译源码始终使用构建时链接的表 |
| `--help`、`-h`、`--version`、`-v`、`--selftest` | 保留原有帮助、版本与离线自检入口 |

## 真实 AST 与自动机图

```powershell
./build/mc samples/demo.mc --ast-dot --out out/demo
dot -Tsvg out/demo/ast.dot -o out/demo/ast.svg
./build/mc --dump-nfa --dump-dfa --dump-min --out out/graphs
dot -Tsvg out/graphs/dfa.dot -o out/graphs/dfa.svg
```

`viz::ast_graph` 从解析结果的 Program 根节点开始，按层为真实节点分配稳定编号。每个标签包含节点类型、非空名称和 1 基位置。边标签为从 1 开始的孩子序号，跳过缺省初值或 else 的空槽。DOT 复用 `viz::to_dot` 转义。SVG 调用直接传递参数，不把路径拼接为 shell 命令。若找不到 dot，保留 DOT 并返回失败。

自动机图通过 [#12 的生成器接口](lexgen-automata.md) 从规则重建，分别为 `nfa.dot`、`dfa.dot`、`min.dot`。仓库规则的状态数为 71、28、26。上述命令均不改动 `gen/`。

## 诊断和页面接入

- 返回值 0 表示所请求的阶段成功，1 表示文件、编译、绘图或运行失败，2 表示用法错误。诊断写入 stderr，保留源码位置和错误码。运行时错误沿用解释器的 TAC 指令号。
- [解析器](parser.md) 内置扫描过程。仅请求 token 时直接扫描。组合导出时额外扫描得到 token 文本，成功路径由解析器统一报告词法警告。语法失败不导出 AST，语义失败不导出 TAC，任一阶段出错即停止后续执行。警告不阻止执行，诊断收集溢出时停止。
- 输出目录中的同名产物会被覆盖。失败时已完成的阶段产物会保留，未执行的阶段不会清除旧文件。#19 应为每次运行使用独立目录并检查退出码，避免显示旧结果。解释器没有步数限制，调用者应设置进程超时。

[端到端测试](../tests/e2e/README.md) 覆盖演示程序、实际 SVG、自动机、分阶段错误及输入输出。

## 2026-12-17 本地验证

Windows、CMake 4.1.1、Release、`MC_WERROR=ON`、Graphviz 12.2.1。MSVC 19.44 x64 在中文项目路径构建，MinGW GCC 15.2 在同一版本的英文路径副本构建。两者均通过 126 个单元用例、8 项 CTest（含实际 SVG）与 7 项自检。重新生成的两份分析表与 `gen/` 逐字节一致。

Windows 下三个 CLI 均从宽字符参数转换为 UTF-8，避免 `mc-gen` 和 `lr-debug` 在含中文的路径上丢失文件名。若 MinGW Makefiles 在编译前就报告找不到有中文路径的源文件，可换用 Visual Studio 或无中文的源码和构建目录。

```powershell
cmake -S . -B build/issue18-msvc -G "Visual Studio 17 2022" -A x64 -DMC_WERROR=ON
cmake --build build/issue18-msvc --config Release -j 4
ctest --test-dir build/issue18-msvc -C Release --output-on-failure --timeout 60 -j 3
./build/issue18-msvc/Release/mc.exe --selftest
```
