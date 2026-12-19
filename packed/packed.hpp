#pragma once
#include "../solver.hpp"
#include <cassert>

namespace fc::packed {
// 一列 = 仍在原位的前缀 + 最长有序后缀。下标 0 在牌桌上方。
// 位段从低到高：首点数 4 | 末点数 4 | 首颜色 1 | 各张花色高位 13 | 前缀长度 3。
// suit: C=00 D=01 S=10 H=11。最低位就是颜色，另一位区分同色花色。
struct Column {
    uint32_t bits = 0;
    int first() const { return bits & 15; }
    int last() const { return (bits >> 4) & 15; }
    int prefix() const { return bits >> 22; }
    int length() const { return bits ? first() - last() + 1 : 0; }

    U card(int i) const {
        int color = ((bits >> 8) ^ i) & 1;
        int high = (bits >> (9 + i)) & 1;
        return U(((first() - i) << 2) | (high << 1) | color);
    }

    static Column encode(const U* cards, int count) {
        if (!count) return {};
        // 只能往列尾接有序牌，所以最后一处断点一定来自原始发牌。
        // 原列最多 7 张，断点前最多 6 张。空列重新接牌时前缀为 0。
        int p = count - 1;
        while (p && fits(cards[p], cards[p - 1])) --p;
        assert(p <= 6 && count - p <= 13);
        uint32_t code = rankOf(cards[p]) | (rankOf(cards[count-1]) << 4)
                      | ((cards[p] & 1) << 8) | (p << 22);
        for (int i = p; i < count; ++i)
            code |= uint32_t((cards[i] >> 1) & 1) << (9 + i - p);
        return {code};
    }

    // initial 指向本次 search 的起点，即使从半局开始也成立：
    // 已被取走的牌若重新接回，只能落在新的有序后缀中。
    U decode(const U* initial, U* dest) const {
        int p = prefix();
        std::copy_n(initial, p, dest);
        for (int i = 0; i < length(); ++i) dest[p+i] = card(i);
        return U(p + length());
    }
};

struct Policy : Standard {
    struct State {
        Column col[8];
        U cell[4], home[4];
    };
    static State store(const Board& b) {
        State s;
        for (int i = 0; i < 8; ++i) s.col[i] = Column::encode(b.col[i], b.len[i]);
        std::copy_n(b.cell, 4, s.cell);
        std::copy_n(b.home, 4, s.home);
        return s;
    }
    static Board load(const State& s, const Board& initial) {
        Board b;
        for (int i = 0; i < 8; ++i)
            b.len[i] = s.col[i].decode(initial.col[i], b.col[i]);
        std::copy_n(s.cell, 4, b.cell);
        std::copy_n(s.home, 4, b.home);
        return b;
    }
};
static_assert(sizeof(Policy::State) == 40);
} // namespace fc::packed
