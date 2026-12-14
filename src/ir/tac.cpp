#include "ir/tac.h"

#include <cstddef>
#include <string>
#include <vector>

namespace mc {
namespace {

bool isAsciiDigit(char ch) {
    return ch >= '0' && ch <= '9';
}

// 约定（quad.h）：t1/t2...（临时量）与 L1/L2...（标号）与用户标识符分命名空间。
bool isReservedTacName(const std::string& name) {
    if (name.size() < 2)
        return false;
    if (name[0] != 't' && name[0] != 'L')
        return false;
    for (std::size_t i = 1; i < name.size(); ++i) {
        if (!isAsciiDigit(name[i]))
            return false;
    }
    return true;
}

bool isUnsignedDecimal(const std::string& text) {
    if (text.empty())
        return false;
    for (char ch : text) {
        if (!isAsciiDigit(ch))
            return false;
    }
    return true;
}

bool isValueBinaryOp(const std::string& op) {
    return op == "+" || op == "-" || op == "*" || op == "/" || op == "<" || op == ">" || op == "<=" ||
           op == ">=" || op == "==" || op == "!=";
}

bool isLogicalBinaryOp(const std::string& op) {
    return op == "&&" || op == "||";
}

bool isLogicalNode(const AstNode& node) {
    return node.kind == NodeKind::Binary && isLogicalBinaryOp(node.name);
}

using PatchList = std::vector<std::size_t>;

struct BoolPatches {
    PatchList trueList;
    PatchList falseList;
};

PatchList makeList(std::size_t quadIdx) {
    return PatchList{quadIdx};
}

PatchList mergeLists(PatchList lhs, const PatchList& rhs) {
    lhs.insert(lhs.end(), rhs.begin(), rhs.end());
    return lhs;
}

class TacLowerer {
public:
    explicit TacLowerer(DiagnosticSink& diags) : diags_(diags) {}

    TacProgram run(const AstNode& root) {
        if (!checkLocation(root, "Program 根节点"))
            return {};
        if (root.kind != NodeKind::Program) {
            fail(root, std::string("TAC 翻译期望根节点为 Program，实际得到 ") + to_string(root.kind));
            return {};
        }

        for (const AstNode* stmt : root.kids) {
            if (stmt == nullptr) {
                fail(root, "Program 语句列表包含空节点");
                continue;
            }
            lowerStmt(*stmt);
        }

        if (failed_)
            return {};
        return std::move(program_);
    }

private:
    std::string nextTemp() { return "t" + std::to_string(++tempCount_); }

    std::string nextLabel() { return "L" + std::to_string(++labelCount_); }

    std::size_t emit(std::string op, std::string a1, std::string a2, std::string res) {
        const std::size_t idx = program_.quads.size();
        program_.quads.push_back(Quad{std::move(op), std::move(a1), std::move(a2), std::move(res)});
        return idx;
    }

    std::string emitLabel() {
        std::string label = nextLabel();
        emit("label", label, "", "");
        return label;
    }

    void backpatch(const PatchList& list, const std::string& label) {
        for (std::size_t idx : list) {
            Quad& quad = program_.quads[idx];
            if (quad.op == "goto") {
                quad.a1 = label;
            } else {
                quad.res = label;
            }
        }
    }

    void fail(const AstNode& node, std::string msg, const char* code = codes::kTacLowering) {
        failed_ = true;
        diags_.error(code, std::move(msg), node.line, node.col);
    }

    bool checkLocation(const AstNode& node, const char* context) {
        if (has_location(node))
            return true;
        fail(node, std::string(context) + "缺少有效的 1 基行列位置");
        return false;
    }

    bool checkUserIdentifier(const AstNode& node, const std::string& name, const char* context) {
        if (name.empty()) {
            fail(node, std::string(context) + "标识符名称为空");
            return false;
        }
        if (isReservedTacName(name)) {
            fail(node, std::string(context) + "标识符 '" + name + "' 与 TAC 保留命名空间（tN/LN）冲突");
            return false;
        }
        return true;
    }

