#include "calibration.hpp"
#include "selection.hpp"
#include "solo_challenger.hpp"
#include <algorithm>
#include <charconv>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>
#include <vector>
using namespace sudoku;
extern "C" int race_old(const unsigned char*,unsigned char*);
extern "C" int race_scalar(const unsigned char*,unsigned char*);
extern "C" int race_tdoku(const unsigned char*,unsigned char*);
Search kernel(const std::string& name) {
    if(name=="challenger")return race_challenger;
    if(name=="old")return race_old;
    if(name=="scalar")return race_scalar;
    if(name=="tdoku")return race_tdoku;
    throw std::runtime_error("Unknown solver "+name);
}
Grid parse_grid(const std::string& line) {
    if(line.size()!=81)throw std::runtime_error("Expected 81 cells per line");
    Grid g{};
    for(unsigned i=0;i<81;++i) {
        char x=line[i];
        if(x=='.')continue;
        if(x<'0'||x>'9')throw std::runtime_error("Invalid puzzle character");
        g[i]=static_cast<unsigned char>(x-'0');
    }
    return g;
}
static unsigned number(const std::string& s,unsigned limit) {
    unsigned n=0; auto result=std::from_chars(s.data(),s.data()+s.size(),n);
    if(result.ec!=std::errc{}||result.ptr!=s.data()+s.size()||n>limit)throw std::runtime_error("Invalid numeric option "+s);
    return n;
}
static int topology(int cpu,const std::string& which) {
    std::ifstream f("/sys/devices/system/cpu/cpu"+std::to_string(cpu)+"/topology/"+which);
    int id=-1;if(!(f>>id))throw std::runtime_error("Cannot read CPU topology");return id;
}
static bool different(int a,int b) {
    return topology(a,"core_id")!=topology(b,"core_id") || topology(a,"physical_package_id")!=topology(b,"physical_package_id");
}
struct Case {std::string group,id; bool sat; Grid grid;};
static std::vector<Case> load_panel(const std::string& path) {
    std::ifstream f(path); if(!f)throw std::runtime_error("Cannot read panel");
    std::vector<Case> cases; std::string line;
    while(std::getline(f,line)) {
        if(!line.empty() && line.back()=='\r')line.pop_back();
        std::istringstream s(line);std::string group,id,status,board,extra;
        if(!(s>>group>>id>>status>>board) || (s>>extra) || (status!="1" && status!="0"))throw std::runtime_error("Invalid benchmark row");
        cases.push_back({group,id,status=="1",parse_grid(board)});
    }
    if(cases.empty())throw std::runtime_error("Empty benchmark panel");return cases;
}
#ifdef RACE_TESTING
int safety_main(const std::string&);
int generate(const std::string&,uint64_t,int,int);
#endif
int main(int argc,char** argv) try {
    std::ios::sync_with_stdio(false);std::cin.tie(nullptr);
    Options o; int ac=-1,bc=-1,cc=-1;unsigned batch=1;bool assist=true;
    unsigned calibration_scale=SUDOKU_CALIBRATION_SCALE;bool calibrating=false,report_calibration=false;
    std::string mode="auto",secondary="scalar",primary="challenger",measure,aggregate;bool flush=false,cold=false;
    for(int i=1;i<argc;++i) {
        std::string k=argv[i];
        auto value=[&](){if(++i==argc)throw std::runtime_error("Missing value for "+k);return std::string(argv[i]);};
        if(k=="--mode")mode=value();
        else if(k=="--calibration-scale"){calibration_scale=number(value(),8);if(!calibration_scale)throw std::runtime_error("Calibration scale must be positive");}
        else if(k=="--calibration-report")report_calibration=true;
        else if(k=="--second")secondary=value();
        else if(k=="--primary")primary=value();
        else if(k=="--on-scalar")o.partner_by_phase[unsigned(Phase::scalar_branch)]=kernel(value());
        else if(k=="--on-band")o.partner_by_phase[unsigned(Phase::band_branch)]=kernel(value());
        else if(k=="--on-digit")o.partner_by_phase[unsigned(Phase::digit_path)]=kernel(value());
        else if(k=="--delay-ns")o.delay=number(value(),1000000000);
        else if(k=="--primary-cpu")ac=number(value(),CPU_SETSIZE-1);
        else if(k=="--secondary-cpu")bc=number(value(),CPU_SETSIZE-1);
        else if(k=="--coordinator-cpu")cc=number(value(),CPU_SETSIZE-1);
        else if(k=="--layout"){auto v=value();if(v!="inline"&&v!="workers")throw std::runtime_error("Invalid layout");o.sync=v=="inline";}
        else if(k=="--cancel"){auto v=value();if(v!="on"&&v!="off")throw std::runtime_error("Invalid cancellation option");o.cancel=v=="on";}
        else if(k=="--batch"){batch=number(value(),32);if(!batch)throw std::runtime_error("Batch must be between 1 and 32");}
        else if(k=="--assist"){auto v=value();if(v!="on"&&v!="off")throw std::runtime_error("Invalid tail-assist mode");assist=v=="on";}
        else if(k=="--handoff"){auto v=value();if(v!="deferred"&&v!="prepared")throw std::runtime_error("Invalid handoff");o.direct_gate=v=="deferred";}
        else if(k=="--spawn"){auto v=value();if(v!="pinned"&&v!="inherit")throw std::runtime_error("Invalid worker placement");o.pin_at_create=v=="pinned";}
        else if(k=="--idle-spins")o.idle_spins=number(value(),1000000);
        else if(k=="--busy"){auto v=value();if(v!="wait"&&v!="solo")throw std::runtime_error("Invalid busy-helper policy");o.solo_if_busy=v=="solo";}
        else if(k=="--after")o.work_gate=number(value(),10000);
        else if(k=="--gate"){auto v=value();if(v!="branch"&&v!="work")throw std::runtime_error("Invalid work gate");o.gate_updates=v=="work";}
        else if(k=="--poll"){auto v=value();if(v!="full"&&v!="branches")throw std::runtime_error("Invalid polling policy");o.updates=v=="full";}
        else if(k=="--stride"){o.stride=number(value(),1024);if(!o.stride)throw std::runtime_error("Invalid polling stride");}
        else if(k=="--measure")measure=value();
        else if(k=="--aggregate")aggregate=value();
        else if(k=="--flush")flush=true;
        else if(k=="--cold")cold=true;
#ifdef RACE_TESTING
        else if(k=="--count-work"){record_work=true;std::atexit(print_work);}
        else if(k=="--self-test")return safety_main(value());
        else if(k=="--generate"){auto path=value();auto seed=std::stoull(value());auto roots=number(value(),10000);auto steps=number(value(),2000);return generate(path,seed,roots,steps);}
#endif
        else if(k=="--help"){std::cout<<"sudoku [--mode auto|calibrated|first|challenger|old|scalar|tdoku|both|delayed] [--second old|scalar|tdoku]\n"
            <<"       [--delay-ns N] [--layout inline|workers] [--cancel on|off] [--poll full|branches] [--stride N]\n"
            <<"       [--primary challenger|old|scalar|tdoku] [--gate branch|work --after N] [--handoff prepared|deferred]\n"
            <<"       [--calibration-scale N] [--calibration-report] [--on-scalar KERNEL] [--on-band KERNEL] [--on-digit KERNEL]\n"
            <<"       [--batch 1..32] [--assist on|off] [--spawn pinned|inherit] [--busy wait|solo] [--idle-spins N]\n"
            <<"       [--primary-cpu N --secondary-cpu N --coordinator-cpu N] [--flush] < puzzles.txt\n";return 0;}
        else throw std::runtime_error("Unknown option "+k);
    }
    if(!measure.empty() && !aggregate.empty())throw std::runtime_error("Choose one benchmark output");
    if(mode=="calibrated" || (mode=="auto" && batch==1)) {
        calibrating=true;mode="both";o.idle_spins=512;o.work_gate=0;
        if(!o.sync)throw std::runtime_error("Calibration requires the inline primary");
    } else if(mode=="first" || mode=="auto") {
        // A stream can request parallel batches. A single request uses the first search branch as its trigger.
        if(batch<=1 || flush){o.work_gate=1;o.direct_gate=true;o.idle_spins=512;}
        mode="both";
    }
    bool racing=mode=="both"||mode=="delayed";
    if(mode=="both")o.delay=0;else if(mode=="delayed" && !o.delay) {
        bool specified=false;for(int i=1;i<argc;++i)if(std::string(argv[i])=="--delay-ns")specified=true;
        if(!specified)o.delay=2000;
    }
    if(flush)batch=1;
#if !SUDOKU_CUSTOM_BULK
    if(batch>1)throw std::runtime_error("Use --bulk as the first option for independent two-core input");
#endif
    if(batch>1 && (!racing || !o.sync || o.work_gate || o.delay))throw std::runtime_error("Batches require an immediate inline race with no work gate");
    if(o.solo_if_busy && !o.sync)throw std::runtime_error("Busy-helper bypass requires an inline primary");
    if(o.work_gate && (!o.sync || o.delay))throw std::runtime_error("Work triggers require inline primary and zero time delay");
    for(auto partner:o.partner_by_phase)if(partner && (!racing || !o.work_gate || partner==kernel(primary)))
        throw std::runtime_error("Phase-specific partners need a gated race and a different kernel");
    Search first=kernel(racing?primary:mode),second=kernel(secondary);
    if(!racing && mode=="challenger")first=solve_challenger_solo;
    if(racing && primary==secondary)throw std::runtime_error("Choose distinct racing kernels");
    cpu_set_t allowed;CPU_ZERO(&allowed);
    if(sched_getaffinity(0,sizeof(allowed),&allowed))throw std::runtime_error("Cannot read CPU affinity");
    if(ac<0)for(int i=0;i<CPU_SETSIZE;++i)if(CPU_ISSET(i,&allowed)){ac=i;break;}
    if(racing && bc<0)for(int i=0;i<CPU_SETSIZE;++i)if(CPU_ISSET(i,&allowed)&&different(i,ac)){bc=i;break;}
    if(ac<0 || !CPU_ISSET(ac,&allowed) || (racing && (bc<0||!CPU_ISSET(bc,&allowed)||!different(ac,bc))))throw std::runtime_error("CPU placement unavailable; a race requires two physical cores");
    if(cc>=0 && !CPU_ISSET(cc,&allowed))throw std::runtime_error("Unavailable coordinator CPU");
    o.primary=ac;o.secondary=bc;
    std::unique_ptr<Race> race;
    if(racing) {if(!o.sync && cc>=0)pin(cc);race=std::make_unique<Race>(first,second,o);}
    else pin(ac);
    if(calibrating){auto sample=calibrate(*race,first,calibration_scale);if(report_calibration)show_calibration(sample);}
    auto solo=[&](const Grid& input) {
        Answer a;a.status=static_cast<Status>(first(input.data(),a.grid.data()));
        if((a.status!=Status::solved && a.status!=Status::impossible)||(a.status==Status::solved && !verified(input,a.grid)))throw std::runtime_error("Invalid solo result");
        return a;
    };
    auto solve=[&](const Grid& g){return racing?race->solve<false>(g):solo(g);};
    if(!measure.empty() || !aggregate.empty()) {
        auto cases=load_panel(measure.empty()?aggregate:measure);
        for(size_t i=0;!cold && i<std::min<size_t>(128,cases.size());++i)if((solve(cases[i].grid).status==Status::solved)!=cases[i].sat)throw std::runtime_error("Warmup status mismatch");
        if(racing)race->finish();
        std::vector<Observation> rows(measure.empty()?0:cases.size());
        ns_t cpu=now(CLOCK_PROCESS_CPUTIME_ID),wall=now();
        if(batch>1){
            std::array<Grid,32> inputs;std::array<Answer,32> outputs;
            for(size_t pos=0;pos<cases.size();pos+=batch){
                unsigned n=std::min<size_t>(batch,cases.size()-pos);
                for(unsigned j=0;j<n;++j)inputs[j]=cases[pos+j].grid;
                if(measure.empty())race->solve_batch<false>(inputs.data(),n,outputs.data(),nullptr,assist);
                else race->solve_batch<true>(inputs.data(),n,outputs.data(),&rows[pos],assist);
                for(unsigned j=0;j<n;++j)if((outputs[j].status==Status::solved)!=cases[pos+j].sat)throw std::runtime_error("Batch status mismatch");
            }
        }else for(size_t i=0;i<cases.size();++i) {
            auto& c=cases[i]; Answer a;
            if(measure.empty())a=solve(c.grid);
            else if(racing)a=race->solve<true>(c.grid,&rows[i],i?&rows[i-1]:nullptr);
            else {
                auto& r=rows[i];r.entry=r.dispatch=r.began[0]=now();
                a=solo(c.grid);r.returned=r.drained=r.published=r.finished[0]=now();
                r.statuses[0]=int(a.status);r.statuses[1]=-2;r.winner=0;
            }
            if((a.status==Status::solved)!=c.sat)throw std::runtime_error("SAT status mismatch at "+c.id);
        }
        if(racing)race->finish(measure.empty()?nullptr:&rows.back());
        wall=now()-wall;cpu=now(CLOCK_PROCESS_CPUTIME_ID)-cpu;
        std::cout<<"# "<<wall<<" "<<cpu<<" "<<cases.size()<<"\n";
        for(size_t i=0;i<rows.size();++i){
            const auto& r=rows[i];auto loser=1-r.winner;
            auto diff=[](ns_t a,ns_t b){return a>b?a-b:0;};
            std::cout<<cases[i].group<<'\t'<<cases[i].id<<'\t'<<diff(r.published,r.dispatch)<<'\t'<<diff(r.returned,r.dispatch)
                <<'\t'<<diff(r.returned,r.entry)<<'\t'<<diff(r.drained,r.dispatch)<<'\t'<<diff(r.finished[loser],r.published)
                <<'\t'<<r.prior_wait<<'\t'<<r.winner<<'\t'<<r.statuses[0]<<'\t'<<r.statuses[1]
                <<'\t'<<(r.began[0]&&r.began[1] ? int64_t(r.began[1])-int64_t(r.began[0]):0)<<'\t'<<int(r.bypassed)<<"\n";
        }
        return 0;
    }
    auto print_answer=[&](const Answer& ans){
        if(ans.status==Status::impossible)std::cout<<"UNSAT\n";
        else {char text[82];for(int j=0;j<81;++j)text[j]=char('0'+ans.grid[j]);text[81]='\n';std::cout.write(text,82);}
        if(flush)std::cout.flush();
    };
    std::array<Grid,32> inputs;std::array<Answer,32> outputs;unsigned used=0;
    auto emit_batch=[&](){
        if(!used)return;
        race->solve_batch<false>(inputs.data(),used,outputs.data(),nullptr,assist);
        for(unsigned j=0;j<used;++j)print_answer(outputs[j]);
        used=0;
    };
    std::string line;
    while(std::getline(std::cin,line)){
        if(!line.empty() && line.back()=='\r')line.pop_back();
        if(line.empty())continue;
        Grid grid;
        try {grid=parse_grid(line);}catch(...){if(batch>1)emit_batch();throw;}
        if(batch==1)print_answer(solve(grid));
        else {inputs[used++]=grid;if(used==batch)emit_batch();}
    }
    if(batch>1)emit_batch();
    if(racing)race->finish();
    return std::cin.bad()||!std::cout?2:0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 2;}
