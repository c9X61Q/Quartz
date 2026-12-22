import java.util.LinkedHashMap;
import java.util.List;
import java.util.Map;
import java.util.Scanner;

// The JAR supplies block states, bounds, notification callbacks and output.
// The lightweight world provides the tick queue and a controlled occupant.
public final class TripwireOracle {
    record Key(cj pos,afh block) {}
    static final class Fixture extends bdb {
        final Map<Key,Integer> pending=new LinkedHashMap<>();
        pk contact;
        int time,shots;
        Fixture() {super(null,new adp(91L,adp.a.a,false,false,adr.c),0,oj.c,new nt());}
        @Override public void a(cj pos,afh block,int delay) {
            pending.putIfAbsent(new Key(pos,block),time+delay);
        }
        @Override public List<pk> b(pk excluded,aug box) {
            return contact!=null && contact!=excluded && box.b(contact.aR())?List.of(contact):List.of();
        }
        @Override public boolean d(pk actor) {if(actor instanceof wq) ++shots;return true;}
        @Override public void b(int event,cj pos,int data) {}
        void step() {
            ++time;
            var due=pending.entrySet().stream().filter(e->e.getValue()<=time).map(Map.Entry::getKey).toList();
            for(var tick:due) {
                pending.remove(tick);
                var state=p(tick.pos());
                if(state.c()==tick.block()) state.c().b(this,tick.pos(),state,s);
            }
            if(contact!=null) {
                var bb=contact.aR();
                for(int x=(int)Math.floor(bb.a);x<=(int)Math.floor(bb.d);++x)
                    for(int y=(int)Math.floor(bb.b);y<=(int)Math.floor(bb.e);++y)
                        for(int z=(int)Math.floor(bb.c);z<=(int)Math.floor(bb.f);++z) {
                            var pos=new cj(x,y,z);
                            var state=p(pos);
                            if(state.c()==afi.bS) {
                                // The JAR stores state-dependent bounds on a
                                // shared block instance. Set this cell's
                                // bounds so earlier fixtures cannot leak in.
                                state.c().a((adq)this,pos);
                                state.c().a(this,pos,state,contact);
                            }
                        }
            }
        }
    }
    public static void main(String[] args) throws Exception {
        kb.c();
        var world=new Fixture();
        var server=adm.class.getField("D");server.setAccessible(true);server.setBoolean(world,false);
        var chunks=(bcz)world.N();
        for(int x=-4;x<=4;++x) for(int z=-4;z<=4;++z) chunks.c(x,z);
        try(var input=new Scanner(System.in)) {
            while(input.hasNext()) {
                var op=input.next();
                if(op.equals("T")) {
                    for(int i=input.nextInt();i>0;--i) world.step();
                    continue;
                }
                if(op.equals("N")) {System.out.println("N "+world.shots);continue;}
                int x=input.nextInt(),y=input.nextInt(),z=input.nextInt();
                var pos=new cj(x,y,z);
                switch(op) {
                    case "S" -> {
                        var block=afh.c(input.nextInt());
                        world.a(pos,block.a(input.nextInt()));
                        if(block==afi.bR) block.a(world,pos,world.p(pos),(pr)null,(zx)null);
                        if(block==afi.z) {
                            var tile=new alc();
                            tile.a(0,new zx(zw.b(262),64));
                            world.a(pos,tile);
                        }
                    }
                    case "X" -> {
                        var state=world.p(pos);
                        if(state.c()==afi.bS) world.a(pos,state.a(aki.O,true),4);
                        world.g(pos);
                    }
                    case "C" -> {
                        int kind=input.nextInt();
                        double height=input.nextDouble();
                        world.contact=switch(kind) {
                            case 1 -> new uz(world,x+.5,y+height,z+.5,new zx(zw.b(287)));
                            case 2 -> new tt(world);
                            case 3 -> new tk(world);
                            default -> null;
                        };
                        if(world.contact!=null) world.contact.b(x+.5,y+height,z+.5);
                    }
                    case "P" -> System.out.println("P "+world.A(pos));
                    case "B" -> {
                        var state=world.p(pos);
                        System.out.printf("B %d %d%n",afh.a(state.c()),state.c().c(state));
                    }
                    default -> throw new IllegalArgumentException(op);
                }
            }
        }
    }
}
