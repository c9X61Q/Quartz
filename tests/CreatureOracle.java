package verify;

import java.util.HashMap;
import java.util.IdentityHashMap;
import java.util.List;

// Print the live vanilla registry and the identity of shared biome entries.
public final class CreatureOracle {
    public static void main(String[] args) throws Exception {
        Class.forName("kb").getMethod("c").invoke(null);
        var biome = Class.forName("ady");
        var category = Class.forName("pt");
        var ids = new HashMap<Class<?>,Integer>();
        var entityById = Class.forName("pm").getMethod("a", int.class);
        for (int id = 0; id < 256; ++id) {
            var klass = (Class<?>)entityById.invoke(null,id);
            if (klass != null) ids.put(klass,id);
        }
        var list = biome.getMethod("a", category);
        var entry = Class.forName("ady$c");
        var entity = entry.getField("b");
        var min = entry.getField("c");
        var max = entry.getField("d");
        var weight = entry.getSuperclass().getDeclaredField("a");
        weight.setAccessible(true);
        var biomeId = biome.getField("az");
        for (int group : new int[]{1,0}) {
            var entryOwners = new IdentityHashMap<Object,Integer>();
            for (Object b : (Object[])biome.getMethod("n").invoke(null)) {
                if (b == null) continue;
                int id = biomeId.getInt(b);
                var line = new StringBuilder(group == 0 ? "M " : "").append(id);
                for (Object item : (List<?>)list.invoke(b,category.getEnumConstants()[group])) {
                    int owner = entryOwners.computeIfAbsent(item,key -> id);
                    line.append(' ').append(ids.get(entity.get(item))).append(':').append(weight.getInt(item))
                        .append(':').append(min.getInt(item)).append(':').append(max.getInt(item)).append('@').append(owner);
                }
                System.out.println(line);
            }
        }
        var block = Class.forName("afh");
        var blockById = block.getMethod("c",int.class);
        var opacity = block.getMethod("p");
        var emission = block.getMethod("r");
        var normal = block.getMethod("v");
        for (int id = 0; id < 256; ++id) {
            Object b = blockById.invoke(null,id);
            System.out.printf("B %d %d %d %d%n",id,Math.min(15,(int)opacity.invoke(b)),
                              (int)emission.invoke(b),(boolean)normal.invoke(b)?1:0);
        }
    }
}
