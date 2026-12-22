package verify;

import java.io.BufferedOutputStream;
import java.io.DataOutputStream;
import java.io.File;
import java.lang.reflect.Field;
import java.lang.reflect.InvocationTargetException;
import java.util.Arrays;
import java.util.ArrayList;
import java.util.Comparator;
import java.util.HashSet;
import java.util.Random;
import java.util.Set;
import java.util.TreeSet;

// Run the real population setup and ore methods from the installed 1.8.9 JAR.
public final class PopulationOracle {
    private record Chunk(int x, int z) {
        int phase() { return (x & 1) * 2 + (z & 1); }
        int springPhase() { return 4 * phase() + (x >> 1 & 1) * 2 + (z >> 1 & 1); }
    }

    // Expand the entire dependency footprint independently of C++'s lazy
    // reads. Within one phase the sources use disjoint 4x4 neighborhoods.
    private static void collectSprings(Chunk target, int before, Set<Chunk> sources) {
        if (target.x < -1875000 || target.x >= 1875000 || target.z < -1875000 || target.z >= 1875000) return;
        for (int dx = -1; dx <= 2; ++dx) for (int dz = -1; dz <= 2; ++dz) {
            Chunk source = new Chunk(target.x - dx, target.z - dz);
            if (source.springPhase() >= before || !sources.add(source)) continue;
            for (int sx = -1; sx <= 2; ++sx) for (int sz = -1; sz <= 2; ++sz)
                collectSprings(new Chunk(source.x + sx, source.z + sz), source.springPhase(), sources);
        }
    }

    private static void collect(Chunk target, int before, Set<Chunk> sources) {
        for (int dx = 0; dx <= 1; ++dx) for (int dz = 0; dz <= 1; ++dz) {
            Chunk source = new Chunk(target.x - dx, target.z - dz);
            if (source.phase() >= before || !sources.add(source)) continue;
            for (int sx = 0; sx <= 1; ++sx) for (int sz = 0; sz <= 1; ++sz)
                collect(new Chunk(source.x + sx, source.z + sz), source.phase(), sources);
        }
    }

    static Field field(Class<?> owner, String name) throws Exception {
        Field field = owner.getDeclaredField(name);
        field.setAccessible(true);
        return field;
    }

