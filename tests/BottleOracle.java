import java.util.ArrayList;
import java.util.Locale;
import java.util.Random;

public final class BottleOracle {
    private static java.lang.reflect.Field entityRandom;
    private static long launchSeed;
    static final class Bottle extends xb {
        Bottle(adm world,pr from) {super(world,from);}
        Bottle(adm world,double x,double y,double z) {super(world,x,y,z);}
        @Override public void c(double x,double y,double z,float speed,float scatter) {
            try {
                ((Random)entityRandom.get(this)).setSeed(launchSeed);
            } catch (ReflectiveOperationException failure) {
                throw new AssertionError(failure);
            }
            super.c(x,y,z,speed,scatter);
        }
        void hit(auh hit) {super.a(hit);}
    }
    static final class Target extends tt {
        boolean attacked;
        Target(adm world) {super(world);}
        @Override public boolean a(ow source,float damage) {
            attacked=true;
            return super.a(source,damage);
        }
    }
    static final class World extends bdb {
        final ArrayList<pp> orbs=new ArrayList<>();
        int event,meta;
        cj cell=cj.a;
        World() {super(null,new adp(91L,adp.a.a,false,false,adr.c),0,oj.c,new nt());}
        @Override public boolean d(pk entity) {
            if(!(entity instanceof pp)) throw new AssertionError(entity);
            orbs.add((pp)entity);
            return true;
        }
        @Override public void b(int event,cj at,int meta) {
            if(this.event!=0 || !orbs.isEmpty()) throw new AssertionError("wrong smash order");
            this.event=event;cell=at;this.meta=meta;
        }
    }
    public static void main(String[] args) throws Exception {
        Locale.setDefault(Locale.ROOT);
        kb.c();
        var worldFlag=adm.class.getDeclaredField("D");
        worldFlag.setAccessible(true);
        entityRandom=pk.class.getDeclaredField("V");
        entityRandom.setAccessible(true);
        World world=new World();
        Target target=new Target(world);
        if(zw.b(zy.bK)!=384 || new zx(zy.bK).c()!=64 || !zy.bK.f(new zx(zy.bK)))
            throw new AssertionError("item definition");
        for (float yaw:new float[]{0,-73.4f,90.5f,180}) for (float pitch:new float[]{-90,-55,-13,0,36,89.9f,90}) {
            launchSeed=launchSeed*3+5;
            target.b(-2.5,9.,5.5,yaw,pitch);
            Bottle bottle=new Bottle(world,target);
            System.out.printf("L %.9g %.9g %d %.17g %.17g %.17g %.17g %.17g %.17g %.17g%n",
                yaw,pitch,launchSeed,9.+target.aS(),bottle.s,bottle.t,bottle.u,bottle.v,bottle.w,bottle.x);
        }
        for(int side=0;side<2;++side) {
            worldFlag.setBoolean(world,side==1);
            for(int i=0;i<512;++i) {
                final long seed=i*14731L;
                world.event=world.meta=0;world.cell=cj.a;world.orbs.clear();
                world.s.setSeed(seed);
                final double x=-1.125,y=9.25,z=-5.01;
                Bottle bottle=new Bottle(world,x,y,z);
                bottle.hit(i%2==0?new auh(new aui(-.9,8.999,-5.),cq.b,new cj(-1,8,-5)):new auh(target));
                if(target.attacked) throw new AssertionError("bottles do not try damage");
                System.out.printf("H %d %d %d %d %d %d %d %d",side,seed,bottle.I?1:0,
                    world.event,world.meta,world.cell.n(),world.cell.o(),world.cell.p());
                for(pp orb:world.orbs) {
                    if(orb.s!=x || orb.t!=y || orb.u!=z || orb.v<-.2f || orb.v>.2f ||
                       orb.w<0 || orb.w>.4f || orb.x<-.2f || orb.x>.2f) throw new AssertionError("orb birth");
                    System.out.printf(" %d",orb.j());
                }
                System.out.println();
            }
        }
    }
}
