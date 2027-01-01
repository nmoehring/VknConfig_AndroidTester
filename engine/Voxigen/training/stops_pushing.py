# Takes out what a body pushes against its own ends and sides for nothing: shifts what nerves ask by a fixed bit for each joint.  stops_pushing.py <nerves> <offsets> <out> <share>
import sys,struct,numpy as np
b=open(sys.argv[1],'rb').read();n=struct.unpack_from('i',b,0)[0];at=4;L=[]
for _ in range(n):
    i,o=struct.unpack_from('ii',b,at);at+=8;w=np.frombuffer(b,'f4',i*o,at).copy();at+=4*i*o;c=np.frombuffer(b,'f4',o,at).copy();at+=4*o;L.append((i,o,w,c))
v=np.loadtxt(sys.argv[2]).reshape(-1)*float(sys.argv[4])
i,o,w,c=L[-1];c[:len(v)]+=(2*np.arctanh(np.clip(v/1.2,-.9,.9))).astype('f4')
with open(sys.argv[3],'wb') as f:
    f.write(struct.pack('i',n))
    for i,o,w,c in L:f.write(struct.pack('ii',i,o)+w.tobytes()+c.tobytes())
    f.write(b[at:])
