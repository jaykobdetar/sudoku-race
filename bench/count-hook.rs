fn bench_count_only(file: &str, rounds: usize) {
    let puzzles=read_puzzles(file);
    assert!(!puzzles.is_empty() && rounds>=1);
    let batch=|| {
        let mut counts=[0u64;3];
        let mut order=0u64;
        for p in &puzzles {
            let n=auto_count_solutions(p,2) as usize;
            counts[n]+=1;
            order=order.wrapping_mul(31).wrapping_add(n as u64);
        }
        (counts,order)
    };
    let expected=batch();
    assert_eq!(batch(),expected);
    let mut best=f64::INFINITY;
    for _ in 0..rounds {
        let t=Instant::now();
        let q=batch();
        let ns=t.elapsed().as_secs_f64()*1e9;
        assert_eq!(q,expected);
        best=f64::min(best,ns/puzzles.len() as f64);
    }
    println!("{best:.3} ns/board [{} puzzles, {} zero, {} unique, {} multiple, 1t, best/{rounds}, sum {:x}]",
        puzzles.len(),expected.0[0],expected.0[1],expected.0[2],expected.1);
}
