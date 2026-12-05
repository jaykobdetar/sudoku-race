extern crate fastdoku;
use fastdoku::{jcz, triad};
unsafe fn run(input: *const [u8;81], output: *mut [u8;81], mode: u8) -> i32 {
    let mut partial=[0u8;81];
    let mut g=&*input;
    let mut clues=0;
    if mode==0 {let mut transfer=[0u32;72];let n=grid_construct(g.as_ptr(),partial.as_mut_ptr(),transfer.as_mut_ptr());
        if n==i32::MIN { return -1; }
        if n>=512{clues=n-512;}else{let planes=*(transfer.as_ptr() as *const [u32;27]);
        if n==1{*output=partial;return 1;}if n==0{return 0;}
        let result=frontier_finish(n,&transfer);
        if let Some(done)=result{*output=done;return 1;}return 0;}
    }
    if mode==0 {
        if fastdoku::race_stop(6) { return -1; }
        if clues<=6 && solve_linear_chart(g.as_ptr(),output as *mut u8)!=0{return 1;}
        if clues<=4{let certificate=solve_anchor_pair(g.as_ptr(),output as *mut u8);if certificate == -2 {return -1;}if certificate>=0{return certificate;}
        }
        if construct_portfolio(g.as_ptr(),output as *mut u8)!=0 {fastdoku::event(3);return 1;}
        if mode==0 {
        
        if clues>=0 && clues<=16 {
            if clues>4{let certificate=solve_anchor_pair(g.as_ptr(),output as *mut u8);if certificate == -2 {return -1;}if certificate>=0{return certificate;}
        }
        if fastdoku::race_stop(6) { return -1; }
        let result=path_try(g.as_ptr(),output as *mut u8,128);
            if result == -2 { return -1; }
            if result>=0{fastdoku::event(5);return result;}
        }
    }
        if let Some(done)=fastdoku::sparse_guarded_jcz::guarded(g){*output=done;return 1;}return 0;
    }
    let result = match mode {
        1 => triad::solve_grid(g),
        2 => jcz::solve_grid(g),
        _ => match jcz::run(g, 1, fastdoku::HYBRID_MAX_UNSOLVED, fastdoku::HYBRID_GUESS_BUDGET) {
            jcz::Outcome::Done(n, sol) => if n == 0 { None } else { sol },
            jcz::Outcome::Deferred(root) => triad::from_masks(&root),
        }
    };
    if let Some(grid) = result { *output = grid; 1 } else { 0 }
}
#[no_mangle] pub unsafe extern "C" fn solve(input: *const [u8;81], output: *mut [u8;81]) -> i32 {
    run(input, output, 0)
}
#[no_mangle] pub unsafe extern "C" fn solve_triad(input: *const [u8;81], output: *mut [u8;81]) -> i32 {
    run(input, output, 1)
}
#[no_mangle] pub unsafe extern "C" fn solve_jcz(input: *const [u8;81], output: *mut [u8;81]) -> i32 {
    run(input, output, 2)
}

#[cfg(campaign_stats)]
#[no_mangle] pub unsafe extern "C" fn take_events(output:*mut [u64;8]){*output=fastdoku::take_events();}

extern "C" {fn latin_construct(input:*const u8,out:*mut u8)->i32;fn clue_count(input:*const u8)->i32;}

extern "C" {fn grid_construct(g:*const u8,out:*mut u8,planes:*mut u32)->i32;}

extern "C" {fn sync_construct(input:*const u8,out:*mut u8)->i32;}

extern "C" {fn construct_portfolio(g:*const u8,out:*mut u8)->i32;}

extern "C"{fn path_try(g:*const u8,out:*mut u8,limit:i32)->i32;}

#[no_mangle]
pub unsafe extern "C" fn audit_stable(g:*const [u8;81],out:*mut [u32;4])->i32{
    let mut storage=[0u32;72];let mut result=[0u8;81];
    let status=grid_construct(g as *const u8,result.as_mut_ptr(),storage.as_mut_ptr());let n=if status < -128{status+128}else{status};if -1-n>50{return 0;}let planes=*(storage.as_ptr() as *const [u32;27]);
    if status>=0{return 0;}
    jcz::audit_stable(&planes,status < -128,&mut *out);1
}

extern "C"{fn solve_linear_chart(g:*const u8,out:*mut u8)->i32;}

extern "C"{fn solve_anchor_pair(g:*const u8,out:*mut u8)->i32;}

#[no_mangle]pub unsafe extern "C" fn resume_sample(r:*const [u32;41],a:u32,out:*mut [u8;81])->i32{
    match jcz::forced_continuation(&*r,a as u8){Some(g)=>{*out=g;1},None=>0}
}
#[cfg(capture_controller)]#[no_mangle]pub unsafe extern "C" fn take_decisions(p:*mut u32)->usize{jcz::take_controller(p)}

extern "C"{fn read_root_values(out:*mut i32);}
#[no_mangle]pub unsafe extern "C" fn observe_root(g:*const u8,out:*mut i32)->i32{
    let mut answer=[0u8;81];let mut p=[0u32;72];
    let status=grid_construct(g,answer.as_mut_ptr(),p.as_mut_ptr());if status<0{read_root_values(out);}
    status
}

