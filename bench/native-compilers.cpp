#include <array>
#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>
#include <time.h>
#include <sys/resource.h>
extern "C" int race_challenger(const unsigned char*,unsigned char*);
extern "C" int count_challenger(const unsigned char*);
using Byte=unsigned char;
using Grid=std::array<Byte,81>;
using Clock=std::chrono::steady_clock;
struct Result { uint64_t h=0; std::array<uint64_t,3> totals{}; bool operator==(const Result&) const=default; };
uint64_t cpu(){timespec t; if(clock_gettime(CLOCK_THREAD_CPUTIME_ID,&t))std::abort();return t.tv_sec*1000000000ull+t.tv_nsec;}
bool valid(const Byte* in, const Byte* out) {
  unsigned rows[9]{}, cols[9]{}, b[9]{};
  for(unsigned i=0;i<81;++i) {
    unsigned a=out[i];if(a<1||a>9||(in[i]&&in[i]!=a))return false;
    rows[i/9]|=1u<<a;cols[i%9]|=1u<<a;b[i/27*3+i%9/3]|=1u<<a;
  }
  for(unsigned i=0;i<9;++i)if(rows[i]!=1022||cols[i]!=1022||b[i]!=1022)return false;
  return true;
}
Result scan(const Byte* data,size_t n,bool count,bool check=false) {
  Result a;Grid solution;
  for(size_t i=0;i<n;++i) {
    const Byte* in=data+i*81;
    int k=count?count_challenger(in):race_challenger(in,solution.data());
    if(k<0||k>(count?2:1))std::exit(11); ++a.totals[k]; a.h=a.h*31+k;
    if(!count&&k){if(check&&!valid(in,solution.data()))std::exit(12);for(auto x:solution)a.h=31*a.h+x;}
  }
  return a;
}
int main(int argc,char** argv){
  if(argc!=6)return 2;
  std::ifstream in(argv[1]); if(!in)return 3;
  std::string x;std::vector<Grid> rows;
  while(std::getline(in,x)){
    Grid g; if(x.size()!=81)return 4;
    for(unsigned i=0;i<81;++i){if(x[i]=='.'||x[i]=='0')g[i]=0;else if(x[i]>='1'&&x[i]<='9')g[i]=x[i]-'0';else return 4;}rows.push_back(g);
  }
  bool count=std::string(argv[2])=="check";if(!count&&std::string(argv[2])!="first")return 4;
  size_t offset=std::stoul(argv[3]), rounds=std::stoul(argv[4]), repeats=std::stoul(argv[5]);
  if(offset>4095||rows.empty()||!rounds||!repeats)return 5;
  std::vector<Byte> buf(8192+rows.size()*81);
  Byte* data=buf.data()+((4096-(reinterpret_cast<uintptr_t>(buf.data()) & 4095))&4095)+offset;
  for(size_t i=0;i<rows.size();++i)std::copy(rows[i].begin(),rows[i].end(),data+81*i);
  auto expected=scan(data,rows.size(),count,true);
  for(size_t pass=0;pass<rounds;++pass) {
    rusage a{}, b{};getrusage(RUSAGE_THREAD,&a);auto c=cpu();auto wall=Clock::now();
    for(size_t rep=0;rep<repeats;++rep)if(scan(data,rows.size(),count)!=expected)return 8;
    auto elapsed=std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now()-wall).count();auto oncpu=cpu()-c;
    getrusage(RUSAGE_THREAD,&b);
    std::cout<<pass<<','<<rows.size()<<','<<repeats<<','<<offset<<','<<elapsed<<','<<oncpu<<','
      <<b.ru_nivcsw-a.ru_nivcsw<<','<<b.ru_nvcsw-a.ru_nvcsw<<','<<expected.h;
    for(auto z:expected.totals)std::cout<<','<<z;
    std::cout<<'\n';
  }
}
