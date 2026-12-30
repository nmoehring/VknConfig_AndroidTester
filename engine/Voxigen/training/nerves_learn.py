# Teaches one small set of nerves what nerves_whole.cpp gathered:  nerves_learn.py <nerves to write> <into> <out of> <minutes> <gathered>...
import sys,time,struct,numpy as np,torch
to,I,O,minutes=sys.argv[1],int(sys.argv[2]),int(sys.argv[3]),float(sys.argv[4])
d=torch.from_numpy(np.concatenate([np.fromfile(f,np.float32).reshape(-1,I+O) for f in sys.argv[5:]]))
x,y=d[:,:I],d[:,I:]
mean,wide=x.mean(0),x.std(0).clamp_min(.02)
torch.manual_seed(1)
class Soft(torch.nn.Module):
    def forward(s,v):return v/(1+v*v).sqrt()
import os
H=[int(q) for q in os.environ.get('HIDDEN','256,128').split(',')]
L=[];a=I
for h in H:L+=[torch.nn.Linear(a,h),Soft()];a=h
net=torch.nn.Sequential(*L,torch.nn.Linear(a,O))
if os.environ.get('FROM'):net.load_state_dict(torch.load(os.environ['FROM'])['net']);s=torch.load(os.environ['FROM']);mean,wide=s['mean'],s['wide']
x=(x-mean)/wide
test=torch.arange(len(x))%20==0;tx,ty=x[test],y[test];x,y=x[~test],y[~test]
opt=torch.optim.Adam(net.parameters(),1e-3);t0=time.time();n=0
while (p:=(time.time()-t0)/60/minutes)<1:
    for g in opt.param_groups:g['lr']=1.5e-3*(1-p)+2e-5
    i=torch.randint(len(x),(1024,));loss=((net(x[i])-y[i])**2).mean();opt.zero_grad();loss.backward();opt.step();n+=1
with torch.no_grad():print(f"{len(x)} moments, {n} steps, {sum(q.numel() for q in net.parameters())} numbers: off by {((net(tx)-ty)**2).mean()**.5:.4f} of {ty.std():.4f}")
torch.save({'net':net.state_dict(),'mean':mean,'wide':wide},to+'.pt')
lin=[m for m in net if isinstance(m,torch.nn.Linear)]
with open(to,'wb') as f:
    f.write(struct.pack('i',len(lin)))
    for k,m in enumerate(lin):
        w,b=m.weight.detach().clone(),m.bias.detach().clone()
        if k==0:b-=w@(mean/wide);w/=wide
        f.write(struct.pack('ii',m.in_features,m.out_features)+w.numpy().astype('f4').tobytes()+b.numpy().astype('f4').tobytes())
