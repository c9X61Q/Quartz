package verify;

import java.lang.reflect.Field;
import java.lang.reflect.Constructor;
import java.lang.reflect.Method;
import java.util.Locale;
import java.util.Random;

// Run actual wq ticks from the installed, unmodified 1.8.9 client JAR.
public final class ArrowOracle {
    private static Class<?> type(String name) throws ClassNotFoundException {
        return Class.forName(name);
    }
    private static Field field(Class<?> owner, String name) {
        try {
            Field f = owner.getDeclaredField(name);
            f.setAccessible(true);
            return f;
        } catch (ReflectiveOperationException e) {
            throw new AssertionError(e);
        }
    }
    static final class Fixture {
        final Object chunks;
        final Method getChunk = type("bcz").getMethod("d",int.class,int.class);
        final Method loadChunk = type("bcz").getMethod("c",int.class,int.class);
        final Method edit = type("amy").getMethod("a",type("cj"),type("alz"));
        final Method block = type("afh").getMethod("c",int.class);
        final Method variant = type("afh").getMethod("a",int.class);
        final Constructor<?> cell = type("cj").getConstructor(int.class,int.class,int.class);
        Fixture(Object world) throws Exception {
            chunks = type("adm").getMethod("N").invoke(world);
            for (int x = -1; x <= 2; ++x) for (int z = -1; z <= 2; ++z) loadChunk.invoke(chunks,x,z);
        }
        void set(int x, int y, int z, int id, int meta) throws Exception {
            edit.invoke(getChunk.invoke(chunks,x >> 4,z >> 4),cell.newInstance(x,y,z),variant.invoke(block.invoke(null,id),meta));
        }
    }
    public static void main(String[] args) throws Exception {
        if (args.length>=1) {
            try (var fixture=new java.net.URLClassLoader(new java.net.URL[]{java.nio.file.Path.of(args[0]).toUri().toURL()})) {
                fixture.loadClass(args.length==1?"BowOracle":args[1]).getMethod("main",String[].class).invoke(null,(Object)new String[0]);
            }
            return;
        }
        type("kb").getMethod("c").invoke(null);
        Locale.setDefault(Locale.ROOT);
        var info = type("adp").getConstructor(long.class,type("adp$a"),boolean.class,boolean.class,type("adr"));
        var worldCtor = type("bdb").getConstructor(type("bcy"),type("adp"),int.class,type("oj"),type("nt"));
        var arrow = type("wq");
        var arrowCtor = arrow.getConstructor(type("adm"),double.class,double.class,double.class);
        var seed = field(type("pk"),"V");
        var tickArrow = arrow.getMethod("t_");
        var direction = arrow.getMethod("c",double.class,double.class,double.class,float.class,float.class);
        var velocity = arrow.getMethod("i",double.class,double.class,double.class);
        var tag = type("dn");
        var save = arrow.getMethod("b",tag);
        var tagByte = tag.getMethod("d",String.class);
        var tagShort = tag.getMethod("e",String.class);
        Field[] axis = new Field[6];
        for (int i=0;i<axis.length;++i) axis[i]=type("pk").getField(Character.toString('s'+i));
        for (int scenario = 0; scenario < 3; ++scenario) {
            var worldInfo = info.newInstance(91L,type("adp$a").getField("a").get(null),false,false,type("adr").getField("c").get(null));
            Object world = worldCtor.newInstance(null,worldInfo,0,type("oj").getField("c").get(null),type("nt").getConstructor().newInstance());
            var fixture = new Fixture(world);
            if (scenario == 1) for (int x = 1; x <= 12; ++x) fixture.set(x,9,5,9,0);
            if (scenario == 2) {
                fixture.set(3,9,5,31,1);
                fixture.set(5,9,5,1,0);
            }
            Object shot = arrowCtor.newInstance(world,1.5,9.25,5.5);
            ((Random)seed.get(shot)).setSeed(83);
            if (scenario == 0) direction.invoke(shot,8.,1.2,-1.,1.6f,6.f);
            else velocity.invoke(shot,1.2,.02,0.);
            int ticks = scenario == 2 ? 19 : scenario == 1 ? 10 : 16;
            for (int tick = 0; tick <= ticks; ++tick) {
                if (scenario == 2 && tick == 10) fixture.set(5,9,5,0,0);
                if (tick > 0) tickArrow.invoke(shot);
                Object nbt = tag.getConstructor().newInstance();
                save.invoke(shot,nbt);
                System.out.printf("A %d %d",scenario,tick);
                for (var component:axis) System.out.printf(" %.16g",component.getDouble(shot));
                System.out.printf(" %d %d %d%n",tagByte.invoke(nbt,"inGround"),tagShort.invoke(nbt,"life"),tagByte.invoke(nbt,"shake"));
            }
        }
    }
}
