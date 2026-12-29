import numpy as np, struct, sys, conv, kh2tex as T
D='/mnt/c/Users/YOU/kh2_test/azahar/user/sdmc/kh2gate3/'
def rd(n): b=open(D+f'pic_{n}.bmp','rb').read(); return np.frombuffer(b,'u1',400*240*3,54).reshape(240,400,3)[::-1,:,::-1]
I=[rd(n) for n in sys.argv[1:]]; 
while len(I)%2: I.append(I[-1]*0)
T.png(conv.O+'v.png',np.concatenate([np.concatenate(I[i:i+2],1) for i in range(0,len(I),2)],0))
