#include "race.hpp"
#include <algorithm>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>
using namespace sudoku;
Search kernel(const std::string&);
Grid parse_grid(const std::string&);
namespace {
void require(bool truth,const char* why){if(!truth)throw std::runtime_error(why);}
const Grid full=parse_grid("123456789456789123789123456234567891567891234891234567345678912678912345912345678");
std::atomic<unsigned> loser_entered{0},loser_exited{0},thread_count{0};
int slow(const unsigned char*g,unsigned char*out) {
    loser_entered.fetch_add(1);auto limit=now()+1000000;
    while(now()<limit){if(poll(Phase::scalar_branch)){loser_exited.fetch_add(1);return -1;} _mm_pause();}
    std::copy(full.begin(),full.end(),out);return g[0]&&g[1]==g[0]?0:1;
}
int quick(const unsigned char*g,unsigned char*out) {
    auto end=now()+30000;while(now()<end)_mm_pause();
    std::copy(full.begin(),full.end(),out);return g[0]&&g[1]==g[0]?0:1;
}
int corrupt(const unsigned char*,unsigned char*out){std::fill_n(out,81,1);return 1;}
int unexplained_cancel(const unsigned char*,unsigned char*){return -1;}
}
int safety_main(const std::string& panel) {
    pin(2);std::ifstream f(panel);std::vector<std::pair<Grid,int>> boards;
    std::string line;
    while(std::getline(f,line)){
        std::istringstream s(line);std::string group,id,g;int sat;
        if(s>>group>>id>>sat>>g)boards.emplace_back(parse_grid(g),sat);
    }
    require(!boards.empty(),"No test inputs");
    std::atomic<unsigned> flag{0};unsigned total=0,live=0;
    for(auto name:{"challenger","old","scalar","tdoku"}){
        auto engine=kernel(name); std::array<unsigned,unsigned(Phase::count)> reached{};
        for(auto& item:boards){
            auto& g=item.first;Grid output{};Probe census;probe=&census;
            auto plain=invoke(engine,g.data(),output.data(),{&flag,1,true});probe=nullptr;
            require(int(plain)==item.second && (plain!=Status::solved||verified(g,output)),"Uninterrupted kernel incorrect");
            for(unsigned ph=0;ph<reached.size();++ph){
                if(!census.seen[ph]||reached[ph]>=5)continue;
                for(unsigned visit: {1u,std::min(3u,census.seen[ph])}){
                    Probe hook;hook.phase=int(ph);hook.visit=visit;probe=&hook;
                    auto stopped=invoke(engine,g.data(),output.data(),{&flag,1,true});probe=nullptr;
                    require(stopped==Status::cancelled,"Cancelled search published an exact result");
                    auto next=invoke(engine,g.data(),output.data(),{&flag,1,true});
                    require(next==plain && (next!=Status::solved||verified(g,output)),"State carried across jobs");
                    ++total;
                }
                if(!reached[ph]) {
                    std::atomic<unsigned> arrived{0};
                    Probe hook;hook.phase=int(ph);hook.reached=&arrived;
                    std::thread sender([&](){pin(4);while(!arrived.load(std::memory_order_acquire))_mm_pause();flag.store(1,std::memory_order_release);});
                    probe=&hook;
                    auto stopped=invoke(engine,g.data(),output.data(),{&flag,1,true});
                    probe=nullptr; sender.join();flag.store(0);
                    require(stopped==Status::cancelled,"Live cross-core cancellation failed");++live;
                }
                ++reached[ph];
            }
        }
        require(reached[unsigned(Phase::entry)] && reached[unsigned(Phase::returning)],"Missing ABI boundary coverage");
        if(std::string(name)=="tdoku")require(reached[unsigned(Phase::tdoku_branch)],"No Tdoku search covered");
        else if(std::string(name)=="scalar")require(reached[2]&&reached[3],"Public scalar search missing");
        else require(reached[1]&&reached[2]&&reached[3]&&reached[4]&&reached[5]&&reached[6],"General engine phase missing");
        flag.store(1);Grid x{};require(invoke(engine,boards[0].first.data(),x.data(),{&flag,1,true})==Status::cancelled,"Armed cancellation lost");flag.store(0);
        std::cout<<name;for(auto v:reached)std::cout<<' '<<v;std::cout<<'\n';
    }
    unsigned races=0;
    for(bool sync:{false,true})for(bool reverse:{false,true})for(bool cancel:{false,true})for(unsigned delay:{0u,2000u}){
        Options o;o.sync=sync;o.cancel=cancel;o.primary=2;o.secondary=4;o.delay=delay;
        Race r(reverse?slow:quick,reverse?quick:slow,o);
        unsigned wins[2]{},cancelled=0;
        for(unsigned k=0;k<24;++k){
            Grid g{};if(k%2)g[0]=g[1]=1;
            Observation obs;auto a=r.solve<true>(g,&obs);r.finish(&obs);
            require(a.status==(k%2?Status::impossible:Status::solved),"Incorrect result in race lifecycle");
            if(a.status==Status::solved)require(verified(g,a.grid),"Race published a bad witness");
            ++wins[obs.winner];cancelled+=obs.statuses[1-obs.winner]==-1;
            if(k==5)usleep(2000); // let the persistent helper enter its futex wait
            ++races;
        }
        require(wins[reverse?1:0]>0,"Expected lane never won");
        if(cancel)require(cancelled>0,"Losing kernel never cancelled");
        else require(cancelled==0,"Disarmed kernel returned cancelled");
    }
    for(bool direct:{false,true}) for(bool bypass:{false,true}) {
        Options o;o.work_gate=3;o.direct_gate=direct;o.solo_if_busy=bypass;o.primary=2;o.secondary=4;
        Race guided(slow,quick,o);
        std::array<Observation,15> timings{};
        Grid mutable_input{};
        for(int i=0;i<15;++i){
            mutable_input[0]=mutable_input[1]=i%2?1:0;
            auto answer=guided.solve<true>(mutable_input,&timings[i]);
            require(answer.status==(i%2?Status::impossible:Status::solved),"Gated job leakage");
        }
        guided.finish();
        require(std::any_of(timings.begin(),timings.end(),[](auto& t){return t.winner==1;}),"Guide never activated");
        Race easy(quick,slow,o);Observation obs;Grid blank{};
        require(easy.solve<true>(blank,&obs).status==Status::solved,"Unassisted job failed");easy.finish();
        require(obs.statuses[1]==-2,"Unneeded helper was started");
    }
    for(bool help:{false,true}) for(unsigned len:{1u,2u,3u,7u,16u,32u}){
        Options o;o.primary=2;o.secondary=4;
        Race r(kernel("challenger"),kernel("scalar"),o);
        std::array<Grid,32> inputs;std::array<Answer,32> answers;std::array<Observation,32> obs{};
        for(int rep=0;rep<6;++rep){
            for(unsigned j=0;j<len;++j)inputs[j]=boards[(rep*37+j*53)%boards.size()].first;
            r.solve_batch<true>(inputs.data(),len,answers.data(),obs.data(),help);
            for(unsigned j=0;j<len;++j){
                auto& item=boards[(rep*37+j*53)%boards.size()];
                require(int(answers[j].status)==item.second && (!item.second||verified(item.first,answers[j].grid)),"Batch state leaked or reordered");
                require(obs[j].winner>=0 && obs[j].statuses[obs[j].winner]==item.second,"Invalid batch completion state");
            }
        }
    }
    for(Search broken:{corrupt,unexplained_cancel}) {
        for(bool sync:{false,true}) {
            Options o;o.sync=sync;o.primary=2;o.secondary=4;o.delay=100000000;
            Race r(broken,quick,o);bool rejected=false;
            try {Grid g{};r.solve<false>(g);}catch(const std::runtime_error&){rejected=true;}
            require(rejected,"Invalid terminal state accepted");
        }
    }
    std::cout<<"phase_cancellations "<<total<<" live_cross_core_stops "<<live<<" lifecycle_jobs "<<races<<" observed_stops "<<loser_exited.load()<<"\n";
    return 0;
}
