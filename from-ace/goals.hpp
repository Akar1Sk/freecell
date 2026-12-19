#pragma once
#include "../solver.hpp"

namespace fc::goals {
struct Position { U pile, row; };
inline constexpr int defaultWeight = 32;
// 从收牌条件向后找依赖，实际移动仍由原求解器正向生成。
// 每次展开一个局面就重建一次。即使某一步触发了一长串自动收牌，也不会用到过期目标。
template<int Weight, class Layout = Board>
struct GoalGuide {
    struct Hint { int priority = 0, size = 0; };
    Position where[56];   // 只查询仍在桌上、尚未收走的牌
    Hint hint[12]{};
    bool visiting[56]{};  // 当前递归链；局面在本次递归内不变，所以只需用牌编号索引
    const Layout& b;
    int capacity;

    explicit GoalGuide(const Layout& board) : b(board), capacity(b.capacity()) {
        if constexpr (requires { b.indexColumns(where); }) {
            b.indexColumns(where);
        } else {
            for (U a = 0; a < 8; ++a)
                for (U i = 0; i < b.len[a]; ++i) where[b.at(a,i)] = {a,i};
        }
        for (U a = 8; a < 12; ++a) if (b.top(a)) where[b.top(a)] = {a,0};
        for (int s = 0; s < 4; ++s)
            if (b.home[s] < 13) expose(4 * (b.home[s] + 1) + s, Weight);
    }

    void expose(int goal, int priority) {
        if (priority < Weight / 4 || visiting[goal]) return;
        auto [a, row] = where[goal];
        if (a >= 8 || row + 1 == b.len[a]) return;  // 已经露出

        // 例如 AD 7S 6H 5C，想露出 AD 就先尝试整组搬走 7S 6H 5C。
        // 若只有一个空格，最多搬 6H 5C。目标本身必须留在原列。
        int end = b.len[a] - 1, begin = end;
        int limit = b.len[a] > 8 ? 1 : capacity; // 与 reachable 的长列保护一致
        while (begin > row + 1 && end - begin + 1 < limit &&
               fits(b.at(a,begin), b.at(a,begin-1))) --begin;
        if (priority > hint[a].priority) hint[a] = {priority, end - begin + 1};

        // 搬 7S 时可以接 8D 或 8H。若已有一个可用，就不必再为另一个绕路。
        // K 上面没有更大点数。空列、暂存格、主动收牌等选项仍留给正向搜索。
        int card = b.at(a,begin);
        if (rankOf(card) == 13) return;
        int rank = rankOf(card) + 1;
        int red = (card & 1) ^ 1;
        int targets[2] = {rank * 4 + red, rank * 4 + red + 2};
        for (int t : targets) {
            if (b.home[suit(t)] >= rank) continue;
            int dest = where[t].pile;
            if (dest < 8 && dest != a && b.top(dest) == t) return;
        }
        visiting[goal] = true;
        for (int t : targets) {
            if (b.home[suit(t)] >= rank) continue;
            if (where[t].pile != a) expose(t, priority / 2);
        }
        visiting[goal] = false;
    }

    // 只是给优先队列加分，不能把“暂时找不到接牌”当作死局。
    int bonus(Move m) const {
        auto [priority, size] = hint[m.from];
        int gain = m.n == size ? priority : priority / 2;
        return gain - (m.to < 8 ? hint[m.to].priority / 2 : 0);
    }
};

template<int Weight>
struct Weighted : Standard {
    static_assert(Weight >= 4);
    using Guide = GoalGuide<Weight>;
};
// 根目标 32 分，接牌子目标 16 分，再下一层 8 分。更深的依赖留到下一次展开。
using Policy = Weighted<defaultWeight>;
} // namespace fc::goals
