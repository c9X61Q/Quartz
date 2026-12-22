package verify;

import java.lang.reflect.Field;
import java.util.Random;

// Run pk.a(Material), pr.K and pr.j against the unmodified 1.8.9 client.
public final class BreathingOracle {
    private static Class<?> type(String name) throws ClassNotFoundException {
        return Class.forName(name);
    }
    public static void main(String[] args) throws Exception {
        type("kb").getMethod("c").invoke(null);
        var worldClass = type("adm");
        var blockPos = type("cj").getConstructor(int.class,int.class,int.class);
        var fixtureCell = blockPos.newInstance(0,64,0);
        var worldInfo = type("adp").getConstructor(long.class,type("adp$a"),boolean.class,boolean.class,type("adr"));
        var worldCtor = type("bdb").getConstructor(type("bcy"),type("adp"),int.class,type("oj"),type("nt"));
        var getChunk = type("bcz").getMethod("d",int.class,int.class);
        var loadChunk = type("bcz").getMethod("c",int.class,int.class);
        var edit = type("amy").getMethod("a",type("cj"),type("alz"));
        var block = type("afh").getMethod("c",int.class);
        var variant = type("afh").getMethod("a",int.class);
        Object air = variant.invoke(block.invoke(null,0),0);
        Field random = type("pk").getDeclaredField("V");
        random.setAccessible(true);
        var place = type("pk").getMethod("b",double.class,double.class,double.class);
        var tick = type("pr").getMethod("K");
        var airTicks = type("pk").getMethod("az");
        var loseAir = type("pr").getDeclaredMethod("j",int.class);
        loseAir.setAccessible(true);
        var setHelmet = type("ps").getMethod("c",int.class,type("zx"));
        for (int scenario=0;scenario<5;++scenario) {
            var info = worldInfo.newInstance(91L,type("adp$a").getField("a").get(null),false,false,type("adr").getField("c").get(null));
            Object world = worldCtor.newInstance(null,info,0,type("oj").getField("c").get(null),type("nt").getConstructor().newInstance());
            var chunks = worldClass.getMethod("N").invoke(world);
            for (int x=-1;x<=1;++x) for (int z=-1;z<=1;++z) loadChunk.invoke(chunks,x,z);
            Object column = getChunk.invoke(chunks,0,0);
            int level = scenario==1?3:scenario==3?7:0;
            edit.invoke(column,fixtureCell,variant.invoke(block.invoke(null,level==0?9:8),level));
            Object mob = type("tt").getConstructor(worldClass).newInstance(world);
            place.invoke(mob,.5,63.75,.5);
            if (scenario==2) {
                Object helmet = type("zx").getConstructor(type("zw")).newInstance(type("zw").getMethod("b",int.class).invoke(null,310));
                type("zx").getMethod("a",type("aci"),int.class).invoke(helmet,type("aci").getField("h").get(null),3);
                setHelmet.invoke(mob,4,helmet);
            }
            if (scenario==4) {
                var buff=type("pf").getConstructor(int.class,int.class,int.class).newInstance(13,10000,0);
                type("pr").getMethod("c",type("pf")).invoke(mob,buff);
            }
            ((Random)random.get(mob)).setSeed(891);
            int respirationAir=300;
            for (int i=0;i<360;++i) {
                if (i==354) edit.invoke(column,fixtureCell,air);
                int remaining;
                if (scenario==2 && i<354) {
                    // Isolate the enchantment's shared entity RNG from
                    // unrelated living-tick draws before the breathing branch.
                    respirationAir=(int)loseAir.invoke(mob,respirationAir);
                    remaining=respirationAir;
                } else {
                    tick.invoke(mob);
                    remaining=(int)airTicks.invoke(mob);
                }
                System.out.printf("%d %d %d%n",scenario,i,remaining);
            }
        }
    }
}
