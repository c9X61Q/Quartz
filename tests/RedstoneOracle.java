package verify;

import java.util.Random;
import java.util.Scanner;

public final class RedstoneOracle {
    static Class<?> t(String name) throws Exception {return Class.forName(name);}
    public static void main(String[] args) throws Exception {
        t("kb").getMethod("c").invoke(null);
        var w=t("adm");
        var c=t("cj");
        var s=t("alz");
        var b=t("afh");
        var info=t("adp").getConstructor(long.class,t("adp$a"),boolean.class,boolean.class,t("adr"))
            .newInstance(91L,t("adp$a").getField("a").get(null),false,false,t("adr").getField("c").get(null));
        var world=t("bdb").getConstructor(t("bcy"),t("adp"),int.class,t("oj"),t("nt"))
            .newInstance(null,info,0,t("oj").getField("c").get(null),t("nt").getConstructor().newInstance());
        var fixture=new ArrowOracle.Fixture(world);
        var client=w.getField("D");
        client.setAccessible(true);
        client.setBoolean(world,false); // Enable the original server-side callbacks.
        var read=w.getMethod("p",c);
        var edit=w.getMethod("a",c,s);
        var owner=s.getMethod("c");
        var plate=fixture.block.invoke(null,70);
        var wire=fixture.block.invoke(null,55);
        var scheduled=t("afd").getMethod("b",w,c,s,Random.class);
        var notify=t("afd").getDeclaredMethod("e",w,c);
        notify.setAccessible(true);
        var collide=t("afd").getMethod("a",w,c,s,t("pk"));
        var move=t("pk").getMethod("b",double.class,double.class,double.class);
        var registry=b.getMethod("a",b);
        var meta=b.getMethod("c",s);
        var power=w.getMethod("A",c);
        var support=w.getMethod("a",t("adq"),c);
        var canPlace=b.getMethod("d",w,c);
        int supportCase=0;
        try(var input=new Scanner(System.in)) {
            while(input.hasNext()) {
                String op=input.next();
                if(op.equals("D")) {
                    System.out.printf("D %d%n",b.getMethod("a",w).invoke(plate,world));
                    continue;
                }
                int x=input.nextInt(),y=input.nextInt(),z=input.nextInt();
                var pos=fixture.cell.newInstance(x,y,z);
                switch(op) {
                    case "S" -> edit.invoke(world,pos,fixture.variant.invoke(fixture.block.invoke(null,input.nextInt()),input.nextInt()));
                    case "O" -> {
                        if(input.nextInt()!=0) {
                            // Drive the input state directly; the original
                            // moving-player callback is verified on the real server.
                            w.getMethod("a",c,s,int.class).invoke(world,pos,fixture.variant.invoke(plate,1),2);
                            notify.invoke(plate,world,pos);
                        }
                    }
                    case "T" -> scheduled.invoke(plate,world,pos,read.invoke(world,pos),new Random(0));
                    case "A" -> {
                        int kind=input.nextInt();
                        var actor=t(kind==90?"tt":"tk").getConstructor(w).newInstance(world);
                        move.invoke(actor,x+.5,(double)y,z+.5);
                        w.getMethod("d",t("pk")).invoke(world,actor);
                        collide.invoke(plate,world,pos,read.invoke(world,pos),actor);
                        var chunk=fixture.getChunk.invoke(fixture.chunks,x>>4,z>>4);
                        t("amy").getMethod("b",t("pk")).invoke(chunk,actor);
                        w.getMethod("e",t("pk")).invoke(world,actor);
                    }
                    case "B" -> {
                        var state=read.invoke(world,pos);
                        var block=owner.invoke(state);
                        System.out.printf("B %d %d%n",registry.invoke(null,block),meta.invoke(block,state));
                    }
                    case "P" -> System.out.printf("P %d%n",power.invoke(world,pos));
                    case "F" -> {
                        var above=fixture.cell.newInstance(x,y+1,z);
                        var block=owner.invoke(read.invoke(world,pos));
                        System.out.printf("F %d %b %b %b %b%n",++supportCase,b.getMethod("u").invoke(block),
                            support.invoke(null,world,pos),canPlace.invoke(wire,world,above),canPlace.invoke(plate,world,above));
                    }
                    default -> throw new IllegalArgumentException(op);
                }
            }
        }
    }
}
