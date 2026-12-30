"""Turn character scripts into readable text. usage: scripts.py EXTRACTED LEVEL (script number | char NUMBER | all)
Command names and meanings follow the tpm-decomp project's reading of the interpreter (MIT licence, github.com/esp-cpp/tpm-decomp),
checked against the European game. A script runs from step 1 every frame, then from its current state. A question that is not met goes on
at its "else" step, or ends the frame."""
import sys,struct
CMP=['==','>=','<=','!=','>','<']; CALC=['=','+=','-=','= random 0..','+= random 0..']
# number: (name, how many numbers it takes, asks a question)
OPS={1:('LABEL',0,0),2:('STATE',1,0),3:('GO',3,1),4:('ANIM',3,1),5:('NEAR',3,1),6:('SEES',3,1),7:('DEAD',0,1),8:('STATE_BACK',0,0),9:('RUN_STATE',0,0),10:('END',0,0),11:('NOTHING',0,0),12:('SET',2,0),13:('LESS1',1,0),14:('MORE1',1,0),15:('IF',3,1),16:('CHOOSE',1,1),17:('CHOICE',1,0),18:('WORLD_SET',2,0),19:('WORLD_IS',2,1),20:('WORLD_SET_FOR',3,0),21:('SHOOT',4,0),22:('STRIKE',5,1),23:('STRIKE2',5,1),24:('DEFEND',4,0),25:('SIDESTEP',2,1),26:('JUMP',3,1),27:('DIE',1,0),28:('HIT',1,1),29:('HEALTH',2,1),30:('CLEAR_SHOT',1,1),31:('SHOT_NEAR',2,1),32:('SPEED',1,0),33:('MOVES',1,0),34:('WEIGHT',1,0),35:('SET_SIDE',2,0),36:('SIDE_IS',3,1),37:('TURN_SPEED',1,0),38:('ROUTE_POINT',1,0),39:('SET_HEALTH',2,0),40:('SIZE',2,0),41:('BONE',2,0),42:('EFFECT',3,0),43:('FLAG',2,0),44:('PART',2,0),45:('FACES',2,0),46:('TRIGGER',2,0),47:('EMITTER',2,0),48:('TIMER',0,0),49:('TIME',2,1),50:('SOUND',2,0),51:('CALC',3,0),52:('ANIM2',1,0),53:('ANIM2_OVER',0,1),54:('SPECIAL',3,1),55:('TOUCH',5,1),56:('TALK',3,1),57:('ANSWER',1,0),58:('TALK_END',0,0),59:('SAY',2,0),60:('DONE_SET',2,0),61:('DONE',1,1),62:('CAMERA',1,0),63:('ASK',2,1),64:('SCENE',2,0),65:('PLAYER_ACT',2,0),66:('MAKE',2,0),67:('PART_ON',1,0),68:('PART_OFF',1,0),69:('FACES_ON',1,0),70:('FACES_OFF',1,0),72:('DONE_ON',1,0),73:('DONE_OFF',1,0),74:('SIGHT',1,0)}
# The encoded numbers follow evaluateActorScriptCondition in actor4.c.
ASK=['button','armed','important','talk','told','answer','speech','skill','always','water','ammo']
class Level:
    def __init__(s,b):
        s.b=b; h=s.h=struct.unpack('<110I',b[:440]); u=lambda n,o:struct.unpack(f'<{n}I',b[o:o+4*n]); s.scripts=u(h[8],h[9]); s.spawns=u(h[83],h[84])
        s.texts=[]
        for i in range(h[2]):
            a=h[4]+struct.unpack('<H',b[h[3]+4*i+2:h[3]+4*i+4])[0]; s.texts.append(b[a+1:b.index(0,a+1)].decode('latin1').replace('\r',' / '))
    def text(s,i): return f'#{i} "{s.texts[i]}"' if 0<=i<len(s.texts) else f'#{i} ???'
    def steps(s,n):
        q=s.scripts[n]; count,labels,lp,dp=struct.unpack('<2H2I',s.b[q:q+12]); out=[]
        for i in range(count):
            other,what,data=struct.unpack('<BBH',s.b[q+12+4*i:q+16+4*i]); short=what>>7; op=what&127
            if op not in OPS or (op==1 and not short): out.append((i,other,op,None if op!=1 else s.b[q+14+4*i:q+16+4*i].decode('latin1'))); continue
            k=OPS[op][1]; d=[struct.unpack('<h',s.b[q+14+4*i:q+16+4*i])[0]] if short else list(struct.unpack(f'<{k}h',s.b[dp+2*data:dp+2*data+2*k])); out.append((i,other,op,d))
        return out,[struct.unpack('<H',s.b[lp+2*i:lp+2*i+2])[0] for i in range(labels)] if lp else []
    def show(s,n,spawn=None):
        st,lab=s.steps(n); names={p:(k,st[p][3]) for k,p in enumerate(lab) if p<len(st)}
        def who(w): return ['PLAYER','nearest Jedi side','nearest side 2','nearest side 3'][w] if 0<=w<4 else f'other[{w-4}]'+(f'=char {s.b[spawn+0x24+w-4]}' if spawn and w-4<16 else '')
        def goal(g):
            # GO uses the movement goals in actor3.c. NEAR and SEES use targets.
            if 0 <= g < 5:
                return ('home', 'next waypoint', 'nearest waypoint', 'PLAYER', 'nearest side 2')[g]
            if 5 <= g <= 8:
                slot, kind = 12 + (g - 5), 'waypoint'
            elif 9 <= g <= 20:
                slot, kind = g - 9, 'actor'
            else:
                return f'[invalid goal {g}]'
            if spawn is None:
                return f'{kind} in other[{slot}]'
            return f'other[{slot}] -> {kind} {s.b[spawn+0x24+slot]}'
        L=[]
        for i,other,op,d in st:
            if op==0: L.append(f'{i:4}  start'); continue
            if op not in OPS: L.append(f'{i:4}  ??? {op}'); continue
            nm,k,q=OPS[op]; a=' '.join(map(str,d[:k])) if d and op!=1 else ''
            if op==1: L.append(f'{i:4} STATE {names.get(i,("?",))[0]} "{d}":'); continue
            if op==2: a=str(d[0])+(f' "{st[lab[d[0]]][3]}"' if 0<=d[0]<len(lab) else '')
            elif op==3: a=f'to {goal(d[0])} anim {d[1]} within {d[2]}'
            elif op==5: a=f'{who(d[0])} distance {CMP[d[1]]} {d[2]}'
            elif op in(6,): a=f'{who(d[0])} direction {d[1]} width {d[2]}'
            elif op in(12,): a=f'v{d[0]} = {d[1]}'
            elif op in(13,14): a=f'v{d[0]}'
            elif op==15: a=f'v{d[0]} {CMP[d[1]]} {d[2]}'
            elif op==51: a=f'v{d[0]} {CALC[d[1]]} {d[2]}'
            elif op in(29,49): a=f'{CMP[d[0]]} {d[1]}'
            elif op==56: a=f'camera {d[0]} anim {d[1]} {s.text(d[2])}'
            elif op==57: a=s.text(d[0])
            elif op==59: a=f'camera {d[0]} {s.text(d[1])}'
            elif op==63: a=(ASK[d[0]] if d[0]<len(ASK) else str(d[0]))+f' {d[1]}'
            elif op==66: a=f'other[{d[0]}]'+(f'=char {s.b[spawn+0x24+d[0]]}' if spawn else '')+f' script {d[1]}'
            elif op==54 and d[0]==1: a='LEVEL WON'
            L.append(f'{i:4}    {nm}{"?" if q else ""} {a}'+((f'   else -> {i+other}' if 0<other<255 else '   else stop') if q else (f'   next -> {i+other}' if op in(17,57) and 0<other<255 else '')))
        return '\n'.join(L)
if __name__=='__main__':
    l=Level(open(f'{sys.argv[1]}/{sys.argv[2]}.LVL','rb').read()); a=sys.argv[3:]
    if a and a[0]=='char': q=l.spawns[int(a[1])]; print(f'character {a[1]}, script {l.b[q+0x40]}'); print(l.show(l.b[q+0x40],q))
    elif a and a[0]=='all':
        for n in range(len(l.scripts)):
            who=[i for i,q in enumerate(l.spawns) if l.b[q+0x40]==n]
            print(f'=== script {n}, used by characters {who}'); print(l.show(n,l.spawns[who[0]] if who else None))
    elif a: print(l.show(int(a[0])))
