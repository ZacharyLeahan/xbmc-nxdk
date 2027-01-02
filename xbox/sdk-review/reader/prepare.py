# SPDX-License-Identifier: MIT
import subprocess,sys,hashlib
from pathlib import Path
data=subprocess.check_output([sys.argv[1],'-v','error','-f','lavfi','-i','testsrc2=size=160x112:rate=25',
    '-f','lavfi','-i','anullsrc=r=48000:cl=stereo','-t','3','-threads','1','-c:v','mpeg2video','-g','10','-bf','2',
    '-b:v','400k','-c:a','mp2','-b:a','128k','-f','vob','pipe:1'],timeout=45)
print(len(data),hashlib.sha256(data).hexdigest())
Path('fixture.inc').write_text(''.join(','.join(str(b) for b in data[i:i+32])+',\n' for i in range(0,len(data),32)))
