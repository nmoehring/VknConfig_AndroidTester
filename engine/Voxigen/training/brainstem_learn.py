# Learning by trying (PPO) for the lower brain:  brainstem_learn.py <program> <folder> <minutes> <list> <hand> <answers>
import sys,time,os,struct,subprocess,numpy as np,torch
prog,out,mins,rest=sys.argv[1],sys.argv[2],float(sys.argv[3]),sys.argv[4:]
os.makedirs(out,exist_ok=True);torch.manual_seed(1)
class Soft(torch.nn.Module):
    def forward(s,v):return v/(1+v*v).sqrt()
def net(I,O,h=tuple(int(q) for q in os.environ.get('HIDDEN','128,64').split(','))):
    L=[];a=I
    for w in h:L+=[torch.nn.Linear(a,w),Soft()];a=w
    L.append(torch.nn.Linear(a,O));return torch.nn.Sequential(*L)
def save(p,to,mean,wide):
    lin=[m for m in p if isinstance(m,torch.nn.Linear)]
    with open(to,'wb') as f:
        f.write(struct.pack('i',len(lin)))
        for k,m in enumerate(lin):
            w,b=m.weight.detach().clone(),m.bias.detach().clone()
            if k==0:b-=w@(mean/wide);w/=wide
            f.write(struct.pack('ii',m.in_features,m.out_features)+w.numpy().astype('f4').tobytes()+b.numpy().astype('f4').tobytes())
