import sys
# turns.py N "6 1 1;7 2 2" [N2 "acts2" ...]: N turns with the first unit list, then N2 with the next
args=sys.argv[1:]
L=["wait 2700","side 0","wait 60","dump"]
for k in range(0,len(args),2):
    turns=int(args[k]); acts=args[k+1].split(';')   # e.g. "6 1 1;7 2 2"
    for t in range(turns):
        for a in acts: L += [f"act {a}","dump"]
        L += ["press 0x200 4 40","press 0x200 4 40","press 0x800 4 60"]+["press 0x1 4 50"]*4+["press 0x100 4 60","press 0x100 4 60","nextturn 20000","dump","shot"]
L.append("quit")
print("\n".join(L))
