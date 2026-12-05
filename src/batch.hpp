#pragma once
// Included as a member of Race. One caller and the same persistent helper own
// distinct kernels. They take fresh inputs until the last unfinished input can
// use both kernels. No input, token or output is reused before both lanes drain.
static constexpr unsigned max_batch=32;
struct alignas(64) BatchItem {
    Grid grid{};
    Word result{0};
    struct alignas(64) Attempt {Grid grid{};int status=skipped;ns_t start=0,publish=0,end=0;};
    Attempt attempt[2];
};
struct BatchState {
    std::array<BatchItem,max_batch> items{};
    alignas(64) Word next{0};
    unsigned count=0;
    bool assist=true;
};
std::unique_ptr<BatchState> batch_state;
bool batch_active=false;

template<bool Timing> void try_batch(unsigned lane,unsigned index) {
    auto& item=batch_state->items[index];auto& a=item.attempt[lane];
    if(item.result.load(std::memory_order_acquire))return;
    if constexpr(Timing)a.start=now();
    try {
        a.status=int(invoke(kernels[lane],item.grid.data(),a.grid.data(),{cfg.cancel?&item.result:nullptr,cfg.stride,cfg.updates}));
        if(a.status==int(Status::solved) && !verified(item.grid,a.grid))a.status=failure;
    }catch(...){a.status=failure;}
    if(a.status==int(Status::cancelled) && !item.result.load(std::memory_order_acquire))a.status=failure;
    if(a.status!=int(Status::cancelled)){
        if constexpr(Timing)a.publish=now();
        unsigned empty=0;item.result.compare_exchange_strong(empty,lane+1,std::memory_order_acq_rel);
    }
    if constexpr(Timing)a.end=now();
}
template<bool Timing> void run_batch_lane(unsigned lane,unsigned generation) {
    auto& b=*batch_state;
    unsigned i=lane;
    while(i<b.count){
        try_batch<Timing>(lane,i);
        i=b.next.fetch_add(1,std::memory_order_relaxed);
    }
    if(b.assist) {
        // Once the queue is empty, every unfinished board belongs to the other
        // lane. A lane never has two of its original inputs in flight.
        for(unsigned n=0;n<b.count;++n)if(!b.items[n].result.load(std::memory_order_acquire)){
            try_batch<Timing>(lane,n);break;
        }
    }
    lanes[lane].done.store(generation,std::memory_order_release);
}
public:
template<bool Timing> void solve_batch(const Grid* inputs,unsigned count,Answer* outputs,Observation* observations=nullptr,bool assist=true) {
    if(!cfg.sync||!count||count>max_batch)throw std::runtime_error("Invalid batch request");
    finish();
    if(!batch_state)batch_state=std::make_unique<BatchState>();
    auto& b=*batch_state;
    ns_t entry=0;if constexpr(Timing)entry=now();
    b.count=count;b.assist=assist;b.next.store(2,std::memory_order_relaxed);
    for(unsigned i=0;i<count;++i){
        auto& item=b.items[i];item.grid=inputs[i];item.result.store(0,std::memory_order_relaxed);
        for(auto& a:item.attempt){a.status=skipped;if constexpr(Timing)a.start=a.publish=a.end=0;}
    }
    if(seq==exit_epoch-1)throw std::runtime_error("Sequence limit reached");
    measured=Timing;batch_active=true;helper_job=++seq;
    announce(seq);run_batch_lane<Timing>(0,seq);finish();batch_active=false;
    const auto returned=Timing?now():0;
    for(unsigned i=0;i<count;++i){
        auto& item=b.items[i];unsigned mark=item.result.load(std::memory_order_acquire);
        if(mark<1||mark>2)throw std::runtime_error("No complete batch result");
        unsigned w=mark-1;auto& best=item.attempt[w];
        if(best.status!=0 && best.status!=1)throw std::runtime_error("Invalid batch result");
        outputs[i].status=static_cast<Status>(best.status);
        if(best.status==1)outputs[i].grid=best.grid;
        if constexpr(Timing){
            auto& o=observations[i];o.entry=o.dispatch=entry;o.returned=returned;o.winner=w;o.published=best.publish;
            for(int j=0;j<2;++j){o.statuses[j]=item.attempt[j].status;o.began[j]=item.attempt[j].start;o.finished[j]=item.attempt[j].end;}
            o.drained=std::max(o.finished[0],o.finished[1]);
        }
    }
}
private:
