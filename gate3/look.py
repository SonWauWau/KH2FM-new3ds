import conv, numpy as np, time, soft, kh2tex as T, pickle, sys, kh2fs as K, struct, os
n=sys.argv[1]; t=time.time(); pk,soup,B,st=conv.room(f'map/jp/{n}.map'); print(n,round(time.time()-t,1),'s',st,'draws',len(pk.draws),'tex',len(pk.img),'vertices',sum(d[6] for d in pk.draws),'triangles',sum(d[8] for d in pk.draws)//3,'vb',len(pk.vb),'per pass',[sum(d[1]==p for d in pk.draws) for p in range(5)],'sky',sum(d[0]==1 for d in pk.draws),pk.meta)
P=np.concatenate([s[4].reshape(-1,3) for s in soup if s[0]==0]); print('box',P.min(0),P.max(0)); pickle.dump((soup,pk.img),open(conv.O+n+'.pk','wb'))
