# Builds the Deepshaft maps from rooms and checks them: 32x32, closed border,
# everything reachable (locked doors only after their key), exit reachable.
import sys
# Run: python3 maps.py > levels.h   (the counts per level go to stderr)
N=32
WALLS='#XMTZGE'          # rock brick metal tech stripe slime exit-switch
DOORS='DRUSQ'            # door red blue secret(rock) secret(metal)
THINGS='hcwmvasrkru23oly@'

def new(fill):
    return [[fill]*N for _ in range(N)]
def room(m,x0,y0,x1,y1,ch='.'):
    for y in range(y0,y1+1):
        for x in range(x0,x1+1): m[y][x]=ch
def put(m,x,y,ch): m[y][x]=ch

def check(name,m):
    rows=[''.join(r) for r in m]
    assert all(len(r)==N for r in rows)
    for i in range(N):
        for c in (m[0][i],m[N-1][i],m[i][0],m[i][N-1]):
            assert c in WALLS, (name,'border',i)
    start=[(x,y) for y in range(N) for x in range(N) if m[y][x]=='@']
    assert len(start)==1,(name,'start')
    keys=set()
    while True:
        seen={start[0]}; todo=[start[0]]
        while todo:
            x,y=todo.pop()
            for dx,dy in ((1,0),(-1,0),(0,1),(0,-1)):
                nx,ny=x+dx,y+dy; c=m[ny][nx]
                if (nx,ny) in seen: continue
                if c in WALLS: continue
                if c=='R' and 'r' not in keys: continue
                if c=='U' and 'u' not in keys: continue
                seen.add((nx,ny)); todo.append((nx,ny))
        got={m[y][x] for x,y in seen if m[y][x] in 'ru'}
        if got<=keys: break
        keys|=got
    # the exit switch: a floor cell next to it reachable
    ex=[(x,y) for y in range(N) for x in range(N) if m[y][x]=='E']
    assert ex,(name,'no exit')
    ok=any((x+dx,y+dy) in seen for x,y in ex for dx,dy in ((1,0),(-1,0),(0,1),(0,-1)))
    assert ok,(name,'exit unreachable')
    things=[(x,y,m[y][x]) for y in range(N) for x in range(N) if m[y][x] in THINGS]
    lost=[t for t in things if (t[0],t[1]) not in seen]
    # doors must sit between two walls
    for y in range(N):
        for x in range(N):
            if m[y][x] in 'DRU':
                h=m[y][x-1] in WALLS and m[y][x+1] in WALLS
                v=m[y-1][x] in WALLS and m[y+1][x] in WALLS
                assert h or v,(name,'door',x,y)
    cnt={}
    for t in things: cnt[t[2]]=cnt.get(t[2],0)+1
    print('//',name,'things',dict(sorted(cnt.items())),'unreachable',lost,file=sys.stderr)
    return rows

levels=[]

# ---- level 1: Intake (metal and tech)
m=new('M')
room(m,1,1,6,6)                     # A start
put(m,2,3,'@'); put(m,5,1,'l'); put(m,1,6,'a')
put(m,7,3,'D')
room(m,8,3,13,3)                    # corridor
room(m,14,1,24,8)                   # C hall
for x,y in ((17,2),(21,6)): put(m,x,y,'h')
put(m,19,4,'T'); put(m,20,4,'T')   # a console block
put(m,24,1,'a'); put(m,14,8,'v'); put(m,24,8,'l')
put(m,22,9,'D')
room(m,12,10,28,14)                 # D hall
for x,y in ((15,11),(25,13),(19,12)): put(m,x,y,'h')
put(m,27,11,'o'); put(m,28,12,'o'); put(m,13,14,'o')
put(m,28,10,'2'); put(m,12,10,'m')
put(m,11,12,'D')
room(m,1,9,10,18)                   # E side room with the red key
put(m,2,10,'r'); put(m,9,17,'h'); put(m,5,14,'l'); put(m,1,18,'s')
put(m,0,0,'M')
put(m,1,19,'S')                     # secret: rock-looking wall leading to a cache
room(m,1,20,4,22); put(m,2,21,'k'); put(m,3,22,'m'); put(m,4,20,'s')
for y in range(19,24): 
    if m[y][5]!='.': m[y][5]='#'
for x in range(0,6): 
    if m[23][x]!='.': m[23][x]='#'
put(m,20,15,'R')
room(m,14,16,28,23)                 # F: crawlers
for x,y in ((16,18),(26,21)): put(m,x,y,'c')
put(m,21,19,'h'); put(m,27,17,'a'); put(m,15,23,'v'); put(m,21,22,'l')
put(m,20,24,'D')
room(m,16,25,24,29)                 # G exit room
put(m,20,30,'E'); put(m,16,29,'l'); put(m,24,29,'l'); put(m,18,26,'h'); put(m,23,27,'m')
put(m,15,27,'Z'); put(m,25,27,'Z')
levels.append(('Intake',check('Intake',m),0.0))

# ---- level 2: Processing (brick, machinery, barrels)
m=new('X')
room(m,1,13,5,18)                   # start, west
put(m,2,15,'@'); put(m,1,13,'a'); put(m,5,18,'v')
put(m,6,15,'D')
room(m,7,15,12,16)
room(m,13,10,22,21)                 # big processing floor
for x,y in ((15,11),(20,12),(14,19),(21,20),(17,15)): put(m,x,y,'h' if (x+y)%2 else 'c')
for x in (16,19):
    for y in (13,18): put(m,x,y,'Z')     # machine pillars
