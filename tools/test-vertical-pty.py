#!/usr/bin/env python3
"""Real PTY inputs and frame checks. Run in Linux/WSL with pexpect."""
import sys,time,re,pexpect,io,json
from pathlib import Path
binary=sys.argv[1] if len(sys.argv)>1 else "./build-local/DungeonCrawlerPP"
cases=[
 ("slime-perfect",0,1,0,.12,None,"PERFECT 1 | BLOCK 0 | MISS 0"),
 ("slime-slow",0,1,0,.55,None,"PERFECT 1 | BLOCK 0 | MISS 0"),
 ("slime-block",0,1,0,.82,None,"PERFECT 0 | BLOCK 1 | MISS 0"),
 ("slime-absent",0,1,0,None,None,"PERFECT 0 | BLOCK 0 | MISS 1"),
 ("slime-wrong",0,1,0,.12,"wrong","PERFECT 0 | BLOCK 0 | MISS 1"),
 ("slime-early",0,1,0,.12,"early","PERFECT 0 | BLOCK 0 | MISS 1"),
 ("heavy-ready",14,1,2,.24,"ready","PERFECT 1 | BLOCK 0 | MISS 0"),
 ("wolf-final",10,25,0,.205,None,"PERFECT 3 | BLOCK 0 | MISS 0"),
 ("dragon-chain",15,25,3,.155,None,"PERFECT 5 | BLOCK 0 | MISS 0"),
 ("recovery",15,25,0,.15,"recovery","PERFECT 1 | BLOCK 0 | MISS 1"),
 ("readable-feint",4,25,0,.15,"feint","PERFECT 1 | BLOCK 0 | MISS 0"),
 ("narrow-window",0,1,0,.20,"narrow","PERFECT 1 | BLOCK 0 | MISS 0"),
]
ansi=re.compile(r"\x1b\[[0-9;?]*[A-Za-z]")
cursor=re.compile(r"\x1b\[(\d+);(\d+)H")
def frames(log):
    # Parse the exact three cursor-addressed rows instead of mocking the UI.
    pieces=cursor.split(log)
    records=[]
    for i in range(1,len(pieces),3):
        row,col,body=int(pieces[i]),int(pieces[i+1]),pieces[i+2]
        clean=ansi.sub("",body.split("\x1b[2J")[0]).split("\n")[0].strip("\r")
        records.append((row,col,clean))
    ret=[]
    for i,(r,c,text) in enumerate(records[:-2]):
        a,b=records[i+1:i+3]
        if a[:2]==(r+1,c) and b[:2]==(r+2,c) and a[2].startswith("|") and b[2].startswith("|"):
            ret.append((r,c,text,a[2],b[2]))
    return ret
