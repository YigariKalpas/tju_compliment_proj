#include "common/diagnostic.h"

#include <algorithm>
#include <sstream>

namespace mc {

std::string Diagnostic::format() const {
    std::ostringstream os;
    if (line > 0) {
        os << line << ':' << (column > 0 ? column : 1) << ' ';
    }
    os << (level == Level::Error ? "error " : "warning ") << code << ": " << message;
    return os.str();
}

void DiagnosticSink::push(Diagnostic d) {
    if (items_.size() >= max_) {
        overflowed_ = true;
        return;
    }
    items_.push_back(std::move(d));
}

void DiagnosticSink::error(std::string code, std::string message, int line, int column) {
    push(Diagnostic{Level::Error, std::move(code), std::move(message), line, column});
}

void DiagnosticSink::warning(std::string code, std::string message, int line, int column) {
    push(Diagnostic{Level::Warning, std::move(code), std::move(message), line, column});
}

std::size_t DiagnosticSink::errorCount() const {
    return static_cast<std::size_t>(
        std::count_if(items_.begin(), items_.end(), [](const Diagnostic& d) { return d.isError(); }));
}

std::size_t DiagnosticSink::warningCount() const {
    return static_cast<std::size_t>(std::count_if(
        items_.begin(), items_.end(), [](const Diagnostic& d) { return d.level == Level::Warning; }));
}

void DiagnosticSink::clear() {
    items_.clear();
    overflowed_ = false;
}

}  // namespace mc
