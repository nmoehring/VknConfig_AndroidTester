# One small network that learns what will be felt next, from what is felt and what the muscles are told:  expects_learn.py <minutes> <rows>...
import sys,time,numpy as np,torch
S,M=24,60;W=S+2*M+S+S+2
D=[np.fromfile(f,np.float32).reshape(-1,W) for f in sys.argv[2:]]
x=[torch.from_numpy(d[:,:S+2*M]) for d in D];y=[torch.from_numpy(d[:,S+2*M:2*S+2*M]) for d in D];tab=[torch.from_numpy(d[:,2*S+2*M:3*S+2*M]) for d in D];who=[d[:,-2] for d in D];when=[d[:,-1] for d in D]
train=[(w>=200)&(w<560) for w in who];test=[(w>=560) for w in who]
X=torch.cat([a[torch.from_numpy(t)] for a,t in zip(x,train)]);Y=torch.cat([a[torch.from_numpy(t)] for a,t in zip(y,train)])
m,s=X.mean(0),X.std(0).clamp_min(.02);ym,ys=Y.mean(0),Y.std(0).clamp_min(.02)
torch.manual_seed(1);net=torch.nn.Sequential(torch.nn.Linear(S+2*M,64),torch.nn.Tanh(),torch.nn.Linear(64,48),torch.nn.Tanh(),torch.nn.Linear(48,S))
opt=torch.optim.Adam(net.parameters(),2e-3);t0=time.time();mins=float(sys.argv[1])
while (p:=(time.time()-t0)/60/mins)<1:
    for g in opt.param_groups:g['lr']=2e-3*(1-p)+2e-5
    i=torch.randint(len(X),(512,));loss=((net((X[i]-m)/s)-(Y[i]-ym)/ys)**2).mean();opt.zero_grad();loss.backward();opt.step()
print(sum(q.numel() for q in net.parameters()),'numbers,',len(X),'moments to learn from')
rms=lambda d:float((((d)/ys)**2).mean()**.5)
with torch.no_grad():
    for k,f in enumerate(sys.argv[2:]):
        t=torch.from_numpy(test[k]);g=net((x[k]-m)/s)*ys+ym
        print(f.split('/')[-1],'wrong by: nothing changes %.3f | table of this motion %.3f | network %.3f'%(rms(y[k][t]-x[k][t][:,:S]),rms(y[k][t]-tab[k][t]),rms(y[k][t]-g[t])))
        e=(((y[k]-g)/ys)**2).mean(1).sqrt().numpy();n=who[k]<=-100
        base=e[test[k]].mean();print('   its own surprise: usually %.3f; ground lower'%base,' '.join('%d:%.2f'%(a,e[n&(when[k]==a)].mean()) for a in sorted(set(when[k][n].astype(int))) if e[n&(when[k]==a)].mean()>4*base)[:200])
torch.save({'net':net.state_dict(),'m':m,'s':s,'ym':ym,'ys':ys},'/tmp/f21/n/expects.pt')
