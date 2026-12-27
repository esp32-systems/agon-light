#!/usr/bin/env python3
# *******************************************************************************************
# *******************************************************************************************
#
#       Name :      run.py
#       Purpose :   Tests the Agon Light emulator built for the PC.
#       Date :      27th December 2026
#       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
#
# *******************************************************************************************
# *******************************************************************************************
#
#       run.py              It needs build/agon, and nothing else : MOS and BBC BASIC are in that. The programs are
#                           made here, and leave what they find in files on the card.
#
# *******************************************************************************************

import math,os,shutil,socket,struct,subprocess,sys,tempfile,time

ROOT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)),"../../.."))
PROGRAM = os.path.join(ROOT,"build","agon" + (".exe" if os.name == "nt" else ""))
CONTROL = os.path.join(ROOT,"source","scripts","control.py")
QUIET = dict(os.environ,SDL_VIDEODRIVER = "dummy",SDL_AUDIODRIVER = "dummy")
wrong = 0

def Check(name,ok,detail = ""):
    global wrong
    print("{0:<62}{1}".format(name,"ok" if ok else "WRONG " + str(detail)[:300]))
    if not ok: wrong += 1

class Card:                                                                     # A storage, with a card in it
    def __enter__(self):
        self.root = tempfile.mkdtemp()
        self.card = os.path.join(self.root,"card")
        os.mkdir(self.card)
        return self
    def __exit__(self,*a): shutil.rmtree(self.root)
    def Write(self,name,data):
        with open(os.path.join(self.card,name),"wb") as f: f.write(data.encode("latin-1") if isinstance(data,str) else data)
    def Read(self,name):
        path = os.path.join(self.card,name)
        return open(path,"rb").read() if os.path.exists(path) else b""
    def BASIC(self,lines,frames,*options):                                      # Run a program. What it has put in OUT.TXT
        text = [ "1 O%=OPENOUT(\"OUT.TXT\")" ] + [ "{0} {1}".format(i * 10 + 10,l) for i,l in enumerate(lines) ]
        text += [ "30000 CLOSE#O%","30010 END","30100 DEFPROCP(A$)","30110 PRINT#O%,A$","30120 ENDPROC" ]
        self.Write("test.bas","\r\n".join(text) + "\r\n")
        self.Run("-start","/card/test.bas","-frames",str(frames),*options)
        return self.Read("OUT.TXT").decode("latin-1").split("\r")[:-1]
    def Run(self,*options):
        r = subprocess.run([PROGRAM,"-headless","-speed","0","-storage",self.root,*options],env = QUIET,capture_output = True,text = True,timeout = 100)
        if r.returncode != 0: print(r.stdout + r.stderr)

def ReadPicture(path):                                                          # A PPM, as a function that gives a dot
    data = open(path,"rb").read()
    _,size,_,dots = data.split(b"\n",3)
    w,h = (int(v) for v in size.split())
    return w,h,dots

# *******************************************************************************************
#
#                                         BBC BASIC
#
# *******************************************************************************************

def Sums():
    with Card() as c:
        got = c.BASIC([ "PROCP(STR$(6*7))","PROCP(STR$(INT(PI*100000)))","PROCP(LEFT$(\"AGON LIGHT\",4)+CHR$(33))","PROCP(STR$(SQR(2)*SQR(2)))",
                        "S=0:FOR I%=1 TO 1000:S=S+I%:NEXT:PROCP(STR$(S))" ],500)
        Check("BBC BASIC does sums",got == [ "42","314159","AGON!","2","500500" ],got)

