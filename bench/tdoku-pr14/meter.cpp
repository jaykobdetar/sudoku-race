#include "witness.hpp"
#include <algorithm>
#include <chrono>
#include <dlfcn.h>
#include <fstream>
#include <iomanip>
#include <limits>
#include <vector>
#include <cstring>

extern "C" int solve_challenger_solo(const unsigned char*,unsigned char*);
using Tdk = size_t (*)(const char*,size_t,uint32_t,char*,size_t*);
struct Sum { uint64_t all = 0, uniq_hash = 14695981039346656037ull, guesses = 0; size_t ok = 0, uniq = 0; };
using Board = std::array<unsigned char,96>; // includes Tdoku format sentinel at byte 81
using Clock = std::chrono::steady_clock;
template<bool Tdoku, int Limit, bool Verify>
Sum measure(const std::vector<Board>& boards, const std::vector<unsigned char>& truth, Tdk tdk, uint32_t config) {
 Sum s;
 for (size_t i = 0; i < boards.size(); ++i) {
  Grid answer{};
  size_t ng = 0;
  int v;
  if (Tdoku) {
    v = int(tdk(reinterpret_cast<const char*>(boards[i].data()), Limit, config,
                reinterpret_cast<char*>(answer.data()), &ng));
  } else {
    v = solve_challenger_solo(boards[i].data(),answer.data());
  }
  if (Verify) {
   if (v != (Limit==1 ? int(truth[i]!=0) : int(truth[i]))) {
    std::cerr << "Status mismatch in row " << i+1 << "\n"; std::exit(4);
   }
   s.guesses += ng;
  }
  if (v) {
   ++s.ok;
   if (Limit==1) {
    if (Tdoku) for (auto& d: answer) d -= '0';
    s.all+=checksum(answer);
    if (Verify) {
     Grid g; std::copy_n(boards[i].data(),81,g.data());
     if (Tdoku) for (auto& d: g) d = d=='.' ? 0 : d-'0';
     require(valid(g,answer),"invalid solution");
     if (truth[i]==1) {++s.uniq;unique_mix(s.uniq_hash,i,answer);}
    }
   }
  }
 }
 return s;
}
template<bool Tdoku>
void timed(const std::vector<Board>& boards, const std::vector<unsigned char>& labels, Tdk f, uint32_t config) {
 auto expected=measure<Tdoku,1,true>(boards,labels,f,config);
 auto warm=measure<Tdoku,1,false>(boards,labels,f,config);
 require(expected.ok==warm.ok && expected.all==warm.all,"warmup differs");
 double best = std::numeric_limits<double>::infinity();
 for (int r=0;r<3;++r) {
  auto start=Clock::now();
  auto s=measure<Tdoku,1,false>(boards,labels,f,config);
  auto ns=std::chrono::duration<double,std::nano>(Clock::now()-start).count();
  require(expected.ok==s.ok && expected.all==s.all,"timed checksum differs");best=std::min(best,ns/boards.size());
 }
 std::cout<<std::fixed<<std::setprecision(3)<<"{\"ns\":"<<best<<",\"grids\":"<<boards.size()
  <<",\"sat\":"<<expected.ok<<",\"unique\":"<<expected.uniq<<",\"guesses1\":"<<expected.guesses
  <<",\"hash\":\""<<std::hex<<expected.all<<"\",\"unique_hash\":\""<<expected.uniq_hash<<"\"}\n";
}
int main(int argc,char** argv) {
 require(argc==5,"meter release|LIBTDOKU.so CORPUS LABELS time|count");
 const std::string arm=argv[1],mode=argv[4]; const bool own=arm=="release";
 require(mode=="time"||(mode=="count"&&!own),"invalid mode");
 const uint32_t config=0;
 Tdk fn=nullptr;
 if (!own) {
  auto so=dlopen(arm.c_str(),RTLD_NOW|RTLD_LOCAL);
  if (!so) {std::cerr<<dlerror()<<"\n";return 8;}
  fn=reinterpret_cast<Tdk>(dlsym(so,"TdokuSolverDpllTriadSimd"));require(fn!=nullptr,"missing Tdoku function");
 }
 std::ifstream p(argv[2]),t(argv[3]);require(bool(p)&&bool(t),"missing input");
 std::vector<Board> grids;
 std::vector<unsigned char> labels;
 std::string line, truth;
 while(std::getline(p,line)) {
  require(bool(std::getline(t,truth)),"missing row label");
  auto g=decode(line);
  if(!own) for (auto& d: g) d=d ? '0'+d : '.';
  Board padded{}; std::copy_n(g.data(),81,padded.data()); grids.push_back(padded);labels.push_back(label(truth));
 }
 require(!grids.empty()&&p.eof()&&!std::getline(t,truth),"row count mismatch");
 if (mode=="count") {
  const auto s=measure<true,2,true>(grids,labels,fn,config);
  std::cout<<"{\"grids\":"<<grids.size()<<",\"sat\":"<<s.ok<<",\"guesses2\":"<<s.guesses<<"}\n";
 } else if (own) timed<false>(grids,labels,fn,config);
 else timed<true>(grids,labels,fn,config);
}
