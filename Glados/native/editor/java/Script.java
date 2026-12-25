package glados;

import java.util.*;
import java.util.function.Consumer;

/** Un componente por archivo y entidad. Las instancias solo viven durante Play. */
public abstract class Script {
    protected Game game;
    protected Entity self;
    protected Map<String,Object> properties;
    public final Map<String,Object> persistent=new LinkedHashMap<>();
    boolean enabled=true;
    String file;
    public void onCreate(){}
    public void onEnable(){}
    public void onReady(){}
    public void onPhysics(double dt){}
    public void onUpdate(double dt){}
    public void onLateUpdate(double dt){}
    public void onInteract(Entity actor){}
    public void onTriggerEnter(Entity other){}
    public void onTriggerExit(Entity other){}
    public void onCollisionEnter(Entity other){}
    public void onCollisionStay(Entity other){}
    public void onCollisionExit(Entity other){}
    public void onAnimationEvent(String name){}
    public void onDisable(){}
    public void onDestroy(){}
    protected final Entity reference(String key){return game.find(String.valueOf(properties.get(key)));}
    protected final double number(String key,double fallback){return Game.num(properties.get(key),fallback);}
    protected final Runnable listen(String key,Consumer<Object> callback){return game.listen(this,key,callback);}
    protected final Runnable after(double seconds,Runnable callback){return game.timer(this,seconds,false,callback);}
    protected final Runnable every(double seconds,Runnable callback){return game.timer(this,seconds,true,callback);}
    protected final void log(Object value){game.log(file+" · "+value);}
}
