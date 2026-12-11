#include "lexgen/lexgen_internal.h"

#include <string>
#include <utility>

namespace mc::lexgen {
namespace {

class ReParser {
public:
    ReParser(std::string_view pattern, int line, DiagnosticSink& diags)
        : text_(pattern), line_(line), diags_(diags) {}

    std::unique_ptr<ReNode> parse() {
        auto node = parse_alt();
        if (node != nullptr && pos_ != text_.size()) {
            error("正规式有多余内容: '" + std::string(text_.substr(pos_)) + "'");
            return nullptr;
        }
        return node;
    }

private:
    void error(const std::string& message) { diags_.error(codes::kGeneratorInput, message, line_, 0); }

    bool peek(char c) const { return pos_ < text_.size() && text_[pos_] == c; }

    std::unique_ptr<ReNode> parse_alt() {
        auto first = parse_concat();
        if (first == nullptr)
            return nullptr;
        if (first->kind == ReKind::Empty) {
            error("正则式不允许空分支");
            return nullptr;
        }
        if (!peek('|'))
            return first;

        auto alt = std::make_unique<ReNode>();
        alt->kind = ReKind::Alt;
        alt->kids.push_back(std::move(first));
        while (peek('|')) {
            ++pos_;
            auto next = parse_concat();
            if (next == nullptr)
                return nullptr;
            if (next->kind == ReKind::Empty) {
                error("正则式不允许空分支");
                return nullptr;
            }
            alt->kids.push_back(std::move(next));
        }
        return alt;
    }

    std::unique_ptr<ReNode> parse_concat() {
        auto node = std::make_unique<ReNode>();
        node->kind = ReKind::Concat;
        while (pos_ < text_.size() && !peek('|') && !peek(')')) {
            auto atom = parse_repeat();
            if (atom == nullptr)
                return nullptr;
            node->kids.push_back(std::move(atom));
        }
        if (node->kids.empty()) {
            node->kind = ReKind::Empty;
            return node;
        }
        if (node->kids.size() == 1)
            return std::move(node->kids[0]);
        return node;
    }

    std::unique_ptr<ReNode> parse_repeat() {
        auto atom = parse_atom();
        if (atom == nullptr)
            return nullptr;
        while (pos_ < text_.size()) {
            ReKind kind = ReKind::Empty;
            if (peek('*')) {
                kind = ReKind::Star;
            } else if (peek('+')) {
                kind = ReKind::Plus;
            } else if (peek('?')) {
                kind = ReKind::Opt;
            } else {
                break;
            }
            ++pos_;
            auto wrap = std::make_unique<ReNode>();
            wrap->kind = kind;
            wrap->kids.push_back(std::move(atom));
            atom = std::move(wrap);
        }
        return atom;
    }

    std::unique_ptr<ReNode> parse_atom() {
        if (pos_ >= text_.size()) {
            error("正规式意外结束");
            return nullptr;
        }
        const char c = text_[pos_];
        if (c == '(') {
            ++pos_;
            auto node = parse_alt();
            if (node == nullptr)
                return nullptr;
            if (!peek(')')) {
                error("缺少 ')'");
                return nullptr;
            }
            ++pos_;
            return node;
        }
        if (c == '[')
            return parse_class();
        if (c == '.') {
            ++pos_;
            auto node = std::make_unique<ReNode>();
            node->kind = ReKind::CharSet;
            for (int ch = 0; ch < 256; ++ch)
                node->chars.add(static_cast<std::size_t>(ch));
            return node;
        }
        if (c == '\\') {
            ++pos_;
            return make_escaped();
        }
        if (c == '|' || c == ')') {
            error("意外的 '|' 或 ')'");
            return nullptr;
        }
        if (c == '*' || c == '+' || c == '?') {
            error("量词前缺少操作数");
            return nullptr;
        }
        ++pos_;
        return make_char(static_cast<unsigned char>(c));
    }

    std::unique_ptr<ReNode> make_escaped() {
        if (pos_ >= text_.size()) {
            error("转义符后意外结束");
            return nullptr;
        }
        const char escaped = text_[pos_++];
        switch (escaped) {
        case 'n':
            return make_char('\n');
        case 't':
            return make_char('\t');
        case 'r':
            return make_char('\r');
        case 'f':
            return make_char('\f');
        case 'v':
            return make_char('\v');
        default:
            return make_char(static_cast<unsigned char>(escaped));
        }
    }

    std::unique_ptr<ReNode> make_char(unsigned char c) {
        auto node = std::make_unique<ReNode>();
        node->kind = ReKind::CharSet;
        node->chars.add(static_cast<std::size_t>(c));
        return node;
    }

    // 读字符类里的一个字符：支持转义；失败返回 -1。
    int read_class_char() {
        if (pos_ >= text_.size()) {
            error("字符类意外结束");
            return -1;
        }
        if (text_[pos_] == '\\') {
            ++pos_;
            if (pos_ >= text_.size()) {
                error("字符类转义符后意外结束");
                return -1;
            }
            const char escaped = text_[pos_++];
            switch (escaped) {
            case 'n':
                return '\n';
            case 't':
                return '\t';
            case 'r':
                return '\r';
            case 'f':
                return '\f';
            case 'v':
                return '\v';
            default:
                return static_cast<unsigned char>(escaped);
            }
        }
        return static_cast<unsigned char>(text_[pos_++]);
    }

    std::unique_ptr<ReNode> parse_class() {
        ++pos_;  // '['
        bool negate = false;
        if (peek('^')) {
            negate = true;
            ++pos_;
        }

        BitSet set(256);
        bool any = false;
        while (pos_ < text_.size() && !peek(']')) {
            const int lo = read_class_char();
            if (lo < 0)
                return nullptr;
            any = true;
            const bool is_range = pos_ + 1 < text_.size() && text_[pos_] == '-' && text_[pos_ + 1] != ']';
            if (!is_range) {
                set.add(static_cast<std::size_t>(lo));
                continue;
            }
            ++pos_;  // '-'
            const int hi = read_class_char();
            if (hi < 0)
                return nullptr;
            if (lo > hi) {
                error("字符类区间反序");
                return nullptr;
            }
            for (int ch = lo; ch <= hi; ++ch)
                set.add(static_cast<std::size_t>(ch));
        }
        if (!peek(']')) {
            error("字符类缺少 ']'");
            return nullptr;
        }
        ++pos_;  // ']'
        if (!any) {
            error("空字符类");
            return nullptr;
        }

        if (negate) {
            BitSet inverted(256);
            for (std::size_t ch = 0; ch < 256; ++ch) {
                if (!set.test(ch))
                    inverted.add(ch);
            }
            set = inverted;
        }

        auto node = std::make_unique<ReNode>();
        node->kind = ReKind::CharSet;
        node->chars = set;
        return node;
    }

    std::string_view text_;
    std::size_t pos_ = 0;
    int line_ = 0;
    DiagnosticSink& diags_;
};

}  // namespace

std::unique_ptr<ReNode> parse_regex(std::string_view pattern, int line, DiagnosticSink& diags) {
    if (pattern.empty()) {
        diags.error(codes::kGeneratorInput, "正规式为空", line, 0);
        return nullptr;
    }
    ReParser parser(pattern, line, diags);
    return parser.parse();
}

}  // namespace mc::lexgen
