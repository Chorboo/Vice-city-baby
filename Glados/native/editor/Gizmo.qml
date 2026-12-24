import QtQuick
import QtQuick.Controls
import QtQuick3D

Item {
    id:overlay
    property var basis:[Qt.vector3d(1,0,0),Qt.vector3d(0,1,0),Qt.vector3d(0,0,1)]
    property var colors:["#f05753","#91c627","#468bee"]
    property vector3d pivot:obj?Qt.vector3d(obj.x,obj.y,obj.z).times(100):Qt.vector3d(0,0,0)
    property var camera:view.camera
    property vector3d origin:{
        let deps=[camera.sceneTransform,width,height,distance,cam.fieldOfView]
        return view.mapFrom3DScene(pivot)
    }
    Item {
        anchors.top:parent.top;anchors.right:parent.right;width:108;height:122
        Repeater {
            model:3
            delegate:Item {
                required property int index
                x:54;y:55
                property vector3d axis:overlay.basis[index]
                property real dx:axis.dotProduct(overlay.camera.right)*36
                property real dy:-axis.dotProduct(overlay.camera.up)*36
                Rectangle {
                    x:-Math.hypot(parent.dx,parent.dy);y:-1;width:-2*x;height:2;color:"#dedede"
                    rotation:Math.atan2(parent.dy,parent.dx)*180/Math.PI
                }
                Rectangle{x:-parent.dx-5;y:-parent.dy-5;width:10;height:10;radius:5;color:"#999"}
                Rectangle {
                    x:parent.dx-9;y:parent.dy-9;width:18;height:18;radius:9;color:overlay.colors[index]
                    Label {anchors.centerIn:parent;text:"XYZ"[index];color:"white";font.bold:true}
                    MouseArea {anchors.fill:parent;cursorShape:Qt.PointingHandCursor;onClicked:{flat=true;yaw=index===0?90:0;pitch=index===1?-89.99:0}}
                }
            }
        }
        Rectangle {x:48;y:49;width:12;height:12;color:"white";MouseArea{anchors.fill:parent;onClicked:{flat=false;yaw=26;pitch=-16}}}
        Label {anchors.bottom:parent.bottom;anchors.horizontalCenter:parent.horizontalCenter;text:flat?"Ortográfica":"Perspectiva";color:"white"}
    }
    Repeater {
        model:obj&&tool>0?3:0
        delegate:Item {
            id:handle;required property int index
            x:overlay.origin.x;y:overlay.origin.y;visible:overlay.origin.z>0
            property var entity:nodes.objectAt(selected)
            property vector3d axis:globalAxes||!entity?overlay.basis[index]:entity.mapDirectionToScene(overlay.basis[index])
            property real dx:axis.dotProduct(overlay.camera.right)*74
            property real dy:-axis.dotProduct(overlay.camera.up)*74
            Rectangle{
                height:3;width:Math.hypot(handle.dx,handle.dy);transformOrigin:Item.Left
                rotation:Math.atan2(handle.dy,handle.dx)*180/Math.PI;color:overlay.colors[index]
            }
            Rectangle{
                width:20;height:20;radius:tool===3?1:10;x:handle.dx-10;y:handle.dy-10
                color:overlay.colors[index];border.color:drag.containsMouse?"white":"#555"
                Label {anchors.centerIn:parent;text:"XYZ"[index];color:"white"}
                MouseArea{
                    id:drag;anchors.fill:parent;hoverEnabled:true;cursorShape:Qt.SizeAllCursor
                    property point start
                    property real amount:0
                    property vector3d direction
                    property real vx
                    property real vy
                    onPressed:m=>{
                        start=mapToItem(overlay,m.x,m.y);amount=0;direction=handle.axis;vx=handle.dx;vy=handle.dy
                    }
                    onPositionChanged:m=>{
                        if(!pressed)return
                        let pt=mapToItem(overlay,m.x,m.y)
                        let delta=((pt.x-start.x)*vx+(pt.y-start.y)*vy)/Math.max(1,Math.hypot(vx,vy))
                        amount=delta*(tool===2?.012:distance*1.35/overlay.height)
                        let increment=tool===2?Math.PI/12:.5
                        if(snap)amount=Math.round(amount/increment)*increment
                        handle.entity.reset()
                        if(tool===1)handle.entity.position=overlay.pivot.plus(direction.times(amount*100))
                        if(tool===2)handle.entity.rotate(amount*57.29578,direction,Node.SceneSpace)
                        if(tool===3)handle.entity.scale=Qt.vector3d(1,1,1).plus(overlay.basis[index].times(amount/Math.max(.001,obj[["ancho","alto","fondo"][index]]||1)))
                    }
                    onCanceled:handle.entity.reset()
                    onReleased:{
                        if(!amount)return
                        let rot=handle.entity.eulerRotation.times(Math.PI/180),a=items.slice()
                        let ids=new Set(selection.map(i=>items[i].uid))
                        if(tool===1)for(let k=0;k<a.length;k++){
                            let prev=ids.size
                            for(let item of a)if(item.padre&&ids.has(item.padre))ids.add(item.uid)
                            if(prev===ids.size)break
                        }
                        for(let i=0;i<a.length;i++){
                            if(!ids.has(a[i].uid)||a[i].bloqueado)continue
                            let o=Object.assign({},a[i])
                            if(tool===1){o.x+=direction.x*amount;o.y+=direction.y*amount;o.z+=direction.z*amount}
                            if(tool===2){
                                let r=(o.rot||[0,0,0]).slice();r[index]+=amount
                                o.rot=i===selected?[rot.x,rot.y,rot.z]:r
                            }
                            if(tool===3){let key=["ancho","alto","fondo"][index];o[key]=Math.max(.001,(o[key]||1)+amount)}
                            a[i]=o
                        }
                        handle.entity.reset();editCopy(a)
                    }
                }
            }
        }
    }
}
