// Compute the original universal digit-placement cover without reading puzzle data.
#define PAIR_COVER_AUDIT
#include "pair_chart_cover.hpp"
#include <cstdio>
#include <cstdlib>
int main(){
    const auto& b=twocover::bank();
    if(b.covered!=3924 || b.required!=3924 || b.charts.empty())return 2;
    for(int p=0;p<81;++p)for(int q=0;q<81;++q){
        int i=b.witness[p][q];if((i>=0)!=b.possible[p][q])return 3;
        if(i>=0 && (unsigned(i)>=b.charts.size() || !b.charts[i][p] || b.charts[i][p]!=b.charts[i][q]))return 4;
    }
    for(const auto& a:b.charts)for(int h=0;h<9;++h){
        int row=0,col=0,box=0;for(int j=0;j<9;++j){
            row|=1<<a[9*h+j];col|=1<<a[9*j+h];box|=1<<a[27*(h/3)+3*(h%3)+9*(j/3)+j%3];
        }if(row!=511||col!=511||box!=511)return 5;
    }
    std::printf("struct ReadOnlyCoverage {short witness[81][81]; Word charts[%zu]; unsigned covered;};\n",b.charts.size());
    std::puts("inline constexpr ReadOnlyCoverage fixed_coverage = { {");
    for(auto& row:b.witness){std::putchar('{');for(auto x:row)std::printf("%d,",int(x));std::puts("},");}
    std::puts("}, {");
    for(auto& a:b.charts){std::putchar('{');for(auto x:a)std::printf("%u,",unsigned(x));std::puts("},");}
    std::printf("}, %u };\ninline const ReadOnlyCoverage& bank(){return fixed_coverage;}\n",b.covered);
}
