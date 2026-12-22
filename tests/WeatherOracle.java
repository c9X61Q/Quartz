package verify;

import java.lang.invoke.MethodHandles;
import java.lang.invoke.MethodType;
import java.util.Random;

// Run the original adm.p implementation on a local world fixture. The
// bdb override is intentionally empty; only this fixture calls the base
// method and uses a seeded RNG. The original signed JAR stays untouched.
public final class WeatherOracle {
    static Class<?> type(String name) throws ClassNotFoundException {return Class.forName(name);}
    public static void main(String[] args) throws Throwable {
        type("kb").getMethod("c").invoke(null);
        var adm=type("adm");
        var client=type("bdb");
        var infoClass=type("ato");
        var settings=type("adp").getConstructor(long.class,type("adp$a"),boolean.class,boolean.class,type("adr"));
        var constructor=client.getConstructor(type("bcy"),type("adp"),int.class,type("oj"),type("nt"));
        var tick=MethodHandles.privateLookupIn(client,MethodHandles.lookup())
            .findSpecial(adm,"p",MethodType.methodType(void.class),client);
        var remote=adm.getField("D");remote.setAccessible(true);
        var random=adm.getField("s");
        var rain=adm.getMethod("j",float.class);
        var thunder=adm.getMethod("h",float.class);
        var light=adm.getMethod("a",float.class);
        var clearTime=infoClass.getMethod("i",int.class);
        var rainTime=infoClass.getMethod("g",int.class);
        var thunderTime=infoClass.getMethod("f",int.class);
        var raining=infoClass.getMethod("b",boolean.class);
        var thundering=infoClass.getMethod("a",boolean.class);
        for(int seed=0;seed<4;++seed) {
            var g=settings.newInstance((long)seed,type("adp$a").getField("a").get(null),
                false,false,type("adr").getField("c").get(null));
            Object world=constructor.newInstance(null,g,0,type("oj").getField("c").get(null),type("nt").getConstructor().newInstance());
            remote.set(world,false);
            ((Random)random.get(world)).setSeed(seed);
            Object info=adm.getMethod("P").invoke(world);
            for(int i=0;i<1600;++i) {
                int mode=-1,seconds=0;
                if(i==10) {mode=1;seconds=9;}
                if(i==243) {mode=2;seconds=20;}
                if(i==386) {mode=0;seconds=6;}
                if(i==520) {mode=2;seconds=2;}
                if(i==1100) {mode=1;seconds=1;}
                if(mode>=0) {
                    clearTime.invoke(info,mode==0?20*seconds:0);
                    rainTime.invoke(info,mode==0?0:20*seconds);
                    thunderTime.invoke(info,mode==0?0:20*seconds);
                    raining.invoke(info,mode!=0);
                    thundering.invoke(info,mode==2);
                }
                tick.invoke(world);
                System.out.printf("T %d %d %d %d %d %b %b %d %d %d%n",seed,i,
                    infoClass.getMethod("A").invoke(info),infoClass.getMethod("q").invoke(info),infoClass.getMethod("o").invoke(info),
                    infoClass.getMethod("p").invoke(info),infoClass.getMethod("n").invoke(info),
                    Float.floatToRawIntBits((float)rain.invoke(world,1.f)),
                    Float.floatToRawIntBits((float)thunder.invoke(world,.375f)),light.invoke(world,1.f));
            }
        }
        var ady=type("ady");
        Object[] biomes=(Object[])ady.getMethod("n").invoke(null);
        var pos=type("cj").getConstructor(int.class,int.class,int.class);
        for(int id=0;id<biomes.length;++id) {
            Object biome=biomes[id];
            if(biome==null) continue;
            for(int y:new int[]{4,64,92,143,255}) for(int x:new int[]{-417,2,190})
                System.out.printf("B %d %d %d %b %b %b%n",id,x,y,
                    ady.getMethod("e").invoke(biome),ady.getMethod("d").invoke(biome),
                    (float)ady.getMethod("a",type("cj")).invoke(biome,pos.newInstance(x,y,117))>=.15f);
        }
        var block=type("afh").getMethod("c",int.class);
        for(int id:new int[]{0,1,9,10,18,20,31,37,44,51,78,85,106,111,140,147,148}) {
            var material=type("afh").getMethod("t").invoke(block.invoke(null,id));
            System.out.printf("H %d %b%n",id,
                (boolean)type("arm").getMethod("c").invoke(material) || (boolean)type("arm").getMethod("d").invoke(material));
        }
        var g=settings.newInstance(0L,type("adp$a").getField("a").get(null),false,false,type("adr").getField("c").get(null));
        var world=constructor.newInstance(null,g,0,type("oj").getField("c").get(null),type("nt").getConstructor().newInstance());
        var cj=type("cj");var afh=type("afh");var alz=type("alz");var ads=type("ads");
        client.getMethod("b",int.class,int.class,boolean.class).invoke(world,0,0,true);
        var chunk=adm.getMethod("f",cj).invoke(world,pos.newInstance(8,80,8));
        var biomesInChunk=(byte[])type("amy").getMethod("k").invoke(chunk);
        var set=type("amy").getMethod("a",cj,alz);
        var meta=afh.getMethod("a",int.class);
        var setLight=type("amy").getMethod("a",ads,cj,int.class);
        var sky=ads.getField("a").get(null);var blockLight=ads.getField("b").get(null);
        var target=pos.newInstance(8,80,8);var below=pos.newInstance(8,79,8);
        var sides=new Object[]{pos.newInstance(7,80,8),pos.newInstance(9,80,8),pos.newInstance(8,80,7),pos.newInstance(8,80,9)};
        var air=meta.invoke(block.invoke(null,0),0);
        var flowing=meta.invoke(block.invoke(null,8),1);
        var freeze=adm.getMethod("e",cj,boolean.class);var snow=adm.getMethod("f",cj,boolean.class);
        var snowLayer=block.invoke(null,78);
        var supports=afh.getMethod("d",adm,cj);
        for(int id=0;id<=197;++id) {
            var support=block.invoke(null,id);
            var material=afh.getMethod("t").invoke(support);
            var arm=type("arm");
            boolean stops=(boolean)arm.getMethod("c").invoke(material) || (boolean)arm.getMethod("d").invoke(material);
            for(int state=0;state<(id==78?8:1);++state) {
                set.invoke(chunk,below,meta.invoke(support,state));
                System.out.printf("V %d %d %b %b%n",id,state,supports.invoke(snowLayer,world,target),stops);
            }
        }
        for(int biome:new int[]{1,12,13,30}) {
            java.util.Arrays.fill(biomesInChunk,(byte)biome);
            for(int id:new int[]{0,8,9,10}) for(int level:new int[]{0,1,8}) {
                if(id==0 && level!=0) continue;
                set.invoke(chunk,target,meta.invoke(block.invoke(null,id),level));
                for(int border=0;border<2;++border) {
                    for(int side=0;side<sides.length;++side)
                        set.invoke(chunk,sides[side],border==1 && side==0?air:flowing);
                    for(int value:new int[]{0,8,9,10,11,12}) {
                        setLight.invoke(chunk,sky,target,15);
                        setLight.invoke(chunk,blockLight,target,value);
                        System.out.printf("F %d %d %d %d %d %b %b%n",biome,id,level,border,value,
                            freeze.invoke(world,target,true),freeze.invoke(world,target,false));
                    }
                }
            }
            for(Object side:sides) set.invoke(chunk,side,air);
            for(int id:new int[]{0,1,18,20,44,46,52,54,61,78,79,80,81,85,118,140,174}) {
                for(int level=0;level<(id==78?8:1);++level) {
                    set.invoke(chunk,below,meta.invoke(block.invoke(null,id),level));
                    for(int occupied=0;occupied<2;++occupied) {
                        set.invoke(chunk,target,occupied==0?air:meta.invoke(block.invoke(null,31),1));
                        for(int value:new int[]{0,9,10,12}) {
                            setLight.invoke(chunk,sky,target,15);
                            setLight.invoke(chunk,blockLight,target,value);
                            System.out.printf("S %d %d %d %d %d %b%n",biome,id,level,occupied,value,
                                snow.invoke(world,target,true));
                        }
                    }
                }
            }
        }
        for(int id:new int[]{78,79,80}) {
            var frozen=block.invoke(null,id);
            var frozenState=meta.invoke(frozen,0);
            for(int value=0;value<=15;++value) {
                set.invoke(chunk,below,meta.invoke(block.invoke(null,1),0));
                set.invoke(chunk,target,frozenState);
                setLight.invoke(chunk,sky,target,15);
                setLight.invoke(chunk,blockLight,target,value);
                afh.getMethod("b",adm,cj,alz,Random.class).invoke(frozen,world,target,frozenState,new Random(0));
                var result=adm.getMethod("p",cj).invoke(world,target);
                var resultBlock=alz.getMethod("c").invoke(result);
                int after=(int)afh.getMethod("a",afh).invoke(null,resultBlock);
                int drops=after!=id?(int)afh.getMethod("a",Random.class).invoke(frozen,new Random(0)):0;
                System.out.printf("M %d %d %d %d%n",id,value,after,drops);
            }
        }
    }
}
