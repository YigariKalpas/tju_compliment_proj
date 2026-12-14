#include "front/sema.h"

#include <cstdint>
#include <limits>
#include <optional>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace mc {
namespace {

struct Symbol {
    std::string name;
    int line = 0;
    int col = 0;
    bool initialized = false;
    bool used = false;
};

std::optional<std::int64_t> checkedNeg(std::int64_t val) {
    if (val == std::numeric_limits<std::int64_t>::min())
        return std::nullopt;
    return -val;
}

std::optional<std::int64_t> checkedAdd(std::int64_t lhs, std::int64_t rhs) {
    constexpr auto kMax = std::numeric_limits<std::int64_t>::max();
    constexpr auto kMin = std::numeric_limits<std::int64_t>::min();
    if (rhs > 0 && lhs > kMax - rhs)
        return std::nullopt;
    if (rhs < 0 && lhs < kMin - rhs)
        return std::nullopt;
    return lhs + rhs;
}

std::optional<std::int64_t> checkedSub(std::int64_t lhs, std::int64_t rhs) {
    constexpr auto kMax = std::numeric_limits<std::int64_t>::max();
    constexpr auto kMin = std::numeric_limits<std::int64_t>::min();
    if (rhs < 0 && lhs > kMax + rhs)
        return std::nullopt;
    if (rhs > 0 && lhs < kMin + rhs)
        return std::nullopt;
    return lhs - rhs;
}

std::optional<std::int64_t> checkedMul(std::int64_t lhs, std::int64_t rhs) {
    if (lhs == 0 || rhs == 0)
        return 0;
    constexpr auto kMax = std::numeric_limits<std::int64_t>::max();
    constexpr auto kMin = std::numeric_limits<std::int64_t>::min();
    const std::uint64_t absL =
        lhs < 0 ? (0ULL - static_cast<std::uint64_t>(lhs)) : static_cast<std::uint64_t>(lhs);
    const std::uint64_t absR =
        rhs < 0 ? (0ULL - static_cast<std::uint64_t>(rhs)) : static_cast<std::uint64_t>(rhs);
    const bool negative = (lhs < 0) != (rhs < 0);
    const std::uint64_t limit =
        negative ? (static_cast<std::uint64_t>(kMax) + 1ULL) : static_cast<std::uint64_t>(kMax);
    if (absL > limit / absR)
        return std::nullopt;
    const std::uint64_t prod = absL * absR;
    if (negative) {
        if (prod == static_cast<std::uint64_t>(kMax) + 1ULL)
            return kMin;
        return -static_cast<std::int64_t>(prod);
    }
    return static_cast<std::int64_t>(prod);
}

std::optional<std::int64_t> checkedDiv(std::int64_t lhs, std::int64_t rhs) {
    if (rhs == 0)
        return std::nullopt;
    if (lhs == std::numeric_limits<std::int64_t>::min() && rhs == -1)
        return std::nullopt;
    return lhs / rhs;
}

// 仅用于 W2002（常量除零）的轻量常量求值；遇到变量、溢出或除零返回 nullopt。
std::optional<std::int64_t> tryEvalConst(const AstNode& node) {
    switch (node.kind) {
    case NodeKind::IntLit: {
        if (node.name.empty())
            return std::nullopt;
        constexpr auto kMax = std::numeric_limits<std::int64_t>::max();
        std::int64_t val = 0;
        for (char ch : node.name) {
            if (ch < '0' || ch > '9')
                return std::nullopt;
            const std::int64_t digit = ch - '0';
            if (val > (kMax - digit) / 10)
                return std::nullopt;
            val = val * 10 + digit;
        }
        return val;
    }
    case NodeKind::Unary: {
        if (node.name != "-" || node.kids.size() != 1 || node.kids[0] == nullptr)
            return std::nullopt;
        auto inner = tryEvalConst(*node.kids[0]);
        if (!inner)
            return std::nullopt;
        return checkedNeg(*inner);
    }
    case NodeKind::Binary: {
        if (node.kids.size() != 2 || node.kids[0] == nullptr || node.kids[1] == nullptr)
            return std::nullopt;
        auto lhs = tryEvalConst(*node.kids[0]);
        auto rhs = tryEvalConst(*node.kids[1]);
        if (!lhs || !rhs)
            return std::nullopt;
        if (node.name == "+")
            return checkedAdd(*lhs, *rhs);
        if (node.name == "-")
            return checkedSub(*lhs, *rhs);
        if (node.name == "*")
            return checkedMul(*lhs, *rhs);
        if (node.name == "/")
            return checkedDiv(*lhs, *rhs);
        return std::nullopt;
    }
    default:
        return std::nullopt;
    }
}

class SemanticChecker {
public:
    explicit SemanticChecker(DiagnosticSink& diags) : diags_(diags) {}

