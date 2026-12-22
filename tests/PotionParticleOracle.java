import java.lang.reflect.Method;

// Query the installed, unmodified 1.8.9 client, including unused recipe values.
final class PotionParticleOracle {
    public static void main(String[] args) throws Exception {
        Class.forName("kb").getMethod("c").invoke(null);
        Method color=Class.forName("abe").getMethod("a",int.class,boolean.class);
        Object item=Class.forName("zy").getField("bz").get(null);
        Method instant=item.getClass().getMethod("h",int.class);
        for(int meta=0;meta<32768;++meta)
            System.out.println(meta+" "+color.invoke(null,meta,false)+" "+instant.invoke(item,meta));
    }
}
