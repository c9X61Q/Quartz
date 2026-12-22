package verify;

import java.io.BufferedOutputStream;
import java.io.DataOutputStream;
import java.io.File;
import java.lang.reflect.Constructor;
import java.lang.reflect.Method;
import java.net.Proxy;
import java.util.Random;

// Exercise the actual WorldServer callbacks, without starting an integrated
// server thread or opening a level on disk.
final class SpringOracle {
    static final Class<?> WORLD = type("adm"), SERVER_WORLD = type("le"), POS = type("cj"),
        BLOCK = type("afh"), STATE = type("alz"), CHUNK = type("amy");
    static Class<?> type(String name) {
        try { return Class.forName(name, false, SpringOracle.class.getClassLoader()); }
        catch (ClassNotFoundException error) { throw new IllegalArgumentException(name, error); }
    }

    private final Object server;
    private final Method blockById = BLOCK.getMethod("c", int.class);
    private final Method fromMeta = BLOCK.getMethod("a", int.class);
    private final Method stateCode = BLOCK.getMethod("f", STATE);
    private final Constructor<?> locate = POS.getConstructor(int.class, int.class, int.class);
    private final Method get = WORLD.getMethod("p", POS);
    private final Constructor<?> spring = type("apr").getConstructor(BLOCK);
    private final Method generate = type("apr").getMethod("b", WORLD, Random.class, POS);
    private final Object water = spring.newInstance(blockById.invoke(null, 8));
    private final Object lava = spring.newInstance(blockById.invoke(null, 10));

    SpringOracle(File scratch) throws Exception {
        Class<?> base = type("net.minecraft.server.MinecraftServer");
        Class<?> reflectionFactory = type("sun.reflect.ReflectionFactory");
        Object factory = reflectionFactory.getMethod("getReflectionFactory").invoke(null);
        // Run the base constructor used by the client before starting its
        // integrated server. Give WorldServer the normal player manager too;
        // it needs the manager's view distance, even with no players.
        var constructor = (Constructor<?>) reflectionFactory.getMethod("newConstructorForSerialization", Class.class, Constructor.class)
            .invoke(factory, type("bpo"), base.getConstructor(Proxy.class, File.class));
        server = constructor.newInstance(Proxy.NO_PROXY, new File(scratch, "usercache.json"));
        base.getMethod("a", type("lx")).invoke(server, type("bpn").getConstructor(type("bpo")).newInstance(server));
    }

    Object world(Object settings) throws Exception {
        Object info = type("ato").getConstructor(type("adp"), String.class).newInstance(settings, "Spring oracle");
        Object save = type("atx").getConstructor().newInstance();
        Object profiler = type("nt").getConstructor().newInstance();
        return SERVER_WORLD.getConstructor(type("net.minecraft.server.MinecraftServer"), type("atp"), type("ato"), int.class, type("nt"))
            .newInstance(server, save, info, 0, profiler);
    }

    Object chunkMap(Object world) throws Exception {
        Object provider = WORLD.getMethod("N").invoke(world);
        return PopulationOracle.field(type("ld"), "g").get(provider);
    }

    void run(Object world, Random random, int x, int y, int z, boolean molten) throws Exception {
        generate.invoke(molten ? lava : water, world, random, locate.newInstance(x, y, z));
    }

    void decorate(Object world, Random random, int x, int z) throws Exception {
        for (int i = 0; i < 50; ++i) {
            int px = x + random.nextInt(16) + 8, pz = z + random.nextInt(16) + 8;
            run(world, random, px, random.nextInt(random.nextInt(248) + 8), pz, false);
        }
        for (int i = 0; i < 20; ++i) {
            int px = x + random.nextInt(16) + 8, pz = z + random.nextInt(16) + 8;
            run(world, random, px, random.nextInt(random.nextInt(random.nextInt(240) + 8) + 8), pz, true);
        }
    }

    private record Cell(int x, int y, int z, int id, int meta) {
        Cell(int x, int y, int z, int id) { this(x, y, z, id, 0); }
    }

    private Object settings(long seed, String preset) throws Exception {
        var mode = type("adp$a").getField("a").get(null);
        var kind = type("adr").getMethod("a", String.class).invoke(null, preset);
        return type("adp").getConstructor(long.class, type("adp$a"), boolean.class, boolean.class, type("adr"))
            .newInstance(seed, mode, false, false, kind);
    }

