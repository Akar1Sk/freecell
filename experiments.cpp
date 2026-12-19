#include "bench.hpp"
#include "packed/packed.hpp"
#include "packed/direct.hpp"
#include "from-ace/goals.hpp"
#include "packed/test.hpp"
#include "from-ace/test.hpp"

using namespace fc;
using Packed = packed::Policy;
using Goals = goals::Policy;
using Direct = packed::Direct;
using Combined = packed::Combined;

// 统一评测首解。固定一种权重、同样的展开预算，不触发多线程竞速或二次搜索。
// 这样不会因为某版先碰到 80 ms 实机保护线，就突然换到另一种列高限制。
struct Sample {
    double time;
    uint64_t nodes;
    size_t steps;
};
constexpr size_t budget = 50000;

template<class Policy>
Sample measure(const Board& b, const Options& o) {
    Result r;
    Shared shared(o.limit);
    search<Policy>(b, o, shared, 0, r, budget);
    if (!r.plan.empty() && !verify(b, r.plan, o))
        throw runtime_error("Replay failed");
    return {ms(shared.start), r.expanded, r.plan.size()};
}

template<class Policy>
void report(const char* label, const vector<Sample>& samples) {
    vector<double> times;
    double total = 0, nodes = 0, peak = 0, steps = 0;
    for (auto s : samples) {
        total += s.time;
        nodes += s.nodes;
        peak = max(peak, double(s.nodes));
        if (s.steps) {
            steps += s.steps;
            times.push_back(s.time);
        }
    }
    sort(times.begin(),times.end());
    size_t n = times.size();
    auto percentile = [&](size_t p) { return times[(p*n+99)/100-1]; };
    cout << fixed << setprecision(3) << label << "  verified=" << n << "/" << samples.size()
         << "  state=" << sizeof(typename Policy::State) << " B  node=" << sizeof(SearchNode<Policy>)
         << " B  peak_node_payload=" << peak*sizeof(SearchNode<Policy>)/1048576 << " MiB"
         << "  all_ms=" << total << "  all_nodes=" << uint64_t(nodes);
    if (n) cout << "  median_ms=" << percentile(50) << "  p95_ms=" << percentile(95)
                << "  p99_ms=" << percentile(99) << "  steps=" << steps/n;
    cout << endl;
}

Board deal(mt19937& rng) {
    U deck[52];
    iota(deck,deck+52,4);
    shuffle(deck,deck+52,rng);
    Board b;
    for (int j = 0; j < 52; ++j) b.col[j%8][b.len[j%8]++] = deck[j];
    return b;
}

template<int Weight>
void tryWeight(int count, const Options& o) {
    mt19937 rng(125);
    vector<Sample> stats;
    for (int i = 0; i < count; ++i)
        stats.push_back(measure<goals::Weighted<Weight>>(deal(rng),o));
    cout << "weight=" << Weight << " ";
    report<goals::Weighted<Weight>>("goals",stats);
}

void benchmark(int count, const Options& o, unsigned seed, bool compare) {
    mt19937 rng(seed);
    vector<Sample> stats[5];
    using Runner = Sample(*)(const Board&, const Options&);
    Runner run[] = {measure<Standard>,measure<Packed>,measure<Goals>,measure<Direct>,measure<Combined>};
    int variants = compare ? 5 : 3;
    int different = 0, common = 0, fewer = 0, more = 0;
    double base = 0, goals = 0;
    for (int i = 0; i < count; ++i) {
        Board b = deal(rng);
        // 轮换先后顺序，尽量平摊冷缓存和 CPU 频率变化。
        for (int j = 0; j < variants; ++j) {
            int k = (i+j)%variants;
            stats[k].push_back(run[k](b,o));
        }
        auto a = stats[0].back(), p = stats[1].back(), g = stats[2].back();
        if (compare) {
            auto d = stats[3].back(), c = stats[4].back();
            if (a.nodes != d.nodes || a.steps != d.steps || g.nodes != c.nodes || g.steps != c.steps)
                throw runtime_error("Direct search differs on deal " + to_string(i));
        }
        different += a.nodes != p.nodes || a.steps != p.steps;
        if (a.steps && g.steps) {
            ++common;
            base += a.time;
            goals += g.time;
            fewer += g.nodes < a.nodes;
            more += g.nodes > a.nodes;
        }
    }
    report<Standard>("astra ",stats[0]);
    report<Packed>("packed",stats[1]);
    report<Goals>("goals ",stats[2]);
    if (compare) {
        report<Direct>("direct",stats[3]);
        report<Combined>("combo ",stats[4]);
    }
    cout << "packed different node/step counts=" << different
         << "  common=" << common << "  common_astra_ms=" << base << "  common_goals_ms=" << goals
         << "  goals_fewer_nodes=" << fewer << "  goals_more_nodes=" << more << endl;
}

