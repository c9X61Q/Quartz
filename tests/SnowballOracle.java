package verify;

import java.lang.reflect.Field;
import java.lang.reflect.Proxy;
import java.util.Locale;
import java.util.Random;

public final class SnowballOracle {
    private static Class<?> cls(String name) throws Exception { return Class.forName(name); }
    public static void main(String[] args) throws Exception {
        Locale.setDefault(Locale.ROOT);
        cls("kb").getMethod("c").invoke(null);
        var worldInfo = cls("adp").getConstructor(long.class,cls("adp$a"),boolean.class,boolean.class,cls("adr"));
        var worldCtor = cls("bdb").getConstructor(cls("bcy"),cls("adp"),int.class,cls("oj"),cls("nt"));
        var entity = cls("pk");
        final boolean egg=args.length>0 && args[0].equals("egg");
        final boolean bottle=args.length>0 && args[0].equals("bottle");
        var projectile = cls(egg?"wz":bottle?"xb":"wx");
        var spawn = projectile.getConstructor(cls("adm"),double.class,double.class,double.class);
        var tick = projectile.getMethod("t_");
        var velocity = projectile.getMethod("i",double.class,double.class,double.class);
        var random = entity.getDeclaredField("V");random.setAccessible(true);
        var slots = new Field[6];
        for(int i=0;i<6;++i) slots[i]=entity.getField(Character.toString('s'+i));
        for(int scenario=0;scenario<6;++scenario) {
            var info = worldInfo.newInstance(91L,cls("adp$a").getField("a").get(null),false,false,cls("adr").getField("c").get(null));
            var world = worldCtor.newInstance(null,info,0,cls("oj").getField("c").get(null),cls("nt").getConstructor().newInstance());
            var fixture = new ArrowOracle.Fixture(world);
            var effects = new int[3]; // Snowball poofs, bubble trail, initial splash.
            var listener = cls("ado");
            var receiver = Proxy.newProxyInstance(listener.getClassLoader(), new Class<?>[]{listener}, (o,m,a)->{
                if (a!=null && a.length==9 && a[0] instanceof Integer id && a[1] instanceof Boolean) {
                    if(bottle?(id==31 || id==36):id==(egg?36:31)) ++effects[0];
                    if(id==4) ++effects[1];
                    if(id==5) ++effects[2];
                }
                return null;
            });
            cls("adm").getMethod("a",listener).invoke(world,receiver);
            if(scenario==1 || scenario==4 || scenario==5) {
                for(int x=scenario==5?4:0;x<=12;++x) for(int z=4;z<=6;++z) {
                    int level=scenario==4?Math.min(x,7):0;
                    fixture.set(x,9,z,level==0?9:8,level);
                }
            }
            if(scenario==2) fixture.set(5,9,5,1,0);
            if(scenario==3) fixture.set(3,9,5,31,1);
            Object shot;
            if(scenario==0) {
                Object thrower=cls("tt").getConstructor(cls("adm")).newInstance(world);
                final float yaw=-73.4f,pitch=-13.f;
                entity.getMethod("b",double.class,double.class,double.class,float.class,float.class)
                    .invoke(thrower,1.5,9.,5.5,yaw,pitch);
                shot=projectile.getConstructor(cls("adm"),cls("pr")).newInstance(world,thrower);
                ((Random)random.get(shot)).setSeed(83);
                final float y=yaw/180.f*(float)Math.PI,p=pitch/180.f*(float)Math.PI;
                var sin=cls("ns").getMethod("a",float.class);
                var cos=cls("ns").getMethod("b",float.class);
                final float sy=(float)sin.invoke(null,y),cy=(float)cos.invoke(null,y);
                final float vertical=bottle?(pitch-20.f)/180.f*(float)Math.PI:p;
                final float sp=(float)sin.invoke(null,vertical),cp=(float)cos.invoke(null,p);
                projectile.getMethod("c",double.class,double.class,double.class,float.class,float.class)
                    .invoke(shot,(double)(-sy*cp*.4f),(double)(-sp*.4f),(double)(cy*cp*.4f),bottle?.7f:1.5f,1.f);
                System.out.printf("E %.16g%n",9.+(float)entity.getMethod("aS").invoke(thrower));
            } else {
                shot=spawn.newInstance(world,1.5,9.25,5.5);
                velocity.invoke(shot,1.2,.02,0.);
            }
            int ticks=scenario==0?16:10;
            for(int t=0;t<=ticks;++t) {
                java.util.Arrays.fill(effects,0);
                if(t>0) tick.invoke(shot);
                System.out.printf("S %d %d",scenario,t);
                for(var f:slots) System.out.printf(" %.16g",f.getDouble(shot));
                System.out.printf(" %d %d %d%n",effects[0],effects[1],effects[2]);
            }
        }
    }
}
