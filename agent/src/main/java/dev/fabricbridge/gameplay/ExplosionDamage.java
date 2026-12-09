package dev.fabricbridge.gameplay;
import static dev.fabricbridge.gameplay.GameAccess.*;

/** Vanilla player damage pipeline; exposure uses the adapter's collision-shape ray casts. */
public final class ExplosionDamage {
    private ExplosionDamage(){}
    public static double estimate(GameAccess g,Vec center,double power,Player p,Cell removed){
        if(p.creative() || p.spectator() || g.difficulty()==0)return 0;
        double radius=power*2,distance=p.position().distance(center);
        if(distance>radius)return 0;
        double impact=(1-distance/radius)*g.exposure(center,p.box(),removed);
        double damage=(int)((impact*impact+impact)*.5*7*radius+1);
        if(g.difficulty()==1)damage=Math.min(damage/2+1,damage);else if(g.difficulty()==3)damage*=1.5;
        double armor=Math.clamp(p.armor()-damage/(2+p.toughness()/4),p.armor()*.2,20);
        damage*=1-armor/25;
        damage*=Math.max(0,1-.2*p.resistance());
        return Math.max(0,damage*(1-Math.clamp(p.protection(),0,20)/25.0));
    }
    public record Evaluation(double target,double self){public double score(){return target-self;}}
    public static Evaluation evaluate(GameAccess g,Settings s,String prefix,Player target,Vec center,double power,Cell removed){
        double damage=estimate(g,center,power,target,removed),self=estimate(g,center,power,g.self(),removed);
        if(damage<s.number(prefix+"-min-damage") || self>s.number(prefix+"-max-self-damage") ||
            (s.bool(prefix+"-anti-suicide") && self>=g.self().effectiveHealth()))return null;
        return new Evaluation(damage,self);
    }
}
