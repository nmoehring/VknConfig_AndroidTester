# Two networks, one wire that is either on or off at each moment. A sees something that only B can answer. Firing costs a little.
import torch,sys
torch.set_num_threads(1)
def run(cost,switch,wire=True,seed=0,steps=1500,B=128,T=60,H=48):
    torch.manual_seed(seed)
    a=torch.nn.GRUCell(1+1,H); b=torch.nn.GRUCell(1+1,H); say=torch.nn.Linear(H,1); do=torch.nn.Linear(H,1); hint=torch.nn.Linear(H,1)
    P=[p for m in(a,b,say,do) for p in m.parameters()]; o=torch.optim.Adam(P,3e-3)
    def go(B,T,cut=None):
        s=(torch.rand(B)<.5).float(); ha=torch.zeros(B,H); hb=torch.zeros(B,H); w=torch.zeros(B,1); X=[];Y=[];W=[]
        for t in range(T):
            f=(torch.rand(B)<switch).float(); s=(s+f)%2 if t else s
            ha=a(torch.cat([s[:,None]*2-1,w],1),ha); p=torch.sigmoid(say(ha)*2-1); hard=(torch.rand_like(p)<p).float() if torch.is_grad_enabled() else (p>.5).float()
            w=(hard+p-p.detach()) if wire else torch.zeros(B,1)
            if cut is not None and t>=cut: w=torch.zeros(B,1)
            hb=b(torch.cat([w,torch.randn(B,1)*.1],1),hb); X.append(s); Y.append(do(hb)[:,0]); W.append(w[:,0])
        return torch.stack(X),torch.stack(Y),torch.stack(W)
    learned=None
    for k in range(steps):
        x,y,w=go(B,T); l=torch.nn.functional.binary_cross_entropy_with_logits(y[1:],x[1:])+cost*w.mean()*min(1,k/600); o.zero_grad(); l.backward(); torch.nn.utils.clip_grad_norm_(P,1.); o.step()
        if learned is None and ((y>0)==(x>0)).float().mean()>.9: learned=k
    with torch.no_grad():
        x,y,w=go(512,120); ok=((y>0)==(x>0)).float(); ch=torch.zeros_like(x); ch[1:]=(x[1:]!=x[:-1]).float()
        near=ch.clone(); near[1:]=torch.maximum(near[1:],ch[:-1])
        r=dict(right=ok[5:].mean().item(),fires=w[5:].mean().item(),changes=ch[5:].mean().item(),at_change=w[5:][ch[5:]>0].mean().item(),when_on=w[5:][(ch[5:]==0)&(x[5:]>0)].mean().item(),when_off=w[5:][(ch[5:]==0)&(x[5:]==0)].mean().item(),learned=learned)
        x,y,w=go(512,120,cut=60); ok=((y>0)==(x>0)).float(); r['after_cut_soon']=ok[60:65].mean().item(); r['after_cut_late']=ok[100:].mean().item()
    return r
if __name__=='__main__':
    for name,c,s,w in(('no wire',0,.05,False),('free',0,.05,True),('cheap',.1,.05,True),('dear',.5,.05,True),('very dear',2.,.05,True),('fast world, dear',.5,.3,True)):
        for seed in(0,1): print(name,seed,{k:(round(v,3) if isinstance(v,float) else v) for k,v in run(c,s,w,seed).items()},flush=True)
