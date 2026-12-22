package verify;

import java.io.BufferedReader;
import java.io.InputStreamReader;
import java.lang.reflect.Array;
import java.nio.file.Files;
import java.nio.file.Path;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.Comparator;
import java.util.HashSet;
import java.util.List;
import java.util.Set;

// Compare Quartz's native recipes with the installed, unmodified Java client.
public final class CraftingOracle {
    private record Key(int id, int damage) {}

    @FunctionalInterface
    private interface GridConsumer {
        void accept(Key[] grid) throws Exception;
    }

    // For shaped recipes each ingredient has a fixed position. For
    // shapeless recipes try all the positions via the unoccupied cells.
    private static void layouts(List<List<Key>> choices, int at, Key[] grid,
                                int[] cells, GridConsumer visit) throws Exception {
        if (at == choices.size()) {
            visit.accept(grid);
            return;
        }
        int first = cells == null ? 0 : cells[at];
        int end = cells == null ? grid.length : first + 1;
        for (int i = first; i < end; ++i) {
            if (grid[i] != null) continue;
            for (Key key : choices.get(at)) {
                grid[i] = key;
                layouts(choices, at + 1, grid, cells, visit);
            }
            grid[i] = null;
        }
    }

    // Walk the registry in the other direction so missing Quartz recipes
    // cannot pass merely because no Quartz grid was sent to the oracle.
    private static void supportedRecipes(Object manager, Set<Key> catalog, Path destination) throws Exception {
        var getRecipes = manager.getClass().getMethod("b");
        var shape = Class.forName("abv");
        var width = shape.getDeclaredField("a");
        var height = shape.getDeclaredField("b");
        var cells = shape.getDeclaredField("c");
        var shapeless = Class.forName("abw");
        var ingredients = shapeless.getDeclaredField("b");
        for (var field : List.of(width, height, cells, ingredients)) field.setAccessible(true);
        var output = Class.forName("abs").getMethod("b");
        var stack = Class.forName("zx");
        var item = Class.forName("zw");
        var getKind = stack.getMethod("b");
        var getId = item.getMethod("b", item);
        var getDamage = stack.getMethod("i");
        var getCount = stack.getField("b");
        var gridType = Class.forName("xp");
        var gridCtor = gridType.getConstructor(Class.forName("xi"), int.class, int.class);
        var stackCtor = stack.getConstructor(item, int.class, int.class);
        var getItem = item.getMethod("b", int.class);
        var content = gridType.getDeclaredField("a");
        content.setAccessible(true);
        var find = manager.getClass().getMethod("a", gridType, Class.forName("adm"));
        var remainder = manager.getClass().getMethod("b", gridType, Class.forName("adm"));
        int absentOutput = 0, absentInput = 0, supported = 0, special = 0;
        Set<String> seen = new HashSet<>();
        try (var file = Files.newBufferedWriter(destination)) {
            recipes: for (Object recipe : (List<?>)getRecipes.invoke(manager)) {
                boolean shaped = recipe.getClass() == shape;
                if (!shaped && recipe.getClass() != shapeless) {
                    ++special;
                    continue;
                }
                Object result = output.invoke(recipe);
                var key = new Key((int)getId.invoke(null, getKind.invoke(result)), (int)getDamage.invoke(result));
                if (!catalog.contains(key)) {
                    ++absentOutput;
                    continue;
                }
                List<?> inputs = shaped ? Arrays.asList((Object[])cells.get(recipe)) : (List<?>)ingredients.get(recipe);
                var choices = new ArrayList<List<Key>>();
                var occupied = new ArrayList<Integer>();
                for (int i = 0; i < inputs.size(); ++i) {
                    Object in = inputs.get(i);
                    if (in == null) continue;
                    int id = (int)getId.invoke(null, getKind.invoke(in));
                    int damage = (int)getDamage.invoke(in);
                    var candidates = catalog.stream()
                        .filter(k -> k.id == id && (damage == 32767 || k.damage == damage))
                        .sorted(Comparator.comparingInt(Key::damage)).toList();
                    if (candidates.isEmpty()) {
                        ++absentInput;
                        continue recipes;
                    }
                    choices.add(candidates);
                    occupied.add(i);
                }
                ++supported;
                for (int size : new int[]{2, 3}) {
                    int w = shaped ? width.getInt(recipe) : 0;
                    int h = shaped ? height.getInt(recipe) : 0;
                    if (w > size || h > size || occupied.size() > size*size) continue;
                    Object javaGrid = gridCtor.newInstance(null, size, size);
                    Object stacks = content.get(javaGrid);
                    GridConsumer visit = grid -> {
                        var line = new StringBuilder().append(size).append(' ');
                        for (Key cell : grid)
                            line.append(cell == null ? "0 0 " : cell.id + " " + cell.damage + " ");
                        if (!seen.add(line.toString())) return;
                        for (int i = 0; i < grid.length; ++i) {
                            Key cell = grid[i];
                            Array.set(stacks, i, cell == null ? null :
                                stackCtor.newInstance(getItem.invoke(null, cell.id), 1, cell.damage));
                        }
                        // Ask the manager to resolve overlaps using its real recipe order.
                        Object matched = find.invoke(manager, javaGrid, null);
                        if (matched == null) throw new AssertionError("vanilla registry layout did not match: " + line);
                        for (Object returned : (Object[])remainder.invoke(manager, javaGrid, null)) {
                            if (returned != null)
                                throw new AssertionError("catalog recipe needs a container remainder check: " + line);
                        }
                        line.append(getId.invoke(null, getKind.invoke(matched))).append(' ')
                            .append(getCount.getInt(matched)).append(' ').append(getDamage.invoke(matched));
                        file.write(line.append('\n').toString());
                    };
                    if (!shaped) {
                        layouts(choices, 0, new Key[size*size], null, visit);
                        continue;
                    }
                    for (int z = 0; z <= size-h; ++z)
                        for (int x = 0; x <= size-w; ++x)
                            for (boolean mirror : new boolean[]{false, true}) {
                                int[] positions = new int[occupied.size()];
                                for (int i = 0; i < positions.length; ++i) {
                                    int cell = occupied.get(i);
                                    positions[i] = (z + cell/w)*size + x + (mirror ? w-1-cell%w : cell%w);
                                }
                                layouts(choices, 0, new Key[size*size], positions, visit);
                            }
                }
            }
        }
        System.out.println(supported + " of " + (supported + absentOutput + absentInput)
            + " vanilla ordinary recipes use only Quartz catalog items; " + seen.size()
            + " layouts/variant combinations, none with a container remainder");
        System.out.println(absentOutput + " ordinary recipes lack the output, " + absentInput
            + " have the output but lack an ingredient; " + special + " special registry entries checked separately or unported");
    }

