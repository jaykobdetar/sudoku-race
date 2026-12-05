#include "selection.hpp"
#include <cstdio>
int independent_entry(int,char**);
#include <cstring>
#include <vector>
#include "uniqueness.hpp"

int ordinary_entry(int, char**);
int queue_entry(int, char**);

int main(int argc, char** argv) {
    if(argc>1 && std::strcmp(argv[1],"--check")==0)return uniqueness_entry(argc, argv);
    if(argc>1 && std::strcmp(argv[1],"--independent")==0)return independent_entry(argc,argv);
#if !SUDOKU_CUSTOM_BULK
    if(argc>1 && std::strcmp(argv[1],"--bulk")==0)return independent_entry(argc,argv);
#endif
    if (argc <= 1 || std::strcmp(argv[1], "--bulk") != 0) {
        if (argc == 2 && std::strcmp(argv[1], "--help") == 0)
            std::puts("sudoku --bulk [options]   Solve a queue on two physical cores and preserve input order.\n"
                      "sudoku --check [--flush]  Count solutions up to two; one 0/1/2+/INVALID per input.");
        return ordinary_entry(argc, argv);
    }
    // Select the bulk scheduler once per process. Both front ends link to the
    // same four kernel implementations and the same cancellation machinery.
    const char* preset[] = {"--mode","both","--second","old","--batch","128",
                            "--tail-kernel","scalar","--order","clues","--chunk","4"};
    std::vector<char*> args;
    args.reserve(argc + 12);
    args.push_back(argv[0]);
    for (auto flag : preset) args.push_back(const_cast<char*>(flag));
    for (int i = 2; i < argc; ++i) args.push_back(argv[i]);
    args.push_back(nullptr);
    return queue_entry(static_cast<int>(args.size() - 1), args.data());
}
