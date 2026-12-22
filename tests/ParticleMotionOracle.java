package verify;

import com.mojang.authlib.GameProfile;
import java.lang.reflect.Field;
import java.lang.reflect.Proxy;
import java.net.URL;
import java.net.URLClassLoader;
import java.nio.file.Path;
import java.util.ArrayList;
import java.util.List;
import java.util.Locale;
import java.util.Map;
import java.util.Random;
import java.util.UUID;

public final class ParticleMotionOracle {
    private static Class<?> type(String name) throws Exception { return Class.forName(name); }
    private static Field field(Class<?> owner, String name) throws Exception {
        var field=owner.getDeclaredField(name);
        field.setAccessible(true);
        return field;
    }

    @SuppressWarnings("unchecked")
    public static void main(String[] args) throws Exception {
        Locale.setDefault(Locale.ROOT);
        type("kb").getMethod("c").invoke(null);
        var adm=type("adm");
        var gen=type("adr");
        var mode=type("adp$a");
        var info=type("adp").getConstructor(long.class,mode,boolean.class,boolean.class,gen)
            .newInstance(48L,mode.getField("a").get(null),false,false,gen.getField("c").get(null));
        var world=type("bdb").getConstructor(type("bcy"),type("adp"),int.class,type("oj"),type("nt"))
            .newInstance(null,info,0,type("oj").getField("c").get(null),type("nt").getConstructor().newInstance());
        var fixture=new ArrowOracle.Fixture(world);
        for(int x=0;x<10;++x) for(int z=0;z<10;++z) fixture.set(x,8,z,1,0);
        var effects=type("bec").getConstructor(adm,type("bmj")).newInstance(world,null);
        var factories=(Map<Integer,?>)field(type("bec"),"g").get(effects);
        var create=type("bed").getMethod("a",int.class,adm,double.class,double.class,double.class,
                                       double.class,double.class,double.class,int[].class);
        var pk=type("pk");
        var move=pk.getMethod("b",double.class,double.class,double.class);
        var tick=pk.getMethod("t_");
        var beb=type("beb");
        var life=field(beb,"g");
        var age=field(beb,"f");
        var dead=field(pk,"I");
        var noclip=field(pk,"T");
        Field[] axes=new Field[6];
        for(int i=0;i<6;++i) axes[i]=field(pk,Character.toString('s'+i));
        var frameColumn=field(beb,"b");
        var frameRow=field(beb,"c");
        Field[] colors={field(beb,"ar"),field(beb,"as"),field(beb,"at")};
        var players=(List<Object>)field(adm,"j").get(world);
        var fixtures=new URLClassLoader(new URL[]{Path.of(System.getProperty("experience.fixture")).toUri().toURL()});
        var player=fixtures.loadClass("ExperiencePlayerFixture").getConstructor(adm,GameProfile.class)
            .newInstance(world,new GameProfile(new UUID(0,51),"ParticleFixture"));
        var footprintCtor=type("bds").getDeclaredConstructor(type("bmj"),adm,double.class,double.class,double.class);
        footprintCtor.setAccessible(true);
        if(factories.size()!=41 || factories.containsKey(40)) throw new AssertionError("Unexpected vanilla registry");
        for(int id:new java.util.TreeSet<>(factories.keySet())) System.out.printf("R %d%n",id);
        for(int id:new int[]{8,20,21,22,23,24,25,28,29,32,34,35}) {
            if(id==35) continue; // bdj needs Minecraft's baked item atlas.
            for(int scenario=0;scenario<3;++scenario) {
                boolean arc=id==24 || id==25;
                boolean footprint=id==28;
                if(((arc || footprint) && scenario==1) || (scenario==2 && id!=29)) continue;
                players.clear();
                if(scenario==2) {
                    move.invoke(player,4.,9.,4.);
                    field(pk,"w").setDouble(player,.065);
                    players.add(player);
                }
                double x=4.,y=scenario==1?9.075:10.,z=4.;
                double vx=id==23?.625:.21,vy=id==23?0.:.14,vz=id==23?0.:-.42;
                Object p=footprint
                    ? footprintCtor.newInstance(null,world,x,y,z)
                    : create.invoke(factories.get(id),id,world,x,y,z,vx,vy,vz,new int[0]);
                if(scenario==1) {
                    move.invoke(p,x,y,z);
                    axes[3].setDouble(p,.23);
                    axes[4].setDouble(p,-.12);
                    axes[5].setDouble(p,-.2);
                }
                int lifetime=footprint?field(type("bds"),"aA").getInt(p):life.getInt(p);
                System.out.printf("S %d %d %.17g %.17g %.17g %.17g %.17g %.17g %d %b %.9g",
                                  id,scenario,x,y,z,vx,vy,vz,lifetime,noclip.getBoolean(p),field(beb,"h").getFloat(p)*.1f);
                for(var color:colors) System.out.printf(" %.9g",color.getFloat(p));
                System.out.println();
                for(int step=0;step<=lifetime+1;++step) {
                    if(step>0) tick.invoke(p);
                    int frame=frameColumn.getInt(p)+16*frameRow.getInt(p);
                    int elapsed=id==8 || id==21 || id==22?lifetime-life.getInt(p):age.getInt(p);
                    System.out.printf("T %d %d %b %d",step,elapsed,dead.getBoolean(p),frame);
                    for(var axis:axes) System.out.printf(" %.17g",axis.getDouble(p));
                    System.out.println();
                    if(dead.getBoolean(p)) break;
                }
            }
        }
        // Direct constructor avoids starting the client singleton, which the
        // bdq.d factory touches only to get its ParticleManager.
        var spark=type("bdq$b");
        var sparkCtor=spark.getDeclaredConstructor(adm,double.class,double.class,double.class,double.class,
                                                   double.class,double.class,type("bec"));
        sparkCtor.setAccessible(true);
        var fade=field(beb,"au");
        for(int scenario=0;scenario<3;++scenario) {
            double x=4.,y=scenario==0?10.:9.075,z=4.;
            double vx=.17,vy=scenario==2?-.25:.23,vz=-.15;
            Object p=sparkCtor.newInstance(world,x,y,z,vx,vy,vz,effects);
            fade.setFloat(p,.99f); // Skip the renderer's list migration on initial alpha assignment.
            spark.getMethod("a",int.class).invoke(p,0xff2200);
            spark.getMethod("b",int.class).invoke(p,0x00ff88);
            if(scenario==2) move.invoke(p,x,y,z);
            final int lifetime=life.getInt(p);
            System.out.printf("F %d %.17g %.17g %.17g %.17g %.17g %.17g %d%n",scenario,x,y,z,vx,vy,vz,lifetime);
            for(int step=0;step<=lifetime+1;++step) {
                if(step>0) tick.invoke(p);
                System.out.printf("T %d %d %b %d",step,age.getInt(p),dead.getBoolean(p),
                                  frameColumn.getInt(p)+16*frameRow.getInt(p));
                for(var axis:axes) System.out.printf(" %.17g",axis.getDouble(p));
                System.out.printf(" %.9g",fade.getFloat(p));
                for(var color:colors) System.out.printf(" %.9g",color.getFloat(p));
                System.out.println();
                if(dead.getBoolean(p)) break;
            }
        }
        // bdq.c's private pattern functions spawn original particles into
        // bec. Their velocities can be compared with a controlled RNG stream.
        var starter=type("bdq$c");
        var construct=starter.getConstructor(adm,double.class,double.class,double.class,double.class,
                                             double.class,double.class,type("bec"),type("dn"));
        var group=field(type("bec"),"c");
        var ball=starter.getDeclaredMethod("a",double.class,int.class,int[].class,int[].class,boolean.class,boolean.class);
        var burst=starter.getDeclaredMethod("a",int[].class,int[].class,boolean.class,boolean.class);
        ball.setAccessible(true);burst.setAccessible(true);
        var onlyColor=new int[]{0xabcdef};
        var noFade=new int[0];
        final long patternSeed=8887L;
        // Supply the singleton fields used by beb's alpha-list bookkeeping
        // without starting LWJGL or patching the client JAR.
        var client=type("ave");
        var unsafe=field(type("sun.misc.Unsafe"),"theUnsafe").get(null);
        Object instance=unsafe.getClass().getMethod("allocateInstance",Class.class).invoke(unsafe,client);
        field(client,"S").set(null,instance);
        for(int shape:new int[]{0,1,4}) {
            var manager=type("bec").getConstructor(adm,type("bmj")).newInstance(world,null);
            field(client,"j").set(instance,manager);
            Object p=construct.newInstance(world,4.,10.,4.,.11,.23,-.17,manager,null);
            field(pk,"V").set(p,new Random(patternSeed));
            if(shape==4) burst.invoke(p,onlyColor,noFade,false,false);
            else ball.invoke(p,shape==1?.5:.25,shape==1?4:2,onlyColor,noFade,false,false);
            List<Object> samples=((List<Object>[][])group.get(manager))[0][0];
            System.out.printf("P %d %d %d%n",shape,patternSeed,samples.size());
            for(var sample:samples)
                System.out.printf("%.17g %.17g %.17g%n",axes[3].getDouble(sample),axes[4].getDouble(sample),axes[5].getDouble(sample));
        }
        field(client,"S").set(null,null);
        Object apparition=create.invoke(factories.get(41),41,world,4.,10.,4.,.11,.23,-.17,new int[0]);
        System.out.printf("G %d%n",life.getInt(apparition));
        for(int step=0;step<=31;++step) {
            if(step>0) tick.invoke(apparition);
            System.out.printf("T %d %d %b %d",step,age.getInt(apparition),dead.getBoolean(apparition),0);
            for(var axis:axes) System.out.printf(" %.17g",axis.getDouble(apparition));
            System.out.println();
        }
        // The actual aib display tick is independent of the renderer. Drive
        // it with identical JavaRandom seeds and compare the emitted fields.
        var listener=type("ado");
        var emitted=new ArrayList<Object[]>();
        Object probe=Proxy.newProxyInstance(listener.getClassLoader(),new Class<?>[]{listener},(object,method,parameters)->{
            if(parameters!=null && parameters.length==9 && parameters[0] instanceof Integer &&
               parameters[1] instanceof Boolean) emitted.add(parameters);
            return null;
        });
        ((List<Object>)field(adm,"u").get(world)).add(probe);
        Object cell=fixture.cell.newInstance(4,8,4);
        var display=type("afh").getMethod("c",adm,type("cj"),type("alz"),Random.class);
        for(int id:new int[]{110,75,76,93,94}) {
            Object block=fixture.block.invoke(null,id);
            for(int m=id==75 || id==76?1:0;m<(id==110?1:id<90?6:16);++m) {
                Object state=fixture.variant.invoke(block,m);
                for(int seed=0;seed<(id==110?256:16);++seed) {
                    emitted.clear();
                    display.invoke(block,world,cell,state,new Random(seed*181L));
                    if(id==110) System.out.printf("M %d %d",seed,emitted.size());
                    else System.out.printf("D %d %d %d %d",id,m,seed,emitted.size());
                    for(var p:emitted) {
                        System.out.printf(" %d",p[0]);
                        for(int i=2;i<8;++i) System.out.printf(" %.17g",p[i]);
                    }
                    System.out.println();
                }
            }
        }
    }
}
