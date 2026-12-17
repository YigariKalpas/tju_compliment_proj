// Each executable links one freshly generated lexer table and the real parser/IR.
#include <iostream>
#include <sstream>
#include <string>

#include "front/parser.h"
#include "front/scanner.h"
#include "front/sema.h"
#include "ir/interp.h"
#include "ir/tac.h"

namespace {
bool run(const std::string& source, mc::TokenKind kind, const std::string& spelling,
         const std::string& operation, const std::string& expected, bool execute = true) {
    mc::DiagnosticSink diags;
    auto scanner = mc::make_scanner(source, diags);
    bool saw_operator = false;
    for (auto token = scanner->next(); token.kind != mc::TokenKind::Eof; token = scanner->next()) {
        if (token.kind != kind)
            continue;
        saw_operator = token.lexeme == spelling && mc::to_string(kind) == operation &&
                       mc::format(token) ==
                           std::to_string(token.line) + ":" + std::to_string(token.col) + " " + operation;
    }
    if (!saw_operator || diags.hasErrors()) {
        std::cerr << "scanner spelling/kind/display mismatch\n";
        return false;
    }
    mc::AstArena arena;
    const auto parsed = mc::parse(source, diags, arena);
    if (!parsed.ok || !parsed.root || parsed.root->kids.size() != 1 ||
        parsed.root->kids[0]->kind != mc::NodeKind::Write || parsed.root->kids[0]->kids.size() != 1) {
        std::cerr << "parse failed\n";
        return false;
    }
    const auto* expression = parsed.root->kids[0]->kids[0];
    const auto expected_kind = spelling == "+" ? mc::NodeKind::Unary : mc::NodeKind::Binary;
    if (!expression || expression->kind != expected_kind || expression->name != operation) {
        std::cerr << "AST expected " << operation << ", actual " << (expression ? expression->name : "null")
                  << '\n';
        return false;
    }
    mc::check(*parsed.root, diags);
    if (diags.hasErrors())
        return false;
    const auto tac = mc::lower(*parsed.root, diags);
    if (diags.hasErrors()) {
        for (const auto& d : diags.all())
            std::cerr << d.format() << '\n';
        return false;
    }
    if (kind == mc::TokenKind::Eq && mc::format(tac) != "t1 = 1 == 1\nwrite t1\n") {
        std::cerr << "equality TAC mismatch: " << mc::format(tac);
        return false;
    }
    if (!execute) {
        // develop's sequential interpreter does not implement comparisons yet (#17).
        std::cout << source << " -> Binary == -> " << mc::format(tac);
        return true;
    }
    std::istringstream input;
    std::ostringstream output;
    if (mc::interpret(tac, input, output) != 0 || output.str() != expected) {
        std::cerr << "execution expected " << expected << ", actual " << output.str();
        return false;
    }
    std::cout << source << " -> " << mc::to_string(expression->kind) << ' ' << expression->name << " -> "
              << output.str();
    return true;
}
}  // namespace

int main(int argc, char** argv) {
    if (argc != 2)
        return 2;
    const std::string mode = argv[1];
    if (mode == "eq")
        return run("write(1=1);", mc::TokenKind::Eq, "=", "==", "1\n", false) ? 0 : 1;
    if (mode == "eq-execute")
        return run("write(1=1);", mc::TokenKind::Eq, "=", "==", "1\n") ? 0 : 1;
    if (mode == "swap") {
        const bool binary = run("write(7-2);", mc::TokenKind::Plus, "-", "+", "9\n");
        const bool unary = run("write(+2);", mc::TokenKind::Minus, "+", "-", "-2\n");
        return binary && unary ? 0 : 1;
    }
    return 2;
}
