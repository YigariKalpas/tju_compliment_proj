#include "front/scanner.h"

#include <climits>
#include <cstddef>
#include <string>
#include <string_view>

#include "front/lexer_tables.h"

namespace mc {
namespace {

constexpr int kCharCount = 256;

class TableScanner final : public Scanner {
public:
    TableScanner(std::string_view source, DiagnosticSink& diags)
        : source_(source), diags_(diags), tables_(front::lexer_tables()) {}

    Token next() override {
        for (;;) {
            if (pos_ >= source_.size())
                return make_token(TokenKind::Eof, pos_, pos_, line_, col_);

            const std::size_t begin = pos_;
            const int begin_line = line_;
            const int begin_col = col_;
            int state = tables_.startState;
            std::size_t last_pos = begin;
            int last_kind = front::kNoAcceptState;
            int last_line = begin_line;
            int last_col = begin_col;

            while (pos_ < source_.size()) {
                const unsigned char symbol = static_cast<unsigned char>(source_[pos_]);
                const int next_state = tables_.transition[state * kCharCount + static_cast<int>(symbol)];
                if (next_state < 0)
                    break;
                advance();
                state = next_state;
                const int kind = tables_.kindByState[state];
                if (kind != front::kNoAcceptState) {
                    last_pos = pos_;
                    last_kind = kind;
                    last_line = line_;
                    last_col = col_;
                }
            }

            if (last_kind != front::kNoAcceptState) {
                pos_ = last_pos;
                line_ = last_line;
                col_ = last_col;
                if (last_kind == front::kSkipState)
                    continue;
                return make_token(static_cast<TokenKind>(last_kind), begin, last_pos, begin_line, begin_col);
            }

            // 没有接受状态：报错并跨过这个字符（UTF-8 序列整体跳过，避免一串错）。
            report_error(static_cast<unsigned char>(source_[begin]), begin_line, begin_col);
            pos_ = begin;
            line_ = begin_line;
            col_ = begin_col;
            skip_code_point();
            return make_token(TokenKind::Error, begin, pos_, begin_line, begin_col);
        }
    }

    int line() const override { return line_; }
    int column() const override { return col_; }

private:
    void advance() {
        const unsigned char c = static_cast<unsigned char>(source_[pos_]);
        ++pos_;
        if (c == '\n') {
            ++line_;
            col_ = 1;
        } else if ((c & 0xC0) != 0x80) {
            ++col_;
        }
    }

    void skip_code_point() {
        advance();
        while (pos_ < source_.size() && (static_cast<unsigned char>(source_[pos_]) & 0xC0) == 0x80)
            advance();
    }

    void report_error(unsigned char c, int line, int col) {
        if (c >= 0x80) {
            diags_.error(codes::kNonAsciiIdent, "标识符不能包含非 ASCII 字符", line, col);
        } else {
            diags_.error(codes::kIllegalChar, "非法字符 '" + std::string(1, static_cast<char>(c)) + "'", line,
                         col);
        }
    }

    int parse_number(std::string_view text, int line, int col) {
        unsigned long long value = 0;
        for (const char digit : text) {
            const unsigned long long d = static_cast<unsigned long long>(digit - '0');
            if (value > (static_cast<unsigned long long>(INT_MAX) - d) / 10) {
                diags_.warning(codes::kNumberOverflow, "数字字面量溢出，已饱和到 int 上限", line, col);
                return INT_MAX;
            }
            value = value * 10 + d;
        }
        return static_cast<int>(value);
    }

    Token make_token(TokenKind kind, std::size_t begin, std::size_t end, int line, int col) {
        Token token;
        token.kind = kind;
        token.line = line;
        token.col = col;
        token.lexeme = std::string(source_.substr(begin, end - begin));
        if (kind == TokenKind::Number) {
            token.ival = parse_number(token.lexeme, line, col);
        } else if (kind == TokenKind::Ident) {
            for (int i = 0; i < tables_.keywordCount; ++i) {
                if (token.lexeme == tables_.keywords[i].text) {
                    token.kind = static_cast<TokenKind>(tables_.keywords[i].kind);
                    break;
                }
            }
        }
        return token;
    }

    std::string_view source_;
    DiagnosticSink& diags_;
    const front::LexerTables& tables_;
    std::size_t pos_ = 0;
    int line_ = 1;
    int col_ = 1;
};

}  // namespace

std::unique_ptr<Scanner> make_scanner(std::string_view source, DiagnosticSink& diags) {
    return std::make_unique<TableScanner>(source, diags);
}

}  // namespace mc