    // Write both the initial and final non-air states of a synthetic cave.
    private void fixture(DataOutputStream out, int scenario) throws Exception {
        final int bound = scenario == 4 ? 1 : 2;
        Object world = world(settings(0, "default")), chunks = chunkMap(world);
        var key = type("adg").getMethod("a", int.class, int.class);
        var insert = type("nq").getMethod("a", long.class, Object.class);
        for (int x = -1; x <= bound; ++x) for (int z = -1; z <= bound; ++z)
            insert.invoke(chunks, key.invoke(null, x, z), CHUNK.getConstructor(WORLD, int.class, int.class).newInstance(world, x, z));
        int x = scenario == 3 ? 31 : scenario == 4 ? 24 : 16, y = 48, z = 16;
        boolean molten = scenario == 1 || scenario == 2 || scenario == 5;
        var initial = new java.util.ArrayList<Cell>();
        for (int px = x - 8; px <= x + 8 && px < 16 * (bound + 1); ++px)
            for (int pz = z - 8; pz <= z + 8; ++pz) initial.add(new Cell(px, y - 8, pz, 1));
        initial.add(new Cell(x, y + 1, z, 1));
        initial.add(new Cell(x, y - 1, z, 1));
        initial.add(new Cell(x - 1, y, z, 1));
        initial.add(new Cell(x, y, z - 1, 1));
        if (scenario != 6) initial.add(new Cell(x, y, z + 1, 1));
        if (scenario == 1) initial.add(new Cell(x + 2, y, z, 9));
        if (scenario == 2) initial.add(new Cell(x + 1, y - 1, z, 9));
        if (scenario == 5) initial.add(new Cell(x + 1, y, z + 1, 9));
        if (scenario == 7) {
            // An older still-water source can participate in the new flow.
            initial.add(new Cell(x + 2, y, z + 1, 9));
            for (int dx = 1; dx <= 8; ++dx) initial.add(new Cell(x + dx, y - 1, z, 1));
            initial.add(new Cell(x + 2, y - 1, z + 1, 1));
        }
        if (scenario == 8) initial.add(new Cell(x+2, y, z, 11));
        if (scenario == 9) {
            initial.add(new Cell(x+1, y-1, z, 1));
            initial.add(new Cell(x+2, y, z, 9));
        }
        if (scenario >= 10) {
            // The first step must still be air for apr. Once past it,
            // the stream can wash away either half of a double plant.
            for (int dx = 1; dx <= 2; ++dx) for (int side : new int[]{-1, 1})
                initial.add(new Cell(x+dx, y, z+side, 1));
            initial.add(new Cell(x+1, y-1, z, 1));
            int bottom = scenario == 10 ? y : y-1;
            initial.add(new Cell(x+2, bottom-1, z, 2));
            initial.add(new Cell(x+2, bottom, z, 175, 2));
            initial.add(new Cell(x+2, bottom+1, z, 175, 10));
        }
        // Defer updates while preparing the geometry, like loading block
        // data from a chunk primer. None of this is part of the spring test.
        var chunkAt = WORLD.getMethod("a", int.class, int.class);
        var put = CHUNK.getMethod("a", POS, STATE);
        for (Cell p : initial) {
            Object state = fromMeta.invoke(blockById.invoke(null, p.id), p.meta);
            put.invoke(chunkAt.invoke(world, p.x >> 4, p.z >> 4), locate.newInstance(p.x, p.y, p.z), state);
        }
        out.writeInt(bound); out.writeInt(x); out.writeInt(y); out.writeInt(z); out.writeBoolean(molten);
        out.writeInt(initial.size());
        for (Cell p : initial) {
            out.writeInt(p.x); out.writeInt(p.y); out.writeInt(p.z); out.writeShort(p.id | p.meta << 12);
        }
        Random rng = new Random(0);
        ((Random) WORLD.getField("s").get(world)).setSeed(0);
        run(world, rng, x, y, z, molten);
        var result = new java.util.ArrayList<int[]>();
        int east = 0, falling = 0;
        for (int px = -16; px < 16 * (bound + 1); ++px)
            for (int pz = -16; pz < 16 * (bound + 1); ++pz) for (int py = 0; py <= y+1; ++py) {
                int code = (int) stateCode.invoke(null, get.invoke(world, locate.newInstance(px, py, pz)));
                int id = code & 4095;
                if (id == 0) continue;
                result.add(new int[]{px, py, pz, code});
                if (px >= 32 && id >= 8 && id <= 11) ++east;
                if (code >>> 12 >= 8 && id >= 8 && id <= 11) ++falling;
            }
        if (scenario == 3 && (east == 0 || falling == 0))
            throw new AssertionError("Expected cross-chunk falling water in loaded world");
        if (scenario == 4 && falling != 0)
            throw new AssertionError("Unloaded neighbor incorrectly allowed immediate callback");
        if (scenario == 8 && (int) stateCode.invoke(null, get.invoke(world, locate.newInstance(x+2, y, z))) != 49)
            throw new AssertionError("Expected obsidian after water touches existing lava source");
        if (scenario == 9 && (int) stateCode.invoke(null, get.invoke(world, locate.newInstance(x+1, y, z))) != 9)
            throw new AssertionError("Expected a regenerated water source");
        if (scenario >= 10) {
            int bottom = scenario == 10 ? y : y-1;
            for (int py = bottom; py <= bottom+1; ++py) {
                int id = (int) stateCode.invoke(null, get.invoke(world, locate.newInstance(x+2, py, z))) & 4095;
                if (id == 175) throw new AssertionError("Expected both halves of the flooded plant to be gone");
            }
        }
        out.writeInt(result.size());
        for (int[] p : result) {
            out.writeInt(p[0]); out.writeInt(p[1]); out.writeInt(p[2]); out.writeShort(p[3]);
        }
        System.err.printf("Spring case %d: %d cross-border fluid cells, %d falling cells%n", scenario, east, falling);
    }

