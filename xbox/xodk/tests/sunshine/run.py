from pathlib import Path
import struct, socket, time, subprocess, json, re, argparse, tempfile, shutil
import urllib.request
from threading import Thread

def fixture(ffmpeg):
    raw = subprocess.check_output([ffmpeg, "-loglevel","error","-f","lavfi","-i",
        "testsrc2=size=320x180:rate=15", "-frames:v","60","-c:v","libx264","-preset","ultrafast",
        "-tune","zerolatency","-threads","1","-g","15","-x264-params","aud=1:repeat-headers=1",
        "-f","h264","-"])
    aud = b"\0\0\0\1\x09"
    frames = [aud + f for f in raw.split(aud)[1:]]
    assert len(frames) == 60 and b"".join(frames) == raw
    yuv = subprocess.check_output([ffmpeg,"-loglevel","error","-f","h264","-i","-",
                                   "-f","rawvideo","-pix_fmt","yuv420p","-"],input=raw)
    assert len(yuv) == 60*86400
    return frames, yuv

def checksum(data):
    h = 0
    for b in data:
        h = (h*33+b)&0xffffffff
    return h

def send(sock, frames, drop):
    sock.settimeout(40)
    ping, peer = sock.recvfrom(256)
    if ping != b"OMEGA-VIDEO-TEST":
        return
    seq = 65520
    size = 1008
    start = time.monotonic()
    for i, frame in enumerate(frames):
        time.sleep(max(0,start+i/15-time.monotonic()))
        last = (len(frame)+8)%size or size
        data = struct.pack("<BHBHxx",1,0,2 if i%15==0 else 1,last)+frame
        count = (len(data)+size-1)//size
        for j in range(count):
            flags = 1 | (4 if j==0 else 0) | (2 if j==count-1 else 0)
            rtp = struct.pack(">BBHIII",0x90,0,seq,i*6000,0,0)
            nv = struct.pack("<IIBBBBI",seq<<8,i+1,flags,0,16,0,(count<<22)|(j<<12))
            packet = rtp + nv + data[size*j:size*(j+1)].ljust(size,b"\0")
            if not(drop and i==18 and j==0):
                sock.sendto(packet,peer)
            seq = (seq+1)&65535
            time.sleep(.001)
    time.sleep(.3)
    sock.sendto(b"DONE",peer)

def collect(sock,root,out):
    sock.settimeout(35)
    with sock.makefile("rwb") as f:
        def cmd(name,**args):
            f.write((json.dumps(dict(execute=name,arguments=args))+"\n").encode())
            f.flush()
            while True:
                msg=json.loads(f.readline())
                if "error" in msg: raise RuntimeError(msg)
                if "return" in msg: return msg["return"]
        assert "QMP" in json.loads(f.readline())
        cmd("qmp_capabilities")
        for _ in range(12):
            time.sleep(3)
            ram=root/"ram.tmp"
            cmd("pmemsave",val=0,size=128<<20,filename=str(ram))
            data=ram.read_bytes()
            ram.unlink()
            for m in re.finditer(b"KODISUNSHINEX01",data):
                a=struct.unpack_from("<10I",data,m.start()+16)
                print("guest",a,flush=True)
                if a[-1]==0x1234abcd:
                    if a[5]:
                        val=cmd("human-monitor-command",**{"command-line":"xp /1wx 0xfd600800"})
                        base=int(re.search(r": 0x([0-9A-Fa-f]+)",val)[1],16)
                        if 0 < base <= len(data)-640*480*4:
                            (out/"last.bgra").write_bytes(data[base:base+640*480*4])
                    f.write(b'{"execute":"quit"}\n')
                    f.flush()
                    return dict(zip("stage host packets lastFrame decoded presented rejected hash error done".split(),a))
        raise RuntimeError("No completion record")

def stop(process):
    if process.poll() is None:
        process.terminate()
        process.wait(10)

def run(args, root, frames):
    for name in ("eeprom.bin","disk.qcow2"):
        shutil.copyfile(args.inputs/name,root/name)
    cfg=root/"isolated.toml"
    lines=["[general]","show_welcome = false","skip_boot_anim = true","[general.updates]",
           "check = false","[net]","enable = true","[sys.files]"]
    for key,path in (("flashrom",args.inputs/"bios.bin"),("hdd",root/"disk.qcow2"),
                     ("eeprom",root/"eeprom.bin"),("dvd",args.out/"probe.iso")):
        lines.append(key+"_path = "+json.dumps(path.resolve(strict=True).as_posix()))
    cfg.write_text("\n".join(lines)+"\n")
    with socket.socket() as reserve:
        reserve.bind(("127.0.0.1",0))
        addr=reserve.getsockname()
    si=subprocess.STARTUPINFO()
    si.dwFlags|=subprocess.STARTF_USESHOWWINDOW
    with socket.socket(socket.AF_INET,socket.SOCK_DGRAM) as udp, (args.out/"xemu.log").open("w") as log:
        udp.bind(("127.0.0.1",52008))
        proc=subprocess.Popen([args.xemu,"-config_path",cfg,"-m","128","-qmp",
              f"tcp:127.0.0.1:{addr[1]},server=on,wait=off"],cwd=root,startupinfo=si,stdout=log,stderr=log)
        try:
            Thread(target=send,args=(udp,frames,args.drop),daemon=True).start()
            for _ in range(60):
                try: s=socket.create_connection(addr,timeout=1)
                except OSError:
                    time.sleep(.25)
                    continue
                with s: return collect(s,root,args.out)
            raise RuntimeError("xemu did not start")
        finally:
            stop(proc)

def main():
    parser=argparse.ArgumentParser()
    for name in ("inputs","out","xemu","ffmpeg"):
        parser.add_argument("--"+name,type=Path,required=True)
    parser.add_argument("--drop",action="store_true")
    args=parser.parse_args()
    args.out=args.out.resolve()
    frames,yuv=fixture(args.ffmpeg)
    if args.drop: yuv=yuv[:18*86400]+yuv[30*86400:]
    expected=checksum(yuv)
    host=args.out/"host/Sunshine"
    with tempfile.TemporaryDirectory() as tmp, (args.out/"host.log").open("w") as log:
        root=Path(tmp)
        proc=subprocess.Popen([host/"sunshine.exe",Path(__file__).resolve().with_name("omega.conf")],
            cwd=host,stdout=log,stderr=log,creationflags=subprocess.CREATE_NO_WINDOW)
        try:
            for _ in range(50):
                if proc.poll()!=None: raise RuntimeError("Sunshine exited")
                try:
                    with urllib.request.urlopen("http://127.0.0.1:51989/serverinfo?uniqueid=KodiXbox",timeout=1) as r:
                        if b"<hostname>OmegaLab</hostname>" in r.read(): break
                except OSError: pass
                time.sleep(.5)
            else: raise RuntimeError("Sunshine unavailable")
            result=run(args,root,frames)
        finally:
            stop(proc)
    result["expectedHash"]=expected
    result["expectedFrames"]=len(yuv)//86400
    print(result)
    (args.out/("loss.json" if args.drop else "clean.json")).write_text(json.dumps(result,indent=2))
    if (result["error"] or not result["host"] or result["hash"]!=expected or
        result["decoded"]!=result["presented"] or result["presented"]!=result["expectedFrames"]):
        raise SystemExit(1)

if __name__=="__main__":
    main()
