# 顺序 TAC 解释器（D，#9）

入口声明在 [interp.h](../src/ir/interp.h)，实现见 [interp.cpp](../src/ir/interp.cpp)。调用方先检查编译期诊断，确认 [TAC 翻译](tac-lowering.md) 成功后再执行。空程序正常返回 0，因此不能用执行结果代替翻译阶段的错误检查。

## 从四元式到输出

下面的程序与 [#4 的接口约定](https://github.com/YigariKalpas/tju_compliment_proj/issues/4) 一致。每行四个字段按 `op, a1, a2, res` 排列。

```cpp
#include <sstream>
#include "ir/interp.h"

int main() {
    mc::TacProgram program{{
        {"read", "", "", "x"},
        {"*", "x", "2", "t1"},
        {"+", "t1", "1", "t2"},
        {"=", "t2", "", "x"},
        {"write", "x", "", ""},
    }};
    std::istringstream in("3");
    std::ostringstream out;
    return mc::interpret(program, in, out) == 0 && out.str() == "7\n" ? 0 : 1;
}
```

输入 `3` 后，`read` 将 `x` 设为 3。乘法和加法依次写入 `t1 = 6`、`t2 = 7`，赋值将 7 写回 `x`，最后输出一行 `7`。#8 的样例省略赋值，直接执行 `write t2`，输出相同。

每次调用从空的值表开始。变量与临时量按名称查找，翻译阶段为临时量保留 `tN`。无初值声明不生成指令，查找不存在的名称会报错。赋值和运算先读取全部源操作数，成功后才写入目标，因而 `x = x` 无法让未初始化的变量获得默认值。

## 整数和错误处理

- `read` 每次读取一个以空白分隔的十进制整数，允许单个正负号和前导零。输入结束、`12abc`、超出 `int` 范围等情况均失败。手写 TAC 可以直接使用带符号常量，源程序中的一元负号由翻译阶段生成 `neg`。
- 运行值为有符号 `int`。运算前提升到 `std::int64_t`，写回前检查范围。编译期限制 `int` 的数值位不超过 31 位，保证乘法中间值可表示。除法向零截断，除数为零时立即失败。`-INT_MIN` 和 `INT_MIN / -1` 在 32 位 `int` 平台上均报溢出。
- `write` 向调用方的输出流写十进制数和换行。正常结束返回 0。遇到首个错误返回 1，保留此前输出，跳过余下指令。标准错误流记录从 1 开始的指令序号、操作和原因，例如 `运行时错误 (TAC #2, /): 除零`。四元式没有源码位置，运行时错误沿用解释器的独立通道，不新增编译期错误码。
- 本阶段只接受上面的顺序指令以及减法、除法和 `neg`。未知操作、错误的字段组合和输出失败也会中止。关系运算与跳转执行留给 #17，CLI 接入留给 #18。

## 验证

[test_interp.cpp](../tests/unit/test_interp.cpp) 随 `mc_tests` 接入 CTest。联调用例手工构造 AST，依次运行 `mc::check`、`mc::lower`、`mc::interpret`，核对 #4 和 #8 两种四元式以及实际输出。其他用例覆盖多次读写、整数边界、错误定位、失败后停止和多次调用隔离。

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DMC_WERROR=ON
cmake --build build --config Release --parallel 4
ctest --test-dir build -C Release --output-on-failure
```

本次使用 Codex 辅助编写顺序解释器、测试与说明，并执行本地构建、联调及边界验证。
