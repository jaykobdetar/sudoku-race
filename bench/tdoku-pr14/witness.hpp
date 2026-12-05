#pragma once
#include <array>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <string>
using Grid=std::array<unsigned char,81>;
inline void require(bool flag,const char* why){if(!flag){std::cerr<<why<<'\n';std::exit(4);}}
inline void uncr(std::string& s){if(!s.empty()&&s.back()=='\r')s.pop_back();}
inline Grid decode(std::string s){
 uncr(s); require(s.size()==81,"row width");
 Grid result; for(unsigned i=0;i<81;i++){const char c=s[i];require(c=='.'||(c>='0'&&c<='9'),"nondigit");result[i]=c=='.'?0:c-'0';}
 return result;
}
inline bool valid(const Grid& g,const Grid& out){
 unsigned rows[9]{},cols[9]{},boxes[9]{};
 for(unsigned i=0;i<81;i++){
  unsigned a=out[i];if(a<1||a>9||(g[i]&&g[i]!=a))return false;
  rows[i/9]|=1u<<a;cols[i%9]|=1u<<a;boxes[i/27*3+i%9/3]|=1u<<a;
 }
 for(unsigned i=0;i<9;i++)if(rows[i]!=1022||cols[i]!=1022||boxes[i]!=1022)return false;
 return true;
}
inline uint64_t checksum(const Grid& out){uint64_t h=0;for(unsigned a:out)h=31*h+a;return h;}
// Additional sequence checksum on puzzles certified to have one answer.
inline void unique_mix(uint64_t& h,size_t row,const Grid& out){
 h^=row; h*=1099511628211ull; for(auto n:out){h^=n;h*=1099511628211ull;}
}
inline unsigned label(const std::string& line){
 if(line=="0")return 0;
 if(line=="1")return 1;
 if(line=="2+")return 2;
 require(false,"invalid truth label");return 3;
}
