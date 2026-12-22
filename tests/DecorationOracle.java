package verify;

import java.lang.reflect.Constructor;
import java.lang.reflect.Method;
import java.util.Random;

// Run the installed world's actual plant, sediment and tree generators.
// Run consecutive stages of aeb using the JAR's generators and biome counts.
final class DecorationOracle {
    private final Class<?> biomeClass = Class.forName("ady"), generator = Class.forName("aot");
    private final Class<?> doublePlantClass = Class.forName("aos"), doubleType = Class.forName("agi$b");
    private final Class<?> flowerClass = Class.forName("aou"), flowerBlock = Class.forName("agw");
    private final Class<?> flowerType = Class.forName("agw$a"), treeClass = Class.forName("aoh");
    private final Class<?> world = Class.forName("adm"), pos = Class.forName("cj");
    private final Constructor<?> locate = pos.getConstructor(int.class, int.class, int.class);
    private final Method height = world.getMethod("m", pos), underwater = world.getMethod("r", pos);
    private final Method down = pos.getMethod("b"), air = world.getMethod("d", pos);
    private final Method y = pos.getMethod("o"), generate = generator.getMethod("b", world, Random.class, pos);
    private final Method selectTree = biomeClass.getMethod("a", Random.class), selectGrass = biomeClass.getMethod("b", Random.class);
    private final Method selectFlower = biomeClass.getMethod("a", Random.class, pos);
    private final Method initTree = treeClass.getMethod("e"), finishTree = treeClass.getMethod("a", world, Random.class, pos);
    private final Method flowerKind = flowerType.getMethod("a");
    private final Method flowerFromKind = flowerKind.getReturnType().getMethod("a");
    private final Method setFlower = flowerClass.getMethod("a", flowerBlock, flowerType);
    private final Method setDoublePlant = doublePlantClass.getMethod("a", doubleType);
    private final Object flower, doublePlant = doublePlantClass.getConstructor().newInstance();
    private final Object sand, clay, gravel, flowerNoise;
    private final Object deadBush, lily, reeds, pumpkin, cactus;
    private final java.lang.reflect.Field selectedDecorator = biomeClass.getField("as");
    private final java.lang.reflect.Field[] tailCounts = new java.lang.reflect.Field[5];
    private final Method noise;
    private final Object[] plantTypes = doubleType.getEnumConstants();

    DecorationOracle() throws Exception {
        var fields = Class.forName("aeb");
        Object decorator = fields.getConstructor().newInstance();
        sand = PopulationOracle.field(fields, "f").get(decorator);
        clay = PopulationOracle.field(fields, "e").get(decorator);
        gravel = PopulationOracle.field(fields, "g").get(decorator);
        flower = PopulationOracle.field(fields, "s").get(decorator);
        deadBush = Class.forName("aoq").getConstructor().newInstance();
        lily = PopulationOracle.field(fields, "y").get(decorator);
        reeds = PopulationOracle.field(fields, "w").get(decorator);
        pumpkin = Class.forName("apl").getConstructor().newInstance();
        cactus = PopulationOracle.field(fields, "x").get(decorator);
        String[] names = {"D", "z", "E", "F", "G"};
        for (int i = 0; i < names.length; ++i) tailCounts[i] = PopulationOracle.field(fields, names[i]);
        flowerNoise = PopulationOracle.field(biomeClass, "af").get(null);
        noise = flowerNoise.getClass().getMethod("a", double.class, double.class);
    }

    private record Point(int x, int z) {}
    private static Point sample(Random r, int x, int z) {
        return new Point(x + 8 + r.nextInt(16), z + 8 + r.nextInt(16));
    }
    private Object pos(Point p, int py) throws Exception { return locate.newInstance(p.x, py, p.z); }
    private int height(Object level, Point p) throws Exception {
        return (int) y.invoke(height.invoke(level, pos(p, 0)));
    }

    private boolean doublePlant(Object level, Random r, int x, int z, int variant) throws Exception {
        setDoublePlant.invoke(doublePlant, plantTypes[variant]);
        Point at = sample(r, x, z);
        return (boolean) generate.invoke(doublePlant, level, r, pos(at, r.nextInt(height(level, at) + 32)));
    }

    record Plan(int sand, int clay, int gravel, int trees, int flowers, int grass) {}
    Plan beforeOres(Object level, Random r, int x, int z, int biome, boolean extended, boolean icePlains) throws Exception {
        // Only the listed vegetation prefixes are part of this comparison.
        // The actual generators and biome selection methods are from the jar.
        switch (biome) {
            case 1,129 -> {
                boolean tulips = (double) noise.invoke(flowerNoise, (x + 8) / 200.0, (z + 8) / 200.0) < -.8;
                if (!tulips) for (int i = 0; i < 7; i++) doublePlant(level, r, x, z, 2);
                if (biome == 129) for (int i = 0; i < 10; i++) doublePlant(level, r, x, z, 0);
                return new Plan(3, 1, 1, -999, tulips ? 15 : 4, tulips ? 5 : 10);
            }
            case 4,18,27,28,132,155,156 -> {
                if (biome != 155 && biome != 156) {
                    int groups = r.nextInt(5) - 3 + (biome == 132 ? 2 : 0);
                    for (int i = 0; i < groups; i++) {
                        int variant = new int[]{1,4,5}[r.nextInt(3)];
                        for (int tries = 0; tries < 5; tries++) if (doublePlant(level, r, x, z, variant)) break;
                    }
                }
                return new Plan(3, 1, 1, biome == 132 ? 6 : 10, biome == 132 ? 100 : 2, biome == 132 ? 1 : 2);
            }
            case 5,19,30,31,133,158 -> {
                if (biome != 133 && biome != 158)
                    for (int i = 0; i < 7; i++) doublePlant(level, r, x, z, 3);
                return new Plan(3, 1, 1, 10, 2, 1);
            }
            case 2,17,130,25,16,26 -> { return new Plan(3, 1, 1, -999, 2, 1); }
            case 6,134 -> { if (extended) return new Plan(0, 1, 0, 2, 1, 5); }
            case 35,36 -> {
                for (int i = 0; i < 7; i++) doublePlant(level, r, x, z, 2);
            }
            default -> {}
        }
        return switch (biome) {
            case 12,13 -> new Plan(3, 1, 1, 0, icePlains ? 2 : -1, icePlains ? 1 : -1);
            case 6,134 -> new Plan(0, 1, 0, 0, -1, -1);
            case 29,157,32,33,160,161,37,38,39,165,166,167,140 -> new Plan(0, 0, 0, 0, -1, -1);
            default -> new Plan(3, 1, 1, 0, -1, -1);
        };
    }