    void run(const AstNode& root) {
        if (root.kind == NodeKind::Program) {
            for (const AstNode* stmt : root.kids) {
                if (stmt != nullptr)
                    checkStmt(*stmt);
            }
        } else {
            checkStmt(root);
        }

        // W2003：文件末尾按声明顺序汇总未使用的变量。
        for (const std::string& name : declOrder_) {
            const Symbol& sym = symbols_.at(name);
            if (!sym.used) {
                diags_.warning(codes::kUnusedVariable, "变量 '" + sym.name + "' 声明后未使用", sym.line,
                               sym.col);
            }
        }
    }

private:
    void reportUndeclaredOnce(const std::string& name, int line, int col) {
        if (reportedUndeclared_.insert(name).second) {
            diags_.error(codes::kUndeclared, "使用未声明的标识符 '" + name + "'", line, col);
        }
    }

    std::unordered_map<std::string, bool> snapshotInit() const {
        std::unordered_map<std::string, bool> snap;
        snap.reserve(symbols_.size());
        for (const auto& kv : symbols_)
            snap.emplace(kv.first, kv.second.initialized);
        return snap;
    }

    void restoreInit(const std::unordered_map<std::string, bool>& snap) {
        for (const auto& kv : snap) {
            auto it = symbols_.find(kv.first);
            if (it != symbols_.end())
                it->second.initialized = kv.second;
        }
    }

