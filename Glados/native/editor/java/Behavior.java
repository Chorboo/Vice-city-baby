package glados;

import java.util.*;

public class Behavior extends Script {
    public Map<String,Object> update(Map<String,Object> state,double dt){
        String kind=self.text("comportamiento","ninguno");
        double speed=self.number("velocidad",2),damage=self.number("dano",30),t=Game.num(state.get("tiempo"),0);
        double health=Game.num(state.get("vida"),100),score=Game.num(state.get("puntos"),0);
        double x=Game.num(state.get("x"),0),y=Game.num(state.get("y"),0),z=Game.num(state.get("z"),0);
        boolean near=Boolean.TRUE.equals(state.get("cerca"));
        if(kind.equals("girar")||kind.equals("moneda"))state.put("giro",Game.num(state.get("giro"),0)+dt*speed);
        if(kind.equals("flotar"))state.put("y",self.number("inicioY",self.y())+0.5 * Math.sin(t*speed));
        if(kind.equals("puerta")&&score>=self.number("requisito",0))
            state.put("y",Math.min(self.number("inicioY",self.y())+self.number("alto",1),y+dt*speed));
        if(kind.equals("enemigo")&&!self.text("tipo","").equals("enemigo")){
            if(near)health-=damage*dt;
        }else if(kind.equals("enemigo")&&Boolean.TRUE.equals(state.get("hayRival"))){
            double dx=Game.num(state.get("dx"),0),dz=Game.num(state.get("dz"),0),r=Math.hypot(dx,dz);
            if(r>.8&&r<self.number("alcance",12)){
                state.put("x",x+dx/r*speed*dt);state.put("z",z+dz/r*speed*dt);
                if(!self.text("modelo","").isEmpty())state.put("giro",Math.atan2(-dx,-dz));
            }
            if(near&&r<1.1)health-=damage*dt;
        }
        if(near)switch(kind){
            case "moneda" -> {state.put("visible",false);score+=self.number("puntos",1);}
            case "curacion" -> {state.put("visible",false);health=Math.min(Game.num(state.get("maxVida"),100),health+damage);}
            case "peligro" -> health-=damage*dt;
        }
        if(Boolean.TRUE.equals(state.get("entrar")))switch(kind){
            case "trampolin" -> state.put("impulso",self.number("fuerza",13));
            case "acelerador" -> state.put("acelerar",1);
            case "checkpoint" -> state.put("guardarPosicion",true);
            case "portal" -> state.put("destino",Map.of("x",0,"y",9,"z",0));
            case "teletransporte" -> state.put("buscarDestino",self.text("destino",""));
            case "meta" -> state.put("mensaje","Meta alcanzada · "+score+" puntos");
        }
        double phase=Math.sin(t*self.number("ritmo",1));
        for(String axis:List.of("X","Y","Z")){
            double distance=self.number("vaiven"+axis,0);
            if(distance!=0)state.put(axis.toLowerCase(Locale.ROOT),self.number("inicio"+axis,0)+phase*distance);
        }
        state.put("vida",health);state.put("puntos",score);
        return state;
    }
}
