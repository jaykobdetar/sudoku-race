#include "race.hpp"
#include <algorithm>
#include <cerrno>
#include <charconv>
#include <fstream>
#include <iostream>
#include <string>
#include <sys/mman.h>
#include <sys/socket.h>
#include <sys/wait.h>
using namespace sudoku;
extern "C" int race_challenger(const unsigned char*,unsigned char*);
namespace {
constexpr unsigned block_size=1024;
struct Shared {unsigned n=0;Grid grids[block_size],answers[block_size];int statuses[block_size];};
void solve_half(Shared& s,unsigned parity){
    for(unsigned i=parity;i<s.n;i+=2){auto& g=s.grids[i];auto& a=s.answers[i];
        int ok=race_challenger(g.data(),a.data());
        s.statuses[i]=(ok==0 || (ok==1&&verified(g,a)))?ok:-1;
    }
}
bool signal_peer(int fd,char c){
    ssize_t n;do{n=send(fd,&c,1,MSG_NOSIGNAL);}while(n<0&&errno==EINTR);return n==1;
}
int receive(int fd){char c;ssize_t n;do{n=recv(fd,&c,1,0);}while(n<0&&errno==EINTR);return n==1?c:-1;}
class Pair {
    Shared* s=nullptr;pid_t child=-1;int fd=-1;
public:
    Pair(int first,int other){
        void* mem=mmap(nullptr,sizeof(Shared),PROT_READ|PROT_WRITE,MAP_SHARED|MAP_ANONYMOUS,-1,0);
        if(mem==MAP_FAILED)throw std::runtime_error("Cannot allocate shared queue");
        s=new(mem) Shared{};int sock[2];
        if(socketpair(AF_UNIX,SOCK_STREAM,0,sock)){munmap(s,sizeof(*s));throw std::runtime_error("Cannot allocate worker channel");}
        child=fork();
        if(child==0){close(sock[0]);try{pin(other);if(!signal_peer(sock[1],1))_exit(2);
            while(receive(sock[1])==1){solve_half(*s,1);if(!signal_peer(sock[1],1))_exit(2);}
            _exit(0);}catch(...){_exit(2);}}
        close(sock[1]);fd=sock[0];
        if(child<0){close(fd);munmap(s,sizeof(*s));throw std::runtime_error("Cannot create independent worker");}
        try{pin(first);if(receive(fd)!=1)throw std::runtime_error("Worker failed to pin");}
        catch(...){shutdown_pair();throw;}
    }
    void shutdown_pair(){if(fd>=0){close(fd);fd=-1;}if(child>0){int st;while(waitpid(child,&st,0)<0&&errno==EINTR){}child=-1;}if(s){munmap(s,sizeof(*s));s=nullptr;}}
    ~Pair(){shutdown_pair();}
    Pair(const Pair&)=delete;
    void append(const Grid& g){s->grids[s->n++]=g;}
    unsigned size()const{return s->n;}
    void emit(bool flush){if(!s->n)return;
        if(!signal_peer(fd,1))throw std::runtime_error("Independent worker unavailable");
        solve_half(*s,0);if(receive(fd)!=1)throw std::runtime_error("Independent worker failed");
        char line[82];line[81]='\n';
        for(unsigned i=0;i<s->n;++i){if(s->statuses[i]==0)std::cout<<"UNSAT\n";
            else if(s->statuses[i]==1){for(unsigned j=0;j<81;++j)line[j]='0'+s->answers[i][j];std::cout.write(line,82);}
            else throw std::runtime_error("Invalid solver answer");}
        s->n=0;if(flush)std::cout.flush();
    }
};
int cpu_id(const char* s){unsigned n;auto end=s+std::char_traits<char>::length(s);auto r=std::from_chars(s,end,n);if(r.ec!=std::errc{}||r.ptr!=end||n>=CPU_SETSIZE)throw std::runtime_error("Invalid CPU");return n;}
int topology(int cpu,const char* property){std::ifstream in("/sys/devices/system/cpu/cpu"+std::to_string(cpu)+"/topology/"+property);int value;if(!(in>>value))throw std::runtime_error("Cannot inspect physical cores");return value;}
bool distinct(int a,int b){return topology(a,"core_id")!=topology(b,"core_id")||topology(a,"physical_package_id")!=topology(b,"physical_package_id");}
}
int independent_entry(int argc,char** argv)try{
    std::ios::sync_with_stdio(false);std::cin.tie(nullptr);int a=-1,b=-1;bool flush=false;
    for(int i=2;i<argc;++i){std::string key=argv[i];
        if(key=="--flush")flush=true;
        else if(key=="--help"){std::cout<<"Two independent pinned solver processes. Options: --primary-cpu N --secondary-cpu N --flush\n";return 0;}
        else if((key=="--primary-cpu"||key=="--secondary-cpu"||key=="--coordinator-cpu")&&i+1<argc){int n=cpu_id(argv[++i]);if(key=="--primary-cpu")a=n;if(key=="--secondary-cpu")b=n;}
        else throw std::runtime_error("Unknown independent-worker option "+key);
    }
    cpu_set_t allowed;CPU_ZERO(&allowed);if(sched_getaffinity(0,sizeof(allowed),&allowed))throw std::runtime_error("Cannot read CPU affinity");
    if(a<0)for(int i=0;i<CPU_SETSIZE;++i)if(CPU_ISSET(i,&allowed)&&i!=b){a=i;break;}
    if(a<0||!CPU_ISSET(a,&allowed))throw std::runtime_error("Primary core unavailable");
    if(b<0)for(int i=0;i<CPU_SETSIZE;++i)if(CPU_ISSET(i,&allowed)&&distinct(a,i)){b=i;break;}
    if(b<0||!CPU_ISSET(b,&allowed)||!distinct(a,b))throw std::runtime_error("Two physical cores required");
    Pair pool(a,b);std::string line;
    while(std::getline(std::cin,line)){if(!line.empty()&&line.back()=='\r')line.pop_back();if(line.empty())continue;
        Grid g{};bool valid=line.size()==81;if(valid)for(unsigned i=0;i<81;++i){
            char c=line[i];if(c=='.')continue;if(c<'0'||c>'9'){valid=false;break;}g[i]=c-'0';}
        if(!valid){pool.emit(flush);throw std::runtime_error("Expected 81 Sudoku cells");}
        pool.append(g);if(flush||pool.size()==block_size)pool.emit(flush);
    }
    pool.emit(flush);return std::cin.bad()||!std::cout?2:0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 2;}
