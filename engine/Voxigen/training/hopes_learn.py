# Which moment of a motion to go on from after a stumble: learns the odds of staying up from what happened.  hopes_learn.py <out> <minutes> <notes...>
import sys,time,struct,numpy as np,torch
out,mins=sys.argv[1],float(sys.argv[2]);d=torch.from_numpy(np.concatenate([np.fromfile(f,np.float32).reshape(-1,421) for f in sys.argv[3:]]))
torch.manual_seed(1);d=d[torch.randperm(len(d))];x,y=d[:,:420],d[:,420];mean,wide=x.mean(0),x.std(0).clamp_min(.05);x=(x-mean)/wide;n=len(x)//10
class Soft(torch.nn.Module):
    def forward(s,v):return v/(1+v*v).sqrt()
p=torch.nn.Sequential(torch.nn.Linear(420,64),Soft(),torch.nn.Linear(64,32),Soft(),torch.nn.Linear(32,1));o=torch.optim.AdamW(p.parameters(),1e-3,weight_decay=.05);t0=time.time();best=9;keep=None
L=torch.nn.functional.binary_cross_entropy_with_logits
while time.time()-t0<mins*60:
    for i in torch.randperm(len(x)-n).split(512):
        l=L(p(x[n+i]+.1*torch.randn(len(i),420))[:,0],y[n+i]);o.zero_grad();l.backward();o.step()
    with torch.no_grad():v=float(L(p(x[:n])[:,0],y[:n]))
    if v<best:best=v;keep=[q.clone() for q in p.state_dict().values()]
for q,k in zip(p.state_dict().values(),keep):q.copy_(k)
base=float(y.mean());print(f'{len(x)} choices, {100*base:.0f}% stayed up; not seen before: {best:.3f}, knowing nothing {-(base*np.log(base)+(1-base)*np.log(1-base)):.3f}')
lin=[m for m in p if isinstance(m,torch.nn.Linear)]
with open(out,'wb') as f:
    f.write(struct.pack('i',len(lin)))
    for k,m in enumerate(lin):
        w,b=m.weight.detach().clone(),m.bias.detach().clone()
        if k==0:b-=w@(mean/wide);w/=wide
        f.write(struct.pack('ii',m.in_features,m.out_features)+w.numpy().astype('f4').tobytes()+b.numpy().astype('f4').tobytes())
