# What if a body were a little different? Each attribute 25 % less and 33 % more, everything else as it is: who is still at it, how hard they bump, how much they tremble
import subprocess,re,os,sys
E=dict(os.environ,LISTENS='1',UP='1',BORN='training/brains/reflex.brain',PLANS='training/brains/plans/school-slow')
def ex(body,slow=.035,brain='training/brains/liked.brain'):
    o=subprocess.run(['/tmp/teach_train','/tmp/list',brain],env=dict(E,BODY=' '.join(map(str,body)),SLOW=str(slow)),capture_output=True,text=True).stdout
    m=re.search(r'DOES all: (\d+) of (\d+).*?bump ([\d.]+)',o);t=re.search(r'Trembling ([\d.]+)',o)
    return int(m[1]),int(m[2]),float(m[3]),float(t[1])
N=['back strength','hip+knee strength','ankle strength','arm strength','stiffness','joint rubbing','joint damping','sole grip']
if __name__=='__main__':
    b=[1.0]*8;print('now',ex(b),'| no nerves',ex(b,brain='none'),flush=True)
    for i,n in enumerate(N):
        for f in(.75,1.33):
            v=b[:];v[i]=f;print(f'{n} x{f}',ex(v),'| no nerves',ex(v,brain='none'),flush=True)