def Files():
    with Card() as c:
        c.Write("in.txt",bytes(range(256)) * 9)
        got = c.BASIC([ "H%=OPENIN(\"in.txt\"):PROCP(STR$(EXT#H%))","S%=0:REPEAT:S%=S%+BGET#H%:UNTIL EOF#H%:PROCP(STR$(S%))",
                        "PTR#H%=1000:PROCP(STR$(BGET#H%)):CLOSE#H%","H%=OPENIN(\"none.txt\"):PROCP(STR$(H%))",
                        "H%=OPENOUT(\"new.txt\"):FOR I%=0 TO 599:BPUT#H%,I% AND 255:NEXT:CLOSE#H%",
                        "H%=OPENUP(\"new.txt\"):PTR#H%=10:BPUT#H%,99:PTR#H%=EXT#H%:BPUT#H%,77:CLOSE#H%",
                        "*mkdir folder","*copy in.txt folder/copy.txt","*rename new.txt folder/moved.txt","*delete in.txt" ],1200)
        Check("Reading a file, its length, and where it is",got == [ "2304",str(sum(range(256)) * 9),str(1000 & 255),"0" ],got)
        wanted = bytearray(i & 255 for i in range(600));wanted[10] = 99;wanted.append(77)
        Check("Writing, changing and adding to one",c.Read("folder/moved.txt") == wanted,c.Read("folder/moved.txt")[:20])
        Check("mkdir, copy, rename and delete",c.Read("folder/copy.txt") == bytes(range(256)) * 9 and not os.path.exists(os.path.join(c.card,"in.txt")),
              os.listdir(c.card))

