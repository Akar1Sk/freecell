#pragma once
#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstring>
#include <deque>
#include <fstream>
#include <iostream>
#include <mutex>
#include <sstream>
#include <stdexcept>
#include <thread>
#include <vector>

namespace fc {
using namespace std;
using Clock = chrono::steady_clock;
inline double ms(Clock::time_point t){ return chrono::duration<double,milli>(Clock::now()-t).count(); }
using U = uint8_t;
constexpr char suits[]="CDSH", ranks[]="-A23456789TJQK", places[]="12345678abcdH";
inline int rankOf(int c){return c>>2;}
inline int suit(int c){return c&3;}
inline string name(int c){return string{ranks[c>>2],suits[c&3]};}
inline bool fits(int c,int dest){return (rankOf(c)+1==rankOf(dest)) && ((c^dest)&1);}
inline int parseCard(string s){
    for(char &c:s)c=toupper((unsigned char)c);
    if(s.starts_with("10")) s.replace(0,2,"T");
    for(int i=4;i<56;i++)if(name(i)==s)return i;
    throw runtime_error("Invalid card "+s);
}
struct Move{ U from,to,n; };
using Plan=vector<Move>;
// 普通牌面和压缩牌面共用自动收牌判定，避免规则在两份实现间漂移。
inline bool safeToCollect(const U* home,int c,int mode){
    int r=rankOf(c),s=suit(c);
    if(!mode||!c||home[s]+1!=r)return false;
    int low=min(home[s^1],home[s^3]);
    return r<=2||low>=r-1||(mode==2&&low>=r-2&&home[s^2]>=r-3);
}
struct Board{
    // At most six original cards under a descending run of length <= 13.
    U col[8][20]{}, len[8]{}, cell[4]{}, home[4]{};
    int at(int a,int i)const{return col[a][i];}
    int movable(int a,int cap)const{
        if(a>=8)return 1;
        int n=len[a],run=1;
        while(run<min(n,cap)&&fits(col[a][n-run],col[a][n-run-1]))run++;
        return run;
    }
    int top(int i)const{return i<8?(len[i]?col[i][len[i]-1]:0):cell[i-8];}
    bool won()const{return home[0]+home[1]+home[2]+home[3]==52;}
    // Every group must be transferable using only the four temporary
    // cells. Empty tableau columns can be targets, never extra capacity.
    int capacity()const{return 1+count(cell,cell+4,0);}
    bool legal(Move m)const{
        int a=m.from,b=m.to,n=m.n;
        if(!n||a>=12||b>12||a==b||!top(a)||n>(a<8?len[a]:1))return false;
        int c=top(a);
        if(b==12)return n==1&&home[suit(c)]+1==rankOf(c);
        if(b>=8)return n==1&&!top(b);
        if(n>capacity()||len[b]+n>20)return false;
        for(int j=2;j<=n;j++){
            int d=col[a][len[a]-j];
            if(!fits(c,d))return false;
            c=d;
        }
        return !len[b]||fits(c,top(b));
    }
    void play(Move m){
        int a=m.from,b=m.to,n=m.n,c=top(a);
        if(b==12)home[suit(c)]++;
        else if(b>=8)cell[b-8]=c;
        else{
            if(a>=8)col[b][len[b]]=c;
            else for(int j=0;j<n;j++)col[b][len[b]+j]=col[a][len[a]-n+j];
            len[b]+=n;
        }
        if(a<8)len[a]-=n;else cell[a-8]=0;
    }
    // mode 0: explicit foundations, 1: conservative, 2: maximal safe.
    bool safe(int c,int mode)const{
        return safeToCollect(home,c,mode);
    }
    void collect(int mode,Plan *out=nullptr){
        if(!mode)return;
        bool changed;
        do{
            changed=false;
            for(U i=0;i<12;i++)while(safe(top(i),mode)){
                Move m{i,12,1};play(m);changed=true;
                if(out)out->push_back(m);
            }
        }while(changed);
    }
    void print(ostream &o)const{
        for(int i=0;i<8;i++){
            for(int j=0;j<len[i];j++)o<<(j?" ":"")<<name(col[i][j]);
            o<<"\n";
        }
    }
};
inline Board readBoard(istream &in){
    Board b;bool seen[56]{};
    for(int i=0;i<8;i++)for(int j=0;j<6+(i<4);j++){
        string s;if(!(in>>s))throw runtime_error("Expected 52 cards in column order");
        int c=parseCard(s);if(seen[c])throw runtime_error("Duplicate "+s);
        seen[c]=true;b.col[i][b.len[i]++]=c;
    }
    string extra;if(in>>extra)throw runtime_error("Unexpected "+extra);
    return b;
}
struct Options{
    int mode=1,threads=8,opt=20,limit=3000,interval=270,settle=14;
    bool single=false,click=false,emptyFirst=false;
    int maxRows=20;
};
// Keep all piles at their normal pitch when possible. For difficult deals
// allow long columns, but never target a buried strip in one of them.
inline bool reachable(const auto &b,Move m,const Options &o){
    if(m.to<8 && b.len[m.to]+m.n>o.maxRows)return false;
    if(m.n>1&&(o.single||b.len[m.from]>8))return false;
    return true;
}
// A click identifies only a source and a stack length. Model the game's
// destination preference. The full input sequence is determined before play.
inline int clickTarget(const auto &b,int a,int n,bool emptyFirst){
    int c=b.top(a);
    if(n==1&&b.home[suit(c)]+1==rankOf(c))return 12;
    if(n>1){
        if(a>=8||n>b.len[a])return -1;
        c=b.at(a,b.len[a]-n);
    }
    int empty=-1;
    for(int d=0;d<8;d++){
        if(a==d)continue;
        if(!b.len[d]){if(empty<0)empty=d;}
        else if(fits(c,b.top(d)))return d;
    }
    if(emptyFirst&&empty>=0&&a<8&&n!=b.len[a])return empty;
    if(n==1&&a<8)for(int i=8;i<12;i++)if(!b.top(i))return i;
    return empty;
}
inline bool allowed(const Board &b,Move m,const Options &o){
    return reachable(b,m,o)&&(!o.click||clickTarget(b,m.from,m.n,o.emptyFirst)==m.to);
}
struct Result{ Plan plan; uint64_t expanded=0; double elapsed=0; };
// Independent check: physically park the n-1 covering cards, move the
// exposed card, then rebuild the run. No capacity formula or group move.
inline bool auditGroup(const Board &before,Move m){
    if(m.n==1)return true;
    if(m.n<2||m.from>=8||m.to>=8||m.from==m.to)return false;
    Board t=before;
    int parked[4],used=0;
    for(int i=0;i<4&&used<m.n-1;i++){
        if(t.cell[i])continue;
        if(!t.len[m.from])return false;
        t.cell[i]=t.col[m.from][--t.len[m.from]];
        parked[used++]=i;
    }
    if(used!=m.n-1||!t.len[m.from])return false;
    auto place=[&](int card){
        int dest=t.top(m.to);
        if(dest){
            bool redCard=suit(card)==1||suit(card)==3;
            bool redDest=suit(dest)==1||suit(dest)==3;
            if(redCard==redDest||rankOf(dest)-rankOf(card)!=1)return false;
        }
        if(t.len[m.to]>=20)return false;
        t.col[m.to][t.len[m.to]++]=card;
        return true;
    };
    if(!place(t.col[m.from][--t.len[m.from]]))return false;
    while(used){
        int slot=parked[--used];
        if(!place(t.cell[slot]))return false;
        t.cell[slot]=0;
    }
    return true;
}
inline bool verify(Board b,const Plan &p,const Options &o){
    for(auto m:p){
        if(!b.legal(m)||!allowed(b,m,o)||!auditGroup(b,m))return false;
        b.play(m);b.collect(o.mode);
    }
    return b.won();
}
// Close gaps left by independent moves and replace detours with direct transfers.
inline void shorten(Board start,Plan &p,const Options &o){
    int mode=o.mode;
    for(int pass=0;pass<3;pass++){
        size_t old=p.size();
        Board b=start;
        for(size_t i=0;i<p.size();i++){
            for(size_t j=min(p.size()-1,i+16);j>i;j--){
                Move m=p[i],end=p[j];
                bool join=m.to==end.from && m.n==end.n && m.from!=end.to;
                if(join)m.to=end.to;
                else if(m.to!=end.from||m.from!=end.to)continue;
                Board t=b;
                if(join){
                    if(!t.legal(m)||!allowed(t,m,o))continue;
                    t.play(m);t.collect(mode);
                }
                for(size_t k=i+1;k<p.size();k++)if(k!=j){
                    if(!t.legal(p[k])||!allowed(t,p[k],o))break;
                    t.play(p[k]);t.collect(mode);
                }
                if(t.won()){
                    p.erase(p.begin()+j);
                    if(join)p[i]=m;else p.erase(p.begin()+i);
                    break;
                }
            }
            if(i==p.size())break;
            b.play(p[i]);b.collect(mode);
            if(b.won()){p.resize(i+1);break;}
        }
        if(p.size()==old)break;
    }
}
using Hash=uint64_t;
constexpr auto keys=[]{
    array<array<Hash,56>,56> k{};
    Hash x=948290432781ULL;
    for(auto &row:k)for(auto &v:row){
        x^=x<<13;x^=x>>7;x^=x<<17;v=x;
    }
    return k;
}();
// Each card points to its parent, a column root (0), or a free cell (1).
// This identifies a position up to permutations of columns and free cells.
inline Hash hashBoard(const Board &b){
    Hash h=9813123;
    for(int a=0;a<8;a++){
        int prev=0;
        for(int j=0;j<b.len[a];j++){
            int c=b.col[a][j]; h^=keys[c][prev];prev=c;
        }
    }
    for(int c:b.cell)if(c)h^=keys[c][1];
    return h;
}
struct Weights{int home,broken,cell,empty,buried,depth,noise;};
constexpr Weights styles[]={
    {26,37,17,26,10,4,0},{12,32,15,19,14,5,2},{35,26,17,32,6,2,4},
    {17,41,12,23,7,7,1},{20,36,19,22,18,3,5},{9,28,13,14,5,4,3},
    {9,35,19,18,0,1,0},{7,22,12,12,6,0,12},{45,15,2,5,19,0,6},{15,26,14,21,9,0,7},
    {16,42,17,22,13,0,1},{12,42,17,23,1,0,1}
};
inline int evaluate(const Board &b,const Weights &w,int depth){
    int home=0,broken=0,free=0,empty=0,buried=0;
    for(int c:b.home)home+=c;
    for(int c:b.cell)free+=!c;
    for(int a=0;a<8;a++){
        int n=b.len[a],above=0;
        empty+=!n;
        for(int j=n-1;j>=0;j--){
            int c=b.col[a][j];
            int gap=rankOf(c)-b.home[suit(c)];
            if(gap<=2)buried+=(3-gap)*above;
            if(j&&!fits(c,b.col[a][j-1])){above++;broken++;}
        }
    }
    return w.home*home-w.broken*broken+w.cell*free+w.empty*empty-w.buried*buried-w.depth*depth;
}
// Context 由一次搜索共享。默认策略直接引用初始牌局，压缩直算版还会缓存前缀。
struct Standard {
    using State = Board;
    using Context = const Board&;
    static const Board& initial(const Board& b,Context) { return b; }
    static const Board& store(const Board& b) { return b; }
    static const Board& load(const Board& b, const Board&) { return b; }
    struct Guide {
        explicit Guide(const auto&) {}
        int bonus(Move) const { return 0; }
    };
};
template<class Policy>
struct SearchNode{typename Policy::State b;int parent,depth;Move move;};
using Node=SearchNode<Standard>;
struct Entry{
    int score,parent; Move move;
    bool operator<(const Entry& other)const{
        return score!=other.score?score<other.score:parent<other.parent;
    }
};
struct Shared{
    Clock::time_point start=Clock::now();
    atomic<int> best{1000000},stop;
    explicit Shared(int limit):stop(limit){}
};
template<class Policy=Standard>
inline bool search(Board start,const Options &o,Shared &shared,int id,Result &out,size_t budget=180000){
    auto w=styles[id%size(styles)];
    if(id>=12){
        w.noise=3+id%11;
        w.depth=3+(id/7)%9;
        w.home=4+(id/11)%23;
    }
    deque<SearchNode<Policy>> nodes;
    vector<Entry> heap;
    heap.reserve(4096);
    vector<Hash> seen(16384);
    size_t used=0;
    auto mark=[&](Hash h){
        if(used*4>=seen.size()*3){
            vector<Hash> bigger(seen.size()*2);
            for(auto k:seen)if(k){
                size_t a=k&(bigger.size()-1);
                while(bigger[a])a=(a+1)&(bigger.size()-1);
                bigger[a]=k;
            }
            seen.swap(bigger);
        }
        if(!h)h=1;
        size_t a=h&(seen.size()-1);
        while(seen[a]){
            if(seen[a]==h)return false;
            a=(a+1)&(seen.size()-1);
        }
        seen[a]=h;used++;return true;
    };
    typename Policy::Context context(start);
    const auto& root=Policy::initial(start,context);
    mark(hashBoard(start));
    heap.push_back({0,-1,{}});
    while(!heap.empty()&&nodes.size()<budget&&heap.size()<1200000){
        if(!(out.expanded%64)&&ms(shared.start)>=shared.stop.load())return false;
        pop_heap(heap.begin(),heap.end());
        auto e=heap.back();heap.pop_back();
        auto b=root;int depth=0;
        if(e.parent!=-1){
            auto &p=nodes[e.parent];b=Policy::load(p.b,context);depth=p.depth+1;
            b.play(e.move);b.collect(o.mode);
        }
        if(b.won()){
            Plan path;
            for(;e.parent!=-1;){
                path.push_back(e.move);
                auto &p=nodes[e.parent];e.move=p.move;e.parent=p.parent;
            }
            reverse(path.begin(),path.end());
            shorten(start,path,o);
            if(out.plan.empty()||path.size()<out.plan.size())out.plan=move(path);
            int target=int(ms(shared.start))+o.opt;
            int limit=shared.stop.load();
            while(target<limit&&!shared.stop.compare_exchange_weak(limit,target)){}
            int best=shared.best.load(),len=(int)out.plan.size();
            while(len<best&&!shared.best.compare_exchange_weak(best,len)){}
            return false;
        }
        if(depth>=shared.best+8)continue;
        int parent=nodes.size();nodes.push_back({Policy::store(b),e.parent,depth,e.move});out.expanded++;
        // 每个展开的父局面只算一次子目标，多个候选移动共享。
        typename Policy::Guide guide(b);
        auto push=[&](int a,int d,int n){
            Move m{U(a),U(d),U(n)};
            if(!reachable(b,m,o))return;
            auto t=b;t.play(m);t.collect(o.mode);
            Hash h=hashBoard(t);
            if(!mark(h))return;
            int score=t.won()?1000000:evaluate(t,w,depth+1)+guide.bonus(m);
            if(w.noise)score+=int((h*(id*2+1))>>60)*w.noise/4;
            heap.push_back({score,parent,m});push_heap(heap.begin(),heap.end());
        };
        int slot=8,empty=-1,cap=b.capacity();
        while(slot<12&&b.top(slot))slot++;
        for(int i=0;i<8;i++)if(!b.len[i]){empty=i;break;}
        for(int a=0;a<12;a++){
            int c=b.top(a);
            if(!c)continue;
            int count=a<8?b.len[a]:1,run=o.single?1:b.movable(a,cap);
            if(o.click){
                for(int n=1;n<=run;n++){
                    int d=clickTarget(b,a,n,o.emptyFirst);
                    if(d<0)continue;
                    if(d<8&&!b.len[d]&&a<8&&n==count)continue;
                    push(a,d,n);
                }
                continue;
            }
            if(rankOf(c)==b.home[suit(c)]+1)push(a,12,1);
            if(a<8&&slot<12)push(a,slot,1);
            for(int d=0;d<8;d++){
                if(a==d||!b.len[d])continue;
                int n=rankOf(b.top(d))-rankOf(c);
                if(n>=1&&n<=run&&fits(n==1?c:b.at(a,count-n),b.top(d)))push(a,d,n);
            }
            if(empty>=0)for(int n=run;n>=1;n--)
                if(a>=8||count!=n)push(a,empty,n);
        }
    }
    return !heap.empty();
}
// Favor routes with unambiguous landing piles and short columns.
inline int routeCost(Board b,const Plan &p,const Options &o){
    int cost=100*int(p.size());
    if(!o.click)return cost;
    for(auto m:p){
        if(m.to<8&&b.len[m.to]+m.n>8)cost+=150;
        if(m.to<8&&b.len[m.to]){
            int card=m.n==1?b.top(m.from):b.col[m.from][b.len[m.from]-m.n];
            for(int i=0;i<8;i++)
                if(i!=m.from&&i!=m.to&&fits(card,b.top(i)))cost+=350;
        }
        b.play(m);b.collect(o.mode);
    }
    return cost;
}
template<class Policy=Standard>
inline Result solveLimited(Board start,const Options &o){
    Shared shared(o.limit);
    vector<Result> answers(o.threads);
    vector<jthread> workers;
    // Use spare time after the first win to reroute progressively shorter prefixes.
    mutex guard;
    Plan champion;
    auto worker=[&](int i){
        auto &answer=answers[i];
        bool cap=search<Policy>(start,o,shared,i,answer);
        if(!o.opt)return cap;
        unsigned x=(i+1)*1009;
        while(ms(shared.start)<shared.stop.load()){
            Plan p;
            {
                lock_guard lock(guard);
                if(!answer.plan.empty()&&(champion.empty()||routeCost(start,answer.plan,o)<routeCost(start,champion,o)))
                    champion=answer.plan;
                if(champion.empty())break;
                p=champion;
            }
            x=x*1664525u+1013904223u;
            size_t keep=(x%100)*p.size()/125;
            p.resize(keep);
            Board mid=start;
            for(auto m:p){mid.play(m);mid.collect(o.mode);}
            Shared local(shared.stop.load());
            local.start=shared.start;
            Result suffix;
            search<Policy>(mid,o,local,12+(x>>10)%100000,suffix,600);
            answer.expanded+=suffix.expanded;
            if(suffix.plan.empty())continue;
            p.insert(p.end(),suffix.plan.begin(),suffix.plan.end());
            shorten(start,p,o);
            if(answer.plan.empty()||routeCost(start,p,o)<routeCost(start,answer.plan,o))answer.plan=move(p);
        }
        return cap;
    };
    for(int i=1;i<o.threads;i++)workers.emplace_back(worker,i);
    bool capped=worker(0);workers.clear();
    if(capped&&shared.best.load()==1000000&&ms(shared.start)<o.limit)
        search<Policy>(start,o,shared,0,answers[0],2500000);
    Result result;
    for(auto &a:answers){
        result.expanded+=a.expanded;
        if(a.plan.empty())continue;
        if(!verify(start,a.plan,o))throw runtime_error("Internal replay error");
        if(result.plan.empty()||routeCost(start,result.plan,o)>routeCost(start,a.plan,o))result.plan=move(a.plan);
    }
    result.elapsed=ms(shared.start);return result;
}
template<class Policy=Standard>
inline Result solve(Board start,const Options &o){
    Options first=o;
    first.maxRows=8;
    first.limit=min(o.limit,80);
    Result r=solveLimited<Policy>(start,first);
    if(!r.plan.empty()||r.elapsed>=o.limit)return r;
    Options backup=o;
    backup.maxRows=20;
    backup.limit=max(1,o.limit-int(r.elapsed));
    Result next=solveLimited<Policy>(start,backup);
    next.elapsed+=r.elapsed;next.expanded+=r.expanded;
    return next;
}
}


