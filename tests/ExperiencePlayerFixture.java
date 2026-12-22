import com.mojang.authlib.GameProfile;

// Keep the original player and orb mechanics, substituting only the client
// spectator lookup and the dedicated server's collect packet dispatch.
public final class ExperiencePlayerFixture extends bex {
    public boolean spectator;
    public ExperiencePlayerFixture(adm world, GameProfile profile) {super(world,profile);}
    @Override public boolean v() {return spectator;}
    @Override public void a(pk entity,int count) {}
}
