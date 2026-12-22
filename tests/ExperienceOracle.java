package verify;

import com.mojang.authlib.GameProfile;
import java.util.Locale;
import java.util.List;
import java.util.Random;
import java.util.UUID;
import java.net.URL;
import java.net.URLClassLoader;
import java.nio.file.Path;

public final class ExperienceOracle {
    @SuppressWarnings("unchecked")
    public static void main(String[] args) throws Exception {
        Locale.setDefault(Locale.ROOT);
        ItemDropOracle.type("kb").getMethod("c").invoke(null);
        var adm=ItemDropOracle.type("adm");var pk=ItemDropOracle.type("pk");
        var wn=ItemDropOracle.type("wn");var pp=ItemDropOracle.type("pp");
        var type=ItemDropOracle.type("adp$a");var gen=ItemDropOracle.type("adr");
        var dp=ItemDropOracle.type("adp");var nt=ItemDropOracle.type("nt");var oj=ItemDropOracle.type("oj");
        var info=dp.getConstructor(long.class,type,boolean.class,boolean.class,gen)
            .newInstance(42L,type.getField("a").get(null),false,false,gen.getField("c").get(null));
        var world=ItemDropOracle.type("bdb").getConstructor(ItemDropOracle.type("bcy"),dp,int.class,oj,nt)
            .newInstance(null,info,0,oj.getField("c").get(null),nt.getConstructor().newInstance());
        var fixture=new ArrowOracle.Fixture(world);
        ItemDropOracle.field(adm,"D").set(world,false);
        var fixtures=new URLClassLoader(new URL[]{Path.of(System.getProperty("experience.fixture")).toUri().toURL()});
        var player=fixtures.loadClass("ExperiencePlayerFixture").getConstructor(adm,GameProfile.class)
            .newInstance(world,new GameProfile(new UUID(0,52),"ExperienceFixture"));
        var players=(List<Object>)ItemDropOracle.field(adm,"j").get(world);
        var tick=pp.getMethod("t_");
        var id=pk.getMethod("d",int.class);
        var axis=new java.lang.reflect.Field[6];
        for(int i=0;i<6;++i) axis[i]=ItemDropOracle.field(pk,Character.toString('s'+i));
        var age=ItemDropOracle.field(pp,"b");var frame=ItemDropOracle.field(pp,"a");
        var delay=ItemDropOracle.field(pp,"c");var health=ItemDropOracle.field(pp,"d");
        var landed=ItemDropOracle.field(pk,"C");var dead=ItemDropOracle.field(pk,"I");
        var ctor=pp.getConstructor(adm,double.class,double.class,double.class,int.class);
        for(int scenario=0;scenario<8;++scenario) {
            for(int x=-12;x<=12;++x) for(int z=-6;z<=6;++z) {
                fixture.set(x,8,z,scenario==1?79:1,0);
                for(int y=9;y<=12;++y) fixture.set(x,y,z,0,0);
            }
            if(scenario==2) fixture.set(-2,9,0,44,0);
            if(scenario==3) for(int x=-8;x<=0;++x) for(int z=-3;z<=3;++z)
                fixture.set(x,9,z,8,Math.min(x+8,7));
            players.clear();
            if(scenario==4 || scenario==5) {
                pk.getMethod("b",double.class,double.class,double.class).invoke(player,-.5,9.,.5);
                players.add(player);
                player.getClass().getField("spectator").set(player,scenario==5);
            }
            if(scenario==7) fixture.set(-4,9,0,10,0);
            var orb=ctor.newInstance(world,-3.75,scenario==3||scenario==7?9.:10.5,.5,7);
            id.invoke(orb,33);
            ((Random)ItemDropOracle.field(pk,"V").get(orb)).setSeed(83L);
            pk.getMethod("b",boolean.class).invoke(orb,true);
            pk.getMethod("i",double.class,double.class,double.class).invoke(orb,scenario<3?.22:0.,0.,0.);
            age.set(orb,scenario==6?5998:0);delay.set(orb,10);
            int duration=scenario==6?2:scenario==7?1:24;
            for(int step=0;step<=duration;++step) {
                if(step>0) {ItemDropOracle.field(pk,"W").set(orb,step);tick.invoke(orb);}
                System.out.printf("O %d %d",scenario,step);
                for(var a:axis) System.out.printf(" %.17g",a.getDouble(orb));
                System.out.printf(" %d %d %d %d %b %b%n",age.getInt(orb),frame.getInt(orb),delay.getInt(orb),
                    health.getInt(orb),landed.getBoolean(orb),dead.getBoolean(orb));
            }
        }
        var grant=wn.getMethod("u",int.class);
        var needed=wn.getMethod("ck");
        var deathReward=wn.getDeclaredMethod("b",wn);deathReward.setAccessible(true);
        for(int points:new int[]{0,1,6,9,17,3,41,99,291,53,617,1490,2477}) {
            grant.invoke(player,points);
            System.out.printf("P %d %d %d %.9g %d %d%n",points,ItemDropOracle.field(wn,"bB").getInt(player),
                ItemDropOracle.field(wn,"bC").getInt(player),ItemDropOracle.field(wn,"bD").getFloat(player),
                needed.invoke(player),deathReward.invoke(player,player));
        }
        var pickup=pp.getMethod("d",wn);
        var cooldown=ItemDropOracle.field(wn,"bp");
        var totalXp=ItemDropOracle.field(wn,"bC");
        int baseline=totalXp.getInt(player);
        player.getClass().getField("spectator").set(player,false);
        for(int step=0;step<4;++step) {
            var incoming=ctor.newInstance(world,0.,9.,0.,3);
            if(step==0) delay.set(incoming,1);
            if(step==3) cooldown.set(player,0);
            pickup.invoke(incoming,player);
            System.out.printf("C %d %d %d %b%n",step,totalXp.getInt(player)-baseline,cooldown.getInt(player),dead.getBoolean(incoming));
        }
        var split=pp.getMethod("a",int.class);var index=pp.getMethod("l");
        for(int value:new int[]{1,2,3,6,7,16,17,36,37,72,73,148,149,306,307,616,617,1236,1237,2476,2477,32767})
            System.out.printf("D %d %d %d%n",value,split.invoke(null,value),index.invoke(ctor.newInstance(world,0.,9.,0.,value)));
        var entities=(List<Object>)ItemDropOracle.field(adm,"f").get(world);
        var af=ItemDropOracle.type("afh");var state=ItemDropOracle.type("alz");
        var cell=ItemDropOracle.type("cj");var nbt=ItemDropOracle.type("dn");
        var block=af.getMethod("c",int.class);var getState=af.getMethod("Q");
        var drop=af.getMethod("a",adm,cell,state,float.class,int.class);
        var value=pp.getMethod("j");
        for(int blockId:new int[]{14,15,16,21,52,56,73}) {
            var b=block.invoke(null,blockId);
            var rng=(Random)ItemDropOracle.field(adm,"s").get(world);
            for(int sample=0;sample<32;++sample) {
                rng.setSeed(sample*8317L);
                entities.clear();
                drop.invoke(b,world,fixture.cell.newInstance(0,9,0),getState.invoke(b),1.f,0);
                int total=0;
                for(var e:entities) if(pp.isInstance(e)) total+=(int)value.invoke(e);
                System.out.printf("M %d %d%n",blockId,total);
            }
        }
        var zx=ItemDropOracle.type("zx");var zw=ItemDropOracle.type("zw");
        var stack=zx.getConstructor(zw,int.class,int.class);
        var item=zw.getMethod("b",int.class);
        var recipes=ItemDropOracle.type("abo");
        var registry=recipes.getMethod("a").invoke(null);
        var rate=recipes.getMethod("b",zx);
        // Every supported output of src/furnace.hpp.
        for(int[] data:new int[][]{{1,0},{20,0},{172,0},{263,0},{263,1},{264,0},{265,0},{266,0},
                                   {320,0},{331,0},{336,0},{351,2},{351,4},{364,0},{366,0},{412,0},{424,0}})
            System.out.printf("F %d %d %.8g%n",data[0],data[1],rate.invoke(registry,stack.newInstance(item.invoke(null,data[0]),1,data[1])));
        // The 1.8.9 loader constructs a smaller orb and restores only these
        // three subclass fields, so gravity starts with a fresh color phase.
        var tag=nbt.getConstructor().newInstance();
        var save=pp.getMethod("b",nbt);var load=pp.getMethod("a",nbt);
        var original=ctor.newInstance(world,0.,9.,0.,17);
        age.set(original,429);health.set(original,3);frame.set(original,23);delay.set(original,10);
        save.invoke(original,tag);
        var loaded=pp.getConstructor(adm).newInstance(world);
        load.invoke(loaded,tag);
        System.out.printf("S %d %d %d %d %d%n",value.invoke(loaded),age.getInt(loaded),health.getInt(loaded),
            frame.getInt(loaded),delay.getInt(loaded));
    }
}
