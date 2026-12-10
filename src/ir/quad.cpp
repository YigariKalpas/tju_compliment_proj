#include "ir/quad.h"

#include <string>

namespace mc {
namespace {

bool is_binary_op(const std::string& op) {
    static const char* const kOps[] = {"+", "-", "*", "/", "<", ">", "<=", ">=", "==", "!=", "&&", "||"};
    for (const char* candidate : kOps) {
        if (op == candidate)
            return true;
    }
    return false;
}

}  // namespace

// TAC 文本格式（唯一真源，黄金文件按此比对）：
//   L1:              label    a1=标号
//   goto L1          goto     a1=标号
//   if t1 goto L1    if       a1=条件, res=标号
//   ifFalse t1 goto L1
//   read n           read     res=变量
//   write t1         write    a1=值
//   t1 = a           =        a1=值
//   t1 = -a          neg      a1=值
//   t1 = a + b       二元     a1 op a2
std::string format(const Quad& quad) {
    if (quad.op == "label") {
        const std::string& name = quad.a1.empty() ? quad.res : quad.a1;
        return name + ":";
    }
    if (quad.op == "goto")
        return "goto " + quad.a1;
    if (quad.op == "if")
        return "if " + quad.a1 + " goto " + quad.res;
    if (quad.op == "ifFalse")
        return "ifFalse " + quad.a1 + " goto " + quad.res;
    if (quad.op == "read")
        return "read " + quad.res;
    if (quad.op == "write")
        return "write " + quad.a1;
    if (quad.op == "=")
        return quad.res + " = " + quad.a1;
    if (quad.op == "neg")
        return quad.res + " = -" + quad.a1;
    if (is_binary_op(quad.op)) {
        return quad.res + " = " + quad.a1 + " " + quad.op + " " + quad.a2;
    }
    // 未登记的 op 不静默丢弃：用可读的兜底形式暴露出来，便于发现拼错。
    return quad.res + " = " + quad.op + "(" + quad.a1 + ", " + quad.a2 + ")";
}

}  // namespace mc
