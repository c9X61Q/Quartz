import java.util.LinkedHashMap;
import java.util.Map;
import java.util.Scanner;

// Run the original 1.8.9 block callbacks with a controlled world clock.
public final class RedstoneComponentsOracle {
    static final class Fixture extends bdb {
        final Map<adw,adw> pending=new LinkedHashMap<>();
        final Map<adw,adw> executing=new LinkedHashMap<>();
        int time,burns;
        Fixture() {super(null,new adp(91L,adp.a.a,false,false,adr.c),0,oj.c,new nt());}
        @Override public long K() {return time;}
        @Override public void a(cj pos,afh block,int delay) {a(pos,block,delay,0);}
        @Override public void a(cj pos,afh block,int delay,int priority) {
            var tick=new adw(pos,block).a((long)time+delay);
            tick.a(priority);
            pending.putIfAbsent(tick,tick);
        }
        @Override public boolean a(cj pos,afh block) {return executing.containsKey(new adw(pos,block));}
        @Override public void a(double x,double y,double z,String name,float volume,float pitch) {
            if(name.equals("random.fizz")) ++burns;
        }
        void step() {
            ++time;
            var due=pending.keySet().stream().filter(t->t.b<=time).sorted().limit(1000).toList();
            for(var t:due) {pending.remove(t);executing.put(t,t);}
            for(var t:due) {
                executing.remove(t);
                var state=p(t.a);
                if(afh.a(state.c(),t.a())) state.c().b(this,t.a,state,s);
            }
        }
    }
    public static void main(String[] args) throws Exception {
        kb.c();
        var world=new Fixture();
        var server=adm.class.getField("D");server.setAccessible(true);server.setBoolean(world,false);
        var chunks=(bcz)world.N();
        for(int x=-4;x<=4;++x) for(int z=-4;z<=4;++z) chunks.c(x,z);
        try(var in=new Scanner(System.in)) {
            while(in.hasNext()) {
                String op=in.next();
                if(op.equals("T")) {for(int i=in.nextInt();i>0;--i) world.step();continue;}
                if(op.equals("N")) {System.out.println("N "+world.burns);continue;}
                var pos=new cj(in.nextInt(),in.nextInt(),in.nextInt());
                var state=world.p(pos);
                var block=state.c();
                switch(op) {
                    case "S", "R" -> {
                        var type=afh.c(in.nextInt());
                        world.a(pos,type.a(in.nextInt()));
                        if(op.equals("R")) type.a(world,pos,world.p(pos),(pr)null,(zx)null);
                    }
                    case "L" -> block.a(world,pos,state,(wn)null,cq.b,0,0,0);
                    case "P" -> System.out.println("P "+world.A(pos));
                    case "B" -> System.out.println("B "+afh.a(block)+" "+block.c(state));
                    case "K" -> System.out.println("K "+(((ajf)block).b((adq)world,pos,state)?1:0));
                    case "E" -> {
                        for(var d:cq.values()) System.out.print(block.a((adq)world,pos,state,d)+":"+block.b((adq)world,pos,state,d)+" ");
                        System.out.println();
                    }
                    default -> throw new IllegalArgumentException(op);
                }
            }
        }
    }
}
