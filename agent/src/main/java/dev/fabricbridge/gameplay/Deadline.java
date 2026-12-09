package dev.fabricbridge.gameplay;
import java.util.random.RandomGenerator;

/** Sample once when entering an action, never reroll a deadline on each tick. */
public final class Deadline {
    private long due;
    private boolean armed;
    public void set(long now,double milliseconds){due=now+Math.max(0,Math.round(milliseconds));armed=true;}
    public void range(long now,Settings s,String base,RandomGenerator random){
        double low=s.number(base+"-min"),high=s.number(base+"-max");set(now,low==high?low:random.nextDouble(low,high));
    }
    public boolean ready(long now){return !armed || now>=due;}
    public boolean armed(){return armed;}
    public void clear(){armed=false;due=0;}
}
