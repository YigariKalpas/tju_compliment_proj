#include "ir/interp.h"

#include <stdexcept>

namespace mc {

int interpret(const TacProgram& program, std::istream& in, std::ostream& out) {
    (void)program;
    (void)in;
    (void)out;
    throw std::logic_error("TODO(C/ir-interp): TAC 解释器尚未实现");
}

}  // namespace mc
