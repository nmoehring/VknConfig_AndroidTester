// go there: a walk that is turned towards a place, little by little
#include "VoxWhole.hpp"
#include "lessons.hpp"
#include "net.hpp"
#include <cstdio>
using namespace voxigen;
int main(int,char**a){auto L=lessonsOf(a[1]);auto who=Puppet::whole(3);Brain b;bool has=read(b,a[2]);auto born=std::make_shared<Brain>();read(*born,"training/brains/reflex.brain");
for(auto&l:L)for(double rate:{0.,.3,.6,1.0}){int got=0,fell=0,n=16;double took=0;for(int i=0;i<n;++i){Whole w{who,l.motion};w.listens(true);w.follows(l.plan);w.place(l.plan->states[i%4*3],i%4*3*l.plan->window*Whole::TICK);w.born(born);auto&h=w.rig().parts[0];
double face=0;{Vec3 f=h.at;w.act(std::vector<float>(300,0).data());}
double goes=std::atan2(h.speed.z,h.speed.x),ang=goes+(i-7.5)/8*2.4;double tx=h.at.x+45*std::cos(ang),tz=h.at.z+45*std::sin(ang);if(rate==0)tx=h.at.x+45*std::cos(goes),tz=h.at.z+45*std::sin(goes);
std::vector<float>x,y(300,0);double wx=h.speed.x,wz=h.speed.z;bool done=false;for(int t=0;t<30*25;++t){wx+=(h.speed.x-wx)*.05,wz+=(h.speed.z-wz)*.05;double want=std::atan2(tz-h.at.z,tx-h.at.x),is=std::atan2(wz,wx),d=std::remainder(want-is,2*M_PI);if(rate>0&&!w.caught())w.turns(-std::clamp(d,-1.,1.)*rate*Whole::TICK);
w.feel(x);if(has)b.think(x.data(),y.data());w.act(y.data());if(!w.up()){++fell;break;}if(std::hypot(tx-h.at.x,tz-h.at.z)<6){++got;took+=t/30.;done=true;break;}}}
printf("%s turning %.1f a second: %d of %d got there, %d fell, %.1f s\n",l.name.c_str(),rate,got,n,fell,got?took/got:0);}}
