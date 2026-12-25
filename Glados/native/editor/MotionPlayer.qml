import QtQuick

QtObject {
    id:playerMotion
    required property var entityNode
    property var tracks:[]
    property var states:entityNode.spec.movimientos||({})
    property int activeClip:-1
    property string state:""
    property real elapsed:0
    property bool inspecting:false
    property var lastPosition:null
    property string forced:""
    property var bones:[]
    property var transition:[]
    property real blendTime:0
    property var rootStart:null
    property var rootLast:null
    function capture(){
        return bones.map(n=>({p:n.position.times(1),r:Qt.quaternion(n.rotation.scalar,n.rotation.x,n.rotation.y,n.rotation.z)}))
    }
    function blend(pose,weight,mask){
        bones.forEach((n,i)=>{
            const f=mask&&!mask.includes(n.objectName)?0:weight
            n.position=pose[i].p.times(1-f).plus(n.position.times(f))
            n.rotation=motor.blendRotation(pose[i].r,n.rotation,f)
        })
    }
    function extras(c,i,t,dt,wrap){
        if(!c||!playing)return
        if(c.capa&&tracks[c.capa.clip]?.duration){
            const base=capture(),layer=c.capa
            seek(layer.clip,elapsed%tracks[layer.clip].duration)
            const extra=capture()
            seek(i,t)
            const weight=Math.max(0,Math.min(1,layer.peso??1))
            bones.forEach((n,k)=>{
                const f=layer.huesos?.includes(n.objectName)?weight:0
                n.position=base[k].p.times(1-f).plus(extra[k].p.times(f))
                n.rotation=motor.blendRotation(base[k].r,extra[k].r,f)
            })
        }
        if(transition.length){
            blendTime+=dt
            const f=Math.min(1,blendTime/Math.max(.001,c.mezcla||0))
            blend(transition,f,null)
            if(f>=1)transition=[]
        }
        if(c.raiz){
            const root=bones.find(n=>n.objectName===c.raiz)
            if(root){
                const p=root.position.times(1)
                if(!rootStart)rootStart=p
                if(rootLast&&!wrap){
                    const delta=root.parent.mapPositionToScene(p).minus(root.parent.mapPositionToScene(rootLast)).times(.01)
                    const origin=gameplay.pos(entityNode.index)
                    const end=origin.plus(Qt.vector3d(delta.x,0,delta.z))
                    const fraction=motor.cast(origin,end,Qt.vector3d(.1,.1,.1),entityNode.index)
                    const pos=origin.plus(end.minus(origin).times(fraction))
                    gameplay.patch(entityNode.index,{x:pos.x,z:pos.z})
                }
                rootLast=p;root.position=Qt.vector3d(rootStart.x,p.y,rootStart.z)
            }
        }
        for(const chain of c.ik||[]){
            const target=gameplay.find(chain.destino),tip=bones.find(n=>n.objectName===chain.hueso)
            if(tip&&target>=0)motor.solveChain(tip,nodes.objectAt(target).scenePosition,chain.longitud||2,chain.peso??1)
        }
    }
    function trigger(name){
        if(!states[name]&&states["action:"+name])name="action:"+name
        if(!states[name])return
        forced=name;elapsed=0
    }
    function initialize(loader){
        activeClip=-1;state="";elapsed=0
        tracks=motor.motionTracks(loader)
        bones=motor.poseNodes(loader)
        if(tracks.length)step(0,false,false,{},{})
    }
    function seek(index,seconds){
        let t=tracks[index]?.timeline
        if(!t)return
        if(index!==activeClip){
            let old=tracks[activeClip]?.timeline
            if(old)old.enabled=false
            t.enabled=true;activeClip=index
        }
        t.currentFrame=Math.min(t.endFrame,Math.max(0,seconds*1000))
    }
    function reset(){state="";forced="";elapsed=0;lastPosition=null;inspecting=false;transition=[];rootStart=null;rootLast=null}
    function step(dt,moving,fast,actions,previous){
        if(!tracks.length||inspecting)return
        let next=moving&&fast&&states.run?"run":moving&&states.walk?"walk":"idle"
        // Una acción interrumpe la locomoción hasta terminar o soltar el botón.
        if(state.startsWith("action:")&&states[state]){
            let c=states[state]
            if(c.loop?actions[state.slice(7)]:elapsed<c.end-c.start)next=state
        }
        for(let key of Object.keys(states)){
            if(!key.startsWith("action:"))continue
            const a=key.slice(7)
            if(actions[a]&&!previous[a]){next=key;elapsed=0;break}
        }
        if(forced)next=forced
        if(next!==state){
            transition=playing&&state&&states[next]?.mezcla>0?capture():[]
            rootStart=null;rootLast=null;blendTime=0;state=next;elapsed=0
        }
        let c=states[state]
        if(!c&&Object.keys(states).length){
            if(activeClip>=0&&tracks[activeClip]?.timeline)tracks[activeClip].timeline.enabled=false
            activeClip=-1;return
        }
        let i=c?.clip??0,duration=tracks[i]?.duration||0
        if(!duration)return
        const start=c?.start||0,len=Math.max(.001,Math.min(duration,c?.end??duration)-start)
        const old=elapsed
        elapsed+=dt*(c?.speed??1)
        if(win.playing)for(let marker of c?.eventos||[]){
            if((marker.t>old||old===0&&marker.t===0)&&marker.t<=elapsed)
                gameplay.fire(entityNode.index,"animation",marker.nombre)
        }
        if(elapsed>=len)forced=""
        elapsed=(c?.loop??true)?elapsed%len:Math.min(elapsed,len)
        seek(i,start+elapsed)
        extras(c,i,start+elapsed,dt,elapsed<old)
    }
    property FrameAnimation automatic:FrameAnimation {
        running:!win.playing&&!playerMotion.inspecting&&playerMotion.tracks.length>0&&playerMotion.entityNode.visible
        onTriggered:playerMotion.step(frameTime,false,false,{},{})
    }
    property Connections events:Connections {
        target:win
        function onPlayingChanged(){playerMotion.reset()}
    }
}
