#include "ir/optimize.h"

#include <algorithm>
#include <map>
#include <optional>
#include <set>
#include <stdexcept>
#include <tuple>
#include <utility>

#include "ir/arithmetic.h"

namespace mc {
namespace {
using Code = std::vector<Quad>;

bool conditional(const Quad& q) {
    return q.op == "if" || q.op == "ifFalse";
}

bool boundary(const Quad& q) {
    return q.op == "label" || q.op == "goto" || conditional(q);
}

std::optional<int> literal(const std::string& s) {
    if (s.empty() || (s[0] != '-' && (s[0] < '0' || s[0] > '9')))
        return std::nullopt;
    try {
        return arithmetic::parseInt(s);
    } catch (const std::runtime_error&) {
        return std::nullopt;
    }
}

// 只在直线代码内传播常量、复用计算结果。每次写变量都更新版本，
// 因此 read(x) 或 x = ... 之后的 x + 1 不会命中旧表达式。
struct Block {
    std::map<std::string, std::string> known;
    std::map<std::string, std::size_t> version;
    using Key = std::tuple<std::string, std::string, std::size_t, std::string, std::size_t>;
    std::map<Key, std::string> expressions;

    void substitute(std::string& operand) const {
        auto it = known.find(operand);
        if (it != known.end())
            operand = it->second;
    }

    void visit(Quad& q) {
        substitute(q.a1);
        substitute(q.a2);
        if (q.op == "write" || conditional(q))
            return;
        ++version[q.res];
        known.erase(q.res);
        if (q.op == "read")
            return;
        const auto left = literal(q.a1);
        if (q.op == "=") {
            if (left)
                known[q.res] = q.a1;
            return;
        }

        // lower 为每个算术或比较运算分配新的临时量，块内不会重写。
        const auto right = q.op == "neg" ? std::optional<int>(0) : literal(q.a2);
        if (left && right) {
            try {
                auto value = std::to_string(arithmetic::compute(q.op, *left, *right));
                known[q.res] = value;
                q = {"=", value, "", q.res};
            } catch (const std::runtime_error&) {
                // 保留原指令。只有真正执行到这里时才能报告除零、溢出。
            }
            return;
        }
        Key key{q.op, q.a1, version[q.a1], q.a2, version[q.a2]};
        auto [it, fresh] = expressions.emplace(key, q.res);
        if (!fresh) {
            known[q.res] = it->second;
            q = {"=", it->second, "", q.res};
        }
    }
};

void simplify(Code& code) {
    Block block;
    Code result;
    for (auto& q : code) {
        if (q.op != "label" && q.op != "goto")
            block.visit(q);
        if (boundary(q))
            block = {};
        if (conditional(q)) {
            if (auto value = literal(q.a1)) {
                if ((*value != 0) != (q.op == "if"))
                    continue;  // 条件恒定且不跳转
                q = {"goto", q.res, "", ""};
            }
        }
        result.push_back(std::move(q));
    }
    code = std::move(result);
}

// 从入口沿顺序边和跳转边遍历，循环中的回边只访问一次。
void removeUnreachable(Code& code) {
    std::map<std::string, std::size_t> labels;
    for (std::size_t i = 0; i < code.size(); ++i)
        if (code[i].op == "label")
            labels[code[i].a1] = i;
    std::vector<bool> seen(code.size());
    std::vector<std::size_t> work{0};
    while (!work.empty()) {
        auto i = work.back();
        work.pop_back();
        if (i == code.size() || seen[i])
            continue;
        seen[i] = true;
        const auto& q = code[i];
        if (q.op == "goto") {
            work.push_back(labels.at(q.a1));
        } else {
            work.push_back(i + 1);
            if (conditional(q))
                work.push_back(labels.at(q.res));
        }
    }
    Code result;
    for (std::size_t i = 0; i < code.size(); ++i)
        if (seen[i])
            result.push_back(std::move(code[i]));
    code = std::move(result);
}

// 从后向前找无用赋值。跨块仅删除全程无人读取的结果；
// 不删除可能触发未初始化读取、溢出、除零的计算和任何输入输出。
void removeDeadStores(Code& code) {
    std::map<std::string, std::size_t> uses;
    for (const auto& q : code) {
        ++uses[q.a1];
        ++uses[q.a2];
    }
    std::set<std::string> overwritten;
    std::set<std::string> defined;
    std::vector<bool> safe(code.size());
    for (std::size_t i = 0; i < code.size(); ++i) {
        const auto& q = code[i];
        if (boundary(q)) {
            defined.clear();
        } else if (!q.res.empty()) {
            safe[i] = q.op == "=" && (literal(q.a1) || defined.count(q.a1));
            defined.insert(q.res);
        }
    }
    Code result;
    for (std::size_t i = code.size(); i-- > 0;) {
        auto& q = code[i];
        if (boundary(q)) {
            overwritten.clear();
        } else if (!q.res.empty()) {
            if (safe[i] && (uses[q.res] == 0 || overwritten.count(q.res))) {
                --uses[q.a1];
                continue;
            }
            overwritten.insert(q.res);
        }
        overwritten.erase(q.a1);
        overwritten.erase(q.a2);
        result.push_back(std::move(q));
    }
    std::reverse(result.begin(), result.end());
    code = std::move(result);
}
}  // namespace

TacProgram optimize(TacProgram program) {
    simplify(program.quads);
    removeUnreachable(program.quads);
    removeDeadStores(program.quads);
    return program;
}
}  // namespace mc
