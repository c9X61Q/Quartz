import java.util.ArrayList;
import java.util.List;
import java.util.Locale;
import java.util.Random;

// Use the registry behavior, real tile inventory and World callbacks in the
// client JAR. Only the event sink and construction-time RNG are controlled.
public final class DispenserOracle {
    static final class Fixture extends bdb {
        pk spawned;
        final List<Integer> events=new ArrayList<>();
        Fixture() {super(null,new adp(91L,adp.a.a,false,false,adr.c),0,oj.c,new nt());}
        @Override public boolean d(pk entity) {spawned=entity;return true;}
        @Override public void b(int event,cj pos,int data) {events.add(event);events.add(data);}
    }
    public static void main(String[] args) throws Exception {
        Locale.setDefault(Locale.ROOT);
        kb.c();
        Fixture world=new Fixture();
        var server=adm.class.getField("D");server.setAccessible(true);server.setBoolean(world,false);
        var position=new cj(5,9,7);
        var chunks=(bcz)world.N();
        chunks.c(0,0);
        agg block=(agg)afi.z;
        var random=pk.class.getDeclaredField("V");random.setAccessible(true);
        var selection=alc.class.getDeclaredField("f");selection.setAccessible(true);
        var selectRandom=(Random)selection.get(null);
        var tile=new alc();
        world.a(position,tile);
        for(int mask:new int[]{0,1,4,261,381,511}) {
            for(int i=0;i<9;++i) tile.a(i,(mask&(1<<i))==0?null:new zx(afi.e,i+1));
            for(long seed=31;seed<120;seed+=7) {
                selectRandom.setSeed(seed);
                System.out.printf("S %d %d %d%n",mask,seed,tile.m());
            }
        }
        var actor=new tt(world);
        for(double x:new double[]{3.,3.1,5.5,6.99,7.}) for(double y:new double[]{6.,8.,10.}) {
            for(int facing=0;facing<4;++facing) {
                actor.b(x,y,7.5,facing*90.f,0);
                System.out.printf("F %.17g %.17g %d %d%n",x,y+actor.aS(),facing,als.a(world,position,actor).a());
            }
        }
        for(cq direction:cq.values()) {
            int facing=direction.a();
            var state=block.a(facing);
            chunks.d(0,0).a(position,state);
            world.a(position,tile);
            var source=new cl(world,position);
            final long seed=8429+7*facing;
            for(int id:new int[]{4,262,332,344,384}) {
                var stack=new zx(zw.b(id),2);
                world.events.clear();world.spawned=null;world.s.setSeed(seed);
                zx left=agg.N.a(stack.b()).a(source,stack);
                pk projectile=world.spawned;
                if(left.b!=1 || projectile==null || world.events.size()!=4 ||
                   world.events.get(2)!=2000 || world.events.get(0)!=(id==4?1000:1002))
                    throw new AssertionError("discharge behavior");
                if(projectile instanceof wq && ((wq)projectile).a!=1)
                    throw new AssertionError("dispenser arrow pickup");
                if(id!=4) {
                    float speed=1.1f,spread=6.f;
                    if(id==384) {speed*=1.25f;spread*=.5f;}
                    ((Random)random.get(projectile)).setSeed(seed);
                    ((wv)projectile).c(direction.g(),direction.h()+.1f,direction.i(),speed,spread);
                }
                System.out.printf("P %d %d %d %d %.17g %.17g %.17g %.17g %.17g %.17g%n",
                    facing,id,seed,world.events.get(3),projectile.s,projectile.t,projectile.u,
                    projectile.v,projectile.w,projectile.x);
            }
        }
    }
}
