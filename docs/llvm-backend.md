# LLVM 后端

`mc --emit-llvm` 将语义检查通过、跳转目标已回填的三地址代码转换成 LLVM IR。导出 IR 只需要项目自身的 C++ 构建环境。默认的 TAC 解释执行方式保持不变。

## 生成 Windows x64 可执行文件

在仓库根目录打开 PowerShell。以下命令使用 Visual Studio 2022 的 Release 构建。链接需要 Windows SDK、MSVC C++ 工具、Python 3 和含有 llvm-as、opt、llc、clang++、lld-link 的 LLVM 工具链。将这些 LLVM 工具所在的 bin 目录加入 PATH，或用环境变量 `LLVM_BIN` 指定该目录。

```powershell
cmake -S . -B build -DMC_TEST_LLVM=ON
cmake --build build --config Release
.\build\Release\mc.exe samples/optimize.mc --emit-llvm --out build/native
python -X utf8 tools/llvm_native.py build/native/program.ll
echo 14 | .\build\native\program.exe
```

该程序读取一个整数，计算 (x + 1) × (x + 1) + 14。输入 14 时输出 239。输出目录中的同名构建产物会在下一次生成时被覆盖。

## 实现和验证

- `src/ir/llvm.cpp` 为四元式建立基本块，用分支指令表示条件跳转和短路求值。命令行选项 `--optimize` 可以在导出前先优化 TAC。
- `tools/llvm_native.py` 先用 llvm-as 验证 IR，再调用 opt 优化、llc 生成汇编与目标文件，最后用 clang++ 和 LLD 链接运行库。脚本默认启用 O2，传入 `--no-optimize` 可保留未优化的 IR 并按 O0 生成机器码。
- `runtime/llvm_runtime.cpp` 实现整数读写、未初始化读取和算术异常检查，复用解释器的整数运算规则。
- 执行 `ctest --test-dir build -C Release -R llvm_native --output-on-failure`，对比解释器、O0 和 O2 程序的输出、诊断和退出码。该测试由 `MC_TEST_LLVM` 开启，默认关闭。

## 并发缓存与测试依赖

运行库的每次冷缓存编译使用独立的临时目录。编译完成后以硬链接原子发布目标文件，其他进程已发布同名缓存时直接复用。临时目录与缓存位于同一文件系统。编译失败会清理临时目录，避免把未完成的目标文件当成有效缓存。

测试选项 MC_TEST_LLVM=ON 要求存在 Python 3 解释器。缺少该依赖时 CMake 配置失败，并给出提示。关闭选项时仍可在没有 Python 的环境中构建 C++ 项目。

- 默认 cli_llvm_ir 测试覆盖普通 IR 导出、优化 TAC 后导出，以及词法、语法和语义错误不生成 IR，无需安装 LLVM。
- 可选 llvm_cache 测试使用空缓存、两个独立进程和各自的输出目录。同步点保证两进程同时编译同一个运行库，验证两次构建、执行结果和缓存清理。
- 验证命令为 `ctest --test-dir build -C Release -R 'llvm_' --output-on-failure`。