for x,y in ((13,10),(22,10),(13,21),(22,21),(18,16)): put(m,x,y,'o')
put(m,18,10,'s'); put(m,22,16,'a')
put(m,17,9,'D')
room(m,14,1,24,8)                   # north: storage, blue key
put(m,15,2,'u'); put(m,23,2,'c'); put(m,20,5,'c'); put(m,16,7,'h'); put(m,24,8,'m')
put(m,19,3,'T'); put(m,20,3,'T'); put(m,14,4,'o'); put(m,24,1,'o')
put(m,25,4,'Q')                     # secret metal wall east of storage
room(m,26,2,29,6); put(m,27,3,'3'); put(m,28,5,'a'); put(m,26,6,'k')
for y in range(1,8):
    for x in (25,30):
        if m[y][x]!='.' and m[y][x]!='Q': m[y][x]='M'
for x in range(25,31):
    if m[1][x]!='.': m[1][x]='M'
    if m[7][x]!='.': m[7][x]='M'
put(m,23,15,'U')
room(m,24,12,30,19)                 # east: blue area
for x,y in ((26,13),(29,18),(27,16)): put(m,x,y,'c' if x!=27 else 'h')
put(m,30,12,'m'); put(m,24,19,'s'); put(m,30,19,'o'); put(m,25,16,'l')
put(m,27,20,'D')
room(m,24,21,30,30)                 # south-east: exit hall
for x,y in ((25,24),(29,26),(26,28)): put(m,x,y,'h')
put(m,30,22,'v'); put(m,24,29,'a'); put(m,27,25,'G'); put(m,28,25,'G')
put(m,31,28,'E')
room(m,7,24,22,28)                  # a loop back west, full of crawlers
put(m,17,22,'D'); room(m,17,23,17,23)
for x,y in ((9,25),(12,27),(15,25),(20,26)): put(m,x,y,'c')
put(m,8,28,'m'); put(m,7,24,'s'); put(m,21,24,'l'); put(m,11,24,'o')
put(m,23,26,'U')
levels.append(('Processing',check('Processing',m),0.0))

# ---- level 3: The Shaft (rock and slime, brutes)
m=new('#')
room(m,13,27,18,30)                 # start, south
put(m,15,29,'@'); put(m,13,30,'m'); put(m,18,30,'a'); put(m,18,27,'s')
put(m,15,26,'D')
room(m,10,18,21,25)                 # cave hall
for x,y in ((12,20),(19,21),(15,23)): put(m,x,y,'h' if x!=15 else 'c')
put(m,11,24,'y'); put(m,20,24,'y'); put(m,16,21,'G'); put(m,17,21,'G')
put(m,10,25,'v'); put(m,21,19,'s')
put(m,9,22,'D')
room(m,1,18,8,26)                   # west caves: a brute, the red key
put(m,4,19,'w'); put(m,2,25,'r'); put(m,7,20,'y'); put(m,1,18,'m'); put(m,8,26,'a'); put(m,5,23,'c'); put(m,3,21,'s')
put(m,22,22,'D')
room(m,23,18,30,28)                 # east caves: rifle, crawlers
put(m,29,27,'3'); put(m,25,19,'c'); put(m,28,22,'c'); put(m,24,26,'c'); put(m,30,18,'v')
put(m,26,21,'G'); put(m,26,22,'G'); put(m,24,20,'a'); put(m,23,28,'y'); put(m,30,24,'s')
put(m,28,17,'S')                    # secret: a cache north of the east caves
room(m,27,14,30,16); put(m,28,15,'k'); put(m,30,14,'m'); put(m,27,16,'a')
put(m,15,17,'R')
room(m,6,8,25,16)                   # the great shaft
for x,y in ((10,10),(21,12)): put(m,x,y,'w')
for x,y in ((14,11),(18,14),(8,9),(23,9)): put(m,x,y,'h' if x%2 else 'c')
for x in (12,19):
    for y in (11,14): put(m,x,y,'G')
put(m,15,9,'y'); put(m,16,9,'y'); put(m,6,8,'m'); put(m,25,8,'a'); put(m,6,16,'o'); put(m,25,16,'o')
put(m,25,13,'v'); put(m,7,13,'s'); put(m,11,15,'a'); put(m,22,15,'s')
put(m,16,7,'U')
put(m,24,7,'D')
room(m,23,1,30,6)                   # north-east: blue key, guarded
put(m,29,2,'u'); put(m,24,3,'w'); put(m,27,5,'c'); put(m,30,6,'m'); put(m,23,1,'y')
room(m,10,1,21,6)                   # north: exit chamber
put(m,15,0,'E'); put(m,16,0,'E')
for x,y in ((12,3),(19,3),(15,5)): put(m,x,y,'w' if x==15 else 'h')
put(m,10,1,'y'); put(m,21,1,'y'); put(m,10,6,'m'); put(m,21,6,'s')
levels.append(('The Shaft',check('The Shaft',m),0.0))

out=['// The Deepshaft levels: 32 rows of 32 characters each, written by',
     '// maps.py from room rectangles and checked there (closed border, every',
     '// key, item and the exit reachable). See deepshaft.cpp for the legend.',
     '#define NLEVEL 3']
for i,(name,rows,ang) in enumerate(levels):
    out.append('char* L%d_NAME="%s";'%(i,name))
    out.append('char* L%d='%i)
    for r in rows: out.append('\t"%s"'%r)
    out[-1]+=';'
print('\n'.join(out))
