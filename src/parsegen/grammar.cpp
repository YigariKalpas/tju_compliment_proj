#include "parsegen/grammar.h"

#include <filesystem>
#include <fstream>
#include <iterator>
#include <unordered_map>
#include <utility>

namespace mc::parsegen {
namespace {

enum class Kind { Name, Directive, Colon, Pipe, Semi, Empty, Newline, End };
struct Word {
    Kind kind;
    std::string text;
    GrammarLocation location;
};
bool nameStart(char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_';
}
bool namePart(char c) {
    return nameStart(c) || (c >= '0' && c <= '9');
}

class Reader {
public:
    Reader(std::string_view source, DiagnosticSink& diags) : source_(source), diags_(diags) {}

    std::optional<Grammar> run() {
        if (!scan())
            return std::nullopt;
        std::vector<Word> terminals;
        std::vector<Word> nonterminals;
        struct Rule {
            Word lhs;
            std::vector<Word> rhs;
            GrammarLocation location;
        };
        std::vector<Rule> rules;
        std::optional<Word> start;
        bool sawRules = false;
        while (peek().kind != Kind::End) {
            if (peek().kind == Kind::Newline) {
                ++index_;
                continue;
            }
            if (peek().kind == Kind::Directive) {
                const Word directive = take();
                if (sawRules)
                    return error(directive, "声明必须出现在产生式之前");
                if (directive.text == "%start") {
                    if (start)
                        return error(directive, "%start 只能声明一次");
                    if (peek().kind != Kind::Name)
                        return error(peek(), "%start 后需要开始符号");
                    start = take();
                } else if (directive.text == "%token") {
                    if (peek().kind != Kind::Name)
                        return error(peek(), "%token 后至少需要一个终结符");
                    while (peek().kind == Kind::Name)
                        terminals.push_back(take());
                } else {
                    return error(directive, "不支持的声明: " + directive.text);
                }
                if (peek().kind != Kind::Newline && peek().kind != Kind::End)
                    return error(peek(), "声明后存在多余内容");
                continue;
            }
            sawRules = true;
            if (peek().kind != Kind::Name)
                return error(peek(), "需要产生式左部");
            Word lhs = take();
            skipLines();
            if (peek().kind != Kind::Colon)
                return error(peek(), "产生式左部后缺少 ':'");
            take();
            nonterminals.push_back(lhs);
            for (;;) {
                skipLines();
                Rule rule{lhs, {}, peek().location};
                bool explicitEmpty = false;
                while (peek().kind == Kind::Name || peek().kind == Kind::Empty ||
                       peek().kind == Kind::Newline) {
                    if (peek().kind == Kind::Newline) {
                        ++index_;
                        continue;
                    }
                    const Word word = take();
                    if (word.kind == Kind::Empty) {
                        if (explicitEmpty || !rule.rhs.empty())
                            return error(word, "/* empty */ 必须单独作为一个候选式");
                        explicitEmpty = true;
                    } else {
                        if (explicitEmpty)
                            return error(word, "空产生式中不能包含其他符号");
                        rule.rhs.push_back(word);
                    }
                }
                if (peek().kind != Kind::Pipe && peek().kind != Kind::Semi)
                    return error(peek(), "产生式需要 '|' 或结束分号 ';'");
                rules.push_back(std::move(rule));
                if (take().kind == Kind::Semi)
                    break;
            }
        }
        if (!start)
            return error(words_.back(), "缺少 %start 开始符号声明");
        Grammar grammar;
        std::unordered_map<std::string, SymbolId> ids;
        for (const Word& word : terminals) {
            if (ids.count(word.text))
                return error(word, "重复声明终结符: " + word.text);
            ids.emplace(word.text, grammar.symbols.size());
            grammar.symbols.push_back({word.text, true, word.location});
        }
        for (const Word& word : nonterminals) {
            const auto it = ids.find(word.text);
            if (it != ids.end()) {
                if (grammar.symbols[it->second].terminal)
                    return error(word, "终结符不能作为产生式左部: " + word.text);
                continue;
            }
            ids.emplace(word.text, grammar.symbols.size());
            grammar.symbols.push_back({word.text, false, word.location});
        }
        const auto startIt = ids.find(start->text);
        if (startIt == ids.end() || grammar.symbols[startIt->second].terminal)
            return error(*start, "开始符号必须是具有产生式的非终结符");
        grammar.start = startIt->second;
        for (const Rule& rule : rules) {
            Production production{ids.at(rule.lhs.text), {}, rule.location, {}};
            for (const Word& word : rule.rhs) {
                const auto it = ids.find(word.text);
                if (it == ids.end())
                    return error(word, "未定义文法符号: " + word.text);
                production.rhs.push_back(it->second);
                production.rhsLocations.push_back(word.location);
            }
            grammar.productions.push_back(std::move(production));
        }
        return grammar;
    }

private:
    const Word& peek() const { return words_[index_]; }
    Word take() { return words_[index_++]; }
    void skipLines() {
        while (peek().kind == Kind::Newline)
            ++index_;
    }
    std::nullopt_t error(const Word& word, const std::string& message) {
        diags_.error(codes::kGeneratorInput, message, word.location.line, word.location.column);
        return std::nullopt;
    }
    bool scan() {
        std::size_t pos = 0;
        GrammarLocation loc;
        // 只在文件开头接受 UTF-8 BOM，不把它计入第一行列号。
        if (source_.substr(0, 3) == "\xEF\xBB\xBF")
            pos = 3;
        auto advance = [&]() {
            const char c = source_[pos++];
            if (c == '\r' || c == '\n') {
                if (c == '\r' && pos < source_.size() && source_[pos] == '\n')
                    ++pos;
                ++loc.line;
                loc.column = 1;
            } else if ((static_cast<unsigned char>(c) & 0xC0) != 0x80) {
                // UTF-8 注释按字符计列；续字节不增加列号。
                ++loc.column;
            }
        };
        while (pos < source_.size()) {
            char c = source_[pos];
            const auto begin = pos;
            const auto location = loc;
            if (c == ' ' || c == '\t') {
                advance();
                continue;
            }
            if (c == '\r' || c == '\n') {
                words_.push_back({Kind::Newline, "", loc});
                advance();
                continue;
            }
            if (c == '#') {
                while (pos < source_.size() && source_[pos] != '\n' && source_[pos] != '\r')
                    advance();
                continue;
            }
            if (source_.substr(pos, 2) == "/*") {
                advance();
                advance();
                const auto contentStart = pos;
                while (pos < source_.size() && source_.substr(pos, 2) != "*/")
                    advance();
                if (pos == source_.size()) {
                    error({Kind::Empty, "", location}, "未闭合的块注释；仅支持 /* empty */ 空产生式标记");
                    return false;
                }
                auto content = source_.substr(contentStart, pos - contentStart);
                const auto first = content.find_first_not_of(" \t\r\n");
                const auto last = content.find_last_not_of(" \t\r\n");
                if (first == std::string_view::npos || content.substr(first, last - first + 1) != "empty") {
                    error({Kind::Empty, "", location}, "仅支持 /* empty */ 空产生式标记；注释请使用 #");
                    return false;
                }
                advance();
                advance();
                words_.push_back({Kind::Empty, "", location});
                continue;
            }
            if (nameStart(c) || c == '%') {
                advance();
                while (pos < source_.size() && namePart(source_[pos]))
                    advance();
                words_.push_back({c == '%' ? Kind::Directive : Kind::Name,
                                  std::string(source_.substr(begin, pos - begin)), location});
                continue;
            }
            Kind kind;
            if (c == ':')
                kind = Kind::Colon;
            else if (c == '|')
                kind = Kind::Pipe;
            else if (c == ';')
                kind = Kind::Semi;
            else {
                error({Kind::Name, "", location}, "文法包含不支持的字符");
                return false;
            }
            words_.push_back({kind, std::string(1, c), location});
            advance();
        }
        words_.push_back({Kind::End, "", loc});
        return true;
    }
    std::string_view source_;
    DiagnosticSink& diags_;
    std::vector<Word> words_;
    std::size_t index_ = 0;
};
}  // namespace

std::optional<Grammar> read_grammar(std::string_view source, DiagnosticSink& diags) {
    return Reader(source, diags).run();
}
std::optional<Grammar> read_grammar_file(const std::string& path, DiagnosticSink& diags) {
    std::ifstream input(std::filesystem::u8path(path), std::ios::binary);
    if (!input) {
        diags.error(codes::kGeneratorInput, "无法打开文法文件: " + path);
        return std::nullopt;
    }
    const std::string source((std::istreambuf_iterator<char>(input)), std::istreambuf_iterator<char>());
    if (input.bad()) {
        diags.error(codes::kGeneratorInput, "读取文法文件失败: " + path);
        return std::nullopt;
    }
    return read_grammar(source, diags);
}
}  // namespace mc::parsegen