captures={}
for name,species,rank,move,delay,override,expected in cases:
    dims=(16,40) if override=="narrow" else (24,80)
    p=pexpect.spawn(binary,["--parry-lab",str(species),str(rank),str(move),str(2 if override=="feint" else 0)],encoding="utf-8",timeout=20,dimensions=dims)
    p.delaybeforesend=0
    log=io.StringIO();p.logfile_read=log
    if override=="ready":
        p.expect(r"\[ S \]");p.send("S")
    if override=="early":
        p.expect(r"\x1b\[1;96m#");p.send("W")
    lanes=[]
    while True:
        i=p.expect([r">>> ([AWSD]) <<<",r"PARRY LAB /",pexpect.EOF])
        if i==0:
            lane=p.match.group(1);lanes.append(lane)
            if override=="recovery" and len(lanes)==1:
                p.expect_exact("!! MISS !!");p.send("W") # recovery input must be swallowed
            elif delay is not None:
                time.sleep(delay);p.send(("D" if lane!="D" else "A") if override=="wrong" else lane)
        elif i==1:
            p.expect_exact(expected);break
        else:raise AssertionError((name,p.before))
    if name=="dragon-chain":assert lanes==["A","D","W","W","W"],lanes
    if name=="wolf-final":assert len(lanes)==3,lanes
    p.expect(pexpect.EOF);p.close();assert p.exitstatus==0
    raw=log.getvalue()
    for clutter in ["REACTIVE GUARD","WINDUP","Read the motion","Impact 1/","FALSE MOTION","STRIKE"]:
        assert clutter not in raw,(name,clutter)
    view=frames(raw);assert view,(name,"no visible frames")
    expected_width=min(56,dims[1]-4)+2
    for r,c,label,b1,b2 in view:
        assert len(b1)==len(b2)==expected_width,(name,b1,b2)
        assert 1<=r and r+2<=dims[0] and 1<=c and c+expected_width-1<=dims[1]
    impact=[v for v in view if ">>>" in v[2]]
    assert impact and all(v[3]=="|"+"="*(expected_width-2)+"|" for v in impact),name
    if "PERFECT 1" in expected or "PERFECT 3" in expected or "PERFECT 5" in expected:
        assert re.search(r"\x1b\[1;92m +<< PARRY! >>",raw),name
        assert any("*" in v[3] for v in view if "PARRY!" in v[2]),name
    if "BLOCK 1" in expected:
        assert re.search(r"\x1b\[1;93m +\[ BLOCK \]",raw),name
        assert any("=" in v[3] and "." in v[3] for v in view if "BLOCK" in v[2]),name
    if "MISS 1" in expected:
        assert re.search(r"\x1b\[1;91m +(?:!! MISS !!|MISS - EARLY|MISS - WRONG KEY)",raw),name
        assert any("X" in v[3] and " " in v[3] for v in view if "MISS" in v[2]),name
    if override=="feint":
        fills=[v[3].count("#") for v in view if "[ D ]" in v[2] and "=" not in v[3]]
        assert any(a>b>0 for a,b in zip(fills,fills[1:])),fills
    if name in ("wolf-final","dragon-chain"):
        # A hush is three erased rows with no armed lane. Test actual output.
        assert re.search(r"\x1b\[\d+;\d+H\x1b\[0m {58}\x1b\[\d+;\d+H\x1b\[0m {58}",raw),name
    if name=="slime-perfect":
        captures["anticipation"]=next(v[2:] for v in view if v[3].count("#")>=25 and v[3].count("#")<35)
        captures["impact"]=impact[0][2:]
        captures["perfect"]=next(v[2:] for v in view if "PARRY!" in v[2])
    if name=="slime-block":captures["block"]=next(v[2:] for v in view if "BLOCK" in v[2])
    if name=="slime-absent":captures["miss"]=next(v[2:] for v in view if "MISS" in v[2])
    print("PASS",name,expected,"centered three-row canvas",flush=True)

# Full interactive combat, not merely a QTE lab: demonstrate failed attack,
# voluntarily Defend, parry the real slime, finish it through the real engine.
p=pexpect.spawn(binary,["--slime-lesson"],encoding="utf-8",timeout=25,dimensions=(24,80))
p.delaybeforesend=0
p.expect_exact("[SEALED]");p.expect_exact("Defend (2). Press the key when the bar is full.")
p.expect_exact("  > ");p.sendline("1")
p.expect_exact("Choose attack style:");p.expect_exact("    > ");p.sendline("1")
p.expect_exact("Sealed core - choose Defend, then parry.")
p.expect_exact("  > ");p.sendline("2")
p.expect_exact(">>> W <<<");time.sleep(.15);p.send("w")
p.expect_exact("<< PARRY! >>");p.expect_exact("Core exposed!")
# The tutorial will either die to the riposte, or be vulnerable to normal hits.
for _ in range(15):
    i=p.expect([r"SLIME LESSON / COMPLETE",r"Press Enter to continue\.\.\.",r"Adventurer's turn:",pexpect.EOF])
    if i==0:break
    if i==1:p.sendline("")
    elif i==2:
        p.expect_exact("  > ");p.sendline("1");p.expect_exact("Choose attack style:");p.expect_exact("    > ");p.sendline("1")
    else:raise AssertionError("tutorial ended without victory")
else:raise AssertionError("tutorial did not finish")
p.expect(pexpect.EOF);p.close();assert p.exitstatus==0
print("PASS full interactive slime fight: immune strike, defend, perfect, exposed, victory",flush=True)

p=pexpect.spawn(binary,["--expedition","3","64001","2"],encoding="utf-8",timeout=10)
p.delaybeforesend=0
p.expect("Turn 0");p.expect("Direct keys: no Enter needed.");p.send("c")
p.expect("Turn 0");p.expect("CREEPING");p.expect("Direct keys: no Enter needed.");p.send("d")
p.expect("Turn 1");p.expect("Direct keys: no Enter needed.");p.send("l")
p.expect("Turn 2");p.expect("Direct keys: no Enter needed.");p.send("r")
p.expect("Turn 2");p.expect("RUNNING");p.expect("Direct keys: no Enter needed.");p.send("q")
p.expect("EXPEDITION ENDED");p.expect(pexpect.EOF);p.close();assert p.exitstatus==0
print("PASS expedition direct keys, free stance toggle, committed move/listen, exit",flush=True)
if len(sys.argv)>2:Path(sys.argv[2]).write_text(json.dumps(captures,indent=2))
