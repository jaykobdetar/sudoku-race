#include <array>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <string>
#include <vector>
extern "C" int count_challenger(const unsigned char*);
using Grid=std::array<unsigned char,81>;
using C=std::array<uint64_t,4>;
C run(const std::vector<Grid>& in){
 C c{};
 for(const auto& g:in){ int n=count_challenger(g.data()); if(n<0||n>2)std::exit(4); ++c[n];c[3]=31*c[3]+n;}
 return c;
}
int main(int argc,char**argv){
 if(argc!=3)return 2;
 std::ifstream input(argv[1]);if(!input)return 2;
 std::vector<Grid> in;std::string line;
 while(std::getline(input,line)){
  if(!line.empty()&&line.back()=='\r')line.pop_back();
  if(line.empty()||line[0]=='#')continue;
  if(line.size()!=81)return 3;
  Grid g;
  for(unsigned i=0;i<81;++i){char c=line[i];if(c!='.'&&(c<'0'||c>'9'))return 3;g[i]=c=='.'?0:c-'0';}
  in.push_back(g);
 }
 if(in.empty()||input.bad())return 3;
 auto expected=run(in);if(run(in)!=expected)return 4;
 double best=std::numeric_limits<double>::infinity(); const unsigned rounds=std::stoul(argv[2]);
 for(unsigned i=0;i<rounds;++i){auto t=std::chrono::steady_clock::now();auto c=run(in);
  auto ns=std::chrono::duration<double,std::nano>(std::chrono::steady_clock::now()-t).count();
  if(c!=expected)return 4;
  best=std::min(best,ns/in.size());
 }
 std::cout<<std::fixed<<std::setprecision(3)<<best<<" ns/board ["<<in.size()<<" puzzles, "<<expected[0]<<" zero, "<<expected[1]<<" unique, "<<expected[2]<<" multiple, 1t, best/"<<rounds<<", sum "<<std::hex<<expected[3]<<"]\n";
}
