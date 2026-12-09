package dev.fabricbridge.gameplay;
import com.google.gson.JsonObject;
import com.google.gson.JsonParser;

/** The native Setting model validates and supplies every value, including defaults. */
public final class Settings {
    private final JsonObject values;
    public Settings(String json){values=JsonParser.parseString(json).getAsJsonObject();}
    public boolean bool(String id){return values.get(id).getAsBoolean();}
    public double number(String id){return values.get(id).getAsDouble();}
    public int index(String id){return values.get(id).getAsInt();}
    public int color(String id){return (int)values.get(id).getAsLong();}
}