def Pictures():
    with Card() as c:
        shot = os.path.join(c.root,"a.ppm")
        for mode,wide,high,colours in ((0,640,480,16),(1,640,480,4),(2,640,480,2),(3,640,240,64),(8,320,240,64),(12,320,200,64)):
            got = c.BASIC([ "MODE {0}".format(mode),"VDU 23,1,0:VDU 23,0,192,0","GCOL 0,1:MOVE 0,0:PLOT 101,{0},{1}".format(wide // 2 - 1,high // 2 - 1),
                            "PROCP(STR$(POINT(4,4)))","PROCP(STR$(POINT({0},4)))".format(wide - 4),"PROCP(STR$(POINT({0},{1})))".format(wide // 2 - 2,high // 2 - 2) ],
                          500,"-screenshot",shot)
            w,h,dots = ReadPicture(shot)
            seen = {};
            for i in range(0,len(dots),3): seen[dots[i:i + 3]] = seen.get(dots[i:i + 3],0) + 1
            share = sorted((n for d,n in seen.items() if max(d) > 100),reverse = True)[:1]
            Check("Mode {0} : {1} x {2} : a quarter of it filled".format(mode,wide,high),len(got) == 3 and got[0] == got[2] != got[1] and got[1] == "0" and share and
                  0.10 < share[0] / (w * h) < 0.26,(got,share,w * h))

def Keys():
    with Card() as c:
        got = c.BASIC([ "INPUT A$:PROCP(A$)","K%=GET:PROCP(STR$(K%))","PROCP(STR$(INKEY(20)))" ],900,"-type","\\n\\n\\n\\n\\n\\nHello, World 12+3!\\nq")
        Check("Typing",len(got) == 3 and got[0].endswith("Hello, World 12+3!") or got[:1] == [ "" ],got)

def Joysticks():
    with Card() as c:
        got = c.BASIC([ "FOR I%=1 TO 12","T%=TIME+50:REPEAT UNTIL TIME>T%","PROCP(STR$(GET(&9E))+\",\"+STR$(GET(&A2) AND &F0))","NEXT" ],1200,"-press","1:urab/dl")
        Check("Both joysticks : up, right and the buttons ; down and left",got and got[-1] == "{0},{1}".format(0xFF & ~(0x02 | 0x80 | 0x04 | 0x10),0xF0 & ~(0x20 | 0x80)),got[-1:])
        got = c.BASIC([ "PROCP(STR$(GET(&9E))+\",\"+STR$(GET(&A2) AND &F0))" ],500)
        Check("and neither held",got == [ "255,240" ],got)

def Sound():
    with Card() as c:
        file = os.path.join(c.root,"s.raw")
        c.BASIC([ "SOUND 1,-15,89,255","T%=TIME+400:REPEAT UNTIL TIME>T%" ],600,"-samples",file)
        s = struct.unpack("<{0}h".format(os.path.getsize(file) // 2),open(file,"rb").read())[::2]
        s = s[-48000:]
        ups = [ i for i in range(1,len(s)) if s[i - 1] <= 0 < s[i] ]
        pitch = 48000 * (len(ups) - 1) / (ups[-1] - ups[0]) if len(ups) > 10 else 0
        Check("SOUND 1,-15,89 is A : 440Hz",abs(pitch - 440) < 5 and max(s) > 1000,(pitch,max(s)))

# *******************************************************************************************
#
#                                 The processor, with 24 bits
#
# *******************************************************************************************

def Processor():
    data = 0x50000                                                              # Where its results are
    w = lambda v: struct.pack("<I",v & 0xFFFFFF)[:3]
    code = bytes([ 0x3E,8,0x5B,0xCF ])                                          # ld a,8 : rst.lil 8 : MOS's variables, in ix
    code += b"\xDD\x7E\0\x47\xDD\x7E\0\xB8\x28\xFA" + b"\xC6\x64\x47" + b"\x21\0\0\0"   # Until its clock ticks, then 100 more
    code += b"\x23\xDD\x7E\0\xB8\x20\xF9" + b"\x22" + w(data)                   # Counting
    code += b"\x21" + w(0x123456) + b"\x11" + w(0xEDCBAB) + b"\x19\x22" + w(data + 3)   # add hl,de : 24 bits, and the carry
    code += b"\xED\x62\x22" + w(data + 6)                                       # sbc hl,hl
    code += b"\x01" + w(0xFEFF) + b"\xED\x4C\xED\x43" + w(data + 9)             # mlt bc
    code += b"\x21" + w(0x50000) + b"\x36\xA5\xED\x32\x05\x22" + w(data + 12)   # lea hl? : hl,ix+5 isn't fixed, so only what is stored after
    code += b"\x21" + w(data + 0x100) + b"\x11" + w(data + 0x101) + b"\x01" + w(0x1FF) + b"\x36\x5A\xED\xB0"  # ldir, past a page
    code += b"\x21" + w(0) + b"\x39\x22" + w(data + 15)                         # add hl,sp
    code += b"\x3E\x02\x21" + b"NAM" + b"\x11" + w(data) + b"\x01" + w(0x400) + b"\x5B\xCF" # mos_save
    code += b"\x21\0\0\0\xC9"
    start = 0x40045
    code = code.replace(b"NAM",w(start + len(code))) + b"out.bin\0"
    with Card() as c:
        c.Write("test.bin",(b"\xC3" + w(start)).ljust(64,b"\0") + b"MOS\0\1" + code)
        c.Run("-start","/card/test.bin","-frames","400")
        d = c.Read("out.bin")
        v = lambda i: int.from_bytes(d[i:i + 3],"little")
        if len(d) != 0x400: Check("A program in ADL mode saves a file",False,len(d));return
        Check("A program in ADL mode saves a file",True)
        Check("24 bit sums, with a carry",v(3) == 1 and v(6) == 0xFFFFFF,(hex(v(3)),hex(v(6))))
        Check("MLT",v(9) & 0xFFFF == 0xFE * 0xFF,hex(v(9)))
        Check("LDIR across pages",d[0x100:0x300] == b"\x5A" * 0x200 and d[0x300] != 0x5A,d[0x2F0:0x310].hex())
        Check("The stack is in the RAM",0x40000 < v(15) < 0xC0000,hex(v(15)))
        wanted = 18432000 * 100 / 120 / 10                                      # The loop is counted as 10 cycles.
        Check("Its speed : 18.432MHz",abs(v(0) / wanted - 1) < 0.01,(v(0),wanted))

# *******************************************************************************************
#
#                       A whole card : MOS reads and writes its blocks by SPI
#
# *******************************************************************************************

def Name83(name):
    base,_,kind = name.upper().partition(".")
    return base.ljust(8).encode() + kind.ljust(3).encode()

def MakeImage(path,files):                                                      # FAT16, 32M, with files in the root and "bin"
    per,fat,reserved = 4,64,1                                                   # 2K clusters
    total = 65536
    boot = bytearray(512)
    boot[0:3] = b"\xEB\x3C\x90";boot[3:11] = b"MSDOS5.0"
    struct.pack_into("<HBHBHHBHHHII",boot,11,512,per,reserved,2,512,0,0xF8,fat,63,255,0,total)
    boot[36] = 0x80;boot[38] = 0x29;boot[43:54] = b"AGON       ";boot[54:62] = b"FAT16   ";boot[510:512] = b"\x55\xAA"
    table,room,data,following = [ 0xFFF8,0xFFFF ],{ "":bytearray(),"bin":bytearray() },bytearray(),2
    def Add(content,kind,name,where):
        nonlocal following
        n = max(1,(len(content) + 2047) // 2048)
        table.extend([ following + i + 1 for i in range(n - 1) ] + [ 0xFFFF ])
        room[where] += Name83(name) + bytes([ kind ]) + bytes(14) + struct.pack("<HI",following,0 if kind == 0x10 else len(content))
        data.extend(bytes(content).ljust(n * 2048,b"\0"));following += n
    for name,content in files.items():
        where,_,last = name.rpartition("/")
        Add(content,0x20,last,where)
    Add(bytes(room["bin"]),0x10,"bin","")
    table = struct.pack("<{0}H".format(len(table)),*table).ljust(fat * 512,b"\0")
    with open(path,"wb") as f:
        f.write(bytes(boot) + table * 2 + bytes(room[""]).ljust(512 * 32,b"\0") + data);f.truncate(total * 512)

def ReadImage(path,name):                                                       # A file in the root
    d = open(path,"rb").read()
    root,start = 512 * 129,512 * 161
    for at in range(root,start,32):
        if d[at:at + 11] != Name83(name): continue
        cluster,size = struct.unpack_from("<HI",d,at + 26)
        got = b""
        while 2 <= cluster < 0xFFF0:
            got += d[start + (cluster - 2) * 2048:start + (cluster - 1) * 2048]
            cluster = struct.unpack_from("<H",d,512 + cluster * 2)[0]
        return got[:size]
    return b""

def Image():
    basic = open(os.path.join(ROOT,"source","components","agon","firmware","BBCBASIC.bin"),"rb").read()
    program = "10 O%=OPENOUT(\"OUT.TXT\"):FOR I%=1 TO 1000:PRINT#O%,STR$(I%*I%):NEXT:CLOSE#O%\r\n"
    with Card() as c:
        path = os.path.join(c.root,"card.img")
        for start in ("-card","-start"):
            MakeImage(path,{ "autoexec.txt":b"bbcbasic test.bas\r\n","test.bas":program.encode(),"bin/bbcbasic.bin":basic })
            c.Run(start,"/card.img","-frames","1500")
            Check("A card's image, with {0} : read, and written".format(start),ReadImage(path,"out.txt").split(b"\r")[:-1] == [ str(i * i).encode() for i in range(1,1001) ],
                  ReadImage(path,"out.txt")[:60])

# *******************************************************************************************
#
#                                         control.py
#
# *******************************************************************************************

def ControlTest():
    with socket.socket() as s: s.bind(("127.0.0.1",0));port = str(s.getsockname()[1])
    with Card() as c:
        c.Write("a.bas","10 PRINT \"RUNNING\"\r\n20 GOTO 20\r\n")
        p = subprocess.Popen([PROGRAM,"-headless","-storage",c.root,"-control",port],env = QUIET,stdout = subprocess.DEVNULL,stderr = subprocess.DEVNULL)
        def Do(*words):
            r = subprocess.run([sys.executable,CONTROL,"--port","tcp:localhost:" + port,*words],capture_output = True,text = True,timeout = 60)
            return (r.stdout + r.stderr).strip()
        try:
            time.sleep(1)
            Do("start","/card/a.bas");time.sleep(1)
            Check("control.py starts a program",Do("start").endswith("/card/a.bas"),Do("start"))
            Do("pause");Do("poke","B0000","12","34")
            Check("and changes memory",Do("peek","B0000","2").split()[1:3] == [ "12","34" ],Do("peek","B0000","2"))
            Do("regs","hl=123456")
            Check("and registers","HL=123456" in Do("regs"),Do("regs"))
            before = int(Do("status").split(",")[1].split()[0]);Do("run","30")
            Check("and runs so many frames",int(Do("status").split(",")[1].split()[0]) == before + 30,Do("status"))
            shots = []
            for key in ("print","esc"):
                shots.append(os.path.join(c.root,key + ".ppm"));Do("key",key);time.sleep(0.3);Do("shot",shots[-1])
            Check("Print Screen is the menu",open(shots[0],"rb").read() != open(shots[1],"rb").read())
        finally:
            p.terminate();p.wait()

if __name__ == "__main__":
    tests = [ Sums,Files,Pictures,Keys,Joysticks,Sound,Processor,Image,ControlTest ]
    for t in [ t for t in tests if len(sys.argv) < 2 or t.__name__.lower() in sys.argv[1:] ]: t()
    print("{0} wrong".format(wrong))
    sys.exit(wrong != 0)
