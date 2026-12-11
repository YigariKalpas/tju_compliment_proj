#include "common/bitset.h"

#include <algorithm>

#if defined(_MSC_VER)
#include <intrin.h>  // _BitScanForward64
#endif

namespace mc {
namespace {

constexpr std::size_t kWordBits = 64;

std::size_t wordIndex(std::size_t i) {
    return i / kWordBits;
}
std::size_t bitIndex(std::size_t i) {
    return i % kWordBits;
}

// 可移植的 popcount（不用内建指令：MSVC / GCC / Clang 行为一致，且不需要 -mpopcnt）。
std::size_t popcount64(std::uint64_t x) {
    x = x - ((x >> 1) & 0x5555555555555555ULL);
    x = (x & 0x3333333333333333ULL) + ((x >> 2) & 0x3333333333333333ULL);
    x = (x + (x >> 4)) & 0x0F0F0F0F0F0F0F0FULL;
    return static_cast<std::size_t>((x * 0x0101010101010101ULL) >> 56);
}

// 最低位 1 的下标；x 必须非 0。
std::size_t ctz64(std::uint64_t x) {
#if defined(_MSC_VER)
    unsigned long idx = 0;
    _BitScanForward64(&idx, x);
    return static_cast<std::size_t>(idx);
#else
    return static_cast<std::size_t>(__builtin_ctzll(x));
#endif
}

}  // namespace

BitSet::BitSet(std::size_t nbits) : nbits_(nbits) {
    words_.assign((nbits + kWordBits - 1) / kWordBits, 0);
}

void BitSet::add(std::size_t i) {
    if (i >= nbits_)
        resize(i + 1);
    words_[wordIndex(i)] |= (std::uint64_t{1} << bitIndex(i));
}

void BitSet::remove(std::size_t i) {
    if (i >= nbits_)
        return;
    words_[wordIndex(i)] &= ~(std::uint64_t{1} << bitIndex(i));
}

bool BitSet::test(std::size_t i) const {
    if (i >= nbits_)
        return false;
    return ((words_[wordIndex(i)] >> bitIndex(i)) & 1ULL) != 0;
}

void BitSet::reset() {
    for (auto& w : words_)
        w = 0;
}

void BitSet::resize(std::size_t nbits) {
    const std::size_t words = (nbits + kWordBits - 1) / kWordBits;
    words_.resize(words, 0);
    nbits_ = nbits;
}

BitSet& BitSet::operator|=(const BitSet& rhs) {
    if (rhs.nbits_ > nbits_)
        resize(rhs.nbits_);
    for (std::size_t i = 0; i < rhs.words_.size(); ++i)
        words_[i] |= rhs.words_[i];
    return *this;
}

BitSet& BitSet::operator&=(const BitSet& rhs) {
    const std::size_t n = std::min(words_.size(), rhs.words_.size());
    for (std::size_t i = 0; i < n; ++i)
        words_[i] &= rhs.words_[i];
    for (std::size_t i = n; i < words_.size(); ++i)
        words_[i] = 0;
    return *this;
}

std::size_t BitSet::count() const {
    std::size_t total = 0;
    for (const auto w : words_)
        total += popcount64(w);
    return total;
}

std::vector<std::size_t> BitSet::toList() const {
    std::vector<std::size_t> out;
    out.reserve(count());
    for (std::size_t wi = 0; wi < words_.size(); ++wi) {
        std::uint64_t w = words_[wi];
        while (w != 0) {
            out.push_back(wi * kWordBits + ctz64(w));
            w &= w - 1;  // 清掉最低位
        }
    }
    return out;
}

std::string BitSet::toHex() const {
    static const char* kDigits = "0123456789abcdef";
    std::string out(words_.size() * 16, '0');
    for (std::size_t wi = 0; wi < words_.size(); ++wi) {
        for (std::size_t nib = 0; nib < 16; ++nib) {
            out[wi * 16 + nib] = kDigits[(words_[wi] >> (60 - 4 * nib)) & 0xFULL];
        }
    }
    return out;
}

std::size_t BitSet::hash() const {
    std::size_t h = 1469598103934665603ULL;  // FNV-1a offset basis
    for (const auto w : words_) {
        h ^= static_cast<std::size_t>(w);
        h *= 1099511628211ULL;
    }
    return h;
}

bool BitSet::operator==(const BitSet& rhs) const {
    const std::size_t n = std::max(words_.size(), rhs.words_.size());
    for (std::size_t i = 0; i < n; ++i) {
        const std::uint64_t a = i < words_.size() ? words_[i] : 0;
        const std::uint64_t b = i < rhs.words_.size() ? rhs.words_[i] : 0;
        if (a != b)
            return false;
    }
    return true;
}

}  // namespace mc
