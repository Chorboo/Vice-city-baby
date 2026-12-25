package glados;

import java.util.*;

public final class Entity {
    final Game game;
    final int index;
    final Map<String,Object> dirty=new LinkedHashMap<>();
    final List<Script> scripts=new ArrayList<>();
    public final String uid,name,tag;
    public final Map<String,Object> data;
    Entity(Game game,int index,Map<String,Object> data){
        this.game=game;this.index=index;this.data=data;
        uid=text("uid","#"+index);name=text("nombre","");tag=text("etiqueta","");
    }
    public String text(String key,String fallback){return Objects.toString(data.get(key),fallback);}
    public double number(String key,double fallback){return Game.num(data.get(key),fallback);}
    public boolean flag(String key,boolean fallback){return data.get(key) instanceof Boolean b?b:fallback;}
    public double x(){return number("x",0);}
    public double y(){return number("y",0);}
    public double z(){return number("z",0);}
    public double distance(Entity b){return Math.hypot(Math.hypot(x()-b.x(),z()-b.z()),y()-b.y());}
    public void set(String key,Object value){
        if(value instanceof Number n&&!Double.isFinite(n.doubleValue()))throw new IllegalArgumentException(key);
        if(Objects.equals(data.put(key,value),value))return;
        dirty.put(key,value);
        game.changed.add(this);
    }
    public void move(double x,double y,double z){set("x",x);set("y",y);set("z",z);}
    public void rotate(double x,double y,double z){set("rot",List.of(x,y,z));}
    public void visible(boolean value){set("visible",value);}
    public void collider(boolean value){set("collider",value);}
    public void impulse(double x,double y,double z){game.command("impulse",index,List.of(x,y,z));}
    public void play(String animation){game.command("animate",index,animation);}
    public void sound(String path){game.command("sound",index,path);}
    public void attachTo(Entity parent,String socket){game.command("attach",index,List.of(parent.index,socket));}
    public void detach(){game.command("detach",index,"");}
    public void distanceJoint(Entity parent,double length){
        if(parent==this||!Double.isFinite(length)||length<0)throw new IllegalArgumentException("Distancia inválida");
        game.command("joint",index,List.of(parent.index,length));
    }
    public void grab(){game.command("grab",index,"");}
    public void destroy(){game.disable(this);}
}
