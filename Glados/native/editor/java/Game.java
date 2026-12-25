package glados;

import java.util.*;
import java.util.function.Consumer;

/** Una sesión por Play. No se comparten estáticos ni listeners entre partidas. */
public final class Game {
    @SuppressWarnings("unchecked")
    public static Map<String,Object> map(Object v){return v instanceof Map?(Map<String,Object>)v:new LinkedHashMap<>();}
    public static List<?> list(Object v){return v instanceof List<?> l?l:List.of();}
    public static double num(Object v,double fallback){return v instanceof Number n&&Double.isFinite(n.doubleValue())?n.doubleValue():fallback;}
    final List<Entity> entities=new ArrayList<>();
    final Set<Entity> changed=new LinkedHashSet<>();
    private final Map<String,Entity> ids=new HashMap<>(),names=new HashMap<>();
    private final List<Script> components=new ArrayList<>();
    private final List<Object> commands=new ArrayList<>();
    private final Control defaultControl=new Control();
    private final Map<Integer,Control> controls=new HashMap<>();
    private final Map<Integer,Behavior> behaviors=new HashMap<>();
    private record Listener(Script owner,Consumer<Object> fn){}
    private record Event(String key,Object data){}
    private record Timer(Script owner,double at,double repeat,Runnable fn){}
    private final Map<String,List<Listener>> listeners=new HashMap<>();
    private final ArrayDeque<Event> queue=new ArrayDeque<>();
    private final TreeMap<Long,Timer> timers=new TreeMap<>();
    private long nextId;
    private double time;
    private Map<String,Object> keys=Map.of(),previous=Map.of();
    public final Map<String,Object> state=new LinkedHashMap<>();
    public Entity player;
    public final Physics physics=new Physics(this);
    public Entity find(String id){return ids.getOrDefault(id,names.get(id));}
    public List<Entity> group(String tag){return entities.stream().filter(e->e.tag.equals(tag)||list(e.data.get("grupos")).contains(tag)).toList();}
    public boolean down(String action){return Boolean.TRUE.equals(keys.get(action));}
    public boolean pressed(String action){return down(action)&&!Boolean.TRUE.equals(previous.get(action));}
    public boolean released(String action){return !down(action)&&Boolean.TRUE.equals(previous.get(action));}
    public double time(){return time;}
    public void command(String action,int index,Object data){commands.add(List.of(action,index,data));}
    public void log(Object value){command("log",-1,String.valueOf(value));}
    public void emit(String event,Object data){queue.add(new Event(event,data));}
    public void timeline(String id){command("timeline",-1,id);}
    public void dialogue(String id){command("dialogue",-1,id);}
    public void camera(String uid){command("camera",-1,uid);}
    public void message(String key){command("message",-1,key);}
    public void save(){command("save",-1,"");}
    public void drop(double force){command("drop",-1,force);}
    public int count(String id){return (int)num(state.get("item:"+id),0);}
    public void give(String id,int amount){
        state.put("item:"+id,Math.max(0,count(id)+amount));emit("inventario",id);
        if(count(id)==0)state.entrySet().removeIf(e->e.getKey().startsWith("slot:")&&id.equals(e.getValue()));
    }
    public boolean equip(String slot,String id){
        if(!id.isEmpty()&&count(id)==0)return false;
        if(id.isEmpty())state.remove("slot:"+slot);else state.put("slot:"+slot,id);
        emit("equipo",slot);return true;
    }
    public String equipped(String slot){return Objects.toString(state.get("slot:"+slot),"");}
    public int objective(String quest,String task,int delta,int goal){
        String key="objective:"+quest+":"+task;
        int value=Math.clamp((long)num(state.get(key),0)+delta,0,goal);
        state.put(key,value);emit("objetivo",key);return value;
    }
    public void volume(String bus,double value){command("volume",-1,List.of(bus,value));}
    public void quest(String id,String status){state.put("quest:"+id,status);emit("mision",id);}
    Runnable listen(Script owner,String name,Consumer<Object> fn){
        var list=listeners.computeIfAbsent(name,k->new ArrayList<>());
        var listener=new Listener(owner,fn);list.add(listener);
        return ()->list.remove(listener);
    }
    Runnable timer(Script owner,double delay,boolean repeat,Runnable fn){
        if(!Double.isFinite(delay)||delay<0||repeat&&delay==0)throw new IllegalArgumentException("Duración inválida");
        long id=nextId++;
        timers.put(id,new Timer(owner,time+delay,repeat?delay:0,fn));
        return ()->timers.remove(id);
    }
    private void invoke(Script s,Runnable fn){
        if(!s.enabled)return;
        try{fn.run();}
        catch(Throwable ex){
            s.enabled=false;
            log(s.file+" · "+s.self.name+": "+ex+" · "+Arrays.stream(ex.getStackTrace()).findFirst().orElse(null));
        }
    }
    private void signal(){
        int budget=4096;
        while(!queue.isEmpty()){
            if(--budget<0){queue.clear();log("Ciclo de eventos detenido");break;}
            var event=queue.remove();
            for(var l:List.copyOf(listeners.getOrDefault(event.key,List.of())))
                invoke(l.owner,()->l.fn.accept(event.data));
        }
    }
    void disable(Entity e){
        if(!e.flag("activo",true))return;
        e.set("activo",false);e.visible(false);e.collider(false);
        for(var s:e.scripts){
            invoke(s,s::onDisable);invoke(s,s::onDestroy);s.enabled=false;
            timers.values().removeIf(t->t.owner==s);
            listeners.values().forEach(l->l.removeIf(v->v.owner==s));
        }
    }
    private void bind(Entity e,String path,Script s){
        s.self=e;s.game=this;s.file=path;
        s.properties=map(map(e.data.get("atributos")).get(path));
        components.add(s);e.scripts.add(s);
        if(s instanceof Control c)controls.put(e.index,c);
        if(s instanceof Behavior b)behaviors.put(e.index,b);
    }
    private void init(Map<String,Object> scene) throws ReflectiveOperationException {
        for(Object value:list(scene.get("objetos"))){
            Entity e=new Entity(this,entities.size(),map(value));
            entities.add(e);ids.put(e.uid,e);names.putIfAbsent(e.name,e);
            if(!e.flag("activo",true))continue;
            if(e.text("tipo","").equals("jugador"))player=e;
            e.data.put("inicioX",e.x());e.data.put("inicioY",e.y());e.data.put("inicioZ",e.z());
            List<Object> paths=new ArrayList<>(list(e.data.get("scripts")));
            paths.add(e.data.get("controlJava"));paths.add(e.data.get("comportamientoJava"));
            for(var p:paths){
                if(!(p instanceof String path)||!path.endsWith(".java")||list(e.data.get("scriptsPausados")).contains(path))continue;
                String name=path.substring(path.lastIndexOf('/')+1,path.length()-5);
                var type=Class.forName(name).asSubclass(Script.class);
                bind(e,path,type.getConstructor().newInstance());
            }
            if(!behaviors.containsKey(e.index)&&(!e.text("comportamiento","ninguno").equals("ninguno")
                ||e.number("vaivenX",0)!=0||e.number("vaivenY",0)!=0||e.number("vaivenZ",0)!=0))
                bind(e,"Behavior",new Behavior());
        }
        for(var s:components)invoke(s,s::onCreate);
        for(var s:components)invoke(s,s::onEnable);
        for(var s:components)invoke(s,s::onReady);
        signal();
    }
    private void event(Map<String,Object> msg){
        String key=(String)msg.get("key");
        Object data=msg.get("data");
        Entity target=find((String)msg.get("uid"));
        Entity other=data instanceof String id?find(id):player;
        if(target!=null)for(var s:target.scripts)invoke(s,()->{
            switch(key){
                case "interact" -> s.onInteract(player);
                case "enter" -> s.onTriggerEnter(other);
                case "exit" -> s.onTriggerExit(other);
                case "collision" -> s.onCollisionEnter(other);
                case "stay" -> s.onCollisionStay(other);
                case "leave" -> s.onCollisionExit(other);
                case "animation" -> s.onAnimationEvent(String.valueOf(data));
            }
        });
        if(key.equals("give"))give((String)data,1);
        if(key.equals("equip"))equip((String)msg.get("slot"),(String)data);
        if(key.equals("quest"))quest((String)data,(String)msg.get("status"));
        emit(key,data);
    }
    private void sync(Map<String,Object> request){
        for(var value:list(request.get("poses"))){
            var row=list(value);
            int i=(int)num(row.get(0),-1);
            Entity e=i<0?player:entities.get(i);
            if(e==null)continue;
            e.data.put("x",row.get(1));e.data.put("y",row.get(2));e.data.put("z",row.get(3));
            if(row.size()>4)e.data.putAll(map(row.get(4)));
        }
    }
    private void frame(Map<String,Object> request,double dt){
        time+=dt;
        sync(request);
        for(var value:list(request.get("events")))event(map(value));
        for(var id:List.copyOf(timers.keySet())){
            var timer=timers.get(id);
            if(timer==null||timer.at>time)continue;
            if(timer.repeat==0||!timer.owner.enabled)timers.remove(id);
            else timers.put(id,new Timer(timer.owner,Math.max(time,timer.at+timer.repeat),timer.repeat,timer.fn));
            invoke(timer.owner,timer.fn);
        }
        signal();
        for(var s:components)invoke(s,()->s.onUpdate(dt));
        signal();
        for(var s:components)invoke(s,()->s.onLateUpdate(dt));
    }
    private Map<String,Object> snapshot(){
        var objects=new LinkedHashMap<String,Object>();
        for(var e:entities){
            var fields=new LinkedHashMap<String,Object>();
            for(var key:List.of("x","y","z","rot","activo","visible","collider","color","props"))
                if(e.data.containsKey(key))fields.put(key,e.data.get(key));
            for(var s:e.scripts)fields.put(s.file,s.persistent);
            objects.put(e.uid,fields);
        }
        return Map.of("state",state,"objects",objects);
    }
    private void restore(Map<String,Object> saved){
        state.clear();state.putAll(map(saved.get("state")));
        map(saved.get("objects")).forEach((uid,value)->{
            var e=ids.get(uid);
            if(e==null)return;
            var fields=map(value);
            for(var s:e.scripts){
                s.persistent.clear();s.persistent.putAll(map(fields.remove(s.file)));
            }
            fields.forEach(e::set);
            e.dirty.putAll(fields);changed.add(e);
        });
        emit("loaded",null);signal();
    }
    Object dispatch(String op,Map<String,Object> req) throws ReflectiveOperationException {
        int i=(int)num(req.get("index"),-1);
        double dt=num(req.get("dt"),0);
        switch(op){
            case "init" -> init(req);
            case "input" -> {
                player=i>=0?entities.get(i):null;
                previous=map(req.get("anterior"));
                Control c=controls.getOrDefault(i,defaultControl);
                var result=defaultControl.input(req,dt);
                if(c!=defaultControl&&c.enabled)invoke(c,()->{
                    var custom=c.input(req,dt);
                    if(custom.containsKey("acciones")&&!(custom.get("acciones") instanceof Map))
                        throw new IllegalArgumentException("acciones debe ser un mapa");
                    result.putAll(custom);
                });
                keys=map(result.get("acciones"));
                return result;
            }
            case "physics" -> {sync(req);for(var s:components)invoke(s,()->s.onPhysics(dt));}
            case "behavior" -> {
                var b=behaviors.get(i);
                var current=map(req.get("state"));
                if(b!=null)invoke(b,()->current.putAll(b.update(current,dt)));
                return current;
            }
            case "frame" -> frame(req,dt);
            case "sync" -> sync(req);
            case "snapshot" -> {return snapshot();}
            case "restore" -> restore(req);
            case "stop" -> {
                for(var s:components){invoke(s,s::onDisable);invoke(s,s::onDestroy);}
            }
            default -> throw new IllegalArgumentException(op);
        }
        for(var e:changed){
            command("set",e.index,new LinkedHashMap<>(e.dirty));
            e.dirty.clear();
        }
        changed.clear();
        var result=Map.of("commands",List.copyOf(commands),"state",state);
        commands.clear();
        return result;
    }
}