    void afterOres(Object level, Random r, int x, int z, Object biome, Plan plan, boolean extended) throws Exception {
        Object[] sediment = {sand, clay, gravel};
        int[] count = {plan.sand, plan.clay, plan.gravel};
        for (int disk = 0; disk < count.length; disk++) for (int i = 0; i < count[disk]; ++i)
            generate.invoke(sediment[disk], level, r, underwater.invoke(level, pos(sample(r, x, z), 0)));
        if (plan.flowers < 0) return;
        int trees = plan.trees + (r.nextInt(10) == 0 ? 1 : 0);
        for (int i = 0; i < trees; i++) {
            Point p = sample(r, x, z);
            Object tree = selectTree.invoke(biome, r);
            initTree.invoke(tree);
            Object at = height.invoke(level, pos(p, 0));
            if ((boolean) generate.invoke(tree, level, r, at)) finishTree.invoke(tree, level, r, at);
        }
        for (int i = 0; i < plan.flowers; i++) {
            Point p = sample(r, x, z);
            Object at = pos(p, r.nextInt(height(level, p) + 32));
            Object type = selectFlower.invoke(biome, r, at);
            setFlower.invoke(flower, flowerFromKind.invoke(flowerKind.invoke(type)), type);
            generate.invoke(flower, level, r, at);
        }
        for (int i = 0; i < plan.grass; i++) {
            Point p = sample(r, x, z);
            int limit = height(level, p) * 2;
            if (limit > 0) {
                Object at = pos(p, r.nextInt(limit));
                generate.invoke(selectGrass.invoke(biome, r), level, r, at);
            }
        }
        if (extended) afterGrass(level, r, x, z, biome);
    }

    private Object belowTwiceTop(Object level, Random r, int x, int z) throws Exception {
        Point p = sample(r, x, z);
        int limit = height(level, p) * 2;
        return limit > 0 ? pos(p, r.nextInt(limit)) : null;
    }

    private void scatter(Object generator, Object level, Random r, int x, int z) throws Exception {
        Object p = belowTwiceTop(level, r, x, z);
        if (p != null) generate.invoke(generator, level, r, p);
    }

    // Omit the writes that rely on propagated light. The original aom calls
    // nextInt in this fixed order regardless of whether the plant is placed.
    private static void consumeMushroomScatter(Random r) {
        for (int i = 0; i < 64; ++i) {
            r.nextInt(8); r.nextInt(8);
            r.nextInt(4); r.nextInt(4);
            r.nextInt(8); r.nextInt(8);
        }
    }

    private void afterGrass(Object level, Random r, int x, int z, Object biome) throws Exception {
        Object counts = selectedDecorator.get(biome);
        if (Class.forName("aem").isInstance(biome)) {
            Object parent = PopulationOracle.field(Class.forName("aem"), "aE").get(biome);
            counts = selectedDecorator.get(parent);
        }
        for (int i = 0; i < tailCounts[0].getInt(counts); ++i) scatter(deadBush, level, r, x, z);
        for (int i = 0; i < tailCounts[1].getInt(counts); ++i) {
            Object p = belowTwiceTop(level, r, x, z);
            if (p == null) continue;
            while ((int) y.invoke(p) > 0) {
                Object below = down.invoke(p);
                if (!(boolean) air.invoke(level, below)) break;
                p = below;
            }
            generate.invoke(lily, level, r, p);
        }
        for (int i = 0; i < tailCounts[2].getInt(counts); ++i) {
            if (r.nextInt(4) == 0) {
                sample(r, x, z);
                consumeMushroomScatter(r);
            }
            if (r.nextInt(8) == 0 && belowTwiceTop(level, r, x, z) != null) consumeMushroomScatter(r);
        }
        if (r.nextInt(4) == 0 && belowTwiceTop(level, r, x, z) != null) consumeMushroomScatter(r);
        if (r.nextInt(8) == 0 && belowTwiceTop(level, r, x, z) != null) consumeMushroomScatter(r);
        for (int i = 0; i < 10 + tailCounts[3].getInt(counts); ++i) scatter(reeds, level, r, x, z);
        if (r.nextInt(32) == 0) scatter(pumpkin, level, r, x, z);
        for (int i = 0; i < tailCounts[4].getInt(counts); ++i) scatter(cactus, level, r, x, z);
    }
}
