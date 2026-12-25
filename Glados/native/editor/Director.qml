import QtQuick
import QtMultimedia

Item {
    id:dir
    property string sequence:""
    property real cursor:0
    property var clips:[]
    property var saved:new Map()
    property bool preview:false
    property bool previewPlaying:false
    property bool locked:!!conversation||!!sequence&&project.director?.[sequence]?.bloquear!==false
    property bool hideHud:false
    property real fade:0
    property string caption:""
    property string speaker:""
    property real remaining:0
    property string language:"es"
    property string voices:"es"
    property string interfaceLanguage:"es"
    property bool subtitles:true
    property bool names:true
    property bool descriptions:true
    property int fontSize:20
    property real opacityText:.65
    property var mix:({})
    property var sounds:[]
    property string conversation:""
    property int lineIndex:-1
    property var line:project.dialogos?.[conversation]?.[lineIndex]||null
    property var options:[]
    property var history:[]
    property int cameraIndex:-1
    property var cameraOrigin:null
    property real blend:1
    property real blendDuration:0
    property bool useCamera:cameraIndex>=0
    property var cameraNode:useCamera&&cameraIndex<nodes.count?nodes.objectAt(cameraIndex):null
    property real fov:60
    property real shake:0
    property real shakeTime:0
    property vector3d jitter:Qt.vector3d(0,0,0)
    property var buses:["Voces","Efectos","Ambiente","Música","Interfaz","Cinemáticas"]
    function start(){
        finish(false);stopAudio("");closeDialogue();history=[]
        shakeTime=0;jitter=Qt.vector3d(0,0,0)
        const cfg=project.idiomas||{}
        language=cfg.texto||"es";voices=cfg.voz||language;interfaceLanguage=cfg.interfaz||language
        mix=Object.assign({},project.mezcla||{});caption="";remaining=0
        const auto=Object.keys(project.director||{}).find(k=>project.director[k].inicio)
        if(auto)play(auto)
    }
    function trText(key,lang=interfaceLanguage,args={}){
        const t=project.traducciones||{}
        let value=t[lang]?.[key]??t[project.idiomas?.base||"es"]?.[key]??key??""
        if(typeof value==="object")value=value[args.n===1?"one":"other"]||key
        return String(value).replace(/\{(\w+)\}/g,(m,k)=>args[k]??m)
    }
    function say(text,seconds,who=""){
        caption=text;speaker=who;remaining=seconds
    }
    function volume(bus,value){mix=Object.assign({},mix,{[bus]:Math.max(0,Math.min(1,value))})}
    function voiceFile(v){
        if(typeof v==="string")return v
        const path=v?.[voices]
        return path&&motor.localPath(path)?path:v?.[project.idiomas?.base||"es"]||""
    }
    function audio(c,i=-1,owner="",offset=0){
        let path=voiceFile(c.clip)
        if(!path||!motor.localPath(path)){if(path)win.status="Audio ausente: "+path;return null}
        if(sounds.length>=48)removeAudio(sounds[0])
        let p=stream.createObject(dir,{track:c,source:motor.url(path),objectIndex:i,owner,
            loops:c.bucle?-1:1,playbackRate:c.velocidad||1,offsetMs:Math.round((offset+(c.recorte||0))*1000)})
        if(!p)return null
        sounds=sounds.concat([p]);if(!paused)p.play()
        return p
    }
    function removeAudio(p){
        if(!sounds.includes(p))return
        sounds=sounds.filter(v=>v!==p);p.stop();p.destroy()
    }
    function stopAudio(owner){
        for(let p of sounds.slice())if(!owner||p.owner===owner)removeAudio(p)
    }
    onVoicesChanged:if(line&&conversation)playVoice()
    Connections {
        target:win
        function onPausedChanged(){for(let p of dir.sounds)if(paused)p.pause();else p.play()}
    }
    Component {
        id:stream
        MediaPlayer {
            id:playerSound
            property var track
            property string owner
            property int objectIndex
            property int offsetMs:0
            property real endTime:Infinity
            property string bus:track?.canal||"Efectos"
            property real gain:1
            property real attenuation:{
                if(objectIndex<0||track?.espacial===false||objectIndex>=nodes.count)return 1
                const n=nodes.objectAt(objectIndex)
                if(!n)return 0
                const d=n.scenePosition.minus(view.camera.scenePosition).length()*.01
                const min=track?.minimo??1,max=track?.maximo??25
                return Math.max(0,Math.min(1,(max-d)/Math.max(.01,max-min)))
            }
            audioOutput:AudioOutput {
                muted:!win.sound
                volume:Math.min(1,(project.audio?.volumen??1)*(dir.mix[playerSound.bus]??1)*
                    (playerSound.track?.volumen??1)*playerSound.attenuation*playerSound.gain*
                    (dir.sounds.some(p=>p.bus==="Voces")&&["Ambiente","Música"].includes(playerSound.bus)?.35:1))
            }
            onPositionChanged:{
                const t=position/1000-(track?.recorte||0)
                gain=Math.max(0,Math.min(1,track?.entrada?t/track.entrada:1,track?.salida?((track.duracion||duration/1000)-t)/track.salida:1))
            }
            onMediaStatusChanged:{
                if(mediaStatus===MediaPlayer.LoadedMedia&&offsetMs>0)position=offsetMs
                if(mediaStatus===MediaPlayer.EndOfMedia||mediaStatus===MediaPlayer.InvalidMedia)dir.removeAudio(playerSound)
            }
            onErrorOccurred:(error,msg)=>{win.status="Audio · "+msg;dir.removeAudio(playerSound)}
        }
    }
    function talk(id){
        if(!project.dialogos?.[id]?.length){win.status="Diálogo inexistente: "+id;return}
        closeDialogue();conversation=id;go(0)
    }
    function closeDialogue(){
        stopAudio("dialogue");conversation="";lineIndex=-1;options=[];remaining=0;caption=""
    }
    function playVoice(){
        stopAudio("dialogue")
        if(line?.voz)audio({clip:line.voz,canal:"Voces"},-1,"dialogue")
    }
    function go(index){
        lineIndex=index
        if(!line){closeDialogue();return}
        history=history.concat([{quien:line.quien,texto:line.texto}])
        options=(line.opciones||[]).filter(o=>!o.requisito||gameplay.gameState["item:"+o.requisito])
        say(line.texto,line.duracion||3,line.quien||"");playVoice()
        if(line.evento)gameplay.fire(player,line.evento,conversation)
        if(line.animacion)gameplay.animate(gameplay.find(line.actor),line.animacion)
    }
    function next(choice){
        if(!line)return
        if(choice?.evento)gameplay.fire(player,choice.evento,conversation)
        go(choice?.siguiente??line.siguiente??lineIndex+1)
    }
    function camera(id,duration){
        const i=items.findIndex(o=>o.tipo==="camara"&&(o.uid===id||o.nombre===id))
        if(i<0){cameraIndex=-1;return}
        const source=view.camera
        cameraOrigin={position:source.scenePosition.times(1),rotation:source.sceneRotation.toEulerAngles()}
        blend=duration>0?0:1;blendDuration=duration;fov=items[i].fov||project.fov||60
        cameraIndex=i
    }
    function mixAngle(a,b,f){return a+((b-a+540)%360-180)*f}
    function pose(v,rotation){
        if(!cameraOrigin||blend>=1)return v
        let a=rotation?cameraOrigin.rotation:cameraOrigin.position,t=blend*blend*(3-2*blend)
        return rotation?Qt.vector3d(mixAngle(a.x,v.x,t),mixAngle(a.y,v.y,t),mixAngle(a.z,v.z,t)):a.times(1-t).plus(v.times(t))
    }
    function flatten(id,start,seen){
        const sequence=project.director?.[id]
        if(!sequence||seen.includes(id)){win.status="Secuencia inexistente o circular: "+id;return []}
        let result=[]
        for(let c of sequence.pistas||[]){
            if(c.mute)continue
            const t=(c.t||0)+start
            if(c.tipo==="secuencia")result=result.concat(flatten(c.valor,t,seen.concat([id])))
            else result.push(Object.assign({},c,{t}))
        }
        return result
    }
    function play(id,inspect=false){
        finish(false)
        if(!project.director?.[id]){win.status="Falta secuencia: "+id;return}
        sequence=id;preview=inspect;cursor=0
        clips=flatten(id,0,[]).sort((a,b)=>a.t-b.t)
        hideHud=!!project.director[id].ocultarHUD
        saved=new Map()
        evaluate(-1,0,false,inspect)
    }
    function restore(){
        for(let [i,s] of saved){
            const n=nodes.objectAt(i)
            if(!n)continue
            n.overrides=s.overrides;n.position=s.pos;n.eulerRotation=s.rot;n.visible=s.visible;n.scale=s.scale
            if(n.motion)n.motion.inspecting=false
            if(playing){
                gameplay.sync(i)
                if(i===player){focusPoint=gameplay.pos(i);motor.respawn({x:focusPoint.x,y:focusPoint.y,z:focusPoint.z})}
                else motor.moveCollider(i,gameplay.pos(i))
            }
        }
    }
    function finish(keep){
        if(preview||!keep)restore()
        for(let i of saved.keys()){
            const n=nodes.objectAt(i)
            if(n?.motion)n.motion.inspecting=false
        }
        saved.clear();stopAudio("director");cameraIndex=-1;sequence="";clips=[]
        preview=false;previewPlaying=false;fade=0;hideHud=false;cursor=0
        if(!conversation)caption=""
    }
    function seek(t){
        restore();stopAudio("director");cameraIndex=-1;caption="";fade=0
        cursor=Math.max(0,t);evaluate(-1,cursor,false,true)
    }
    function evaluate(old,t,skipping,silent){
        for(let c of clips){
            if(c.t>t)break
            const elapsed=t-c.t,d=Math.max(.001,c.duracion||1),start=c.t>old
            const i=items.findIndex(o=>o.uid===c.destino||o.nombre===c.destino)
            const n=i>=0?nodes.objectAt(i):null
            if(n&&!saved.has(i))saved.set(i,{pos:n.position.times(1),rot:n.eulerRotation.times(1),visible:n.visible,scale:n.scale.times(1),overrides:n.overrides})
            if(n&&["transformacion","propiedad","visible"].includes(c.tipo))gameplay.sync(i)
            let f=Math.min(1,elapsed/d)
            if(c.suave)f=f*f*(3-2*f)
            switch(c.tipo){
            case "camara":
                if(start)camera(c.destino,silent?0:c.transicion||0)
                if(c.fov)fov=c.fov
                break
            case "transformacion":
                if(n&&c.claves?.length){
                    assets.sample(i,c,f*d)
                    if(playing){
                        const p=gameplay.pos(i)
                        if(i===player){focusPoint=p;motor.respawn({x:p.x,y:p.y,z:p.z})}
                        else motor.moveCollider(i,p)
                    }
                }
                break
            case "animacion":
                if(n?.motion&&elapsed<=d){n.motion.inspecting=true;n.motion.seek(c.clip||0,(c.recorte||0)+elapsed*(c.velocidad||1))}
                else if(n?.motion&&old<=c.t+d)n.motion.inspecting=false
                break
            case "propiedad":
                if(n)n.overrides=Object.assign({},n.overrides,{[c.campo]:typeof c.valor==="number"?(c.desde??c.valor)*(1-f)+c.valor*f:c.valor})
                break
            case "visible":if(n)n.visible=!!c.valor;break
            case "fundido":fade=(c.desde||0)*(1-f)+c.valor*f;break
            case "hud":hideHud=!c.valor;break
            case "subtitulo":if(elapsed<d&&(!c.descripcion||descriptions))say(c.valor,d-elapsed,c.quien||"");break
            case "voz":case "audio":
                if(start&&!silent&&!skipping&&elapsed<d){
                    const p=audio(Object.assign({},c,{canal:c.canal||(c.tipo==="voz"?"Voces":"Efectos")}),i,"director",elapsed)
                    if(p)p.endTime=c.t+d
                }
                break
            case "evento":
                if(start&&!preview&&!silent&&(!skipping||c.permanente))gameplay.action(i,c)
                break
            }
        }
        for(let p of sounds.slice())if(p.owner==="director"&&t>=p.endTime)removeAudio(p)
    }
    function advance(dt,skip){
        if(!sequence)return
        const config=project.director[sequence],end=config.duracion||5
        const old=cursor;cursor=skip?end:Math.min(end,cursor+dt)
        evaluate(old,cursor,skip,false)
        if(cursor>=end){
            let id=sequence
            if(config.bucle&&!skip){play(id,preview);return}
            finish(config.conservar===true)
            if(playing)gameplay.fire(player,"sequenceEnd",id)
        }
    }
    function step(dt,a,prev){
        if(blend<1)blend=Math.min(1,blend+dt/blendDuration)
        if(remaining>0)remaining=Math.max(0,remaining-dt)
        if(shakeTime>0){shakeTime-=dt;jitter=Qt.vector3d(Math.random()-.5,Math.random()-.5,0).times(shake)}
        else jitter=Qt.vector3d(0,0,0)
        if(conversation){
            if(!options.length&&((a.usar&&!prev.usar)||(line?.auto&&!remaining&&!sounds.some(p=>p.owner==="dialogue"))))next(null)
            return
        }
        if(!remaining)caption=""
        advance(dt,a.omitir&&!prev.omitir)
    }
    FrameAnimation {running:dir.previewPlaying&&dir.preview;onTriggered:dir.advance(frameTime,false)}
}
