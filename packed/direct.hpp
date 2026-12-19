#pragma once
#include "packed.hpp"
#include "../from-ace/goals.hpp"

namespace fc::packed {
// 单次 search 共用的只读表。prefix 是有序后缀之前的张数，最大为 6。
// 一旦搬空后缀，新的列就是开局前 p 张，直接查表即可。
struct Tables {
    const Board& start;
    Column back[8][7]{};
    U breaks[8][7]{}; // 第 p 行之前（含进入该行的边）有几处断点
    struct Origin { U pile = 0, level = 255; };
    Origin origin[64]{}; // 末两张目标可能超过 K，留哨兵；暂存格中的牌也没有遮挡
    Hash prefixHash[8][7]{};
    goals::Position original[56]{};

    explicit Tables(const Board& b) : start(b) {
        for (int a = 0; a < 8; ++a) {
            int level = 0, prev = 0;
            for (int j = 0; j < b.len[a]; ++j) {
                int c = b.col[a][j];
                if (j && !fits(c,prev)) ++level;
                origin[c] = {U(a),U(level)};
                original[c] = {U(a),U(j)};
                if (j <= 6) breaks[a][j] = U(level);
                if (j < 6) {
                    back[a][j+1] = Column::encode(b.col[a],j+1);
                    prefixHash[a][j+1] = prefixHash[a][j] ^ keys[c][prev];
                }
                prev = c;
            }
        }
    }
};

// 已知从末尾取 n 张。suits 的第 0 位对应所取牌组的首张。
struct Run {
    int head, tail, suits;
    static Run take(Column c, int n) {
        int begin = c.length()-n;
        return {c.card(begin), c.card(c.length()-1), int((c.bits >> (9+begin)) & ((1u<<n)-1))};
    }
    static Run one(int c) { return {c,c,(c>>1)&1}; }

    Column appendTo(Column dst) const {
        // 目标非空时保留原首张与前缀。只替换末点数，拼上新的花色位。
        uint32_t base = dst.bits ? dst.bits & ~0xf0u : rankOf(head) | ((head&1)<<8);
        return {base | uint32_t(rankOf(tail)<<4) | (uint32_t(suits) << (9+dst.length()))};
    }
    static Column remove(Column src, int n, Column fallback) {
        int keep = src.length()-n;
        if (!keep) return fallback;
        uint32_t mask = ((1u<<n)-1) << (9+keep);
        return {(src.bits & ~mask) + uint32_t(n<<4)};
    }
};

// 只有正在展开的牌局需要这些缓存，进入 deque 时仅保存继承来的 40 字节。
struct Live : Policy::State {
    const Tables* table;
    U len[8], exposed[8];
    Hash hash = 9813123;
    bool settled = false;
    int changed = -1;

    Live(const Policy::State& s, const Tables& t) : Policy::State(s), table(&t) {
        // 只遍历有序后缀，同时得到列长、露出的牌和哈希。
        for (int a = 0; a < 8; ++a) {
            int p = col[a].prefix();
            len[a] = U(p+col[a].length());
            hash ^= t.prefixHash[a][p];
            int prev = p ? t.start.col[a][p-1] : 0;
            for (int i = 0; i < col[a].length(); ++i) {
                int c = col[a].card(i);
                hash ^= keys[c][prev];
                prev = c;
            }
            exposed[a] = U(prev);
        }
        for (int c : cell) if (c) hash ^= keys[c][1];
    }
    int at(int a,int i) const {
        int k = i-col[a].prefix();
        return k < 0 ? table->start.col[a][i] : col[a].card(k);
    }
    int top(int a) const { return a<8 ? exposed[a] : cell[a-8]; }
    int movable(int a,int cap) const { return a<8 ? min(cap,col[a].length()) : 1; }
    int capacity() const { return 1+count(cell,cell+4,0); }
    bool won() const { return home[0]+home[1]+home[2]+home[3]==52; }

    // 倒推时复用原位牌的索引，只重填后缀。暂存格由 GoalGuide 填写，已收的牌不会被查询。
    void indexColumns(goals::Position* where) const {
        copy_n(table->original,56,where);
        for (U a=0; a<8; ++a)
            for (int i=0; i<col[a].length(); ++i)
                where[col[a].card(i)] = {a,U(col[a].prefix()+i)};
    }

    // 子节点只改移动牌组首张的连接边。组内相邻关系不变，暂存格用虚拟父牌 1，空列用 0。
    void play(Move m) {
        int a=m.from, d=m.to, n=m.n;
        Run group = n==1 ? Run::one(top(a)) : Run::take(col[a],n);
        if (a<8) {
            Column old = col[a];
            col[a] = Run::remove(old,n,table->back[a][old.prefix()]);
            len[a] -= n;
            exposed[a] = len[a] ? col[a].card(col[a].length()-1) : 0;
            hash ^= keys[group.head][exposed[a]];
        } else {
            cell[a-8] = 0;
            hash ^= keys[group.head][1];
        }
        if (d<8) {
            hash ^= keys[group.head][exposed[d]];
            col[d] = group.appendTo(col[d]);
            len[d] += n;
            exposed[d] = U(group.tail);
        } else if (d<12) {
            hash ^= keys[group.head][1];
            cell[d-8] = U(group.head);
        } else {
            ++home[suit(group.head)];
            settled = false; // 收牌进度改变，其他列也可能突然满足自动收牌条件
        }
        changed = a;
    }

    bool safe(int c,int mode) const {
        return safeToCollect(home,c,mode);
    }
    void collect(int mode) {
        if (!mode) return;
        // 前一局面已收尽，且本步没有主动收牌时，唯一新露出的牌在来源列。
        // 起点不一定收过牌，必须完整扫描，不能直接套用这个捷径。
        if (settled && !safe(top(changed),mode)) return;
        bool again;
        do {
            again = false;
            for (U a=0; a<12; ++a) while (safe(top(a),mode)) {
                play({a,12,1});
                again = true;
            }
        } while (again);
        settled = true;
    }
};

inline Hash hashBoard(const Live& b) { return b.hash; }

// 对齐原 evaluate。每搬空一个有序后缀，该列就少一个断点。已经离开原始
// 前缀的牌，即使换了列，也一定在有序后缀或暂存格里，遮挡惩罚恒为零。
// 因而只查每种花色接下来两张牌在原列的层数，无需扫描整副牌。
inline int evaluate(const Live& b,const Weights& w,int depth) {
    int levels[8], broken=0, empty=0, home=0, buried=0;
    for (int a=0; a<8; ++a) {
        levels[a]=b.table->breaks[a][b.col[a].prefix()];
        broken+=levels[a];
        empty+=!b.len[a];
    }
    for (int s=0; s<4; ++s) {
        home+=b.home[s];
        for (int gap=1; gap<=2; ++gap) {
            auto [a,level]=b.table->origin[4*(b.home[s]+gap)+s];
            buried+=(3-gap)*max(0,levels[a]-level);
        }
    }
    return w.home*home-w.broken*broken+w.cell*(b.capacity()-1)+w.empty*empty
           -w.buried*buried-w.depth*depth;
}

struct Direct : Standard {
    using Context = Tables;
    using State = Policy::State;
    static Live initial(const Board& b,const Context& t) { return Live(Policy::store(b),t); }
    static Live load(const State& s,const Context& t) { return Live(s,t); }
    static const State& store(const Live& b) { return b; }
};
struct Combined : Direct { using Guide = goals::GoalGuide<goals::defaultWeight,Live>; };
} // namespace fc::packed