    private void terrain(DataOutputStream out, long seed, String preset, int x, int z) throws Exception {
        Object world = world(settings(seed, preset)), chunks = chunkMap(world);
        var key = type("adg").getMethod("a", int.class, int.class);
        var insert = type("nq").getMethod("a", long.class, Object.class);
        var gen = type("aoa");
        Object generator = gen.getConstructor(WORLD, long.class, boolean.class, String.class)
            .newInstance(world, seed, false, "");
        var provide = gen.getMethod("d", int.class, int.class);
        var chunkState = CHUNK.getMethod("g", POS);
        Object[] loaded = new Object[16];
        // Build terrain before inserting chunks. No unrelated decoration or
        // automatic population should run while building the test inputs.
        var mesa = type("aek");
        Object bryce = ((Object[]) type("ady").getMethod("n").invoke(null))[165];
        PopulationOracle.field(mesa, "aE").setLong(bryce, 0);
        PopulationOracle.field(mesa, "aF").set(bryce, null);
        PopulationOracle.field(mesa, "aG").set(bryce, null);
        for (int dx = -1; dx <= 2; ++dx) for (int dz = -1; dz <= 2; ++dz)
            loaded[(dx + 1) * 4 + dz + 1] = provide.invoke(generator, x + dx, z + dz);
        for (int dx = -1; dx <= 2; ++dx) for (int dz = -1; dz <= 2; ++dz)
            insert.invoke(chunks, key.invoke(null, x + dx, z + dz), loaded[(dx + 1) * 4 + dz + 1]);

        Random rng = new Random(seed);
        long xFactor = rng.nextLong() / 2 * 2 + 1, zFactor = rng.nextLong() / 2 * 2 + 1;
        rng.setSeed((x * xFactor + z * zFactor) ^ seed);
        ((Random) WORLD.getField("s").get(world)).setSeed(seed);
        decorate(world, rng, x * 16, z * 16);
        out.writeLong(seed);
        out.writeByte(switch (preset) {
            case "default" -> 0;
            case "largeBiomes" -> 2;
            case "amplified" -> 3;
            default -> throw new IllegalArgumentException(preset);
        });
        out.writeInt(x); out.writeInt(z);
        for (int dx = -1; dx <= 2; ++dx) for (int dz = -1; dz <= 2; ++dz) {
            Object chunk = loaded[(dx + 1) * 4 + dz + 1];
            for (int px = 0; px < 16; ++px) for (int pz = 0; pz < 16; ++pz) for (int py = 0; py < 256; ++py)
                out.writeShort((int) stateCode.invoke(null, chunkState.invoke(chunk,
                    locate.newInstance((x + dx) * 16 + px, py, (z + dz) * 16 + pz))));
        }
    }

    public static void main(String[] args) throws Exception {
        type("kb").getMethod("c").invoke(null);
        SpringOracle oracle = new SpringOracle(new File(args[0]));
        var out = new DataOutputStream(new BufferedOutputStream(System.out));
        if (args.length == 1) {
            out.writeInt(0x53313839);
            out.writeInt(12);
            for (int i = 0; i < 12; ++i) oracle.fixture(out, i);
        } else {
            if ((args.length - 1) % 4 != 0) throw new IllegalArgumentException("Expected seed preset chunkX chunkZ");
            out.writeInt(0x52313839);
            out.writeInt((args.length - 1) / 4);
            for (int i = 1; i < args.length; i += 4)
                oracle.terrain(out, Long.parseLong(args[i]), args[i + 1], Integer.parseInt(args[i + 2]), Integer.parseInt(args[i + 3]));
        }
        out.flush();
    }
}
