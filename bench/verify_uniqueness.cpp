#include <array>
#include <fstream>
#include <iostream>
#include <string>
#include <cstdint>
#include <cstdlib>
extern "C" int count_solutions(const uint8_t*,uint8_t*,int,uint64_t);
int main(int argc,char**argv){
 if(argc!=2)return 2;
 std::ifstream f(argv[1]); if(!f)return 2;
 std::array<uint8_t,81> grid{},answer{};
 std::string row;
 while(std::getline(f,row)){
  if(!row.empty()&&row.back()=='\r')row.pop_back();
  if(row.empty())continue;
  if(row.size()!=81)return 3;
  for(int i=0;i<81;i++){char c=row[i];if(c!='.'&&(c<'0'||c>'9'))return 3;grid[i]=c=='.'?0:c-'0';}
  int count=count_solutions(grid.data(),answer.data(),2,0);
  std::cout << (count==2?"2+":count==1?"1":"0") << '\n';
 }
 return f.bad() || !std::cout;
}
