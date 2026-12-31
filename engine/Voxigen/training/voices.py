# A voice out of a body: folds in the neck make the buzz (long and thick is low), and throat and mouth above them are a pipe that colours it (long is dark).
import numpy as np
RATE=32000
VOWELS={'a':(730,1090,2440),'i':(300,2250,3000),'u':(320,870,2240),'o':(500,850,2400),'e':(530,1840,2480),'m':(260,1100,2100)} # Of a pipe of 17 cm
def voice(tract,folds,rough=.01,words=(('m',.09),('a',.17),('m',.07),('i',.19),('u',.12),('a',.22),('o',.34)),tune=(1,1.12,1.02,1.2,1.05,.98,.8)):
    """tract: cm from the folds to the lips. folds: mm they are long."""
    pitch=120*15/folds
    n=sum(int(d*RATE) for _,d in words);t0=[0];f=np.zeros((n,3));loud=np.zeros(n);tone=np.zeros(n);i=0
    for (v,d),k in zip(words,tune):
        m=int(d*RATE);f[i:i+m]=VOWELS[v];loud[i:i+m]=.35 if v=='m' else 1;tone[i:i+m]=k;i+=m
    def soft(x,ms):
        w=np.hanning(int(ms*RATE/1000)|1);w/=w.sum();p=len(w)//2;return np.convolve(np.pad(x,p,'edge'),w,'valid')
    f=np.stack([soft(f[:,j],70) for j in range(3)],1)*17/tract;loud=soft(loud,40);tone=soft(tone,120)
    r=np.random.default_rng(3);wob=soft(r.normal(size=n),12);wob/=wob.std()
    hz=pitch*tone*(1+rough*wob+.012*np.sin(np.arange(n)/RATE*2*np.pi*5))
    ph=np.cumsum(hz)/RATE%1;opens=.6
    g=np.where(ph<opens*.7,.5-.5*np.cos(np.pi*ph/(opens*.7)),np.where(ph<opens,np.cos(np.pi/2*(ph-opens*.7)/(opens*.3)),0))
    x=np.diff(g,prepend=0)*RATE/hz/8+.004*r.normal(size=n)*(.3+g)
    fourth=np.array([3500,4500,5500])*17/tract
    for j in range(6): # Each resonance of the pipe, one after the other
        fr=f[:,j] if j<3 else np.full(n,fourth[j-3]);fr=np.minimum(fr,RATE*.45);bw=(60+.05*fr)
        rr=np.exp(-np.pi*bw/RATE);b1=2*rr*np.cos(2*np.pi*fr/RATE);b2=-rr*rr;a0=1-b1-b2
        y=np.zeros(n);p=q=0.
        for k in range(n):
            y[k]=a0[k]*x[k]+b1[k]*p+b2[k]*q;q=p;p=y[k]
        x=y
    x=x*loud;e=int(.03*RATE);x[:e]*=np.linspace(0,1,e);x[-3*e:]*=np.linspace(1,0,3*e)
    return .6*x/np.abs(x).max(),pitch
