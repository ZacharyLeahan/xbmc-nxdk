# SPDX-License-Identifier: MIT
from pathlib import Path
import hashlib, os, struct, subprocess, sys
def word(data,i):
    return struct.unpack_from('<I',data,i)[0]
def check(pe,stock,candidate,out):
    out=Path(out)
    out.mkdir(exist_ok=True)
    images=[]
    for name,tool in [('A',stock),('B',candidate)]:
        dest=out/(name+'.xbe')
        subprocess.run([tool,'-OUT:'+str(dest),'-TITLE:Unwind test','-TITLEID:XO-000',str(pe)],
                       stdout=subprocess.DEVNULL,check=True,timeout=40,env={**os.environ,'SOURCE_DATE_EPOCH':'1798801147'})
        images.append(dest.read_bytes())
    a,b=images
    data=Path(pe).read_bytes()
    coff=word(data,60)+4
    sections=coff+20+struct.unpack_from('<H',data,coff+16)[0]
    table=word(a,0x120)-word(a,0x104)
    wanted=bytearray(a)
    pages=0
    total=word(a,0x11c)
    assert total==struct.unpack_from('<H',data,coff+2)[0]
    for i in range(total-1):
        at=table+56*i
        sec=sections+40*i
        name=data[sec:sec+8]
        if name not in (b'.eh_fram', b'.gcc_exc') or word(data,sec+36)!=0x40000040:
            continue
        start=word(a,at+4)
        old=word(a,at+8)
        if start%4096 or old%4096:
            continue
        live=max(word(data,sec+8),word(data,sec+16),word(a,at+16))
        new=(live+4095)//4096*4096
        if 0<new<old:
            struct.pack_into('<I',wanted,at+8,new)
            pages+=(old-new)//4096
    assert wanted==b, 'unexpected change outside the predicted preload lengths'
    print(out.name,total,pages,*[hashlib.sha256(x).hexdigest() for x in images])
if __name__=='__main__':
    check(*sys.argv[1:])