extern "C"{fn packed_live_frontier(p:*const u32,dest:*mut u32)->i32;}
unsafe fn frontier_finish(n:i32,transfer:&[u32;72])->Option<[u8;81]>{
    let planes=*(transfer.as_ptr()as *const[u32;27]);
        if fastdoku::race_stop(6) {return None;}
        let mode=(-1-n)/512;let n=n+512*mode;let closed=n < -128;let n=if closed{n+128}else{n};if mode==10{
        if -1-n>50{fastdoku::frontier_old_band::from_boxes(transfer.as_ptr())}else{
            match fastdoku::frontier_old_plain::from_stable(&planes,fastdoku::HYBRID_MAX_UNSOLVED,fastdoku::HYBRID_GUESS_BUDGET,closed,*(transfer.as_ptr().add(27)as *const[u32;6])){
                fastdoku::frontier_old_plain::Outcome::Done(_,s)=>s,fastdoku::frontier_old_plain::Outcome::Deferred(p)=>fastdoku::frontier_old_band::from_masks(&p)}}}
        else if mode>=17{fastdoku::strength_scalar::limited_strength(&planes,*(transfer.as_ptr().add(27) as *const[u32;6]),closed,(mode-17)as u32)}else if mode>=12{
            let budget=if mode==12{0xa5000001}else if mode==13{0xa5000004}else if mode==14{0xa5000008}else{4};
            match fastdoku::frontier_old_plain::from_stable(&planes,81,budget,closed,*(transfer.as_ptr().add(27) as *const[u32;6])){
                fastdoku::frontier_old_plain::Outcome::Done(_,s)=>s,
                fastdoku::frontier_old_plain::Outcome::Deferred(p)=>{let mut out=[0;81];if frontier_resume(p.as_ptr(),out.as_mut_ptr())==1{Some(out)}else{None}}}}
        else if mode==9{fastdoku::prices_native::from_boxes(transfer.as_ptr())}else if mode==8{fastdoku::strength_scalar::run_strength(&planes,*(transfer.as_ptr().add(27) as *const [u32;6]),closed)}else if mode==6{match jcz::from_stable_mode::<6>(&planes,81,128,closed,*(transfer.as_ptr().add(27) as *const [u32;6])){jcz::Outcome::Done(_,s)=>s,jcz::Outcome::Deferred(root)=>triad::from_masks(&root)}}else if mode==3{match jcz::from_stable_mode::<5>(&planes,81,128,closed,*(transfer.as_ptr().add(27) as *const [u32;6])){jcz::Outcome::Done(_,s)=>s,jcz::Outcome::Deferred(root)=>triad::from_masks(&root)}}else if mode==2{match jcz::from_stable_mode::<2>(&planes,81,12,closed,*(transfer.as_ptr().add(27) as *const [u32;6])){jcz::Outcome::Done(_,s)=>s,jcz::Outcome::Deferred(root)=>triad::from_masks(&root)}}else if mode==1 { match jcz::from_stable_mode::<1>(&planes,81,512,closed,*(transfer.as_ptr().add(27) as *const [u32;6])) {jcz::Outcome::Done(_,s)=>s,jcz::Outcome::Deferred(root)=>triad::from_masks(&root)} }else if -1-n>50 {triad::from_boxes(transfer.as_ptr())} else {
            match jcz::from_stable(&planes,fastdoku::HYBRID_MAX_UNSOLVED,fastdoku::HYBRID_GUESS_BUDGET,closed,*(transfer.as_ptr().add(27) as *const [u32;6])) {
                jcz::Outcome::Done(n,sol)=>if n==0{None}else{sol},
                jcz::Outcome::Deferred(root)=>triad::from_masks(&root),
            }}
}
#[no_mangle] pub unsafe extern "C" fn frontier_resume(p:*const u32,out:*mut u8)->i32{
    if fastdoku::race_stop(6) {return -1;}
    let mut transfer=[0u32;72];let n=packed_live_frontier(p,transfer.as_mut_ptr());if n>=0{return 0;}
    match frontier_finish(n,&transfer){Some(g)=>{std::ptr::copy_nonoverlapping(g.as_ptr(),out,81);1},None=>0}
}

#[no_mangle] pub unsafe extern "C" fn race_challenger(g:*const [u8;81], out:*mut [u8;81])->i32 {run(g,out,0)}

extern "C" {fn grid_count_frontier(g:*const u8,out:*mut u8,planes:*mut u32)->i32;}

// The executable supplies 81 decoded cells in 0..=9. Counting never uses
// first-solution-only pruning or symmetry breaking.
#[no_mangle]
pub unsafe extern "C" fn count_challenger(g:*const [u8;81])->i32 {
    let mut answer=[0u8;81];
    let mut planes=[0u32;27];
    match grid_count_frontier(g.cast(),answer.as_mut_ptr(),planes.as_mut_ptr()) {
        0=>0,
        1=>1,
        i32::MIN=>-1,
        n if n>=512=>triad::count_solutions(&*g,2) as i32,
        _=>triad::count_from_masks(&planes) as i32,
    }
}