    public static void main(String[] args) throws Exception {
        Class.forName("kb").getMethod("c").invoke(null);
        Class<?> recipe = Class.forName("abt"), gridType = Class.forName("xp");
        Class<?> stack = Class.forName("zx"), item = Class.forName("zw");
        var gridCtor = gridType.getConstructor(Class.forName("xi"), int.class, int.class);
        var stackCtor = stack.getConstructor(item, int.class, int.class);
        var getItem = item.getMethod("b", int.class);
        var getId = item.getMethod("b", item);
        var getKind = stack.getMethod("b");
        var getCount = stack.getField("b");
        var getDamage = stack.getMethod("i");
        var content = gridType.getDeclaredField("a");
        content.setAccessible(true);
        var find = recipe.getMethod("a", gridType, Class.forName("adm"));
        Object manager = recipe.getMethod("a").invoke(null);
        Class<?> smelting = Class.forName("abo");
        Object smelter = smelting.getMethod("a").invoke(null);
        var smelt = smelting.getMethod("a", stack);
        var burnTime = Class.forName("alh").getMethod("b", stack);
        int cases = 0, furnaceCases = 0, failures = 0;
        Set<Key> catalog = new HashSet<>();
        try (var input = new BufferedReader(new InputStreamReader(System.in))) {
            for (String line; (line = input.readLine()) != null;) {
                String[] fields = line.split(" ");
                if (fields[0].equals("F")) {
                    var key = new Key(Integer.parseInt(fields[1]), Integer.parseInt(fields[2]));
                    catalog.add(key);
                    Object raw = stackCtor.newInstance(getItem.invoke(null, key.id), 1, key.damage);
                    Object cooked = smelt.invoke(smelter, raw);
                    String actual = burnTime.invoke(null, raw) + " " + (cooked == null ? "0 0" :
                        getId.invoke(null, getKind.invoke(cooked)) + " " + getDamage.invoke(cooked));
                    String expected = String.join(" ", fields[3], fields[4], fields[5]);
                    if (!actual.equals(expected) && ++failures <= 12)
                        System.err.println(line + " : vanilla fuel/smelting " + actual);
                    ++furnaceCases;
                    continue;
                }
                int size = Integer.parseInt(fields[0]), index = 1;
                Object grid = gridCtor.newInstance(null, size, size);
                Object stacks = content.get(grid);
                for (int i = 0; i < size * size; ++i) {
                    int id = Integer.parseInt(fields[index++]);
                    int count = Integer.parseInt(fields[index++]);
                    int damage = Integer.parseInt(fields[index++]);
                    if (id != 0) Array.set(stacks, i, stackCtor.newInstance(getItem.invoke(null, id), count, damage));
                }
                Object out = find.invoke(manager, grid, null);
                String actual = out == null ? "0 0 0" :
                    getId.invoke(null, getKind.invoke(out)) + " " + getCount.getInt(out) + " " + getDamage.invoke(out);
                String expected = String.join(" ", fields[index], fields[index + 1], fields[index + 2]);
                if (!actual.equals(expected)) {
                    if (++failures <= 12) System.err.println(line + " : vanilla result " + actual);
                }
                ++cases;
            }
        }
        if (failures > 0) throw new AssertionError(failures + " mismatched recipes");
        System.out.println(cases + " grids match 1.8.9 by output ID, count and damage");
        System.out.println(furnaceCases + " catalog items match 1.8.9 furnace fuel time and output");
        if (args.length != 0) supportedRecipes(manager, catalog, Path.of(args[0]));
    }
}
