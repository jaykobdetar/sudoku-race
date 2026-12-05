#define PATH_ORDER 0
#define PATH_PIVOT 1
#include "digit_path.hpp"
#ifndef PATH_ORDER
#define PATH_ORDER 1
#endif
#ifndef PATH_PIVOT
#define PATH_PIVOT 1
#endif
#ifndef PATH_LIMIT
#define PATH_LIMIT 32
#endif
extern "C" int path_domains(const ternary::Domain* ds,uint8_t* out,int budget,uint32_t* counts){
    paths::Metrics m{};paths::Search engine(budget,out,m);engine.init_domains(ds);int r=engine.run<PATH_ORDER,PATH_PIVOT>();
    std::memcpy(counts,&m,sizeof(m));return r;
}
extern "C" int path_try(const uint8_t* g,uint8_t* out,int limit){
    paths::Metrics m{};paths::Search engine(limit,out,m);if(!engine.read(g))return 0;return engine.run<PATH_ORDER,PATH_PIVOT>();
}
extern "C" int path_construct(const uint8_t* g,uint8_t* out){return path_try(g,out,PATH_LIMIT)==1;}
#ifdef PATH_COMPLETE
extern "C" int solve(const uint8_t* g,uint8_t* out){return path_try(g,out,0);}
#endif
