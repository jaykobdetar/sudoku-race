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
        let mode=if n < -1024 {2} else if n < -512 {1} else {0};let n=n+512*mode;let closed=n < -128;let n=if closed{n+128}else{n};let result=if mode==2{match jcz::from_stable_mode::<2>(&planes,81,12,closed,*(transfer.as_ptr().add(27) as *const [u32;6])){jcz::Outcome::Done(_,s)=>s,jcz::Outcome::Deferred(root)=>triad::from_masks(&root)}}else if mode==1 { match jcz::from_stable_mode::<1>(&planes,81,512,closed,*(transfer.as_ptr().add(27) as *const [u32;6])) {jcz::Outcome::Done(_,s)=>s,jcz::Outcome::Deferred(root)=>triad::from_masks(&root)} }else if -1-n>50 {triad::from_boxes(transfer.as_ptr())} else {
            match jcz::from_stable(&planes,fastdoku::HYBRID_MAX_UNSOLVED,fastdoku::HYBRID_GUESS_BUDGET,closed,*(transfer.as_ptr().add(27) as *const [u32;6])) {
                jcz::Outcome::Done(n,sol)=>if n==0{None}else{sol},
                jcz::Outcome::Deferred(root)=>triad::from_masks(&root),
            }};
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

#[no_mangle] pub unsafe extern "C" fn race_old(g:*const [u8;81], out:*mut [u8;81])->i32 {run(g,out,0)}
