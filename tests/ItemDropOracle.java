package verify;

import com.mojang.authlib.GameProfile;
import java.lang.reflect.Field;
import java.util.Locale;
import java.util.Random;
import java.util.UUID;

// Use the obfuscated classes in the installed, unmodified 1.8.9 client JAR.
public final class ItemDropOracle {
    static Class<?> type(String n) throws Exception {return Class.forName(n);}
    static Field field(Class<?> c,String n) throws Exception {
        var f=c.getDeclaredField(n);f.setAccessible(true);return f;
    }
    public static void main(String[] args) throws Exception {
        Locale.setDefault(Locale.ROOT);
        type("kb").getMethod("c").invoke(null);
        var worldType=type("adm");var pk=type("pk");var uz=type("uz");var zx=type("zx");var wm=type("wm");
        var settings=type("adp").getConstructor(long.class,type("adp$a"),boolean.class,boolean.class,type("adr"));
        var worldCtor=type("bdb").getConstructor(type("bcy"),type("adp"),int.class,type("oj"),type("nt"));
        var info=settings.newInstance(42L,type("adp$a").getField("a").get(null),false,false,type("adr").getField("c").get(null));
        var world=worldCtor.newInstance(null,info,0,type("oj").getField("c").get(null),type("nt").getConstructor().newInstance());
        var fixture=new ArrowOracle.Fixture(world);
        field(worldType,"D").set(world,false);
        var ctor=uz.getConstructor(worldType,double.class,double.class,double.class,zx);
        var item=type("zw").getMethod("b",int.class);
        var stack=zx.getConstructor(type("zw"),int.class,int.class);
        var stone=type("zw").getMethod("a",type("afh")).invoke(null,type("afh").getMethod("c",int.class).invoke(null,1));
        var getVelocity=pk.getMethod("i",double.class,double.class,double.class);
        var step=uz.getMethod("t_");
        var setDelay=uz.getMethod("a",int.class);
        var health=field(uz,"e");var age=field(uz,"c");var delay=field(uz,"d");
        var silent=pk.getMethod("b",boolean.class);
        var axes=new Field[6];
        for(int i=0;i<axes.length;++i) axes[i]=field(pk,Character.toString('s'+i));
        for(int scenario=0;scenario<8;++scenario) {
            for(int x=-12;x<=12;++x) for(int z=-5;z<=5;++z) {
                fixture.set(x,8,z,scenario==1?79:1,0);
                for(int y=9;y<=12;++y) fixture.set(x,y,z,0,0);
            }
            if(scenario==2) fixture.set(-2,9,0,44,0);
            if(scenario==3) for(int x=-8;x<=0;++x) for(int z=-3;z<=3;++z) fixture.set(x,9,z,8,Math.min(x+8,7));
            if(scenario==4) fixture.set(-4,9,0,1,0);
            if(scenario==6) fixture.set(-4,9,0,81,0);
            if(scenario==7) fixture.set(-4,9,0,10,0);
            double x=scenario==4||scenario==7?-3.5:scenario==6?-4.04:-3.75;
            double y=scenario==3||scenario>=6?9.0:scenario==4?9.125:10.5;
            var drop=ctor.newInstance(world,x,y,.5,stack.newInstance(stone,1,0));
            ((Random)field(pk,"V").get(drop)).setSeed(83L);
            silent.invoke(drop,true);
            if(scenario==5) age.set(drop,5998);
            setDelay.invoke(drop,scenario==5?32767:10);
            getVelocity.invoke(drop,scenario>=3?0.:.22,0.,0.);
            int duration=scenario==7?1:scenario==5?2:scenario==6?5:24;
            for(int tick=0;tick<=duration;++tick) {
                if(tick>0) {
                    field(pk,"W").set(drop,tick); // adm.a increments ticksExisted before calling uz.t_
                    step.invoke(drop);
                }
                System.out.printf("D %d %d",scenario,tick);
                for(var axis:axes) System.out.printf(" %.17g",axis.getDouble(drop));
                System.out.printf(" %d %d %d %b %b %b%n",age.getInt(drop),delay.getInt(drop),health.getInt(drop),
                    field(pk,"C").getBoolean(drop),field(pk,"Y").getBoolean(drop),field(pk,"I").getBoolean(drop));
            }
        }
        var combine=uz.getDeclaredMethod("a",uz);combine.setAccessible(true);
        var readStack=uz.getMethod("l");var count=field(zx,"b");
        for(int[] row:new int[][]{{8,12,54,72,3,10},{8,8,54,72,3,10},{12,8,72,54,10,3},
                {32,33,1,1,0,0},{5,9,1,1,32767,0},{5,9,-32768,1,0,0}}) {
            var a=ctor.newInstance(world,.5,10.,.5,stack.newInstance(stone,row[0],0));
            var b=ctor.newInstance(world,.7,10.,.5,stack.newInstance(stone,row[1],0));
            age.set(a,row[2]);age.set(b,row[3]);setDelay.invoke(a,row[4]);setDelay.invoke(b,row[5]);
            var ok=combine.invoke(a,b);
            System.out.printf("M %d %d %d %d %d %d %b",row[0],row[1],row[2],row[3],row[4],row[5],ok);
            for(var e:new Object[]{a,b})
                System.out.printf(" %d %d %d",field(pk,"I").getBoolean(e)?0:count.getInt(readStack.invoke(e)),
                                  age.getInt(e),delay.getInt(e));
            System.out.println();
        }
        var profile=new GameProfile(new UUID(0,1),"PickupFixture");
        var player=type("bex").getConstructor(worldType,GameProfile.class).newInstance(world,profile);
        var inventory=field(type("wn"),"bi").get(player);
        var flags=field(type("wn"),"bA").get(player);
        var main=(Object[])field(wm,"a").get(inventory);
        var give=wm.getMethod("a",zx);
        for(int i=0;i<5;++i) {
            var unstackable=item.invoke(null,257);
            for(int slot=0;slot<36;++slot) main[slot]=i==0?null:stack.newInstance(unstackable,1,0);
            if(i<=2) main[2]=stack.newInstance(stone,62,0);
            if(i==0) main[8]=stack.newInstance(stone,63,0);
            field(wm,"c").set(inventory,8);
            field(type("wl"),"d").set(flags,i>=2);
            var incoming=stack.newInstance(stone,5,0);
            var transferred=give.invoke(inventory,incoming);
            System.out.printf("I %d %b %d",i,transferred,count.getInt(incoming));
            for(int slot:new int[]{0,2,8}) System.out.printf(" %d",main[slot]==null?0:count.getInt(main[slot]));
            System.out.println();
        }
    }
}