template<class Policy>
void solveFile(const Board& b, Options o) {
    auto r = solve<Policy>(b,o);
    if (r.plan.empty()) throw runtime_error("No plan within budget");
    if (!verify(b,r.plan,o)) throw runtime_error("Replay failed");
    cout << r.elapsed << " ms, " << r.expanded << " nodes\n";
    show(b,r.plan,o.mode,cout);
}

// 在真实解法的每一次移动前后都检查压缩，包括从半局重新开始搜索的情况。
template<class Policy>
void checkPlan(Board start, const Options& o) {
    auto r = solve<Policy>(start,o);
    if (r.plan.empty() || !verify(start,r.plan,o)) throw runtime_error("Test replay failed");
    packed::testDirect(start,r.plan,o.mode);
    Board b = start, mid = start;
    for (size_t i = 0; i < r.plan.size(); ++i) {
        if (i == r.plan.size()/2) mid = b;
        packed::checkPosition(b,start);
        b.play(r.plan[i]);
        packed::checkPosition(b,mid);
        b.collect(o.mode);
        packed::checkPosition(b,start);
    }
}

int main(int argc,char** argv) try {
    if (argc == 2 && string(argv[1]) == "test") {
        packed::test();
        goals::test();
        Options o;
        o.threads = 1;
        o.opt = 0;
        for (auto file : {"example.txt","fullscreen.txt"}) {
            ifstream in(file);
            Board b = readBoard(in);
            for (bool click : {false,true}) {
                o.click = click;
                checkPlan<Standard>(b,o);
                checkPlan<Packed>(b,o);
                checkPlan<Goals>(b,o);
                checkPlan<Direct>(b,o);
                checkPlan<Combined>(b,o);
            }
            cout << file << " offline and click replays OK\n";
        }
        return 0;
    }
    if (argc < 3 || argc > 4 || (argc == 4 && string(argv[3]) != "--click"))
        throw runtime_error("experiments test | bench/check/compare/tune N | astra/packed/goals/direct/combo FILE [--click]");
    Options o;
    o.threads = 1;
    o.opt = 0;
    o.click = argc == 4;
    string mode = argv[1];
    if (mode == "bench" || mode == "check" || mode == "compare" || mode == "tune") {
        int count = stoi(argv[2]);
        if (count < 1 || count > 1000000) throw runtime_error("Expected 1..1000000 deals");
        if (mode == "tune") {
            tryWeight<8>(count,o);
            tryWeight<16>(count,o);
            tryWeight<24>(count,o);
            tryWeight<32>(count,o);
            tryWeight<48>(count,o);
        } else benchmark(count,o,mode == "bench" ? 125 : 126,mode == "compare");
    } else {
        ifstream file(argv[2]);
        Board b = readBoard(string(argv[2]) == "-" ? cin : file);
        if (mode == "astra") solveFile<Standard>(b,o);
        else if (mode == "packed") solveFile<Packed>(b,o);
        else if (mode == "goals") solveFile<Goals>(b,o);
        else if (mode == "direct") solveFile<Direct>(b,o);
        else if (mode == "combo") solveFile<Combined>(b,o);
        else throw runtime_error("Unknown solver");
    }
} catch (const exception& e) {
    cerr << e.what() << endl;
    return 1;
}
