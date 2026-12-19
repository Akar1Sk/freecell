#pragma once
#include "packed.hpp"

namespace fc::packed {
inline void test() {
    // 穷举所有合法的非空连续牌组，包含首尾相同但中间花色不同的情况。
    // 在每处切开，分别编码再解码，检查拼回的每张牌以及重新编码的唯一性。
    int cases = 0;
    for (int first = 1; first <= 13; ++first)
        for (int n = 1; n <= first; ++n)
            for (int color = 0; color < 2; ++color)
                for (int mask = 0; mask < (1 << n); ++mask) {
                    U cards[20]{}, restored[20]{}; // 与实际 Board 的列缓冲区一致
                    for (int i = 0; i < n; ++i)
                        cards[i] = U(4*(first-i) + 2*((mask >> i)&1) + (color ^ (i&1)));
                    auto original = Column::encode(cards,n);
                    for (int split = 0; split <= n; ++split) {
                        auto a = Column::encode(cards,split);
                        auto b = Column::encode(cards+split,n-split);
                        // 先核实两段长度，再写入拼接缓冲区，编码出错时也不会越界。
                        if (a.prefix() || b.prefix() || a.length() != split || b.length() != n-split)
                            throw runtime_error("Wrong run length");
                        U left[20]{}, right[20]{};
                        if (a.decode(cards,left) != split || b.decode(cards,right) != n-split)
                            throw runtime_error("Wrong decoded length");
                        copy_n(left,split,restored);
                        copy_n(right,n-split,restored+split);
                        if (!equal(cards,cards+n,restored) ||
                            Column::encode(restored,n).bits != original.bits)
                            throw runtime_error("Run mismatch");
                        ++cases;
                    }
                }
    cout << cases << " split/join checks OK\n";
}

// Board::play 不会清空列尾之外的旧值。比较有效牌，不能直接 memcmp 整个 Board。
inline void checkPosition(const Board& b, const Board& start) {
    auto copy = Policy::load(Policy::store(b), start);
    for (int i = 0; i < 8; ++i)
        if (copy.len[i] != b.len[i] || !equal(b.col[i], b.col[i]+b.len[i], copy.col[i]))
            throw runtime_error("Column mismatch");
    if (!equal(b.home,b.home+4,copy.home) || !equal(b.cell,b.cell+4,copy.cell) ||
        hashBoard(copy) != hashBoard(b))
        throw runtime_error("Board mismatch");
}
} // namespace fc::packed
