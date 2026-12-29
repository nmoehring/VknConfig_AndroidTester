// Bodies to learn with: people, also with fewer bones and larger voxels, and beasts of several shapes
#pragma once
#include "VoxFollow.hpp"
#include <fstream>
#include <iterator>
#include <string>
using namespace voxigen;
/// The same one, with what these names begin with grown on to whatever it hangs on, and voxels that many times as large
inline Puppet without(const Puppet &p, const std::vector<std::string> &gone, int coarse=1){
 const auto &N=p.names(); const auto &J=p.joints(); std::vector<int> into(N.size()); for(size_t i=0;i<N.size();++i) into[i]=(int)i;
 auto isGone=[&](size_t i){ for(auto&g:gone) if(N[i].starts_with(g)) return true; return false; };
 std::vector<int> above(N.size(),-1); std::vector<int> open{0}; std::vector<char> seen(N.size()); seen[0]=1; while(!open.empty()){ int q=open.back(); open.pop_back(); for(auto&j:J) for(auto [a,b]:{std::pair{j.a,j.b},std::pair{j.b,j.a}}) if(a==q&&!seen[b]) seen[b]=1,above[b]=q,open.push_back(b); }
 for(size_t i=0;i<N.size();++i){ int k=(int)i; while(isGone(k)) k=above[k]; into[i]=k; }
 std::vector<int> number(N.size(),-1); std::vector<VoxDag> pieces; std::vector<std::string> names; const uint32_t levels=p.pieces()[0].levels();
 for(size_t i=0;i<N.size();++i) if(into[i]==(int)i){ number[i]=(int)pieces.size(); std::vector<const VoxDag*> all; for(size_t k=0;k<N.size();++k) if(into[k]==(int)i) all.push_back(&p.pieces()[k]); VoxDag d{levels}; std::vector<std::vector<Material>> g; for(auto*a:all) g.push_back(a->grid()); const size_t n=size_t{1}<<levels;
   d.build([&](uint32_t x,uint32_t y,uint32_t z)->Material{ const size_t c=coarse, q=(z/c*c)*n*n+(y/c*c)*n+(x/c*c); for(auto&a:g) if(a[q]) return a[q]; return 0; }); pieces.push_back(d); names.push_back(N[i]); }
 std::vector<Puppet::Joint> joints; for(auto j:J){ if(into[j.a]==into[j.b]) continue; joints.push_back({number[into[j.a]],number[into[j.b]],j.at}); }
 return Puppet{pieces,names,joints}; }
/// On four legs, so high, wide and long
inline Puppet beast(int tall,int wide,int len){ VoxDag tree{6}; tree.build([&](uint32_t x_,uint32_t y_,uint32_t z_)->Material{ int x=x_,y=y_,z=(int)z_-32; bool body=x>=30-len/2&&x<30+len/2&&y>=tall&&y<tall+9&&std::abs(z)<=wide; bool leg=y<=tall&&((x>=31-len/2&&x<36-len/2)||(x>=24+len/2&&x<29+len/2))&&std::abs(z)<=wide&&std::abs(z)>=wide-3; bool head=x>=28+len/2&&x<40+len/2&&y>=tall+6&&y<tall+15&&std::abs(z)<=4; return body||leg||head?1:0; }); Puppet::Plan plan; plan.kind=Puppet::FourLegs,plan.legs=60; return Puppet::planned(tree,plan); }
struct Body { std::string name, walks; Puppet who; };
/// Everyone who should walk with the same network. legs: 2 or 4
inline std::vector<Body> bodies(int legs)
{
    std::vector<Body> all;
    if (legs == 4)
    {
        const std::array<std::array<int, 3>, 6> shapes{{{14, 5, 32}, {17, 6, 32}, {10, 6, 40}, {20, 5, 28}, {12, 4, 26}, {16, 8, 38}}};
        for (const auto &[tall, wide, long_] : shapes) all.push_back({"beast-" + std::to_string(tall) + "-" + std::to_string(wide) + "-" + std::to_string(long_), "trot", beast(tall, wide, long_)});
        return all;
    }
    for (int k = 0; k < 4; ++k) all.push_back({"person-" + std::to_string(k), "walk", Puppet::person(k)});
    all.push_back({"no-toes", "walk", without(Puppet::person(1), {"toes"})});
    all.push_back({"ten-bones", "walk", without(Puppet::person(2), {"toes", "forearm", "head"})});
    all.push_back({"eight-bones", "walk", without(Puppet::person(3), {"toes", "forearm", "head", "upperarm"})});
    all.push_back({"six-bones", "walk", without(Puppet::person(3), {"toes", "foot", "forearm", "head", "upperarm"})});
    all.push_back({"coarse", "walk", without(Puppet::person(3), {"toes"}, 2)});
    return all;
}
