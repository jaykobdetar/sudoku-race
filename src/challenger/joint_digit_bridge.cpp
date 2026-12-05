#include "coordinate_lanes.hpp"
#include "packed_collective.hpp"
extern "C" int hall_axis(const uint16_t* axis,int mask,uint16_t* out){
    std::copy_n(axis,6,out);return joint_digits::hall(out,mask);
}
extern "C" int filter_all_digits(const uint16_t* boxes,const uint16_t* axes,uint16_t* keep,uint16_t* configs){
    joint_digits::Domains g;joint_digits::from_vector(boxes,axes,g);
    for(int it=0;it<1;++it){
        if(0)for(auto& a:g.axis)if(!joint_digits::hall(a))return 0;
        if(!coordinate_lanes::run(g))return 0;
    }
    for(int b=0;b<9;++b){std::fill_n(keep+16*b,16,511);for(int k=0;k<9;++k)keep[16*b+4*(k/3)+k%3]=g.box[b][k];}
    for(int a=0;a<6;++a)std::copy_n(g.axis[a],6,configs+8*a);return 1;
}
