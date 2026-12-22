package verify;
import java.util.Random;
import java.io.*;

// Runs only in tests. Invoke the installed client's actual methods.
public class BoxOracle {
    static double sample(Random r) {
        return (r.nextInt(17)-8)*0.25;
    }
    public static void main(String[] args) throws Exception {
        Class<?> box=Class.forName("aug"), math=Class.forName("ns");
        var ctor=box.getConstructor(double.class,double.class,double.class,double.class,double.class,double.class);
        var dx=box.getMethod("a",box,double.class);
        var dy=box.getMethod("b",box,double.class);
        var dz=box.getMethod("c",box,double.class);
        var intersects=box.getMethod("b",box);
        var sin=math.getMethod("a",float.class);
        var cos=math.getMethod("b",float.class);
        Random r=new Random(189);
        DataOutputStream out=new DataOutputStream(new BufferedOutputStream(System.out));
        for(int n=0;n<12000;n++) {
            double x=sample(r),y=sample(r),z=sample(r);
            double a=x+sample(r),b=y+sample(r),c=z+sample(r);
            double d=sample(r);
            Object block=ctor.newInstance(x,y,z,x+1,y+1,z+1);
            double radius=n%2==0?.3F:.5;
            Object body=ctor.newInstance(a-radius,b,c-radius,a+radius,b+1.8F,c+radius);
            for(double v:new double[]{x,y,z,a,b,c,d,radius,
                    (double)dx.invoke(block,body,d),(double)dy.invoke(block,body,d),(double)dz.invoke(block,body,d)}) out.writeDouble(v);
            out.writeBoolean((boolean)intersects.invoke(block,body));
        }
        for(int i=0;i<65536;i++) {
            float angle=(i-32768)*.017453292F;
            out.writeFloat(angle);
            out.writeFloat((float)sin.invoke(null,angle));
            out.writeFloat((float)cos.invoke(null,angle));
        }
        out.flush();
    }
}
