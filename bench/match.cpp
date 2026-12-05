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
extern "C" int race_challenger(const unsigned char*,unsigned char*);
using Grid=std::array<unsigned char,81>;
using clock_type=std::chrono::steady_clock;
struct Count { uint64_t sum=0, n=0; };
bool valid(const Grid& g,const Grid& out){
 unsigned rows[9]{},cols[9]{},boxes[9]{};
 for(unsigned i=0;i<81;++i){
  unsigned a=out[i]; if(a<1||a>9||(g[i]&&g[i]!=a))return false;
  rows[i/9]|=1u<<a;cols[i%9]|=1u<<a;boxes[i/27*3+i%9/3]|=1u<<a;
 }
 for(unsigned i=0;i<9;++i)if(rows[i]!=1022||cols[i]!=1022||boxes[i]!=1022)return false;
 return true;
}
Count run(const std::vector<Grid>& in,bool verify=false){
 Count c;
 for(const auto& g:in){ Grid out;
  int n=race_challenger(g.data(),out.data());
  if(n<0||n>1)std::exit(4);
  if(n){ if(verify&&!valid(g,out))std::exit(5);
    uint64_t h=0;for(unsigned a:out)h=31*h+a;
    c.sum+=h;++c.n;
  }
 }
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
 Count expected=run(in,true); auto warm=run(in);
 if(warm.sum!=expected.sum||warm.n!=expected.n)return 4;
 double best=std::numeric_limits<double>::infinity(); const unsigned rounds=std::stoul(argv[2]);
 for(unsigned i=0;i<rounds;++i){auto t=clock_type::now();auto c=run(in);
  auto ns=std::chrono::duration<double,std::nano>(clock_type::now()-t).count();
  if(c.sum!=expected.sum||c.n!=expected.n)return 4;
  best=std::min(best,ns/in.size());
 }
 std::cout<<std::fixed<<std::setprecision(3)<<best<<" ns/board ["<<in.size()<<" puzzles, "<<expected.n<<" ok, 1t, best/"<<rounds<<", sum "<<std::hex<<expected.sum<<"]\n";
}
