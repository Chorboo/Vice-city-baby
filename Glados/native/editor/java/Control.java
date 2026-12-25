package glados;

import java.util.*;

public class Control extends Script {
    public Map<String,Object> input(Map<String,Object> in,double dt){
        Map<String,Object> keys=Game.map(in.get("teclado"));
        List<?> pad=Game.list(in.get("mando"));
        Map<String,Object> bindings=new LinkedHashMap<>();
        bindings.put("avanzar",List.of("KeyW",12));
        bindings.put("retroceder",List.of("KeyS",13));
        bindings.put("izquierda",List.of("KeyA",14));
        bindings.put("derecha",List.of("KeyD",15));
        bindings.put("saltar",List.of("Space",0));
        bindings.put("correr",List.of("ShiftLeft",1));
        bindings.put("usar",List.of("KeyE",2));
        bindings.putAll(Game.map(in.get("ajustes")));
        Map<String,Boolean> actions=new LinkedHashMap<>();
        bindings.forEach((name,binding)->{
            List<?> b=Game.list(binding);
            if(b.size()<2)return;
            int button=(int)Game.num(b.get(1),-1)+4;
            actions.put(name,Boolean.TRUE.equals(keys.get(b.get(0)))||
                button>=4&&button<pad.size()&&Boolean.TRUE.equals(pad.get(button)));
        });
        double x=(actions.get("derecha")?1:0)-(actions.get("izquierda")?1:0)+Game.num(in.get("ejeX"),0);
        double z=(actions.get("retroceder")?1:0)-(actions.get("avanzar")?1:0)+Game.num(in.get("ejeZ"),0);
        double speed=Game.num(in.get(actions.get("correr")?"correr":"andar"),3.5)/Math.max(1,Math.hypot(x,z));
        boolean jump=actions.get("saltar")&&!Boolean.TRUE.equals(Game.map(in.get("anterior")).get("saltar"));
        return new LinkedHashMap<>(Map.of("x",x*speed,"z",z*speed,"salto",jump,"acciones",actions));
    }
}
