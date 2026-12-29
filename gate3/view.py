import pickle, soft, conv, sys, numpy as np, kh2tex as T, time
n=sys.argv[1]; eye=eval(sys.argv[2]); at=eval(sys.argv[3]); soup,imgs=pickle.load(open(conv.O+n+'.pk','rb')); t=time.time(); st={}; a=soft.draw(soup,imgs,eye,at,(0,1,0),w=480,h=288,stats=st,fov=0.9); T.png(conv.O+sys.argv[4],a); print(round(time.time()-t,1),'s',st)
