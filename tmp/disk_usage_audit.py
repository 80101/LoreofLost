import os,time,json,heapq
from collections import defaultdict
start=time.time(); sums=defaultdict(int);counts=defaultdict(int);large=[];recent=[];errors=0;n=0
roots=[r'C:\Users',r'C:\LoreofLost',r'C:\Program Files',r'C:\Program Files (x86)',r'C:\ProgramData',r'C:\Windows',r'C:\UE_5.6',r'C:\UE31_Work',r'C:\US3S_Work',r'C:\TM_work',r'C:\Premiere_Work',r'C:\Riot Games',r'C:\$Recycle.Bin',r'C:\Autodesk',r'C:\intern_compass']
def keep(h,item,k=35):
 if len(h)<k:heapq.heappush(h,item)
 elif item>h[0]:heapq.heapreplace(h,item)
for root in roots:
 stack=[root]
 while stack:
  d=stack.pop()
  try:
   with os.scandir(d) as it:
    for e in it:
     try:
      st=e.stat(follow_symlinks=False)
      if e.is_dir(follow_symlinks=False):
       # Avoid junctions/symlinks but traverse OneDrive's ordinary cloud directories.
       if getattr(st,'st_reparse_tag',0) in (0xA0000003,0xA000000C):continue
       stack.append(e.path)
      elif e.is_file(follow_symlinks=False):
       size=st.st_size;n+=1
       parts=e.path.split('\\')
       for depth in range(2,min(len(parts),8)):
        key='\\'.join(parts[:depth]);sums[key]+=size;counts[key]+=1
       keep(large,(size,e.path))
       if st.st_mtime>start-3*86400:keep(recent,(size,e.path,time.strftime('%Y-%m-%d %H:%M',time.localtime(st.st_mtime))))
     except OSError:errors+=1
  except OSError:errors+=1
 print('DONE',root,round(sums[root]/2**30,2),'GiB',flush=True)
report={'elapsed_seconds':round(time.time()-start,1),'files':n,'access_errors':errors,'folders':[{'path':p,'GiB':round(v/2**30,3),'files':counts[p]} for p,v in sorted(sums.items(),key=lambda x:-x[1]) if v>300*2**20],'largest_files':[{'GiB':round(s/2**30,3),'path':p} for s,p in sorted(large,reverse=True)],'recent_large_files':[{'GiB':round(s/2**30,3),'path':p,'modified':t} for s,p,t in sorted(recent,reverse=True)]}
with open(r'C:\LoreofLost\tmp\disk_usage_audit.json','w',encoding='utf-8') as f:json.dump(report,f,ensure_ascii=False,indent=2)
print('REPORT SAVED',report['elapsed_seconds'],n,errors,flush=True)
