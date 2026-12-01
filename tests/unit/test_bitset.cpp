// 位集单测：子集构造、FIRST/FOLLOW、项集比较都依赖这些语义，先把地基测住。
#include "common/bitset.h"
#include "tinytest.h"

TEST(bitset_add_test_count) {
    mc::BitSet bs(128);
    CHECK_EQ(bs.count(), 0u);
    CHECK(!bs.test(0));
    bs.add(0);
    bs.add(64);
    bs.add(65);
    CHECK_EQ(bs.count(), 3u);
    CHECK(bs.test(0));
    CHECK(bs.test(64));
    CHECK(bs.test(65));
    CHECK(!bs.test(63));
    bs.remove(64);
    CHECK_EQ(bs.count(), 2u);
    CHECK(!bs.test(64));
}

TEST(bitset_out_of_range) {
    mc::BitSet bs(8);
    CHECK(!bs.test(1000));       // 读越界：返回 false，不崩
    bs.add(1000);                // 写越界：自动扩容
    CHECK(bs.test(1000));
    CHECK(bs.size() >= 1001);
}

TEST(bitset_list_is_ascending) {
    mc::BitSet bs(200);
    bs.add(199);
    bs.add(3);
    bs.add(70);
    const auto list = bs.toList();
    CHECK_EQ(list.size(), 3u);
    CHECK_EQ(list[0], 3u);
    CHECK_EQ(list[1], 70u);
    CHECK_EQ(list[2], 199u);
}

TEST(bitset_union_intersect) {
    mc::BitSet a(64);
    mc::BitSet b(64);
    a.add(1);
    a.add(2);
    b.add(2);
    b.add(3);

    mc::BitSet u = a;
    u |= b;
    CHECK_EQ(u.count(), 3u);

    mc::BitSet i = a;
    i &= b;
    CHECK_EQ(i.count(), 1u);
    CHECK(i.test(2));
}

TEST(bitset_equality_ignores_trailing_zeros) {
    mc::BitSet a(64);
    mc::BitSet b(128);  // 多一个全零字
    a.add(7);
    b.add(7);
    CHECK(a == b);
    b.add(100);
    CHECK(a != b);
}

TEST(bitset_hex_is_stable_for_hashing) {
    mc::BitSet a(64);
    mc::BitSet b(64);
    a.add(1);
    a.add(63);
    b.add(63);
    b.add(1);
    CHECK_EQ(a.toHex(), b.toHex());  // 与插入顺序无关 → 可作为状态去重键
    CHECK_EQ(a.hash(), b.hash());
}

TEST(bitset_reset) {
    mc::BitSet bs(32);
    bs.add(5);
    bs.reset();
    CHECK_EQ(bs.count(), 0u);
}
