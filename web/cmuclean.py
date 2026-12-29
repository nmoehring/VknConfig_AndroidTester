"""Finds where recordings jump: a bone that turns further in a 120th of a second than any body does, and comes from calm. Writes cmu/clean.txt:
for every recording with jumps, the stretches of a second and more that have none, in seconds. The others are clean from start to end.
   python3 cmuclean.py <folder with .bvh files>"""
import sys, glob, os, re
import numpy as np, cmupack as c
from multiprocessing import Pool
BIG=re.compile('UpLeg|Leg$|Spine|LowerBack|Hips|Neck|Head|Arm$')
def mats(a):
    t=np.radians(a); cz,sz,cy,sy,cx,sx=np.cos(t[:,0]),np.sin(t[:,0]),np.cos(t[:,1]),np.sin(t[:,1]),np.cos(t[:,2]),np.sin(t[:,2])
    Z=np.zeros((len(a),3,3)); Z[:,0,0]=cz;Z[:,0,1]=-sz;Z[:,1,0]=sz;Z[:,1,1]=cz;Z[:,2,2]=1
    Y=np.zeros_like(Z); Y[:,0,0]=cy;Y[:,0,2]=sy;Y[:,2,0]=-sy;Y[:,2,2]=cy;Y[:,1,1]=1
    X=np.zeros_like(Z); X[:,1,1]=cx;X[:,1,2]=-sx;X[:,2,1]=sx;X[:,2,2]=cx;X[:,0,0]=1
    return Z@Y@X
def one(p):
    J,_,_,time,d=c.read(p); d=d[1:]  # The first is a pose to show the bones
    if len(d)<10: return os.path.basename(p)[:-4],len(d),[],0
    bad=np.zeros(len(d)-1,bool)
    v=np.linalg.norm(np.diff(d[:,:3],axis=0),axis=1); bad|=v>1.2 # 8 m/s and more
    for i,j in enumerate(J):
        if j[5]==0: continue
        R=mats(d[:,3+3*i:6+3*i]); tr=np.einsum('nij,nij->n',R[1:],R[:-1]); w=np.degrees(np.arccos(np.clip((tr-1)/2,-1,1)))
        lim=14 if BIG.search(j[0]) else 26
        # A jump: far more than just before and just after
        around=np.maximum(np.r_[0,0,w[:-2]],np.r_[w[2:],0,0])
        bad|=(w>lim)|((w>lim*.45)&(w>4*around+1))
    k=np.flatnonzero(bad); edges=np.r_[-1,k,len(d)-1]; free=[(int(a)+1,int(b)) for a,b in zip(edges[:-1],edges[1:]) if b-a>120]
    return os.path.basename(p)[:-4],len(d),free,len(k)
if __name__=='__main__':
    P=sorted(glob.glob(os.path.join(sys.argv[1], '**/*.bvh'), recursive=True))
    with Pool(2) as pool: R=pool.map(one,P,chunksize=8)
    clean=sum(1 for r in R if r[3]==0); tot=sum(r[1] for r in R); ok=sum(b-a for r in R for a,b in r[2])
    print(len(R),'recordings,',clean,'without a jump.',sum(1 for r in R if not r[2] and r[3]),'with no clean second. Clean time %.1f%%'%(100*ok/tot))
    with open(os.path.join(c.HERE, 'cmu', 'clean.txt'), 'w') as f:
        for name, _, free, jumps in R:
            if jumps: f.write(' '.join([name] + [f'{a / 120:.2f}-{b / 120:.2f}' for a, b in free]) + '\n')
