extern crate fastdoku;
use fastdoku::{jcz, triad};
unsafe fn run(input: *const [u8;81], output: *mut [u8;81], mode: u8) -> i32 {
    let g = &*input;
    let result = match mode {
        1 => triad::solve_grid(g),
        2 => jcz::solve_grid(g),
        _ => match jcz::run(g, 1, fastdoku::HYBRID_MAX_UNSOLVED, fastdoku::HYBRID_GUESS_BUDGET) {
            jcz::Outcome::Done(n, sol) => if n == 0 { None } else { sol },
            jcz::Outcome::Deferred => triad::solve_grid(g),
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

#[no_mangle] pub unsafe extern "C" fn race_scalar(g:*const [u8;81], out:*mut [u8;81])->i32 {run(g,out,2)}
