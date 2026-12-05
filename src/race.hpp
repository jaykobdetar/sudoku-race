#pragma once
#include "cancellation.hpp"
#include <array>
#include <atomic>
#include <cstdint>
#include <immintrin.h>
#include <memory>
#include <linux/futex.h>
#include <pthread.h>
#include <sched.h>
#include <stdexcept>
#include <sys/syscall.h>
#include <thread>
#include <unistd.h>

#ifdef RACE_TESTING
#include "diagnostic_work.hpp"
#endif
namespace sudoku {
using Grid = std::array<unsigned char,81>;
using ns_t = uint64_t;
inline ns_t now(clockid_t id=CLOCK_MONOTONIC_RAW) {
    timespec t{}; clock_gettime(id,&t); return ns_t(t.tv_sec)*1000000000+t.tv_nsec;
}
inline void pin(int cpu) {
    cpu_set_t s; CPU_ZERO(&s);
    if(cpu<0 || cpu>=CPU_SETSIZE) throw std::runtime_error("CPU out of range");
    CPU_SET(cpu,&s);
    if(pthread_setaffinity_np(pthread_self(),sizeof(s),&s)) throw std::runtime_error("Cannot pin CPU");
}
extern "C" int xor_full(const unsigned char*,const unsigned char*);
inline bool verified(const Grid& g,const Grid& a) {return xor_full(g.data(),a.data())!=0;}
struct Options {
    bool sync=true, cancel=true, updates=true;
    unsigned stride=1, work_gate=0;
    bool gate_updates=false, solo_if_busy=false;
    unsigned idle_spins=2048;
    bool pin_at_create=true, direct_gate=false;
    Search partner_by_phase[unsigned(Phase::count)]{};
    ns_t delay=0;
    int primary=0, secondary=1;
};
struct Observation {
    ns_t entry=0, dispatch=0, returned=0, published=0, drained=0, prior_wait=0;
    ns_t began[2]{}, finished[2]{};
    int statuses[2]{}, winner=-1; bool bypassed=false;
};
struct Answer {Grid grid{}; Status status=Status::cancelled;};

class Race {
    using Word=std::atomic<unsigned>;
    static_assert(Word::is_always_lock_free && sizeof(Word)==4);
    static constexpr unsigned exit_epoch=~0u, skipped=-2, failure=-3;
    struct alignas(64) Lane {
        Grid answer{}; int status=skipped;
        ns_t began=0, published=0, finished=0;
        Word done{0};
    };
    alignas(64) Word epoch{0};
    alignas(64) Word winner{0};
    alignas(64) Word sleepers{0}, waiting_result{0}, ready{0}, fault{0};
    alignas(64) std::atomic<ns_t> primary_start{0};
    Lane lanes[2];
    Grid board{};
    Options cfg;
    Search kernels[2];
    Search normal_partner;
    struct Start {Race* owner;unsigned lane;int cpu;};
    Start starts[2]{};
    pthread_t workers[2]{};
    bool launched[2]{};
    static void* worker_start(void* raw) {
        auto p=static_cast<Start*>(raw);
        p->owner->worker(p->lane,p->cpu);
        return nullptr;
    }
    void spawn(unsigned lane,int cpu) {
        starts[lane]={this,lane,cpu};
        pthread_attr_t attr;
        if(pthread_attr_init(&attr))throw std::runtime_error("Cannot set worker attributes");
        int err=0;
        if(cfg.pin_at_create) {
            cpu_set_t set;CPU_ZERO(&set);CPU_SET(cpu,&set);
            err=pthread_attr_setaffinity_np(&attr,sizeof(set),&set);
        }
        if(!err)err=pthread_create(&workers[lane],&attr,worker_start,&starts[lane]);
        pthread_attr_destroy(&attr);
        if(err)throw std::runtime_error("Cannot create pinned solver thread");
        launched[lane]=true;
    }
    unsigned seq=0, helper_job=0;
    bool measured=false;
    Observation* pending_observation=nullptr;
    static void wake(Word& w,int n){syscall(SYS_futex,&w,FUTEX_WAKE_PRIVATE,n,nullptr,nullptr,0);}
    static void park(Word& w,unsigned old){syscall(SYS_futex,&w,FUTEX_WAIT_PRIVATE,old,nullptr,nullptr,0);}
    void announce(unsigned e) {
        epoch.store(e,std::memory_order_seq_cst);
        if(sleepers.load(std::memory_order_seq_cst)) wake(epoch,2);
    }
    static const Word* activate_helper(void* service,Phase phase) {
        auto* race=static_cast<Race*>(service);
        race->choose_partner(phase);
        race->helper_job=race->seq;
        race->announce(race->seq);
        return race->cfg.cancel?&race->winner:nullptr;
    }
    void choose_partner(Phase phase) {
        auto selected=cfg.partner_by_phase[unsigned(phase)];
        kernels[1]=selected?selected:normal_partner;
    }
    struct Triggered {
        Race* race;
        const Grid* grid;
        bool active=false, bypassed=false;
        ns_t entry=0, waited=0;
    };
    template<bool Timing> static const Word* activate_direct(void* raw,Phase phase) {
        auto& job=*static_cast<Triggered*>(raw);
        auto& r=*job.race;
        if(r.cfg.solo_if_busy && r.lanes[1].done.load(std::memory_order_acquire)!=r.helper_job) {
            job.bypassed=true;return nullptr;
        }
        ns_t before=0;
        if constexpr(Timing)before=now();
        r.finish();
        if constexpr(Timing)job.waited=now()-before;
        // Only the shared, stable copy crosses threads. The primary continues using
        // its own input while the helper reads this copy.
        r.choose_partner(phase);r.board=*job.grid;r.measured=Timing;r.winner.store(0,std::memory_order_relaxed);
        r.helper_job=++r.seq;job.active=true;r.announce(r.seq);
        return r.cfg.cancel?&r.winner:nullptr;
    }
    template<bool Timing> Answer solve_when_triggered(const Grid& input,Observation* current) {
        // An inline-only puzzle needs no shared work slot, locked publication or drain.
        // Acquiring a slot is postponed until the first qualifying search checkpoint.
        if(seq==exit_epoch-1)throw std::runtime_error("Sequence limit reached");
        Triggered job{this,&input};
        if constexpr(Timing)job.entry=now();
        Gate gate{&job,activate_direct<Timing>,cfg.work_gate,cfg.gate_updates};
        Answer a;
        bool invalid=false;
        try {
            a.status=invoke(kernels[0],input.data(),a.grid.data(),{nullptr,cfg.stride,cfg.updates,&gate});
            invalid=a.status==Status::solved && !verified(input,a.grid);
        } catch(...) {invalid=true;}
        if(!job.active) {
            if(invalid||a.status==Status::cancelled)throw std::runtime_error("Invalid unassisted result");
            if constexpr(Timing){
                current->entry=current->dispatch=current->began[0]=job.entry;
                current->returned=current->published=current->drained=current->finished[0]=now();
                current->winner=0;current->statuses[0]=int(a.status);current->statuses[1]=skipped;
                current->bypassed=job.bypassed;
            }
            return a;
        }
        auto& lane=lanes[0];
        lane.status=invalid?failure:int(a.status);
        if constexpr(Timing){lane.began=job.entry;lane.published=now();}
        if(lane.status==int(Status::cancelled)&&!winner.load(std::memory_order_acquire))lane.status=failure;
        unsigned w=0;
        if(lane.status==int(Status::cancelled) || !winner.compare_exchange_strong(w,1,std::memory_order_acq_rel)) {
            w=winner.load(std::memory_order_acquire);
            if(w==2){a.status=static_cast<Status>(lanes[1].status);if(a.status==Status::solved)a.grid=lanes[1].answer;}
        }else w=1;
        if constexpr(Timing)lane.finished=now();
        lane.done.store(seq,std::memory_order_release);
        if(!w||(w==1?lane.status:lanes[1].status)<0)throw std::runtime_error("No exact winning result");
        if constexpr(Timing){
            current->entry=current->dispatch=job.entry;current->returned=now();current->prior_wait=job.waited;
            pending_observation=current;
        }
        return a;
    }
    void stop() {
        announce(exit_epoch);
        for(unsigned i=0;i<2;++i)if(launched[i]){pthread_join(workers[i],nullptr);launched[i]=false;}
    }
    template<bool Timing> void attempt(unsigned id,unsigned job) {
        auto& lane=lanes[id];
        lane.status=skipped;
        if constexpr(Timing) lane.began=lane.published=lane.finished=0;
        if(id==1 && cfg.delay) {
            ns_t first=0;
            while(!winner.load(std::memory_order_acquire) && !(first=primary_start.load(std::memory_order_acquire))) _mm_pause();
            if(first) while(!winner.load(std::memory_order_relaxed) && now()-first<cfg.delay) _mm_pause();
        }
        if(!winner.load(std::memory_order_acquire)) {
            ns_t start=0;
            if(Timing || (id==0 && cfg.delay)) start=now();
            if(id==0 && cfg.delay) primary_start.store(start,std::memory_order_release);
            if constexpr(Timing) lane.began=start;
            try {
                Gate gate{this,activate_helper,cfg.work_gate,cfg.gate_updates};
                PollConfig poll_cfg{cfg.cancel?&winner:nullptr,cfg.stride,cfg.updates,
                                    id==0 && cfg.work_gate?&gate:nullptr};
                lane.status=int(invoke(kernels[id],board.data(),lane.answer.data(),poll_cfg));
                if(lane.status==int(Status::solved) && !verified(board,lane.answer)) lane.status=failure;
            } catch (...) {lane.status=failure;}
            if(lane.status==int(Status::cancelled) && !winner.load(std::memory_order_acquire)) lane.status=failure;
            // An interrupted tree is never eligible to publish. A malformed witness fails closed.
            if(lane.status!=int(Status::cancelled)) {
                unsigned empty=0;
                if constexpr(Timing) lane.published=now();
                if(winner.compare_exchange_strong(empty,id+1,std::memory_order_seq_cst)
                   && !cfg.sync && waiting_result.load(std::memory_order_seq_cst)) wake(winner,1);
            }
        }
        if constexpr(Timing) lane.finished=now();
        lane.done.store(job,std::memory_order_release);
    }
    #include "batch.hpp"
    void worker(unsigned id,int cpu) {
#ifdef RACE_TESTING
        work_lane=id;
#endif
        try {pin(cpu);} catch(...) {fault.store(1);ready.fetch_add(1);return;}
        ready.fetch_add(1,std::memory_order_release);
        unsigned last=0;
        for(;;) {
            unsigned next=epoch.load(std::memory_order_acquire);
            for(unsigned spin=0;next==last && spin<cfg.idle_spins;++spin) {_mm_pause();next=epoch.load(std::memory_order_acquire);}
            if(next==last) {
                // A parked bit is visible before the final epoch read. A dispatcher
                // publishing concurrently must either see the bit or precede that read.
                sleepers.fetch_or(1u<<id,std::memory_order_seq_cst);
                if(epoch.load(std::memory_order_seq_cst)==last) park(epoch,last);
                sleepers.fetch_and(~(1u<<id),std::memory_order_seq_cst);
                continue;
            }
            if(next==exit_epoch) return;
            last=next;
            if(batch_active) {if(measured)run_batch_lane<true>(id,last);else run_batch_lane<false>(id,last);}
            else if(measured) attempt<true>(id,last); else attempt<false>(id,last);
        }
    }
    unsigned await_winner() {
        for(unsigned i=0;i<256;++i) {if(auto w=winner.load(std::memory_order_acquire))return w; _mm_pause();}
        waiting_result.store(1,std::memory_order_seq_cst);
        unsigned w;
        while(!(w=winner.load(std::memory_order_seq_cst))) park(winner,0);
        waiting_result.store(0,std::memory_order_relaxed);
        return w;
    }
public:
    Race(Search primary,Search secondary,Options options):cfg(options),kernels{primary,secondary},normal_partner(secondary) {
        if(!cfg.stride)throw std::runtime_error("Poll stride must be at least 1");
        if(cfg.sync) pin(cfg.primary);
        try {
            if(!cfg.sync)spawn(0,cfg.primary);
            spawn(1,cfg.secondary);
        } catch(...) {stop();throw;}
        while(ready.load(std::memory_order_acquire)!=(cfg.sync?1u:2u))_mm_pause();
        if(fault.load()){stop();throw std::runtime_error("Cannot pin a solver worker");}
    }
    ~Race(){pending_observation=nullptr;finish();stop();}
    Race(const Race&)=delete;
    void set_work_threshold(unsigned count) {
        finish();cfg.work_gate=count;cfg.gate_updates=true;cfg.direct_gate=count!=0;
    }
    void finish(Observation* =nullptr) {
        auto* o=pending_observation;
        while(lanes[0].done.load(std::memory_order_acquire)!=seq) _mm_pause();
        while(lanes[1].done.load(std::memory_order_acquire)!=helper_job) _mm_pause();
        if(o && seq) {
            o->winner=int(winner.load(std::memory_order_acquire))-1;
            for(int i=0;i<2;++i) {
                o->began[i]=lanes[i].began; o->finished[i]=lanes[i].finished; o->statuses[i]=lanes[i].status;
            }
            if(helper_job!=seq) {o->began[1]=o->finished[1]=0;o->statuses[1]=skipped;}
            o->published=lanes[o->winner].published;
            o->drained=std::max(o->finished[0],o->finished[1]);
            pending_observation=nullptr;
        }
    }
    template<bool Timing> Answer solve(const Grid& input,Observation* current=nullptr,Observation* previous=nullptr) {
        if(cfg.direct_gate && cfg.work_gate)return solve_when_triggered<Timing>(input,current);
        ns_t entry=0,dispatch=0;
        if constexpr(Timing) entry=now();
        // The helper still owns the preceding board, output and token. Leave them
        // untouched. A skipped request uses only caller-owned data and can return
        // even while that preceding worker is completing cancellation.
        if(cfg.solo_if_busy && lanes[1].done.load(std::memory_order_acquire)!=helper_job) {
            Answer answer;
            answer.status=static_cast<Status>(kernels[0](input.data(),answer.grid.data()));
            if((answer.status!=Status::solved && answer.status!=Status::impossible) ||
               (answer.status==Status::solved && !verified(input,answer.grid)))throw std::runtime_error("Invalid bypassed result");
            if constexpr(Timing) {
                current->bypassed=true; current->entry=current->dispatch=current->began[0]=entry;
                current->returned=current->published=current->drained=current->finished[0]=now();
                current->winner=0;current->statuses[0]=int(answer.status);current->statuses[1]=skipped;
            }
            return answer;
        }
        finish(previous);
        if constexpr(Timing) dispatch=now();
        if(seq==exit_epoch-1)throw std::runtime_error("Sequence limit reached");
        board=input; measured=Timing;
        winner.store(0,std::memory_order_relaxed);
        if(cfg.delay)primary_start.store(0,std::memory_order_relaxed);
        ++seq;
        if(!cfg.work_gate){helper_job=seq;announce(seq);}
        unsigned winning;
        if(cfg.sync) {attempt<Timing>(0,seq); winning=winner.load(std::memory_order_acquire);}
        else winning=await_winner();
        if(!winning)throw std::runtime_error("Cancellation without an exact winner");
        auto& lane=lanes[winning-1];
        if(lane.status!=0 && lane.status!=1)throw std::runtime_error("Invalid solver result");
        Answer result;
        result.status=static_cast<Status>(lane.status);
        if(result.status==Status::solved)result.grid=lane.answer;
        if constexpr(Timing) {
            current->entry=entry; current->dispatch=dispatch; current->returned=now();
            current->prior_wait=dispatch-entry;
            pending_observation=current;
        }
        return result;
    }
};
}