    void checkStmt(const AstNode& node) {
        switch (node.kind) {
        case NodeKind::Program:
        case NodeKind::Block:
            // mini-C 文法不支持块作用域，Block 内声明登记到同一全局符号表。
            for (const AstNode* child : node.kids) {
                if (child != nullptr)
                    checkStmt(*child);
            }
            return;

        case NodeKind::VarDecl: {
            const bool hasInit = !node.kids.empty() && node.kids[0] != nullptr;
            if (hasInit)
                checkExpr(*node.kids[0]);

            auto it = symbols_.find(node.name);
            if (it != symbols_.end()) {
                diags_.error(codes::kRedefinition,
                             "重复定义变量 '" + node.name + "'（首次定义在第 " +
                                 std::to_string(it->second.line) + " 行第 " + std::to_string(it->second.col) +
                                 " 列）",
                             node.line, node.col);
                return;
            }
            symbols_.emplace(node.name, Symbol{node.name, node.line, node.col, hasInit, false});
            declOrder_.push_back(node.name);
            return;
        }

        case NodeKind::Assign: {
            if (node.kids.size() >= 2 && node.kids[1] != nullptr)
                checkExpr(*node.kids[1]);

            if (node.kids.empty() || node.kids[0] == nullptr)
                return;
            const AstNode& lhs = *node.kids[0];
            if (lhs.kind != NodeKind::Ident)
                return;

            auto it = symbols_.find(lhs.name);
            if (it == symbols_.end()) {
                reportUndeclaredOnce(lhs.name, lhs.line, lhs.col);
                return;
            }
            it->second.initialized = true;
            return;
        }

        case NodeKind::Read: {
            if (node.kids.empty() || node.kids[0] == nullptr) {
                diags_.error(codes::kReadNotIdent, "read 的参数必须是标识符", node.line, node.col);
                return;
            }
            const AstNode& arg = *node.kids[0];
            if (arg.kind != NodeKind::Ident) {
                const int errLine = arg.line > 0 ? arg.line : node.line;
                const int errCol = arg.col > 0 ? arg.col : node.col;
                diags_.error(codes::kReadNotIdent, "read 的参数必须是标识符", errLine, errCol);
                return;
            }
            auto it = symbols_.find(arg.name);
            if (it == symbols_.end()) {
                reportUndeclaredOnce(arg.name, arg.line, arg.col);
                return;
            }
            it->second.initialized = true;
            return;
        }

        case NodeKind::Write:
            if (!node.kids.empty() && node.kids[0] != nullptr)
                checkExpr(*node.kids[0]);
            return;

        case NodeKind::If: {
            if (!node.kids.empty() && node.kids[0] != nullptr)
                checkExpr(*node.kids[0]);

            auto before = snapshotInit();
            if (node.kids.size() >= 2 && node.kids[1] != nullptr)
                checkStmt(*node.kids[1]);
            auto afterThen = snapshotInit();

            restoreInit(before);
            if (node.kids.size() >= 3 && node.kids[2] != nullptr)
                checkStmt(*node.kids[2]);
            auto afterElse = snapshotInit();

            // W2001 仅在必然未赋值时报告：任一分支可能赋值即视为不再“必然未赋值”。
            for (auto& kv : symbols_) {
                const bool inThen = afterThen.count(kv.first) ? afterThen[kv.first] : false;
                const bool inElse = afterElse.count(kv.first) ? afterElse[kv.first] : false;
                kv.second.initialized = kv.second.initialized || inThen || inElse;
            }
            return;
        }

        case NodeKind::While: {
            if (!node.kids.empty() && node.kids[0] != nullptr)
                checkExpr(*node.kids[0]);

            auto before = snapshotInit();
            if (node.kids.size() >= 2 && node.kids[1] != nullptr)
                checkStmt(*node.kids[1]);
            auto afterBody = snapshotInit();

            for (auto& kv : symbols_) {
                const bool inBefore = before.count(kv.first) ? before[kv.first] : false;
                const bool inBody = afterBody.count(kv.first) ? afterBody[kv.first] : false;
                kv.second.initialized = inBefore || inBody;
            }
            return;
        }

        case NodeKind::Binary:
        case NodeKind::Unary:
        case NodeKind::Ident:
        case NodeKind::IntLit:
            checkExpr(node);
            return;
        }
    }

    void checkExpr(const AstNode& node) {
        switch (node.kind) {
        case NodeKind::Ident: {
            auto it = symbols_.find(node.name);
            if (it == symbols_.end()) {
                reportUndeclaredOnce(node.name, node.line, node.col);
                return;
            }
            it->second.used = true;
            if (!it->second.initialized && reportedUninitialized_.insert(node.name).second) {
                diags_.warning(codes::kUseBeforeAssign, "变量 '" + node.name + "' 在赋值前被使用", node.line,
                               node.col);
            }
            return;
        }

        case NodeKind::IntLit:
            return;

        case NodeKind::Unary:
            if (!node.kids.empty() && node.kids[0] != nullptr)
                checkExpr(*node.kids[0]);
            return;

        case NodeKind::Binary:
            if (node.kids.size() >= 1 && node.kids[0] != nullptr)
                checkExpr(*node.kids[0]);
            if (node.kids.size() >= 2 && node.kids[1] != nullptr) {
                checkExpr(*node.kids[1]);
                if (node.name == "/") {
                    auto divisor = tryEvalConst(*node.kids[1]);
                    if (divisor.has_value() && *divisor == 0) {
                        diags_.warning(codes::kDivideByZero, "检测到常量除零", node.line, node.col);
                    }
                }
            }
            return;

        case NodeKind::Program:
        case NodeKind::Block:
        case NodeKind::VarDecl:
        case NodeKind::Assign:
        case NodeKind::If:
        case NodeKind::While:
        case NodeKind::Read:
        case NodeKind::Write:
            return;
        }
    }

    DiagnosticSink& diags_;
    std::unordered_map<std::string, Symbol> symbols_;
    std::vector<std::string> declOrder_;
    std::unordered_set<std::string> reportedUndeclared_;
    std::unordered_set<std::string> reportedUninitialized_;
};

}  // namespace

void check(const AstNode& root, DiagnosticSink& diags) {
    SemanticChecker checker(diags);
    checker.run(root);
}

}  // namespace mc
