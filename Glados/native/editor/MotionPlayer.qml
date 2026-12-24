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
    function initialize(loader){
        activeClip=-1;state="";elapsed=0
        tracks=motor.motionTracks(loader)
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
    function reset(){state="";elapsed=0;lastPosition=null;inspecting=false}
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
        if(next!==state){state=next;elapsed=0}
        let c=states[state]
        if(!c&&Object.keys(states).length){
            if(activeClip>=0&&tracks[activeClip]?.timeline)tracks[activeClip].timeline.enabled=false
            activeClip=-1;return
        }
        let i=c?.clip??0,duration=tracks[i]?.duration||0
        if(!duration)return
        const start=c?.start||0,len=Math.max(.001,Math.min(duration,c?.end??duration)-start)
        elapsed+=dt*(c?.speed??1)
        elapsed=(c?.loop??true)?elapsed%len:Math.min(elapsed,len)
        seek(i,start+elapsed)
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
