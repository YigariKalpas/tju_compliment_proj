# FIRST、LR(1) 与 LALR 教学工具

这些工具从原仓库外的 lr-study 整理而来，配合 [B 模块讲解与答辩指南](../../docs/B模块讲解与答辩指南.md) 阅读。使用 C++17、CMake 和 Python 3 标准库。

## 构建与检查

在仓库根目录执行。

```powershell
cmake -S . -B build/learning -DMC_BUILD_LEARNING_TOOLS=ON -DMC_WERROR=ON
cmake --build build/learning --config Release
ctest --test-dir build/learning -C Release --output-on-failure
```

Visual Studio 程序在 build/learning/Release。GCC/Clang 单配置一般在 build/learning，没有 exe 后缀。教学开关默认关闭，正式 mc/mc-gen 继续使用 src/parsegen。未找到 Python 时仍可构建 C++ 工具，CTest 不注册依赖 Python 的实验。

```powershell
.\build\learning\Release\lr-reference.exe tests/fixtures/lr/nullable.y --trace-first
.\build\learning\Release\lr-reference.exe tests/fixtures/lr/nullable.y --lr1
.\build\learning\Release\lr-reference.exe tests/fixtures/lr/nullable.y --lalr
.\build\learning\Release\lr-reference.exe tests/fixtures/lr/nullable.y verbose

'int x; write(x);' | .\build\learning\Release\scan-tokens.exe

python -X utf8 tools/learning/check.py --reference build/learning/Release/lr-reference.exe --scanner build/learning/Release/scan-tokens.exe
```

文法路径支持相对路径和绝对路径。Windows 入口将宽字符路径转为 UTF-8，再交给正式读取器，支持中文目录和文件名。

## 文件与结果

| 文件 | 用途 |
| --- | --- |
| [lr_reference.cpp](lr_reference.cpp) | 独立 FIRST、closure、LR(1)、同心合并和建表，复用正式读取、增广、数据类型和格式化 |
| [scan_tokens.cpp](scan_tokens.cpp) | 从标准输入读源码，用正式 Scanner 输出文法终结符名 |
| [check.py](check.py) | 从 reference 文本读取分析表，独立用状态栈识别输入 |

`--trace-first` 逐轮显示更新，`--first` 只显示最终集合，`--lr1` 显示规范项目与边，`--lalr` 显示合并后的项目与边，`verbose` 显示表和冲突。成功退出 0，文法输入失败退出 1，无法解决的表冲突退出 2。EOF 为 `$`。

learning_stages 复用 [手算检查脚本](../../tests/fixtures/lr/check.py)，核对 10 份文法的 FIRST，以及 7 份文法的 LR(1)、LALR 和表；lr_stages 对正式 lr-debug 做同样检查。

learning_inputs 先验证 29 组 Token 输入，覆盖空串、可空后缀、合并、冲突和悬空 else 的归约顺序；再用正式 Scanner 处理 5 份源码，在原文法和限制 WriteStmt 的文法下各识别一次，共 39 次输入判定。文法副本放在临时目录并自动清理，原规格保持原样。

扫描工具的显式名称表用于当前教学基线。正式共享映射见 [PR #43](https://github.com/YigariKalpas/tju_compliment_proj/pull/43)，变更 Token 契约时也需核对本工具。实验验证语法接受性，AST、语义和执行另由对应测试验证。

原构建缓存、可执行文件和大型状态转储通过上述命令重建。原 FIRST 包装程序的用途由 lr-debug --first 覆盖。
