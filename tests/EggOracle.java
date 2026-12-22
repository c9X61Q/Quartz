import java.util.ArrayList;
import java.util.Locale;
import java.util.Random;

// Execute wz's original impact method with explicit server/client worlds.
public final class EggOracle {
    static final class Egg extends wz {
        Egg(adm world) {super(world,1.5,9.25,5.5);}
        void hit(auh hit) {super.a(hit);}
    }
    static final class World extends bdb {
        final ArrayList<tn> chicks = new ArrayList<>();
        final ArrayList<double[]> shell = new ArrayList<>();
        World() { super(null,new adp(91L,adp.a.a,false,false,adr.c),0,oj.c,new nt()); }
        @Override public boolean d(pk entity) {
            if(entity instanceof tn) chicks.add((tn)entity);
            return true;
        }
        @Override public void a(cy particle,double x,double y,double z,double dx,double dy,double dz,int... args) {
            if(particle!=cy.K || args.length!=1 || args[0]!=344) throw new AssertionError(particle);
            if(x!=1.5 || y!=9.25 || z!=5.5) throw new AssertionError("impact position");
            shell.add(new double[]{dx,dy,dz});
        }
    }
    public static void main(String[] args) throws Exception {
        Locale.setDefault(Locale.ROOT);
        kb.c();
        var worldFlag=adm.class.getDeclaredField("D");
        worldFlag.setAccessible(true);
        var entityRandom=pk.class.getDeclaredField("V");
        entityRandom.setAccessible(true);
        for (int side=0;side<2;++side) {
            World world=new World();
            worldFlag.setBoolean(world,side==1);
            for (int i=0;i<640;++i) {
                world.chicks.clear();world.shell.clear();
                long seed=i*14731L;
                Egg egg=new Egg(world);
                egg.y=63;
                ((Random)entityRandom.get(egg)).setSeed(seed);
                egg.hit(new auh(new aui(1.7,9.,5.5),cq.b,new cj(1,8,5)));
                for(tn chick:world.chicks) {
                    if(chick.l()!=-24000 || chick.s!=1.5 || chick.t!=9.25 || chick.u!=5.5 || chick.y!=63 || chick.z!=0)
                        throw new AssertionError("wrong chick birth state");
                }
                System.out.printf("H %d %d %d %d",side,seed,world.chicks.size(),egg.I?1:0);
                for(double[] chip:world.shell) for(double component:chip) System.out.printf(" %.17g",component);
                System.out.println();
            }
        }
    }
}
