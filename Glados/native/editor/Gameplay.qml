import QtQuick

Item {
    id:session
    property var events:[]
    property var pending:[]
    property var candidates:[]
    property var contacts:new Map()
    property var links:new Map()
    property var gameState:({})
    property var index:new Map()
    property int target:-1
    property int held:-1
    property real progress:0
    property int taps:0
    property real lastTap:0
    property bool completed:false
    property string prompt:""
    property bool debug:false
    property real accumulator:0
    property bool saving:false
    property var disabled:new Set()
    property var cooldown:new Map()
    property var patches:({})
    property var dirtyNodes:new Set()
    property bool dragging:false
    property real dragHeight:0
    property var joints:new Map()
    property real timeScale:1
    function find(key){return index.get(key)??-1}
    function pos(i){return nodes.objectAt(i).position.times(.01)}
    function start(){
        events=[];pending=[];candidates=[];contacts=new Map();links=new Map()
        held=-1;target=-1;progress=0;taps=0;completed=false;prompt="";accumulator=0
        disabled=new Set();cooldown=new Map();patches={};gameState={};saving=false;timeScale=1
        index=new Map();dirtyNodes.clear();joints.clear();dragging=false
        const actorEvents=items.some(o=>isActor(o)&&(o.scripts?.length||o.eventos?.length||o.controlJava||o.comportamientoJava))
        items.forEach((o,i)=>{
            index.set(o.uid||"#"+i,i)
            if(o.nombre&&!index.has(o.nombre))index.set(o.nombre,i)
            if(o.activo!==false&&(o.interaccion||o.eventos?.length||colData(o)?.trigger||o.scripts?.length||
                o.comportamientoJava||actorEvents&&collisionHas(o)&&o.tipo!=="camara"))
                candidates.push(i)
        })
        director.start()
        items.forEach((o,i)=>{if(o.audio?.alIniciar)nodes.objectAt(i)?.syncAudio()})
        accept(motor.session("start",{}))
        for(let i of candidates)fire(i,"ready","")
    }
    function stop(){
        director.finish(false);director.stopAudio("");director.closeDialogue()
        links.clear();events=[];pending=[];held=-1;prompt="";debug=false
    }
    function fire(i,key,data){
        events.push({uid:items[i]?.uid||"#"+i,key,data})
        if(debug)consoleText=(consoleText+"\n"+playTime.toFixed(2)+" · "+items[i]?.nombre+" · "+key).slice(-20000)
        for(let a of items[i]?.eventos||[])if(a.cuando===key)
            pending.push({time:playTime+Math.max(0,+a.retraso||0),i,a})
    }
    function action(i,a){
        let j=a.destino?find(a.destino):i,v=a.valor
        if(a.destino&&j<0){win.status="Referencia rota: "+a.destino;return}
        switch(a.accion){
        case "evento":events.push({key:String(v),uid:items[j]?.uid,data:items[i]?.uid||""});break
        case "recoger":fire(i,"give",String(v||items[i].uid));patch(i,{visible:false,collider:false});break
        case "equipar":events.push({key:"equip",slot:a.campo||"mano",data:String(v)});break
        case "arrastrar":grab(j,true);break
        case "mision":events.push({key:"quest",data:String(v),status:a.estado||"activa"});break
        case "guardar":saving=true;break
        case "propiedad":case "mover":
            if(typeof v==="string"){try{v=JSON.parse(v)}catch(e){}}
            patch(j,a.accion==="mover"?v:{[a.campo]:v});break
        case "empujar":motor.impulse(j,cam.forward.times(+v||5));break
        case "agarrar":grab(j);break
        case "soltar":drop(+v||0);break
        case "animacion":animate(j,v);break
        case "audio":director.audio({clip:v,canal:"Efectos"},j);break
        case "dialogo":director.talk(v);break
        case "secuencia":director.play(v);break
        case "mensaje":director.say(v,3);break
        case "camara":director.camera(v,+(a.duracion||0));break
        case "tiempo":timeScale=Math.max(.01,Math.min(3,Number(v)||1));break
        case "sacudida":director.shake=Number(v)||5;director.shakeTime=a.duracion||.35;break
        }
    }
    function patch(i,p){
        let node=nodes.objectAt(i)
        if(!node||!p||typeof p!=="object")return
        const o=items[i]
        if(p.x!==undefined||p.y!==undefined||p.z!==undefined){
            const old=pos(i),x=p.x??old.x,y=p.y??old.y,z=p.z??old.z
            if(![x,y,z].every(Number.isFinite))return
            node.position=Qt.vector3d(x,y,z).times(100)
            if(playing){
                if(i===player){focusPoint=pos(i);motor.respawn({x,y,z})}
                else motor.moveCollider(i,pos(i))
            }
        }
        if(p.rot?.length===3&&p.rot.every(Number.isFinite))node.turn(p.rot)
        if(p.visible!==undefined)node.visible=!!p.visible
        if(p.activo===false)node.visible=false
        if(p.collider!==undefined&&playing){
            if(p.collider)disabled.delete(i);else disabled.add(i)
            motor.bodyActive(i,!!p.collider)
        }
        if(o.uid)patches[o.uid]=Object.assign({},patches[o.uid],p)
        sync(i)
        const visual=["color","colorNativo","colorLuz","luz","emision","opacidad","metalico","rugosidad","particulas","ancho","alto","fondo"]
        if(visual.some(k=>k in p))node.overrides=Object.assign({},node.overrides,p)
    }
    function sync(i){if(playing)dirtyNodes.add(i)}
    function flush(rows){
        for(let i of dirtyNodes){
            const n=nodes.objectAt(i),p=pos(i),r=n.eulerRotation
            rows.push([i,p.x,p.y,p.z,Object.assign({},n.overrides,{visible:n.visible,collider:!disabled.has(i),
                rot:[r.x,r.y,r.z].map(a=>a*Math.PI/180)})])
        }
        dirtyNodes.clear()
        return rows
    }
    function animate(i,v){
        const node=nodes.objectAt(i),clip=items[i]?.anims?.find(c=>c.nombre===v)
        if(clip){
            animated=animated.filter(p=>p[0]!==i).concat([[i,clip,playTime]])
        }else if(node?.motion)node.motion.trigger(v)
    }
    function accept(result){
        if(result.state)gameState=result.state
        for(let [op,i,v] of result.commands||[]){
            switch(op){
            case "log":win.status=String(v);console.log(String(v));break
            case "set":patch(i,v);break
            case "impulse":motor.impulse(i,Qt.vector3d(...v));break
            case "animate":animate(i,v);break
            case "sound":director.audio({clip:v},i);break
            case "timeline":director.play(v);break
            case "dialogue":director.talk(v);break
            case "camera":director.camera(v,0);break
            case "message":director.say(v,3);break
            case "save":saving=true;break
            case "grab":grab(i);break
            case "drop":drop(v);break
            case "attach":{
                let parent=nodes.objectAt(v[0])
                if(parent&&i!==v[0]){
                    let anchor=motor.socket(parent,v[1])
                    links.set(i,anchor?.scenePosition?anchor:parent)
                    motor.bodyActive(i,false)
                }
                break
            }
            case "joint":joints.set(i,v);break
            case "detach":links.delete(i);joints.delete(i);motor.bodyActive(i,!disabled.has(i));break
            case "volume":director.volume(v[0],v[1]);break
            case "action":action(i,v);break
            }
        }
    }
    function save(){
        if(held>=0)drop(0)
        let world={health,score,checkpoint,player:items[player]?.uid,patches,history:director.history}
        if(dirtyNodes.size)motor.session("sync",{poses:flush([])})
        motor.session("save",world)
        saving=false
    }
    function load(){
        const result=motor.session("load",{}),w=result.world
        if(!w)return
        director.finish(false);director.stopAudio("");director.closeDialogue()
        pending=[];events=[];links.clear();joints.clear();held=-1;contacts.clear();cooldown.clear()
        disabled.clear();dirtyNodes.clear()
        items.forEach((o,i)=>{
            let n=nodes.objectAt(i)
            n.overrides={};n.reset()
            motor.bodyActive(i,colData(o)?.visible!==false)
            motor.moveCollider(i,pos(i))
        })
        const n=actors.findIndex(a=>items[a.index]?.uid===w.player)
        if(n>=0)switchActor(n)
        health=w.health;score=w.score;checkpoint=w.checkpoint;director.history=w.history||[]
        patches={}
        for(let uid of Object.keys(w.patches||{}))if(find(uid)>=0)patch(find(uid),w.patches[uid])
        accept(result)
        prompt=""
    }
    function grab(i,drag=false){
        if(i<0||i===player||!items[i]||held>=0)return
        dragging=drag;dragHeight=pos(i).y
        held=i;motor.bodyActive(i,false);fire(i,"grab",items[player]?.uid)
    }
    function drop(force){
        if(held<0)return
        const i=held;held=-1
        motor.moveCollider(i,pos(i));motor.bodyActive(i,!disabled.has(i))
        motor.impulse(i,cam.forward.times(force));fire(i,"drop",items[player]?.uid)
    }
    function carry(){
        for(const [i,[parent,length]] of joints){
            const origin=pos(parent),delta=pos(i).minus(origin)
            if(delta.length()>.0001){
                const p=origin.plus(delta.normalized().times(length))
                patch(i,{x:p.x,y:p.y,z:p.z})
            }
        }
        for(const [i,node] of links){
            if(!node){links.delete(i);continue}
            nodes.objectAt(i).position=node.scenePosition
            nodes.objectAt(i).rotation=node.sceneRotation
            motor.moveCollider(i,pos(i));sync(i)
        }
        if(held<0)return
        const o=items[held],b=colliderBox(o),half=Qt.vector3d(...b.size).times(.5)
        const start=dragging?Qt.vector3d(focusPoint.x,dragHeight,focusPoint.z):focusPoint.plus(Qt.vector3d(0,.35,0))
        const dir=dragging?Qt.vector3d(cam.forward.x,0,cam.forward.z).normalized():cam.forward
        const delta=dir.times(o.interaccion?.alcance??1.5)
        const fraction=motor.cast(start,start.plus(delta),half,held)
        const p=start.plus(delta.times(Math.max(0,fraction-.01)))
        nodes.objectAt(held).position=p.times(100);motor.moveCollider(held,p);sync(held)
    }
    function interact(dt,a,prev){
        let best=-1,rank=-Infinity
        const playerId=items[player]?.uid,body=items[player],s=colliderBox(body)
        const playerBox=colData(body)||{}
        const playerLayer=1<<((playerBox.capa||project.mundo?.capa||1)-1)
        const playerMask=playerBox.mascara??project.mundo?.mascara??65535
        const center=focusPoint.plus(Qt.vector3d(...s.pos))
        const origin=cam.scenePosition.times(.01)
        for(let i of candidates){
            if(i===player)continue
            let o=items[i],c=o.interaccion,b=colliderBox(o),n=nodes.objectAt(i)
            let p=pos(i).plus(Qt.vector3d(...b.pos)),v=p.minus(focusPoint),d=v.length()
            const enabled=!disabled.has(i)&&n.visible
            const box=colData(o)||{},delta=p.minus(center)
            const touching=player>=0&&!disabled.has(i)&&box.visible!==false&&
                !!(playerLayer&(box.mascara??65535))&&!!(playerMask&(1<<((box.capa||1)-1)))&&
                [delta.x,delta.y,delta.z].every((x,k)=>Math.abs(x)<=(s.size[k]+b.size[k])*.5+.002)
            const inside=player>=0&&(colData(o)?.trigger?touching:enabled&&d<=(c?.distancia??2.5))
            const last=contacts.get(i)||{}
            if(inside!==!!last.inside){
                fire(i,inside?"enter":"exit",playerId)
                if(box.trigger)fire(player,inside?"enter":"exit",o.uid)
            }
            if(!box.trigger&&collisionHas(o)&&(touching||last.touching)){
                const event=touching?(last.touching?"stay":"collision"):"leave"
                fire(i,event,playerId);fire(player,event,o.uid)
            }
            contacts.set(i,{inside,touching})
            if(!c||!enabled||!inside||c.activa===false||playTime<(cooldown.get(i)||0))continue
            if(c.tipo==="auto"){if(!last.inside)use(i);continue}
            const dot=cam.forward.dotProduct(p.minus(origin).normalized())
            if(c.mirar&&dot<Math.cos((c.angulo??45)*Math.PI/180))continue
            if(c.vision&&motor.cast(origin,p,Qt.vector3d(0,0,0),i)<.999)continue
            let r=(c.prioridad||0)*100+dot*2-d
            if(r>rank){rank=r;best=i}
        }
        if(held>=0){
            prompt=director.trText("Soltar") + " · E  /  "+director.trText("Lanzar")+" · Q"
            if(a.usar&&!prev.usar)drop(0)
            else if(a.lanzar&&!prev.lanzar)drop(items[held].interaccion?.fuerza??8)
            return true
        }
        if(target!==best){progress=0;completed=false;taps=0;target=best}
        if(best<0){prompt="";return false}
        const o=items[best],c=o.interaccion,key=c.tecla||"usar"
        const action=o.acciones?.[key]?best+":"+key:key
        const down=a[action],press=down&&!prev[action],release=!down&&prev[action]
        const button=(o.acciones?.[key]||project.entrada?.acciones?.[key]||bindings[key]||[key])[0]
        prompt="["+String(button).replace(/^Key/,"")+"] "+director.trText(c.texto||o.nombre)
        let go=press
        if(c.tipo==="mantener"){
            progress=down?Math.min(1,progress+dt/Math.max(.05,c.duracion??1)):0
            if(!down)completed=false
            go=progress>=1&&!completed
            if(go)completed=true
        }else if(c.tipo==="soltar")go=release
        else if(c.tipo==="repetir"){
            if(playTime-lastTap>.5)taps=0
            if(press){taps++;lastTap=playTime}
            go=taps>=(c.pulsos||3);if(go)taps=0
        }
        if(go)use(best)
        return true
    }
    function use(i){
        const c=items[i].interaccion
        if(c.requisito&&!gameState["item:"+c.requisito]){director.say(c.aviso||"Necesitas una llave",2);return}
        fire(i,"interact",items[player]?.uid)
        if(c.accion)action(i,c)
        cooldown.set(i,playTime+(c.espera||0))
    }
    function frame(dt,a,prev,rows){
        let consumed=director.locked
        if(!consumed)consumed=interact(dt,a,prev)
        else prompt=""
        carry()
        director.step(dt,a,prev)
        let due=pending.filter(p=>p.time<=playTime)
        pending=pending.filter(p=>p.time>playTime)
        for(let p of due)action(p.i,p.a)
        const queue=events;events=[]
        accept(motor.session("frame",{dt,poses:flush(rows),events:queue}))
        if(saving)save()
        return consumed
    }
}
