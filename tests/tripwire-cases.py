"""One command stream for the running Quartz simulation and the Java JAR."""

def edit(p, block, meta=0):
    print("S", *p, block, meta)

def sample(*cells):
    for p in cells:
        print("B", *p)

def tick(n=10):
    print("T", n)

for dx, dz, face in [(0, 1, 0), (-1, 0, 1), (0, -1, 2), (1, 0, 3)]:
    # Use separate vertical slices so no case can power the next.
    for case, distance in enumerate((1, 2, 7, 41, 42)):
        y = 15 + face * 50 + case * 6
        def at(i, dy=0, sideways=0):
            return (dx*i+dz*sideways, y+dy, dz*i-dx*sideways)
        hanging = case >= 2
        edit(at(-1), 1)
        edit(at(distance+1), 1)
        if not hanging:
            for i in range(distance+1):
                edit(at(i,-1), 1)
        # The dispenser is powered through the full block behind the hook.
        edit(at(-2), 23, 1)
        edit(at(0), 131, face)
        for i in range(1, distance):
            edit(at(i), 132)
        edit(at(distance), 131, (face+2)%4)
        tick()
        center = at(distance//2)
        hooks = (at(0), at(distance), center, at(-2))
        sample(*hooks)
        if distance == 1:
            continue
        # The original wire queries all entities except bats and spectators.
        # A floating object over a grounded trigger box must also be ignored.
        print("C", *center, 3, 0)
        tick()
        sample(*hooks)
        print("C", *center, 1, .3)
        tick()
        sample(*hooks)
        print("C", *center, 1, .07 if hanging else 0)
        tick(1)
        sample(*hooks)
        print("P", *at(-2))
        tick(3)
        print("N")
        tick(1)
        print("N")
        print("C", *center, 0, 0)
        tick(5)
        sample(*hooks)
        tick(1)
        sample(*hooks)
        # Both the normal cut's short pulse and safe removal using shears.
        edit(center, 0)
        sample(*hooks)
        tick(4)
        print("N")
        tick(6)
        sample(*hooks)
        edit(center, 132)
        tick()
        print("X", *center)
        sample(*hooks)
        tick()
        print("N")
        edit(center, 132)
        tick()
        # Losing support pops a supported wire and leaves an unsupported
        # hook disconnected; adding a floor under a hanging wire pops it too.
        edit(at(distance//2,-1), 1 if hanging else 0)
        sample(*hooks)
        tick()
        sample(*hooks)
        edit(at(-1), 0)
        sample(*hooks)
