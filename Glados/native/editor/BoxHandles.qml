import QtQuick
import QtQuick.Controls

Item {
    id:overlay
    clip:true
    property var node:visible?nodes.objectAt(selected)?.boxNode:null
    property var drag:null
    property var axes:[Qt.vector3d(1,0,0),Qt.vector3d(0,1,0),Qt.vector3d(0,0,1)]
    // Proyectar aristas y caras con la misma transformación, también al orbitar.
    property var points:{
        if(!node||!node.parent.visible)return []
        let deps=[view.camera.sceneTransform,cam.fieldOfView,width,height,distance,node.sceneTransform]
        let size=node.box.size,out=[]
        function project(p){return view.mapFrom3DScene(node.mapPositionToScene(p))}
        for(let i=0;i<8;i++)out.push(project(Qt.vector3d((i&1?50:-50)*size[0],(i&2?50:-50)*size[1],(i&4?50:-50)*size[2])))
        for(let a=0;a<3;a++)for(let sign of [-1,1])out.push(project(axes[a].times(sign*50*size[a])))
        return out
    }
    function end(commit){
        const value=boxDraft,old=drag
        drag=null;boxDraft=null
        if(commit&&value&&old&&old.index===selected)updateCollision(boxValues(value))
    }
    onVisibleChanged:if(!visible&&drag)end(false)
    Shortcut {sequence:"Esc";enabled:overlay.visible;onActivated:{overlay.end(false);colliderEdit=false}}
    Repeater {
        model:overlay.points.length?12:0
        Rectangle {
            required property int index
            property int bit:1<<Math.floor(index/4)
            property int start:(index%bit)+Math.floor((index%4)/bit)*bit*2
            property var a:overlay.points[start]
            property var b:overlay.points[start+bit]
            visible:!!a&&!!b&&a.z>0&&b.z>0
            x:a?.x||0;y:(a?.y||0)-1;height:2;color:"#68ffab"
            width:visible?Math.hypot(b.x-a.x,b.y-a.y):0
            transformOrigin:Item.Left;rotation:visible?Math.atan2(b.y-a.y,b.x-a.x)*180/Math.PI:0
            antialiasing:true;border.width:0
        }
    }
    Repeater {
        model:overlay.points.length?6:0
        Item {
            id:face
            objectName:index===3?"boxTop":""
            required property int index
            property int axis:Math.floor(index/2)
            property int side:index%2?1:-1
            property var point:overlay.points[8+index]
            visible:!!point&&point.z>0
            x:(point?.x||0)-9;y:(point?.y||0)-9;width:18;height:18
            Rectangle {
                anchors.centerIn:parent;width:mouse.containsMouse||mouse.pressed?14:10;height:width;radius:width/2
                border.width:2;border.color:"#102d27";color:mouse.pressed?"#ffe27c":mouse.containsMouse?"white":"#79ffad"
            }
            MouseArea {
                id:mouse;anchors.fill:parent;hoverEnabled:true;cursorShape:Qt.SizeAllCursor
                onPressed:m=>{
                    const node=overlay.node,axis=face.axis,b=colliderBox(obj),v=overlay.axes[axis]
                    const origin=node.mapPositionToScene(v.times(face.side*50*b.size[axis]))
                    const dir=node.mapDirectionToScene(v).normalized()
                    const a=view.mapFrom3DScene(origin),q=view.mapFrom3DScene(origin.plus(dir.times(1)))
                    const dx=q.x-a.x,dy=q.y-a.y,len=dx*dx+dy*dy
                    if(len<.00001){win.status="Gira la cámara para ver ese eje";return}
                    overlay.drag={index:selected,base:b,start:mapToItem(overlay,m.x,m.y),dx,dy,len,
                        local:node.parent.mapDirectionFromScene(dir),move:!!(m.modifiers&Qt.ShiftModifier),
                        depth:flat?0:dir.dotProduct(view.camera.forward)/Math.max(1,origin.minus(view.camera.scenePosition).dotProduct(view.camera.forward))}
                }
                onPositionChanged:m=>{
                    let d=overlay.drag
                    if(!pressed||!d)return
                    const pt=mapToItem(overlay,m.x,m.y),t=((pt.x-d.start.x)*d.dx+(pt.y-d.start.y)*d.dy)/d.len
                    const delta=t/Math.max(.05,1+(1-t)*d.depth)/100
                    boxDraft=overlay.resized(d.base,face.axis,face.side,delta,d.local,d.move)
                }
                onReleased:overlay.end(true)
                onCanceled:overlay.end(false)
            }
        }
    }
    function resized(base,axis,side,delta,local,move){
        const size=base.size.slice(),old=size[axis]
        if(!move)size[axis]=Math.max(.001,old+side*delta)
        const shift=move?delta:side*(size[axis]-old)/2
        return {size,rot:base.rot,pos:base.pos.map((v,i)=>v+shift*[local.x,local.y,local.z][i])}
    }
}
