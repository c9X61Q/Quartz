package verify;

import java.io.BufferedOutputStream;
import java.io.DataOutputStream;
import java.lang.reflect.Array;
import java.lang.reflect.Field;
import java.util.Random;

// Test-only adapter for the installed, unmodified 1.8.9 client JAR.
// It creates an isolated vanilla WorldClient and calls the actual generator.
public final class WorldgenOracle {
    private static Field field(Class<?> type, String name) throws ReflectiveOperationException {
        Field field = type.getDeclaredField(name);
        field.setAccessible(true);
        return field;
    }

    public static void main(String[] args) throws Exception {
        boolean registry = args.length == 1 && "--registry".equals(args[0]);
        boolean biomesOnly = args.length > 0 && "--biomes".equals(args[0]);
        boolean carvers = args.length > 0 && "--carvers".equals(args[0]);
        int start = biomesOnly || carvers ? 1 : 0;
        if (!registry && (args.length - start < 4 || (args.length - start) % 4 != 0))
            throw new IllegalArgumentException("Expected tuples: seed (default|largeBiomes|amplified) chunkX chunkZ");
        Class.forName("kb").getMethod("c").invoke(null); // Bootstrap
        Class<?> type = Class.forName("adr"), world = Class.forName("adm");
        Class<?> info = Class.forName("adp"), gameMode = Class.forName("adp$a");
        Class<?> difficulty = Class.forName("oj"), profiler = Class.forName("nt");
        Class<?> biome = Class.forName("ady"), biomes = Array.newInstance(biome, 0).getClass();
        if (registry) {
            for (Object b : (Object[]) biome.getMethod("n").invoke(null)) {
                if (b == null) continue;
                var category = (Enum<?>) biome.getMethod("m").invoke(b);
                System.out.printf(java.util.Locale.ROOT, "%d,%s,%d,%b,%s,%s,%s,%s,%s%n",
                    biome.getField("az").getInt(b), ((Class<?>) biome.getMethod("l").invoke(b)).getSimpleName(),
                    category.ordinal(), biome.getMethod("j").invoke(b), biome.getField("an").getFloat(b),
                    biome.getField("ao").getFloat(b), biome.getField("ap").getFloat(b),
                    biome.getField("aq").getFloat(b), biome.getField("ah").get(b));
            }
            return;
        }
        Class<?> primer = Class.forName("ans"), generator = Class.forName("aoa"), provider = Class.forName("aec");
        Class<?> state = Class.forName("alz");
        var worldCtor = Class.forName("bdb").getConstructor(Class.forName("bcy"), info, int.class, difficulty, profiler);
        var infoCtor = info.getConstructor(long.class, gameMode, boolean.class, boolean.class, type);
        var makeGenerator = generator.getConstructor(world, long.class, boolean.class, String.class);
        var getType = type.getMethod("a", String.class);
        var sampleWeights = provider.getMethod("a", biomes, int.class, int.class, int.class, int.class);
        var sampleBiomes = provider.getMethod("b", biomes, int.class, int.class, int.class, int.class);
        var stoneAndWater = generator.getMethod("a", int.class, int.class, primer);
        var cover = generator.getMethod("a", int.class, int.class, primer, biomes);
        var readState = primer.getMethod("a", int.class);
        var stateCode = Class.forName("afh").getMethod("f", state);
        var restartArrayPool = Class.forName("asc").getMethod("a");
        Field density = field(generator, "p"), random = field(generator, "h");
        Field biomeId = biome.getField("az");
        var getBiomes = world.getMethod("v");
        var carve = Class.forName("any").getMethod("a", Class.forName("amv"), world, int.class, int.class, primer);
        Field caves = field(generator, "u"), ravines = field(generator, "z");
        Class<?> mesa = Class.forName("aek");
        Field mesaSeed = field(mesa, "aE"), mesaPillars = field(mesa, "aF"), mesaLimit = field(mesa, "aG");

        try (DataOutputStream out = new DataOutputStream(new BufferedOutputStream(System.out))) {
            out.writeInt(biomesOnly ? 0x42313839 : carvers ? 0x43313839 : 0x57313839);
            out.writeInt((args.length - start) / 4);
            for (int i = start; i < args.length; i += 4) {
                long seed = Long.parseLong(args[i]);
                String kind = args[i + 1];
                int id;
                if ("default".equals(kind)) id = 0;
                else if ("largeBiomes".equals(kind)) id = 2;
                else if ("amplified".equals(kind)) id = 3;
                else throw new IllegalArgumentException("Unknown world type: " + kind);
                int x = Integer.parseInt(args[i + 2]), z = Integer.parseInt(args[i + 3]);
                Object worldType = getType.invoke(null, kind);
                Object worldInfo = infoCtor.newInstance(seed, gameMode.getField("a").get(null), false, false, worldType);
                Object level = worldCtor.newInstance(null, worldInfo, 0, difficulty.getField("c").get(null), profiler.getConstructor().newInstance());
                Object biomesAt = getBiomes.invoke(level);
                out.writeLong(seed);
                out.writeByte(id);
                out.writeInt(x);
                out.writeInt(z);
                restartArrayPool.invoke(null);
                Object[] weights = (Object[]) sampleWeights.invoke(biomesAt, null, x * 4 - 2, z * 4 - 2, 10, 10);
                Object[] columnBiomes = (Object[]) sampleBiomes.invoke(biomesAt, null, x * 16, z * 16, 16, 16);
                for (int j = 0; j < 100; j++) out.writeByte(biomeId.getInt(weights[j]));
                for (int j = 0; j < 256; j++) out.writeByte(biomeId.getInt(columnBiomes[j]));
                if (biomesOnly) continue;
                Object gen = makeGenerator.newInstance(level, seed, false, "");
                Object chunk = primer.getConstructor().newInstance();
                stoneAndWater.invoke(gen, x, z, chunk);
                for (double d : (double[]) density.get(gen)) out.writeDouble(d);
                // Java ChunkPrimer index: x*4096 + z*256 + y.
                for (int j = 0; j < 65536; j++)
                    out.writeShort((int) stateCode.invoke(null, readState.invoke(chunk, j)));
                ((Random) random.get(gen)).setSeed(x * 341873128712L + z * 132897987541L);
                // Biomes are static in the JVM. Make Bryce Mesa use its
                // fresh-game pillar cache for each independent fixture.
                for (Object columnBiome : columnBiomes) {
                    if (biomeId.getInt(columnBiome) != 165) continue;
                    mesaSeed.setLong(columnBiome, 0);
                    mesaPillars.set(columnBiome, null);
                    mesaLimit.set(columnBiome, null);
                    break;
                }
                cover.invoke(gen, x, z, chunk, columnBiomes);
                for (int j = 0; j < 65536; j++)
                    out.writeShort((int) stateCode.invoke(null, readState.invoke(chunk, j)));
                if (carvers) {
                    for (Field pass : new Field[]{caves, ravines}) {
                        carve.invoke(pass.get(gen), gen, level, x, z, chunk);
                        for (int j = 0; j < 65536; j++)
                            out.writeShort((int) stateCode.invoke(null, readState.invoke(chunk, j)));
                    }
                }
            }
        }
    }
}
