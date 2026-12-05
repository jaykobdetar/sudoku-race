#pragma once
#include <array>
#include <iostream>
#include <string>

extern "C" int count_challenger(const unsigned char*);

namespace uniqueness {
using Board=std::array<unsigned char,81>;
inline bool decode(const std::string& line,Board& board) {
    if(line.size()!=board.size()) return false;
    for(size_t i=0;i<board.size();++i) {
        const char ch=line[i];
        if(ch=='.') board[i]=0;
        else if(ch>='0' && ch<='9') board[i]=static_cast<unsigned char>(ch-'0');
        else return false;
    }
    return true;
}
}

inline int uniqueness_entry(int argc,char** argv) {
    const bool flush=argc==3 && std::string(argv[2])=="--flush";
    if(argc!=2 && !flush) {
        std::cerr<<"Usage: sudoku --check [--flush] < puzzles.txt\n";
        return 2;
    }
    std::ios::sync_with_stdio(false);
    std::cin.tie(nullptr);
    std::string line;
    bool invalid=false;
    while(std::getline(std::cin,line)) {
        if(!line.empty() && line.back()=='\r') line.pop_back();
        if(line.empty()) continue;
        uniqueness::Board board;
        if(!uniqueness::decode(line,board)) {
            std::cout<<"INVALID\n";
            invalid=true;
        } else {
            const int count=count_challenger(board.data());
            if(count<0 || count>2) {
                std::cerr<<"Sudoku count failed\n";
                return 1;
            }
            static constexpr const char* output[]={"0\n","1\n","2+\n"};
            std::cout<<output[count];
        }
        if(flush) std::cout<<std::flush;
    }
    std::cout.flush();
    if(std::cin.bad() || !std::cin.eof() || !std::cout) return 1;
    return invalid ? 2 : 0;
}
