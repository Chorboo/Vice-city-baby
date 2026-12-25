package glados;

import java.util.*;

/** Consultas de fase amplia: cajas alineadas a los ejes, en metros. */
public final class Physics {
    private final Game game;
    Physics(Game game){this.game=game;}
    public record Vec(double x,double y,double z){
        public Vec {
            if(!Double.isFinite(x)||!Double.isFinite(y)||!Double.isFinite(z))
                throw new IllegalArgumentException("Vector no finito");
        }
        double at(int k){return k==0?x:k==1?y:z;}
    }
    public record Hit(Entity entity,double fraction,Vec point){}
    public Optional<Hit> ray(Vec start,Vec end,Entity ignore,int mask){
        return sweep(start,end,new Vec(0,0,0),ignore,mask).stream().findFirst();
    }
    public List<Entity> overlap(Vec center,Vec half,Entity ignore,int mask){
        return sweep(center,center,half,ignore,mask).stream().map(Hit::entity).toList();
    }
    public List<Hit> sweep(Vec start,Vec end,Vec half,Entity ignore,int mask){
        List<Hit> hits=new ArrayList<>();
        for(Entity e:game.entities){
            var c=Game.map(e.data.get("colision"));
            if(e==ignore||!e.flag("activo",true)||!e.flag("collider",true)||e.text("tipo","").equals("camara")
                ||Boolean.FALSE.equals(c.get("activa"))||Boolean.FALSE.equals(c.get("visible"))
                ||(mask&(1<<((int)Game.num(c.get("capa"),1)-1)))==0)continue;
            boolean solid=c.get("solido") instanceof Boolean b?b:e.flag("solido",!e.text("forma","").equals("vacio"));
            if(!solid&&!Boolean.TRUE.equals(c.get("trigger"))&&!Boolean.TRUE.equals(c.get("dinamico"))&&!e.flag("dinamico",false))continue;
            var offset=Game.list(c.get("pos"));
            var center=new Vec(e.x(),e.y(),e.z());
            double near=0,far=1;
            for(int k=0;k<3;k++){
                String key=k==0?"ancho":k==1?"alto":"fondo";
                double size=Game.num(c.get(key),e.number(key,1))*.5+half.at(k);
                double p=center.at(k)+(offset.size()>k?Game.num(offset.get(k),0):0)-start.at(k);
                double d=end.at(k)-start.at(k);
                if(d==0){if(Math.abs(p)>size){far=-1;break;}continue;}
                double a=(p-size)/d,b=(p+size)/d;
                near=Math.max(near,Math.min(a,b));far=Math.min(far,Math.max(a,b));
                if(near>far)break;
            }
            if(near<=far)hits.add(new Hit(e,near,new Vec(start.x+(end.x-start.x)*near,
                start.y+(end.y-start.y)*near,start.z+(end.z-start.z)*near)));
        }
        hits.sort(Comparator.comparingDouble(Hit::fraction));
        return hits;
    }
}