    void lowerStmt(const AstNode& node) {
        if (!checkLocation(node, to_string(node.kind)))
            return;

        switch (node.kind) {
        case NodeKind::Block:
            for (const AstNode* child : node.kids) {
                if (child == nullptr) {
                    fail(node, "Block 语句列表包含空节点");
                    continue;
                }
                lowerStmt(*child);
            }
            return;

        case NodeKind::VarDecl: {
            if (!checkUserIdentifier(node, node.name, "VarDecl "))
                return;
            if (node.kids.size() != 1) {
                fail(node, "VarDecl 按 AST 约定必须固定包含 1 个子节点（无初值时为 nullptr）");
                return;
            }
            if (node.kids[0] == nullptr)
                return;
            std::string initVal = lowerExpr(*node.kids[0]);
            if (!failed_)
                emit("=", std::move(initVal), "", node.name);
            return;
        }

        case NodeKind::Assign: {
            if (node.kids.size() != 2 || node.kids[0] == nullptr || node.kids[1] == nullptr) {
                fail(node, "Assign 节点必须包含 2 个非空子节点（左值与右值表达式）");
                return;
            }
            const AstNode& lhs = *node.kids[0];
            if (!checkLocation(lhs, "Assign 左值"))
                return;
            if (lhs.kind != NodeKind::Ident) {
                fail(lhs, std::string("Assign 左值必须为 Ident，实际得到 ") + to_string(lhs.kind));
                return;
            }
            if (!checkUserIdentifier(lhs, lhs.name, "Assign 左值"))
                return;
            if (!lhs.kids.empty()) {
                fail(lhs, "Assign 左值 Ident 不允许包含子节点");
                return;
            }

            std::string rhsVal = lowerExpr(*node.kids[1]);
            if (!failed_)
                emit("=", std::move(rhsVal), "", lhs.name);
            return;
        }

        case NodeKind::Read: {
            if (node.kids.size() != 1 || node.kids[0] == nullptr) {
                fail(node, "Read 节点必须包含 1 个非空子节点");
                return;
            }
            const AstNode& arg = *node.kids[0];
            if (!checkLocation(arg, "Read 参数"))
                return;
            if (arg.kind != NodeKind::Ident) {
                fail(arg, "read 参数必须为标识符", codes::kReadNotIdent);
                return;
            }
            if (!checkUserIdentifier(arg, arg.name, "Read 参数"))
                return;
            if (!arg.kids.empty()) {
                fail(arg, "Read 参数 Ident 不允许包含子节点");
                return;
            }
            emit("read", "", "", arg.name);
            return;
        }

        case NodeKind::Write: {
            if (node.kids.size() != 1 || node.kids[0] == nullptr) {
                fail(node, "Write 节点必须包含 1 个非空子节点");
                return;
            }
            std::string val = lowerExpr(*node.kids[0]);
            if (!failed_)
                emit("write", std::move(val), "", "");
            return;
        }

        case NodeKind::If: {
            if (node.kids.size() != 3 || node.kids[0] == nullptr || node.kids[1] == nullptr) {
                fail(node, "If 按 AST 约定必须固定包含 3 个子节点（条件、then、可选 else）");
                return;
            }
            const AstNode& condNode = *node.kids[0];
            const AstNode& thenNode = *node.kids[1];
            const AstNode* elseNode = node.kids[2];

            PatchList falseList;
            if (isLogicalNode(condNode)) {
                BoolPatches bp = lowerCond(condNode);
                if (failed_)
                    return;
                std::string thenLabel = emitLabel();
                backpatch(bp.trueList, thenLabel);
                falseList = std::move(bp.falseList);
            } else {
                std::string condVal = lowerExpr(condNode);
                if (failed_)
                    return;
                falseList = makeList(emit("ifFalse", std::move(condVal), "", ""));
            }

            lowerStmt(thenNode);
            if (failed_)
                return;

            if (elseNode != nullptr) {
                PatchList endList = makeList(emit("goto", "", "", ""));
                std::string elseLabel = emitLabel();
                backpatch(falseList, elseLabel);
                lowerStmt(*elseNode);
                if (failed_)
                    return;
                std::string endLabel = emitLabel();
                backpatch(endList, endLabel);
            } else {
                std::string endLabel = emitLabel();
                backpatch(falseList, endLabel);
            }
            return;
        }

        case NodeKind::While: {
            if (node.kids.size() != 2 || node.kids[0] == nullptr || node.kids[1] == nullptr) {
                fail(node, "While 节点必须包含 2 个非空子节点（条件与循环体）");
                return;
            }
            const AstNode& condNode = *node.kids[0];
            const AstNode& bodyNode = *node.kids[1];

            std::string loopStart = emitLabel();

            PatchList falseList;
            if (isLogicalNode(condNode)) {
                BoolPatches bp = lowerCond(condNode);
                if (failed_)
                    return;
                std::string bodyLabel = emitLabel();
                backpatch(bp.trueList, bodyLabel);
                falseList = std::move(bp.falseList);
            } else {
                std::string condVal = lowerExpr(condNode);
                if (failed_)
                    return;
                falseList = makeList(emit("ifFalse", std::move(condVal), "", ""));
            }

            lowerStmt(bodyNode);
            if (failed_)
                return;

            emit("goto", loopStart, "", "");
            std::string loopEnd = emitLabel();
            backpatch(falseList, loopEnd);
            return;
        }

        case NodeKind::Program:
        case NodeKind::Binary:
        case NodeKind::Unary:
        case NodeKind::Ident:
        case NodeKind::IntLit:
            fail(node, std::string("语句位置出现非法的节点类型: ") + to_string(node.kind));
            return;
        }
    }

