// A C++ final link (unlike a rustc executable link) must initialize the
// Rust compiler-rt runtime explicitly. Link this only into the trainer.
extern "C" void __llvm_profile_initialize_file();
extern "C" int __llvm_profile_register_write_file_atexit();
__attribute__((constructor)) static void init_rust_profile() {
    __llvm_profile_initialize_file();
    __llvm_profile_register_write_file_atexit();
}
