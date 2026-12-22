// 词法生成器自动机图导出接口（A 线 #12）。
// 从与 generate() 相同的真实规则 → RE → NFA → DFA → 最小化 DFA 结构导出 DOT 与状态数。
#pragma once

#include <optional>
#include <string>

#include "common/diagnostic.h"

namespace mc::lexgen {

struct AutomataGraphs {
    int nfaStates = 0;
    int dfaStates = 0;
    int minStates = 0;
    std::string nfaDot;
    std::string dfaDot;
    std::string minDot;
};

// 读取规则文件并按生成器同一路径构造三个自动机；规则文件/正则错误写 E9001 并返回 nullopt。
// 不写 gen/，也不改变生成的扫描器表。
std::optional<AutomataGraphs> build_automata_graphs(const std::string& specPath, DiagnosticSink& diags);

// 将 nfa.dot / dfa.dot / min.dot 写入已存在的 outDir；写出失败写 E9001 并返回 false。
// graphs 非空时返回实际用于导出的图与状态数，便于调用方打印或做一致性检查。
bool write_automata_graphs(const std::string& specPath, const std::string& outDir, DiagnosticSink& diags,
                           AutomataGraphs* graphs = nullptr);

}  // namespace mc::lexgen
