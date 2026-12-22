import com.mojang.authlib.GameProfile;
import java.lang.reflect.Field;
import java.util.Locale;
import java.util.UUID;

// Real yt / wq, with only spawn dispatch captured by the fixture.
public final class BowOracle {
    private static final class World extends bdb {
        wq shot;
        World() {
            super(null, new adp(91L, adp.a.a, false, false, adr.c), 0, oj.c, new nt());
        }
        @Override public boolean d(pk entity) {
            if (entity instanceof wq) shot = (wq) entity;
            return true;
        }
    }
    private static final class Player extends bex {
        Player(adm world) {
            super(world,new GameProfile(new UUID(0, 1), "BowTest"));
        }
        @Override public void a(pk entity, int count) {}
    }
    private static Field field(Class<?> cls, String key) throws Exception {
        Field field=cls.getDeclaredField(key);
        field.setAccessible(true);
        return field;
    }
    public static void main(String[] args) throws Exception {
        Locale.setDefault(Locale.ROOT);
        kb.c();
        World world=new World();
        field(adm.class,"D").setBoolean(world,false);
        Field rng=field(pk.class,"V"), punch=field(wq.class,"au"), fire=field(pk.class,"i");
        for(int scenario=0;scenario<6;++scenario) for(int ticks=0;ticks<=24;++ticks) {
            Player player=new Player(world);
            player.bA.d=scenario==3;
            float yaw=-67.5f+scenario*33, pitch=7.25f-scenario*7;
            player.b(-11.5,71,8.25,yaw,pitch);
            zx bow=new zx(zy.f,1,scenario==5?384:0);
            if(scenario==2 || scenario==4) bow.a(aci.y,1);
            if(scenario==4) {bow.a(aci.v,3);bow.a(aci.w,2);bow.a(aci.x,1);}
            player.bi.a(0,bow);
            if(scenario==0 || scenario>=4) player.bi.a(9,new zx(zy.g,2));
            world.shot=null;
            zy.f.a(bow,world,player);
            boolean drawing=player.bS();
            if(drawing) zy.f.a(bow,world,player,72000-ticks);
            wq shot=world.shot;
            zx ammo=player.bi.a(9);
            System.out.printf("B %d %d %d %d %d %d %d",scenario,ticks,drawing?1:0,shot!=null?1:0,
                    ammo==null?0:ammo.b,bow.b,bow.h());
            if(shot!=null) {
                final float y=yaw/180.f*(float)Math.PI,p=pitch/180.f*(float)Math.PI;
                // Seed the real wq aiming method after construction; the
                // constructor uses its entity's fresh, system-seeded RNG.
                float t=ticks/20.f, power=Math.min(1.f,(t*t+t*2.f)/3.f);
                ((java.util.Random)rng.get(shot)).setSeed(1729L);
                shot.c(-ns.a(y)*ns.b(p),-ns.a(p),ns.b(y)*ns.b(p),power*2.f*1.5f,1.f);
                System.out.printf(" %d %d %d %d %.12f %.12f %.12f %.12f %.12f %.12f %.12f",
                    shot.a,shot.l()?1:0,punch.getInt(shot),fire.getInt(shot),shot.j(),
                    shot.s,shot.t,shot.u,shot.v,shot.w,shot.x);
            }
            System.out.println();
        }
    }
}
