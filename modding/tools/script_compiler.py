"""Compile our own character scripts. Source: one step a line, `NAME numbers...`, with `state xx` starting a state (two letters).
Questions take `else LABEL`; ANSWER and CHOICE take `next LABEL`; `:LABEL` marks a step. No `else` means: stop for this frame.
{name} is replaced by a number from the table given (texts, states as {state.xx}, characters)."""
import struct,re
from scripts import OPS
NUM={v[0]:(k,v[1],v[2]) for k,v in OPS.items()}
def compile_script(src,names={}):
    lines=[l.split('--')[0].strip() for l in src.strip().splitlines()]; lines=[l for l in lines if l]
    steps=[(0,'',None)]; marks={}; states=[]; order=[l.split()[1] for l in lines if l.startswith('state ')]
    names=dict(names,**{f'state.{s}':i for i,s in enumerate(order)})
    for l in lines:
        if l.startswith(':'): marks[l[1:]]=len(steps); continue
        if l.startswith('state '): s=l.split()[1]; assert len(s)==2,s; states.append(len(steps)); steps.append((1,s,None)); continue
        l=re.sub(r'\{([^}]+)\}',lambda m:str(names[m[1]]),l); m=re.match(r'(\w+)((?:\s+-?\w+)*?)(?:\s+(else|next)\s+(\w+))?$',l); assert m,l
        op,k,q=NUM[m[1]]; a=[int(x,0) for x in m[2].split()]; assert len(a)==k,(l,'needs',k); assert not m[3] or (m[3]=='else')==bool(q),l
        steps.append((op,a,m[4]))
    code=b''; data=[]
    for i,(op,a,go) in enumerate(steps):
        o=0xFF
        if go: o=marks[go]-i; assert 0<o<255,(go,o)
        if op==0: code+=bytes((1,0))+b'my'; continue
        if op==1: code+=bytes((0xFF,1))+a.encode(); continue
        if len(a)<2: code+=struct.pack('<BBh',o,op|0x80,a[0] if a else 0)
        else: code+=struct.pack('<BBH',o,op,len(data)); data+=a
    d=struct.pack(f'<{len(data)}h',*data); d+=b'\0'*(-len(d)%4); lab=struct.pack(f'<{len(states)}H',*states); lab+=b'\0'*(-len(lab)%4)
    def place(at): return struct.pack('<2H2I',len(steps),len(states),at+12+len(code)+len(d),at+12+len(code))+code+d+lab
    return place
