package verify;

import java.lang.reflect.Proxy;
import java.util.Locale;
import java.util.List;
import java.util.Random;

public final class TntOracle {
    private static Class<?> type(String name) throws ClassNotFoundException { return Class.forName(name); }
    public static void main(String[] args) throws Exception {
        type("kb").getMethod("c").invoke(null);
        Locale.setDefault(Locale.ROOT);
        var info=type("adp").getConstructor(long.class,type("adp$a"),boolean.class,boolean.class,type("adr"));
        var worldCtor=type("bdb").getConstructor(type("bcy"),type("adp"),int.class,type("oj"),type("nt"));
        var entity=type("pk");
        var tnt=type("vj");
        var create=tnt.getConstructor(type("adm"),double.class,double.class,double.class,type("pr"));
        var fuse=tnt.getField("a");
        var tick=tnt.getMethod("t_");
        var dead=entity.getField("I");
        var listener=type("ado");
        for(int scenario=0;scenario<3;++scenario) {
            var worldInfo=info.newInstance(91L,type("adp$a").getField("a").get(null),false,false,type("adr").getField("c").get(null));
            var world=worldCtor.newInstance(null,worldInfo,0,type("oj").getField("c").get(null),type("nt").getConstructor().newInstance());
            var fixture=new ArrowOracle.Fixture(world);
            for(int x=0;x<=12;++x) for(int z=3;z<=7;++z) {
                fixture.set(x,8,z,1,0);
                if(scenario==2) fixture.set(x,9,z,x==0?9:8,Math.min(x,7));
            }
            if(scenario==1) {
                fixture.set(4,9,5,1,0);
                fixture.set(4,10,5,1,0);
            }
            double[] smokeY={-1};
            var receiver=Proxy.newProxyInstance(listener.getClassLoader(),new Class<?>[]{listener},(o,m,a)->{
                if(a!=null && a.length==9 && a[0] instanceof Integer id && id==11) smokeY[0]=(double)a[3];
                return null;
            });
            type("adm").getMethod("a",listener).invoke(world,receiver);
            var shot=create.newInstance(world,1.5,scenario==2?9.:11.,5.5,null);
            entity.getMethod("i",double.class,double.class,double.class).invoke(shot,.5,.2,0.);
            fuse.setInt(shot,scenario==0?80:12);
            int count=fuse.getInt(shot)+1;
            for(int i=0;i<=count;++i) {
                smokeY[0]=-1;
                if(i>0) tick.invoke(shot);
                System.out.printf("T %d %d",scenario,i);
                for(int axis=0;axis<6;++axis)
                    System.out.printf(" %.17g",entity.getField(Character.toString('s'+axis)).getDouble(shot));
                System.out.printf(" %d %b %.17g%n",fuse.getInt(shot),dead.getBoolean(shot),smokeY[0]);
            }
        }
        var explosion=type("adi");
        var random=type("adm").getField("s");
        var vec=type("aui").getConstructor(double.class,double.class,double.class);
        var box=type("aug").getConstructor(double.class,double.class,double.class,double.class,double.class,double.class);
        for(int scenario=0;scenario<3;++scenario) {
            var worldInfo=info.newInstance(91L,type("adp$a").getField("a").get(null),false,false,type("adr").getField("c").get(null));
            var world=worldCtor.newInstance(null,worldInfo,0,type("oj").getField("c").get(null),type("nt").getConstructor().newInstance());
            var fixture=new ArrowOracle.Fixture(world);
            for(int x=-10;x<=10;++x) for(int z=-10;z<=10;++z) fixture.set(x,89,z,scenario==2?49:1,0);
            if(scenario==1) fixture.set(-1,90,-2,9,0);
            if(scenario==2)
                for(int z=-3;z<=0;++z) fixture.set(0,90,z,44,1);
            var center=vec.newInstance(-.5,90.07,-1.5);
            ((Random)random.get(world)).setSeed(242L);
            var blast=explosion.getConstructor(type("adm"),entity,double.class,double.class,double.class,
                    float.class,boolean.class,boolean.class).newInstance(world,null,-.5,90.07,-1.5,4.f,false,true);
            explosion.getMethod("a").invoke(blast);
            var cells=(List<?>)explosion.getMethod("e").invoke(blast);
            var c=type("cj");
            var body=box.newInstance(1.7,90.,-1.8,2.3,91.8,-1.2);
            float exposure=(float)type("adm").getMethod("a",type("aui"),type("aug")).invoke(world,center,body);
            System.out.printf("B %d %d %.17g%n",scenario,cells.size(),exposure);
            for(var cell:cells) System.out.printf("C %d %d %d%n",c.getMethod("n").invoke(cell),
                c.getMethod("o").invoke(cell),c.getMethod("p").invoke(cell));
        }
    }
}