    // 布尔条件短路回填：返回真出口链与假出口链，由调用方按目标标号统一回填。
    BoolPatches lowerCond(const AstNode& node) {
        if (!checkLocation(node, to_string(node.kind)))
            return {};

        if (node.kind == NodeKind::Binary && isLogicalBinaryOp(node.name)) {
            if (node.kids.size() != 2 || node.kids[0] == nullptr || node.kids[1] == nullptr) {
                fail(node, "Binary 节点必须包含 2 个非空操作数");
                return {};
            }
            if (node.name == "&&") {
                BoolPatches left = lowerCond(*node.kids[0]);
                if (failed_)
                    return {};
                std::string rhsLabel = emitLabel();
                backpatch(left.trueList, rhsLabel);
                BoolPatches right = lowerCond(*node.kids[1]);
                if (failed_)
                    return {};
                return BoolPatches{std::move(right.trueList),
                                   mergeLists(std::move(left.falseList), right.falseList)};
            }
            // "||"
            BoolPatches left = lowerCond(*node.kids[0]);
            if (failed_)
                return {};
            std::string rhsLabel = emitLabel();
            backpatch(left.falseList, rhsLabel);
            BoolPatches right = lowerCond(*node.kids[1]);
            if (failed_)
                return {};
            return BoolPatches{mergeLists(std::move(left.trueList), right.trueList),
                               std::move(right.falseList)};
        }

        std::string val = lowerExpr(node);
        if (failed_)
            return {};
        std::size_t trueJump = emit("if", std::move(val), "", "");
        std::size_t falseJump = emit("goto", "", "", "");
        return BoolPatches{makeList(trueJump), makeList(falseJump)};
    }

    std::string lowerExpr(const AstNode& node) {
        if (!checkLocation(node, to_string(node.kind)))
            return {};

        switch (node.kind) {
        case NodeKind::IntLit:
            if (!node.kids.empty()) {
                fail(node, "IntLit 不允许包含子节点");
                return {};
            }
            if (!isUnsignedDecimal(node.name)) {
                fail(node, "IntLit 数值原文非法: '" + node.name + "'");
                return {};
            }
            return node.name;

        case NodeKind::Ident:
            if (!node.kids.empty()) {
                fail(node, "Ident 不允许包含子节点");
                return {};
            }
            if (!checkUserIdentifier(node, node.name, "表达式"))
                return {};
            return node.name;

        case NodeKind::Unary: {
            if (node.kids.size() != 1 || node.kids[0] == nullptr) {
                fail(node, "Unary 节点必须包含 1 个非空操作数");
                return {};
            }
            if (node.name != "-") {
                fail(node, "不支持的一元运算符: '" + node.name + "'");
                return {};
            }
            std::string operand = lowerExpr(*node.kids[0]);
            if (failed_)
                return {};
            std::string temp = nextTemp();
            emit("neg", std::move(operand), "", temp);
            return temp;
        }

        case NodeKind::Binary: {
            if (node.kids.size() != 2 || node.kids[0] == nullptr || node.kids[1] == nullptr) {
                fail(node, "Binary 节点必须包含 2 个非空操作数");
                return {};
            }
            if (isLogicalBinaryOp(node.name)) {
                // 值上下文中的 && / || 同样使用短路回填并物化为 0/1，确保跳过右侧副作用/除零。
                BoolPatches bp = lowerCond(node);
                if (failed_)
                    return {};
                std::string temp = nextTemp();
                std::string trueLabel = emitLabel();
                backpatch(bp.trueList, trueLabel);
                emit("=", "1", "", temp);
                PatchList endList = makeList(emit("goto", "", "", ""));
                std::string falseLabel = emitLabel();
                backpatch(bp.falseList, falseLabel);
                emit("=", "0", "", temp);
                std::string endLabel = emitLabel();
                backpatch(endList, endLabel);
                return temp;
            }
            if (!isValueBinaryOp(node.name)) {
                fail(node, "不支持的二元运算符: '" + node.name + "'");
                return {};
            }
            std::string lhs = lowerExpr(*node.kids[0]);
            std::string rhs = lowerExpr(*node.kids[1]);
            if (failed_)
                return {};
            std::string temp = nextTemp();
            emit(node.name, std::move(lhs), std::move(rhs), temp);
            return temp;
        }

        case NodeKind::Program:
        case NodeKind::Block:
        case NodeKind::VarDecl:
        case NodeKind::Assign:
        case NodeKind::If:
        case NodeKind::While:
        case NodeKind::Read:
        case NodeKind::Write:
            fail(node, std::string("表达式位置出现非法的节点类型: ") + to_string(node.kind));
            return {};
        }

        return {};
    }

    DiagnosticSink& diags_;
    TacProgram program_;
    int tempCount_ = 0;
    int labelCount_ = 0;
    bool failed_ = false;
};

}  // namespace

std::string format(const TacProgram& program) {
    std::string out;
    for (const Quad& quad : program.quads) {
        out += format(quad);
        out += '\n';
    }
    return out;
}

TacProgram lower(const AstNode& root, DiagnosticSink& diags) {
    TacLowerer lowerer(diags);
    return lowerer.run(root);
}

}  // namespace mc
