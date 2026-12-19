#pragma once
#include "goals.hpp"

namespace fc::goals {
inline void test() {
    // 构造完整牌面，前三列分别放目标和两张被盖住的 8，排除其他 A 的干扰。
    Board b;
    bool used[56]{};
    auto put = [&](int a,int card) {
        b.col[a][b.len[a]++] = U(card);
        used[card] = true;
    };
    for (auto c : {"AD","7S","6H","5C"}) put(0,parseCard(c));
    for (auto c : {"8D","KC"}) put(1,parseCard(c));
    for (auto c : {"8H","KS"}) put(2,parseCard(c));
    int dest = 4; // 第 4 列（下标 3）留空，作为两个候选走法的合法落点。
    for (int c = 8; c < 56; ++c) if (!used[c]) {
        put(dest,c);
        dest = dest == 7 ? 4 : dest+1;
    }
    put(4,parseCard("AC"));
    put(6,parseCard("AS"));
    put(7,parseCard("AH"));
    Policy::Guide g(b);
    if (g.hint[0].size != 3 || !g.hint[1].priority || !g.hint[2].priority ||
        g.bonus({0,3,3}) <= g.bonus({0,3,1}))
        throw runtime_error("Missing dependency");
    // 暂存三张，容量变为 2，子目标应改为搬 6H 5C。
    for (U i = 0; i < 3; ++i) b.play({U(i+4),U(8+i),1});
    if (Policy::Guide(b).hint[0].size != 2)
        throw runtime_error("Goal ignored free cells");
    cout << "Goal and capacity checks OK\n";
}
} // namespace fc::goals
