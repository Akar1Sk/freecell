#pragma once
#include "solver.hpp"
#include <random>
#include <numeric>
#include <iomanip>
namespace fc {
inline void show(Board b,const Plan& p,int mode,ostream &out){
    int i=0,automatic=0,tallest=7;
    for(auto m:p){
        int a=m.from,c=m.n==1?b.top(a):b.col[a][b.len[a]-m.n];
        out<<setw(3)<<++i<<"  "<<places[a]<<" -> "<<places[m.to]<<"  "<<name(c);
        if(m.n>1)out<<" x"<<int(m.n)<<"  [free="<<b.capacity()-1<<", max="<<b.capacity()<<"]";
        b.play(m);
        tallest=max(tallest,int(*max_element(b.len,b.len+8)));
        Plan autoMoves;b.collect(mode,&autoMoves);
        if(autoMoves.size())out<<"  (+"<<autoMoves.size()<<")";
        automatic+=autoMoves.size();
        out<<"\n";
    }
    out<<"Longest column: "<<tallest<<" cards\n";
    out<<p.size()<<" inputs, "<<automatic<<" automatic, "<<(b.won()?"verified":"incomplete")<<"\n";
}
inline int bench(int n,Options o){
    mt19937 rng(125);
    vector<double> times;
    int missed=0,inputs=0,shortPlans=0;
    auto t=Clock::now();
    for(int i=0;i<n;i++){
        U d[52];iota(d,d+52,4);shuffle(d,d+52,rng);
        Board b;
        for(int j=0;j<52;j++)b.col[j%8][b.len[j%8]++]=d[j];
        Result r=solve(b,o);
        if(r.plan.empty()){
            cout<<"Miss "<<i<<" expanded "<<r.expanded<<endl;b.print(cout);missed++;
        }else{
            inputs+=r.plan.size();times.push_back(r.elapsed);
            Options strict=o;strict.maxRows=8;
            shortPlans+=verify(b,r.plan,strict);
        }
    }
    sort(times.begin(),times.end());
    cout<<fixed<<setprecision(3)<<times.size()<<"/"<<n<<" verified, total "<<ms(t)<<" ms";
    if(times.size())cout<<", median "<<times[times.size()/2]<<" ms, p95 "<<times[times.size()*95/100]
        <<" ms, max "<<times.back()<<" ms, avg inputs "<<double(inputs)/times.size();
    cout<<", "<<shortPlans<<" plans with <=8 rows"<<endl;return missed?2:0;
}
}