    public static void main(String[] args) throws Exception {
        boolean frost = args.length > 0 && args[0].equals("--population-frost");
        boolean jungleTemples = args.length > 0 && args[0].equals("--population-jungle-temples");
        boolean desertPyramids = frost || jungleTemples || (args.length > 0 && args[0].equals("--population-desert-pyramids"));
        boolean creatures = desertPyramids || (args.length > 0 && args[0].equals("--population-creatures"));
        boolean springs = creatures || (args.length > 0 && args[0].equals("--population-springs"));
        boolean extended = springs || (args.length > 0 && args[0].equals("--decoration-tail"));
        boolean decorated = extended || (args.length > 0 && args[0].equals("--decoration"));
        boolean dungeons = decorated || (args.length > 0 && args[0].equals("--dungeons"));
        boolean lakes = dungeons || (args.length > 0 && args[0].equals("--lakes"));
        int start = springs ? 2 : lakes ? 1 : 0;
        if (args.length - start < 4 || (args.length - start) % 4 != 0)
            throw new IllegalArgumentException("Expected tuples: seed (default|largeBiomes|amplified) chunkX chunkZ");
        Class.forName("kb").getMethod("c").invoke(null);
        var springOracle = springs ? new SpringOracle(new File(args[1])) : null;
        Class<?> type = Class.forName("adr"), world = Class.forName("adm");
        Class<?> info = Class.forName("adp"), mode = Class.forName("adp$a");
        Class<?> difficulty = Class.forName("oj"), profiler = Class.forName("nt");
        var worldCtor = Class.forName("bdb").getConstructor(Class.forName("bcy"), info, int.class, difficulty, profiler);
        var infoCtor = info.getConstructor(long.class, mode, boolean.class, boolean.class, type);
        Class<?> gen = Class.forName("aoa"), provider = Class.forName("amv"), pos = Class.forName("cj");
        Class<?> chunk = Class.forName("amy"), key = Class.forName("adg"), map = Class.forName("nq");
        Class<?> biome = Class.forName("ady"), decorator = Class.forName("aeb");
        Class<?> block = Class.forName("afh"), state = Class.forName("alz");
        var generatorCtor = gen.getConstructor(world, long.class, boolean.class, String.class);
        var getType = type.getMethod("a", String.class);
        var locate = pos.getConstructor(int.class, int.class, int.class);
        var getProvider = world.getMethod("N");
        var provide = gen.getMethod("d", int.class, int.class);
        var populate = gen.getMethod("a", provider, int.class, int.class);
        var chunkKey = key.getMethod("a", int.class, int.class);
        var insertChunk = map.getMethod("a", long.class, Object.class);
        var lookupChunk = map.getMethod("a", long.class);
        var biomeArray = chunk.getMethod("k");
        var chunkState = chunk.getMethod("g", pos);
        var stateCode = block.getMethod("f", state);
        var blockById = block.getMethod("c", int.class);
        var fromMeta = block.getMethod("a", int.class);
        var getBiome = world.getMethod("b", pos);
        var precipitation = world.getMethod("q", pos);
        var down = pos.getMethod("b");
        var freeze = world.getMethod("v", pos);
        var snow = world.getMethod("f", pos, boolean.class);
        var write = world.getMethod("a", pos, state, int.class);
        var iceState = fromMeta.invoke(blockById.invoke(null, 79), 0);
        var snowState = fromMeta.invoke(blockById.invoke(null, 78), 0);
        var vegetation = decorated ? new DecorationOracle() : null;
        Field biomeId = biome.getField("az");
        var lakeCtor = Class.forName("apc").getConstructor(block);
        var makeLake = Class.forName("apc").getMethod("b", world, Random.class, pos);
        Class<?> dungeonClass = Class.forName("api"), stack = Class.forName("zx"), item = Class.forName("zw");
        Class<?> tag = Class.forName("dn"), tagList = Class.forName("du");
        Object dungeon = dungeonClass.getConstructor().newInstance();
        var makeDungeon = dungeonClass.getMethod("b", world, Random.class, pos);
        var tile = world.getMethod("s", pos);
        var chestSlot = Class.forName("aky").getMethod("a", int.class);
        var dispenserSlot = Class.forName("alc").getMethod("a", int.class);
        var stackItem = stack.getMethod("b");
        var itemId = item.getMethod("b", item);
        var stackTag = stack.getMethod("o");
        Field stackCount = stack.getField("b");
        var bookList = tag.getMethod("c", String.class, int.class);
        var tagAt = tagList.getMethod("b", int.class);
        var tagCount = tagList.getMethod("c");
        var shortValue = tag.getMethod("e", String.class);
        var spawnerTag = Class.forName("all").getMethod("b", tag);
        var stringValue = tag.getMethod("j", String.class);
        int dungeonCount = 0, chests = 0, books = 0;
        Object waterLake = lakeCtor.newInstance(blockById.invoke(null, 9));
        Object lavaLake = lakeCtor.newInstance(blockById.invoke(null, 11));
        int waterCount = 0, lavaCount = 0, desertCount = 0;
        Field loaded = field(Class.forName("bcz"), "c"), random = field(gen, "h");
        Field empty = field(Class.forName("bcz"), "b");
        Class<?> serverProvider = springs ? Class.forName("ld") : null;
        Field serverChunks = springs ? field(serverProvider, "g") : null;
        Class<?> mesa = Class.forName("aek");
        Field mesaSeed = field(mesa, "aE"), mesaPillars = field(mesa, "aF"), mesaLimit = field(mesa, "aG");
        Object bryce = ((Object[]) biome.getMethod("n").invoke(null))[165];
        Field noFall = Class.forName("agr").getField("N");
        Field selectedDecorator = biome.getField("as");
        Object ocean = biome.getField("p").get(null);
        Object original = selectedDecorator.get(ocean);
        var ores = decorator.getDeclaredMethod("a");
        ores.setAccessible(true);

        // aeb.a(adm,Random,ady,cj) initializes these from ant's defaults.
        // Invoke its ore method in isolation using those same vanilla factories.
        Class<?> factory = Class.forName("ant$a");
        Object defaults = factory.getMethod("b").invoke(factory.getConstructor().newInstance());
        var minable = Class.forName("apj").getConstructor(state, int.class);
        int[][] definitions = {{3,0}, {13,0}, {1,1}, {1,3}, {1,5}, {16,0},
                               {15,0}, {14,0}, {73,0}, {56,0}, {21,0}};
        String[] sizes = {"I","M","Q","U","Y","ac","ag","ak","ao","as","aw"};
        Object oreStage = decorator.getConstructor().newInstance();
        field(decorator, "d").set(oreStage, defaults);
        for (int i = 0; i < definitions.length; i++) {
            Object variant = fromMeta.invoke(blockById.invoke(null, definitions[i][0]), definitions[i][1]);
            int size = defaults.getClass().getField(sizes[i]).getInt(defaults);
            field(decorator, Character.toString('h' + i)).set(oreStage, minable.newInstance(variant, size));
        }
        Field levelField = field(decorator, "a"), rngField = field(decorator, "b"), originField = field(decorator, "c");
        final String settings = "{\"useWaterLakes\":false,\"useLavaLakes\":false,\"useDungeons\":false}";
        Class<?> scattered = Class.forName("aqm"), baseFeature = Class.forName("any"), region = Class.forName("adg");
        var discover = baseFeature.getMethod("a", provider, world, int.class, int.class, Class.forName("ans"));
        var build = scattered.getMethod("a", world, Random.class, region);
        var chunkPos = region.getConstructor(int.class, int.class);
        var spawnAnimals = Class.forName("adt").getMethod("a", world, biome, int.class, int.class, int.class, int.class, Random.class);
        Class<?> mobClass = Class.forName("pk");
        Class<?> livingMob = Class.forName("ps");
        var mobId = Class.forName("pm").getMethod("a", mobClass);
        var entityX = mobClass.getField("s"); var entityY = mobClass.getField("t"); var entityZ = mobClass.getField("u");
        var entityYaw = mobClass.getField("y");
        int animals = 0, witches = 0, snowWrites = 0, iceWrites = 0;
        try (DataOutputStream out = new DataOutputStream(new BufferedOutputStream(System.out))) {
            out.writeInt(frost ? 0x49313839 : jungleTemples ? 0x4a313839 : desertPyramids ? 0x46313839 : creatures ? 0x56313839 : springs ? 0x55313839 : extended ? 0x54313839 : decorated ? 0x50313839 :
                dungeons ? 0x44313839 : lakes ? 0x4c313839 : 0x4f313839);
            out.writeInt((args.length - start) / 4);
            for (int i = start; i < args.length; i += 4) {
                long seed = Long.parseLong(args[i]);
                String kind = args[i + 1];
                int id = switch (kind) {
                    case "default" -> 0;
                    case "largeBiomes" -> 2;
                    case "amplified" -> 3;
                    default -> throw new IllegalArgumentException("Unsupported ore fixture preset: " + kind);
                };
                int x = Integer.parseInt(args[i + 2]), z = Integer.parseInt(args[i + 3]);
                // The JVM shares the Bryce Mesa biome across fixtures.
                mesaSeed.setLong(bryce, 0);
                mesaPillars.set(bryce, null);
                mesaLimit.set(bryce, null);
                Object worldInfo = infoCtor.newInstance(seed, mode.getField("a").get(null), false, false, getType.invoke(null, kind));
                Object level = springs ? springOracle.world(worldInfo) :
                    worldCtor.newInstance(null, worldInfo, 0, difficulty.getField("c").get(null), profiler.getConstructor().newInstance());
                Object generator = generatorCtor.newInstance(level, seed, false, settings);
                Object chunkProvider = getProvider.invoke(level), chunks = (springs ? serverChunks : loaded).get(chunkProvider);
                byte[] emptyBiomes = springs ? null : (byte[]) biomeArray.invoke(empty.get(chunkProvider));
                if (springs) serverProvider.getField("a").setBoolean(chunkProvider, false);
                levelField.set(oreStage, level);
                if (lakes) {
                    // Load dependencies before population. The phases specify
                    // one concrete visit order for both generators.
                    Set<Chunk> sources = new TreeSet<>(Comparator.comparingInt(springs ? Chunk::springPhase : Chunk::phase)
                                                               .thenComparingInt(Chunk::x).thenComparingInt(Chunk::z));
                    Set<Chunk> available = new HashSet<>();
                    for (int dx = -1; dx <= 1; dx++) for (int dz = -1; dz <= 1; dz++)
                        if (springs) collectSprings(new Chunk(x + dx, z + dz), 16, sources);
                        else collect(new Chunk(x + dx, z + dz), 4, sources);
                    for (Chunk source : sources) for (int dx = -1; dx <= 2; dx++) for (int dz = -1; dz <= 2; dz++)
                        available.add(new Chunk(source.x + dx, source.z + dz));
                    for (Chunk p : available) {
                        // WorldClient reuses one empty chunk. A carver's biome
                        // lookup before insertion must not see cached columns
                        // belonging to a different, previously generated chunk.
                        if (!springs) Arrays.fill(emptyBiomes, (byte) -1);
                        insertChunk.invoke(chunks, chunkKey.invoke(null, p.x, p.z), provide.invoke(generator, p.x, p.z));
                    }
                    Object temples = creatures ? scattered.getConstructor().newInstance() : null;
                    if (creatures) {
                        field(world, "z").set(level, Class.forName("aua").getConstructor(Class.forName("atp"))
                            .newInstance((Object) null));
                        // Keep only the aqm piece types implemented by this
                        // population profile. Run the unmodified piece methods.
                        discover.invoke(temples, chunkProvider, level, x, z, null);
                        var starts = (java.util.Map<?, ?>) field(Class.forName("aqq"), "e").get(temples);
                        var pieces = Class.forName("aqu").getMethod("b");
                        starts.values().removeIf(entry -> {
                            try {
                                var list = (java.util.List<?>) pieces.invoke(entry);
                                if (list.isEmpty()) return true;
                                String piece = list.get(0).getClass().getName();
                                return !piece.equals("aqn$d") && !(desertPyramids && piece.equals("aqn$a"))
                                    && !(jungleTemples && piece.equals("aqn$b"));
                            } catch (ReflectiveOperationException error) { throw new RuntimeException(error); }
                        });
                    }

                    // The aoa prefix up to the biome decoration call. Drive the
                    // actual apc and aeb phases without running unrelated features.
                    Random rng = new Random(seed);
                    long xFactor = rng.nextLong() / 2 * 2 + 1, zFactor = rng.nextLong() / 2 * 2 + 1;
                    rngField.set(oreStage, rng);
                    for (Chunk source : sources) {
                        int bx = source.x * 16, bz = source.z * 16;
                        Object selectedBiome = getBiome.invoke(level, locate.newInstance(bx + 16, 0, bz + 16));
                        int selected = biomeId.getInt(selectedBiome);
                        rng.setSeed((source.x * xFactor + source.z * zFactor) ^ seed);
                        if (creatures) build.invoke(temples, level, rng, chunkPos.newInstance(source.x, source.z));
                        if (selected == 2 || selected == 17) desertCount++;
                        if (selected != 2 && selected != 17 && rng.nextInt(4) == 0) {
                            Object p = locate.newInstance(bx + rng.nextInt(16) + 8, rng.nextInt(256), bz + rng.nextInt(16) + 8);
                            if ((boolean) makeLake.invoke(waterLake, level, rng, p)) waterCount++;
                        }
                        if (rng.nextInt(8) == 0) {
                            int px = bx + rng.nextInt(16) + 8, py = rng.nextInt(rng.nextInt(248) + 8), pz = bz + rng.nextInt(16) + 8;
                            if ((py < 63 || rng.nextInt(10) == 0)
                                && (boolean) makeLake.invoke(lavaLake, level, rng, locate.newInstance(px, py, pz))) lavaCount++;
                        }
                        if (dungeons) for (int attempt = 0; attempt < 8; attempt++) {
                            Object p = locate.newInstance(bx + rng.nextInt(16) + 8, rng.nextInt(256), bz + rng.nextInt(16) + 8);
                            if ((boolean) makeDungeon.invoke(dungeon, level, rng, p)) dungeonCount++;
                        }
                        var plan = decorated ? vegetation.beforeOres(level, rng, bx, bz, selected, extended, frost) : null;
                        originField.set(oreStage, locate.newInstance(bx, 0, bz));
                        ores.invoke(oreStage);
                        if (decorated) vegetation.afterOres(level, rng, bx, bz, selectedBiome, plan, extended);
                        if (springs && plan.flowers() >= 0) {
                            // Change only which chunks the server sees as loaded
                            // during this spring cascade, sharing the actual
                            // chunk objects with the enclosing population pass.
                            Object neighborhood = map.getConstructor().newInstance();
                            for (int dx = -1; dx <= 2; ++dx) for (int dz = -1; dz <= 2; ++dz) {
                                Object idKey = chunkKey.invoke(null, source.x + dx, source.z + dz);
                                insertChunk.invoke(neighborhood, idKey, lookupChunk.invoke(chunks, idKey));
                            }
                            serverChunks.set(chunkProvider, neighborhood);
                            try {
                                long worldStreamSeed = creatures ? seed + source.x * 341873128712L
                                    + source.z * 132897987541L : seed;
                                ((Random) world.getField("s").get(level)).setSeed(worldStreamSeed);
                                springOracle.decorate(level, rng, bx, bz);
                            } finally {
                                serverChunks.set(chunkProvider, chunks);
                            }
                            if (creatures) spawnAnimals.invoke(null, level, selectedBiome, bx + 8, bz + 8, 16, 16, rng);
                        }
                        if (frost) {
                            // The last loop of aoa.populate, exercising the
                            // original world's queried heights and light.
                            for (int dx = 8; dx < 24; ++dx) for (int dz = 8; dz < 24; ++dz) {
                                if (bx + dx < -30000000 || bx + dx >= 30000000 ||
                                    bz + dz < -30000000 || bz + dz >= 30000000) continue;
                                Object at = precipitation.invoke(level, locate.newInstance(bx + dx, 0, bz + dz));
                                Object below = down.invoke(at);
                                if ((boolean)freeze.invoke(level, below) && (boolean)write.invoke(level, below, iceState, 2)) ++iceWrites;
                                if ((boolean)snow.invoke(level, at, true) && (boolean)write.invoke(level, at, snowState, 2)) ++snowWrites;
                            }
                        }
                    }
                } else {
                    for (int dx = -1; dx <= 1; dx++) for (int dz = -1; dz <= 1; dz++) {
                        Arrays.fill(emptyBiomes, (byte) -1);
                        insertChunk.invoke(chunks, chunkKey.invoke(null, x + dx, z + dz), provide.invoke(generator, x + dx, z + dz));
                    }
                    rngField.set(oreStage, random.get(generator));
                    for (int dx = -1; dx <= 0; dx++) for (int dz = -1; dz <= 0; dz++) {
                        int ox = x + dx, oz = z + dz;
                        // Redirect only the biome lookup at the population origin to
                        // a biome that uses the common decorator directly. The null
                        // decorator stops aoa at the call site with its real RNG.
                        Object neighbor = lookupChunk.invoke(chunks, chunkKey.invoke(null, ox + 1, oz + 1));
                        byte[] biomes = (byte[]) biomeArray.invoke(neighbor);
                        byte previousBiome = biomes[0];
                        biomes[0] = 0;
                        selectedDecorator.set(ocean, null);
                        try {
                            populate.invoke(generator, chunkProvider, ox, oz);
                            throw new AssertionError("Population did not stop at the common decorator");
                        } catch (InvocationTargetException e) {
                            Throwable failure = e.getCause();
                            StackTraceElement[] trace = failure.getStackTrace();
                            if (!(failure instanceof NullPointerException) || trace.length == 0
                                || !trace[0].getClassName().equals("ady") || !trace[0].getMethodName().equals("a")) throw e;
                        } finally {
                            selectedDecorator.set(ocean, original);
                            biomes[0] = previousBiome;
                            noFall.setBoolean(null, false);
                        }
                        originField.set(oreStage, locate.newInstance(ox * 16, 0, oz * 16));
                        ores.invoke(oreStage);
                    }
                }
                out.writeLong(seed);
                out.writeByte(id);
                out.writeInt(x);
                out.writeInt(z);
                for (int dx = -1; dx <= 1; dx++) for (int dz = -1; dz <= 1; dz++) {
                    Object current = lookupChunk.invoke(chunks, chunkKey.invoke(null, x + dx, z + dz));
                    var entities = new ArrayList<int[]>();
                    for (int px = 0; px < 16; px++) for (int pz = 0; pz < 16; pz++) for (int y = 0; y < 256; y++) {
                        Object p = locate.newInstance((x + dx) * 16 + px, y, (z + dz) * 16 + pz);
                        int code = (int) stateCode.invoke(null, chunkState.invoke(current, p));
                        out.writeShort(code);
                        if (dungeons && ((code & 4095) == 52 || (code & 4095) == 54 || (jungleTemples && (code & 4095) == 23)))
                            entities.add(new int[]{(px * 16 + pz) * 256 + y, code & 4095});
                    }
                    if (dungeons) out.writeShort(entities.size());
                    for (int[] entity : entities) {
                        int index = entity[0];
                        out.writeShort(index);
                        out.writeByte(entity[1]);
                        Object p = locate.newInstance((x + dx) * 16 + index / 4096, index & 255,
                                                      (z + dz) * 16 + ((index >> 8) & 15));
                        Object data = tile.invoke(level, p);
                        if (entity[1] == 23) {
                            for (int slot = 0; slot < 9; ++slot) {
                                Object loot = dispenserSlot.invoke(data, slot);
                                int lootId = loot == null ? 0 : (int) itemId.invoke(null, stackItem.invoke(loot));
                                out.writeShort(lootId);
                                if (loot != null) out.writeByte(stackCount.getInt(loot));
                            }
                            continue;
                        }
                        if (entity[1] == 52) {
                            Object nbt = tag.getConstructor().newInstance();
                            spawnerTag.invoke(data, nbt);
                            out.writeByte(switch ((String) stringValue.invoke(nbt, "EntityId")) {
                                case "Skeleton" -> 1;
                                case "Zombie" -> 2;
                                case "Spider" -> 3;
                                default -> throw new AssertionError("Unexpected dungeon mob: " + nbt);
                            });
                            continue;
                        }
                        chests++;
                        for (int slot = 0; slot < 27; slot++) {
                            Object loot = chestSlot.invoke(data, slot);
                            int lootId = loot == null ? 0 : (int) itemId.invoke(null, stackItem.invoke(loot));
                            out.writeShort(lootId);
                            if (loot == null) continue;
                            out.writeByte(stackCount.getInt(loot));
                            if (lootId == 403) {
                                books++;
                                Object list = bookList.invoke(stackTag.invoke(loot), "StoredEnchantments", 10);
                                int n = (int) tagCount.invoke(list);
                                out.writeByte(n);
                                for (int j = 0; j < n; ++j) {
                                    Object enchant = tagAt.invoke(list, j);
                                    out.writeByte((short) shortValue.invoke(enchant, "id"));
                                    out.writeByte((short) shortValue.invoke(enchant, "lvl"));
                                }
                            }
                        }
                    }
                    if (creatures) {
                        var list = new ArrayList<Object>();
                        for (Object mob : (java.util.List<?>) world.getField("f").get(level)) {
                            if (!livingMob.isInstance(mob)) continue;
                            int mx = (int) Math.floor(entityX.getDouble(mob)), mz = (int) Math.floor(entityZ.getDouble(mob));
                            if ((mx >> 4) == x + dx && (mz >> 4) == z + dz) list.add(mob);
                        }
                        out.writeShort(list.size());
                        for (Object mob : list) {
                            int code = (int) mobId.invoke(null, mob);
                            out.writeByte(code);
                            out.writeInt((int) Math.floor(entityX.getDouble(mob)));
                            out.writeInt((int) Math.floor(entityY.getDouble(mob)));
                            out.writeInt((int) Math.floor(entityZ.getDouble(mob)));
                            out.writeFloat(entityYaw.getFloat(mob));
                            if (code == 66) witches++; else animals++;
                        }
                    }
                }
            }
        }
        if (lakes) System.err.printf("Vanilla population: %d water lakes, %d lava lakes, %d desert sources%n",
                                     waterCount, lavaCount, desertCount);
        if (dungeons) System.err.printf("Vanilla dungeon population: %d successful attempts, %d compared chests, %d enchanted books%n",
                                        dungeonCount, chests, books);
        if (creatures) System.err.printf("Vanilla terrain population: %d animals and %d hut witches%n", animals, witches);
        if (frost) System.err.printf("Vanilla frozen surface: %d initial snow and %d initial ice writes%n", snowWrites, iceWrites);
    }
}
