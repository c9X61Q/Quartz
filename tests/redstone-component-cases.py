#!/usr/bin/env python3

faces = [(0,-1,0), (0,1,0), (0,0,-1), (0,0,1), (-1,0,0), (1,0,0)]
horizontal = [faces[i] for i in (3,4,2,5)]

def add(p, d, sign=1):
    return tuple(x+sign*y for x,y in zip(p,d))

def install(p, block, meta=0, player=False):
    print("R" if player else "S", *p, block, meta)

def tick(n=1):
    print("T", n)

def query(op, p):
    print(op, *p)

for m, side in enumerate((0,5,4,3,2,1,1,0)):
    p = (8*m-27, 9, -26)
    support = add(p, faces[side], -1)
    install(support, 1)
    install(p, 69, m)
    query("E", p)
    query("L", p)
    query("B", p)
    query("E", p)
    for d in faces:
        query("P", add(p,d))
    install(support, 0)
    query("B", p)

for d, side in enumerate(horizontal):
    for delay in range(1,5):
        p = (d*14-22, 9, delay*12-33)
        a, b = add(p,side), add(p,side,-1)
        for c in (p,a,b):
            install(add(c,faces[0]), 1)
        install(b,55)
        install(p,93,(delay-1)*4+d,True)
        install(a,152)
        query("B",p)
        tick()
        install(a,0)
        for t in range(1,4*delay+1):
            query("B",p)
            query("E",p)
            query("B",b)
            tick()
        install(a,152)
        install(p,0)
        install(p,93,(delay-1)*4+d,True)
        tick()
        query("B",p)
        install(add(p,faces[0]),0)
        query("B",p)

# A locked repeater keeps either existing state until the side repeater releases.
for on in (0,1):
    p = (18,20+10*on,21)
    lock,source=(19,p[1],21),(20,p[1],21)
    for c in (p,lock,source):
        install(add(c,faces[0]),1)
    install(source,152)
    install(lock,93,3,True)
    tick()
    install(p,93 if on==0 else 94,2)
    query("K",p)
    incoming = add(p,horizontal[2])
    if not on: install(incoming,152)
    tick(10)
    query("B",p)
    install(source,0)
    for i in range(7):
        query("K",p)
        query("B",p)
        tick()

for m, side in enumerate((5,4,3,2,1),1):
    p=(8*m-24,30,-6)
    support=add(p,faces[side],-1)
    lever=add(support,faces[1]) if side!=1 else add(support,faces[5])
    install(support,1)
    install(p,76,m)
    install(lever,69,5 if side!=1 else 1)
    query("E",p)
    for _ in range(8):
        query("L",lever)
        tick(1);query("B",p);tick(1);query("B",p)
        query("L",lever)
        tick(2);query("B",p)
    print("N")
    tick(157);query("B",p);tick(1);query("B",p)
    install(support,0)
    query("B",p)
