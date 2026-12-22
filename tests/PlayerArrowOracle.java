import com.mojang.authlib.GameProfile;
import java.lang.reflect.Field;
import java.util.Locale;
import java.util.Random;
import java.util.UUID;

// Sample the original renderer's bbr boxes; no graphics context is required.
public final class PlayerArrowOracle {
    private static Field field(Class<?> owner, String key) throws Exception {
        Field f = owner.getDeclaredField(key);
        f.setAccessible(true);
        return f;
    }
    public static void main(String[] args) throws Exception {
        Locale.setDefault(Locale.ROOT);
        kb.c();
        for (boolean slim : new boolean[]{false, true}) {
            bbr model = new bbr(0, slim);
            for (int id : new int[]{0, 1, 37, -42, Integer.MIN_VALUE, Integer.MAX_VALUE}) {
                Random random = new Random(id);
                for (int i = 0; i < 64; ++i) {
                    bct part = model.a(random);
                    bcr box = part.l.get(random.nextInt(part.l.size()));
                    float x = random.nextFloat(), y = random.nextFloat(), z = random.nextFloat();
                    float dx = -(x * 2 - 1), dy = -(y * 2 - 1), dz = -(z * 2 - 1);
                    System.out.printf("P %d %d %d %d %.9g %.9g %.9g %.9g %.9g%n",
                            slim ? 1 : 0, id, i, model.s.indexOf(part),
                            (box.a + (box.d - box.a) * x) / 16,
                            (box.b + (box.e - box.b) * y) / 16,
                            (box.c + (box.f - box.c) * z) / 16,
                            (float)(Math.atan2(dx, dz) * 180 / (float)Math.PI),
                            (float)(Math.atan2(dy, ns.c(dx * dx + dz * dz)) * 180 / (float)Math.PI));
                }
            }
        }
        bdb world = new bdb(null, new adp(91L, adp.a.a, false, false, adr.c), 0, oj.c, new nt());
        field(adm.class, "D").setBoolean(world, false);
        Field timer = field(pr.class, "at");
        for (int initial : new int[]{0, 1, 2, 28, 29, 30, 127, 128, 255}) {
            bex player = player(world);
            player.o(initial);
            for (int i = 0; i < 1250; ++i) {
                boolean hit = i == 1 || i == 7 || i == 575;
                if (hit) player.o(player.bv() + 1);
                player.t_();
                System.out.printf("D %d %d %d %d %d%n", initial, i, hit ? 1 : 0, player.bv(), timer.getInt(player));
            }
            dn saved = new dn();
            player.b(saved);
            bex loaded = player(world);
            loaded.a(saved);
            System.out.printf("S %d %d%n", loaded.bv(), timer.getInt(loaded));
        }
    }
    private static bex player(adm world) {
        // Exercise pr.t_() with server semantics. Only bypass base movement,
        // equipment broadcasts (all slots empty), and periodic combat cleanup.
        bex player = new bex(world, new GameProfile(new UUID(0, 1), "ArrowTest")) {
            @Override public void K() {}
            @Override public void m() {}
            @Override public boolean v() { return false; }
        };
        player.W = 1;
        return player;
    }
}
