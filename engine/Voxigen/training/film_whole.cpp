#include "net.hpp"
#include "VoxTurns.hpp"
#include "VoxMaterial.hpp"
#include <cstdio>
// film <list> <brain or none> <seed> <out prefix> <frames>
#include <memory>
#include <cstdlib>
int main(int,char**a){auto lessons=lessonsOf(a[1]);const Puppet who=Puppet::whole(3);
Brain b;const bool has=read(b,a[2]);auto born=std::make_shared<Brain>();const bool reflexes=std::getenv("BORN")&&read(*born,std::getenv("BORN"));int i=atoi(a[3]);std::mt19937 r{(uint32_t)(i+5000)};const Lesson&les=lessons[(size_t)i%lessons.size()];Whole w{who,les.motion};w.listens(true);if(les.plan)w.follows(les.plan),w.place(les.plan->states[0],0);else w.place(0,0,0,0);if(reflexes)w.born(born);
const double HARD=std::getenv("HARD")?std::atof(std::getenv("HARD")):0;const double ends=std::min(les.motion.loops?12.0:les.motion.seconds,les.ends);
struct V{Vec3 at;uint32_t c;};std::vector<std::vector<V>> vox(w.rig().parts.size());
for(size_t p=0;p<vox.size();++p){auto&t=who.pieces()[w.piece(p)];auto g=t.grid();int n=t.size();auto at=[&](int x,int y,int z){return x<0||y<0||z<0||x>=n||y>=n||z>=n?0u:(uint32_t)g[((size_t)z*n+y)*n+x];};for(int z=0;z<n;++z)for(int y=0;y<n;++y)for(int x=0;x<n;++x)if(auto m=at(x,y,z))if(!at(x+1,y,z)||!at(x-1,y,z)||!at(x,y+1,z)||!at(x,y-1,z)||!at(x,y,z+1)||!at(x,y,z-1))vox[p].push_back({Vec3{x+.5,y+.5,z+.5}*w.scale()-w.rig().parts[p].center,MATERIAL_COLORS[m]});}
std::vector<float>x,y(256,0);double head=0;Vec3 cam=w.rig().parts[0].at;double way=atan2(w.rig().parts[0].speed.z,w.rig().parts[0].speed.x)+1.35;
const int W=300,H=300;const double K=7;
for(int f=0;f<atoi(a[5]);++f){cam.x+=(w.rig().parts[0].at.x-cam.x)*.12;cam.z+=(w.rig().parts[0].at.z-cam.z)*.12;
 Vec3 F{cos(way)*cos(.3),-sin(.3),sin(way)*cos(.3)},S{-sin(way),0,cos(way)},U{cos(way)*sin(.3),cos(.3),sin(way)*sin(.3)};Vec3 mid{cam.x,11,cam.z};
 std::vector<double>dep(W*H,1e18);std::vector<uint8_t>im(W*H*3);
 // ground tiles
 for(int py=0;py<H;++py)for(int px=0;px<W;++px){double s=(px-W/2)/K,h=(H/2-py)/K;Vec3 o=mid+S*s+U*h-F*60;double t=(0-o.y)/F.y;Vec3 q=o+F*t;bool c=((int)floor(q.x/6)+(int)floor(q.z/6))&1;double e=1;int k=(py*W+px)*3;if(t>0&&t<200){im[k]=c?236:226;im[k+1]=c?206:192;im[k+2]=c?214:202;dep[py*W+px]=t;}else im[k]=250,im[k+1]=240,im[k+2]=244;}
 auto&R=w.rig();
 for(int pass=0;pass<2;++pass)for(size_t p=0;p<vox.size();++p)for(auto&v:vox[p]){Vec3 rel=turned(R.parts[p].turn,v.at);Vec3 q=R.parts[p].at+rel;if(!pass)q={q.x,0.02,q.z};Vec3 d=q-mid;double sx=dot(d,S)*K+W/2,sy=H/2-dot(d,U)*K,z=dot(d,F)+60;double L=.72+.28*std::clamp(rel.y*.5+.4-dot(rel,F)*.25,0.,1.);double half=K*w.scale()*.75+.5;for(int yy=(int)(sy-half);yy<=(int)(sy+half);++yy)for(int xx=(int)(sx-half);xx<=(int)(sx+half);++xx)if(xx>=0&&yy>=0&&xx<W&&yy<H){size_t k=yy*W+xx;if(!pass){im[3*k]=std::min<int>(im[3*k],190);im[3*k+1]=std::min<int>(im[3*k+1],158);im[3*k+2]=std::min<int>(im[3*k+2],172);}else if(z<dep[k]+.4){dep[k]=z-.4;im[3*k]=(v.c>>16&255)*L;im[3*k+1]=(v.c>>8&255)*L;im[3*k+2]=(v.c&255)*L;}}}
 char n[200];snprintf(n,200,"%s%03d.ppm",a[4],f);FILE*o=fopen(n,"wb");fprintf(o,"P6 %d %d 255\n",W,H);fwrite(im.data(),1,im.size(),o);fclose(o);
 if(HARD>0&&f%75==40){const double q=(f/75)*2.1+0.6;for(auto&p:w.rig().parts)p.speed=p.speed+Vec3{cos(q)*HARD,0,sin(q)*HARD}*(0.6+0.4*p.at.y/13);}
 w.waits(w.time()>=ends-1e-6);w.feel(x);if(has)b.think(x.data(),y.data());w.act(y.data());for(size_t p=0;p<w.hits().size();++p)if(w.name(p)=="head")head=std::max(head,w.hits()[p]);}
printf("%s %d head %.0f up %d\n",les.name.c_str(),i,head,w.rig().parts[0].at.y>9);}
