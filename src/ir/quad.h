// 中间代码契约（README §6）：三地址四元式。
// 约定：t1/t2...（临时量）与 L1/L2...（标号）与用户标识符分命名空间，用户不能声明同名变量。
#pragma once

#include <string>

namespace mc {

struct Quad {
    std::string op;   // "+" "-" "*" "/" "<" ">" "<=" ">=" "==" "!=" "&&" "||" "="
                      // "read" "write" "label" "goto" "if" "ifFalse" "neg"(一元负号)
    std::string a1;   // 第一个操作数；无则为空
    std::string a2;   // 第二个操作数；无则为空
    std::string res;  // 结果/目标标号
};

// 文本格式（见 quad.cpp 顶部注释，黄金文件的 .expected.tac 按此比对）。
std::string format(const Quad& quad);

}  // namespace mc