S=float(os.environ.get('MUCH','.08'));G,LAM=float(os.environ.get('AHEAD','.98')),.95 # AHEAD: how much the next moment counts next to this one
# ROOMS: how much wider the ranges get each time that BAR of 100 stay up, on average over four rounds (ROOM, as in VoxWhole.cpp)
ROOMS,BAR,room,since=float(os.environ.get('ROOMS','0')),float(os.environ.get('BAR','75')),float(os.environ.get('ROOM','0')),0
tested={};p=v=None;t0=time.time();r=0;best=-1;hist=[]
while time.time()-t0<mins*60:
    a=subprocess.run([prog,'tries',out+'/rows',(os.environ.get('FIRST','none') if p is None else out+'/now'),str(S),str(r+1),*rest],capture_output=True,text=True).stdout.split()
    I,O,up=int(a[-3]),int(a[-2]),int(a[-1]);d=torch.from_numpy(np.fromfile(out+'/rows',np.float32).reshape(-1,I+O+3))
    x,act,rew,fell,last=d[:,:I],d[:,I:I+O],d[:,-3],d[:,-2],d[:,-1]
    if p is None:
        mean,wide=x.mean(0),x.std(0).clamp_min(.05);p,v=net(I,O),net(I,1)
        if os.environ.get('FROM'): # Goes on from nerves that can do something already
            q=torch.load(os.environ['FROM']);w=q.get('net',q.get('p'));old=w['0.weight'].shape[1]
            if old<I:w['0.weight']=torch.cat([w['0.weight'],torch.zeros(w['0.weight'].shape[0],I-old)],1);q['mean']=torch.cat([q['mean'],mean[old:]]);q['wide']=torch.cat([q['wide'],wide[old:]]) # New senses, which say nothing yet
            p.load_state_dict(w);mean,wide=q['mean'],q['wide']
        else:
            with torch.no_grad():p[-1].weight.mul_(0);p[-1].bias.mul_(0)
        op=torch.optim.Adam(p.parameters(),float(os.environ.get('RATE','3e-4')));ov=torch.optim.Adam(v.parameters(),1e-3)
    assert torch.isfinite(d).all(),'somebody blew up'
    x=(x-mean)/wide # As in Nerves::think, which knows no bounds
    with torch.no_grad():
        val=v(x.clamp(-6,6))[:,0]*10;mu0=p(x);lp0=-((act-mu0)**2).sum(1)/(2*S*S);adv=torch.zeros(len(x));g=0.
        for t in range(len(x)-1,-1,-1):
            end=last[t]>0;nxt=0. if fell[t]>0 else (float(val[t]) if end else float(val[t+1]))
            if end:g=0.
            de=float(rew[t])+G*nxt-float(val[t]);g=de+G*LAM*g;adv[t]=g
        ret=(adv+val)/10;adv=(adv-adv.mean())/(adv.std()+1e-6)
    stop=False
    for e in range(30 if r==0 else 8):
        for i in torch.randperm(len(x)).split(1024):
            lv=((v(x[i].clamp(-6,6))[:,0]-ret[i])**2).mean();ov.zero_grad();lv.backward();ov.step()
            if r<(3 if os.environ.get('FROM') else 1) or stop:continue
            lp=-((act[i]-p(x[i]))**2).sum(1)/(2*S*S);q=(lp-lp0[i]).clamp(-5,5).exp();l=-torch.min(q*adv[i],q.clamp(.8,1.2)*adv[i]).mean();op.zero_grad();l.backward();torch.nn.utils.clip_grad_norm_(p.parameters(),1.);op.step()
        with torch.no_grad():
            kl=float(((p(x)-mu0)**2).sum(1).mean()/(2*S*S))
        if kl>.03:stop=True
    # Steps that go too far wreck what was learned: slower when they do, and the best is kept
    if r>2:
        for q in op.param_groups:q['lr']=min(3e-4,max(1e-5,q['lr']*(.9 if kl>.12 else 1.05)))
    hist.append(up);since+=1
    # STEADY: every 12 rounds a real test, a minute each on new courses without trembling. Wider only when they fall less often than every STEADY seconds, and the steadiest is kept
    if os.environ.get('STEADY') and since%12==0 and os.path.exists(out+'/now'):
        said=subprocess.run([prog,'look',out+'/now',*rest],capture_output=True,text=True,env={**os.environ,'GROUND':'5','TURNS':'0','TESTS':'80'}).stdout
        every=float(said.split('A fall every ')[1].split()[0]);print(f'  test: ranges {room:.2f}, a fall every {every:.0f} s',flush=True)
        if every>tested.get(room,0):
            tested[room]=every;open(out+f'/room{room:.2f}','wb').write(open(out+'/now','rb').read());torch.save({'p':{k:q.clone() for k,q in p.state_dict().items()},'mean':mean,'wide':wide},out+f'/room{room:.2f}.pt')
        if every>=float(os.environ['STEADY']):room+=ROOMS;os.environ['ROOM']=str(room);since=0;best=-1
    if ROOMS and not os.environ.get('STEADY') and since>=4 and np.mean(hist[-4:])>=BAR and os.path.exists(out+'/now'):
        open(out+f'/room{room:.2f}','wb').write(open(out+'/now','rb').read());torch.save({'p':{k:q.clone() for k,q in p.state_dict().items()},'mean':mean,'wide':wide},out+f'/room{room:.2f}.pt')
        print(f'  ranges {room:.2f}: {np.mean(hist[-4:]):.0f}% stay up. Wider',flush=True);room+=ROOMS;os.environ['ROOM']=str(room);since=0;best=-1
    if len(hist)>=8 and np.mean(hist[-8:])>best and os.path.exists(out+'/now'):best=np.mean(hist[-8:]);open(out+'/best','wb').write(open(out+'/now','rb').read());torch.save({'p':{k:q.clone() for k,q in p.state_dict().items()},'mean':mean,'wide':wide},out+'/best.pt')
    save(p,out+'/now',mean,wide);r+=1
    if r%5==0:print(f'round {r} room {room:.2f} {int(time.time()-t0)}s: {np.mean(hist[-5:]):.0f}% while trying, good {float(rew.mean()):.3f}, adds {float(mu0.pow(2).mean().sqrt()):.3f}, kl {kl:.3f}, {len(x)} moments',flush=True)
torch.save({'p':p.state_dict(),'v':v.state_dict(),'mean':mean,'wide':wide},out+'/brain.pt')
