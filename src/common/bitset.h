// 位集：子集构造（NFA 状态集合）、FIRST/FOLLOW 集合、LR 项目集比较都用它。
// 设计约束：状态数可达数百 → 用 uint64_t 分块，写入/查询 O(1)；toHex() 供状态去重做哈希键。
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace mc {

class BitSet {
public:
    explicit BitSet(std::size_t nbits = 0);

    std::size_t size() const { return nbits_; }
    bool empty() const { return count() == 0; }

    void add(std::size_t i);
    void remove(std::size_t i);
    bool test(std::size_t i) const;
    void reset();

    // 越界按 0 处理（读）或扩容（写），避免调用方到处判边界。
    void resize(std::size_t nbits);

    BitSet& operator|=(const BitSet& rhs);  // 并：FIRST 计算、状态集合合并
    BitSet& operator&=(const BitSet& rhs);  // 交：活跃变量/可用表达式的交集

    std::size_t count() const;
    std::vector<std::size_t> toList() const;  // 升序下标，便于画图与调试输出
    std::string toHex() const;                // 定长十六进制，可直接当哈希键
    std::size_t hash() const;                 // FNV-1a，供 unordered_map

    bool operator==(const BitSet& rhs) const;
    bool operator!=(const BitSet& rhs) const { return !(*this == rhs); }

private:
    std::vector<std::uint64_t> words_;
    std::size_t nbits_ = 0;
};

}  // namespace mc
