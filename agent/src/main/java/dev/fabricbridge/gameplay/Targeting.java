package dev.fabricbridge.gameplay;
import java.util.ArrayList;
import java.util.Comparator;
import java.util.List;
import java.util.Locale;
import static dev.fabricbridge.gameplay.GameAccess.*;

public final class Targeting {
    private Targeting(){}
    public static boolean valid(GameAccess g,Player p,double range){
        return p!=null && p.alive() && !p.spectator() && !p.creative() && !p.id().equals(g.self().id())
            && !g.friends().contains(p.name().toLowerCase(Locale.ROOT)) && g.self().position().distance(p.position())<=range;
    }
    public static Player select(GameAccess g,double range){return g.players().stream().filter(p->valid(g,p,range)).min(Comparator.comparingDouble(p->p.position().distance(g.self().position()))).orElse(null);}
    public static Player byId(GameAccess g,String id){return g.players().stream().filter(p->p.id().equals(id)).findFirst().orElse(null);}
    public static List<Cell> candidates(Player target){
        Cell base=Cell.at(target.position());List<Cell> result=new ArrayList<>();
        for(int y=-1;y<=1;y++)for(int x=-2;x<=2;x++)for(int z=-2;z<=2;z++)result.add(base.offset(x,y,z));
        return result;
    }
}
