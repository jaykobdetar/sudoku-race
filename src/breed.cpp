// Deterministic puzzle generation from independent random completed grids.
#include "race.hpp"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <random>
#include <string>
#include <vector>
using namespace sudoku;
extern "C" int count_solutions(const unsigned char*,unsigned char*,int,uint64_t);
Search kernel(const std::string&);
using Rng=std::mt19937_64;
static unsigned exact(const Grid& g,int limit=2) {Grid sol{};return count_solutions(g.data(),sol.data(),limit,0);}
static const char* family[]={"dense","sparse","minimal","local-unsat","multi","hard-both","primary-slow","scalar-slow","old-slow","easy-near-complete"};
static Grid minimized(Grid g,const Grid& full,Rng& rng) {
    std::array<int,81> order{};for(int i=0;i<81;++i)order[i]=i;std::shuffle(order.begin(),order.end(),rng);
    for(auto i:order)if(g[i]){g[i]=0;if(exact(g)!=1)g[i]=full[i];}return g;
}
static double effort(const Grid& g,const char* k) {
    std::atomic<unsigned> winning{0};Probe count;probe=&count;Grid out{};
    auto status=invoke(kernel(k),g.data(),out.data(),{&winning,1,true});probe=nullptr;
    if(status!=Status::solved||!verified(g,out))throw std::runtime_error("Generator witness mismatch");
    return std::log1p(count.seen[2]+3*count.seen[3]+3*count.seen[4]+count.seen[1]+count.seen[5]);
}
static double score(const Grid& g,int flavor){
    double a=effort(g,"challenger"),b=effort(g,"scalar"),c=effort(g,"old");
    if(flavor==5)return std::min({a,b,c});
    if(flavor==6)return a-.8*std::min(b,c);
    if(flavor==7)return b-.8*a;
    return c-.8*a;
}
static bool local(const Grid& g,int i,int d){
    for(int k=0;k<81;++k)if(g[k]==d&&(i/9==k/9 || i%9==k%9 || (i/27==k/27 && (i%9)/3==(k%9)/3)))return false;
    return true;
}
int generate(const std::string& path,uint64_t seed,int roots,int steps) {
    pin(2);Rng master(seed);std::ofstream file(path);
    if(!file)throw std::runtime_error("Cannot open fresh panel");
    for(int i=0;i<roots;++i) {
        int flavor=i%10; uint64_t origin=master();Rng rng(origin);
        Grid empty{},full{},g{};if(count_solutions(empty.data(),full.data(),1,rng())!=1)throw std::runtime_error("Missing grid");
        if(flavor<2||flavor==4||flavor==9) {
            std::array<int,81> order{};for(int j=0;j<81;++j)order[j]=j;std::shuffle(order.begin(),order.end(),rng);
            int n=flavor==0?30+rng()%18:flavor==1?5+rng()%12:flavor==4?17+rng()%8:64+rng()%18;
            for(int j=0;j<n;++j)g[order[j]]=full[order[j]];
            if(flavor==4 && exact(g)!=2){g[order[n-1]]=0;while(exact(g)!=2)g[order[--n]]=0;}
        } else {
            g=minimized(full,full,rng);
            if(flavor==3){
                std::vector<std::pair<int,int>> moves;
                for(int j=0;j<81;++j)if(!g[j])for(int d=1;d<=9;++d)if(d!=full[j]&&local(g,j,d))moves.emplace_back(j,d);
                if(moves.empty()) throw std::runtime_error("No locally compatible wrong clue");
                auto m=moves[rng()%moves.size()];g[m.first]=m.second;
            } else if(flavor>=5) {
                auto current=g;auto best=score(g,flavor),last=best;
                for(int p=0;p<steps;++p){
                    Grid child=current;int add=1+rng()%4;
                    while(add){auto j=rng()%81;if(!child[j]){child[j]=full[j];--add;}}
                    child=minimized(child,full,rng);if(child==current)continue;
                    auto value=score(child,flavor);
                    if(value>best){g=child;best=value;}
                    double temperature=(p%48<8)?.75:.17;
                    if(value>=last || std::generate_canonical<double,53>(rng)<std::exp((value-last)/temperature)){current=child;last=value;}
                    if(p%48==47){current=g;last=best;}
                }
            }
        }
        int n=exact(g);
        if((flavor==3&&n!=0)||((flavor==2 || (flavor>=5 && flavor<=8))&&n!=1))throw std::runtime_error("Generator status mismatch");
        file<<family[flavor]<<'\t'<<origin<<'\t'<<(n?1:0)<<'\t';for(auto digit:g)file<<char('0'+digit);file<<'\n';
    }
    return 0;
}
