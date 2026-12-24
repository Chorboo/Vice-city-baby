import QtQuick
import QtQuick3D

Node {
    id:root
    required property var spec
    required property int index
    property bool editor:!playing&&colliderEdit&&page===0
    property bool debug:playing&&collisions
    property bool active:editor||debug
    property bool trig:!!spec.colision?.trigger
    property bool dyn:!!spec.colision?.dinamico||!!spec.dinamico
    property bool colliderSelected:editor&&selection.includes(index)
    property string kind:collisionShape(spec)
    property var box:colliderBox(spec)
    property var live:debug?win.colliderShapes.find(b=>Math.abs(b.x/100-(spec.x+(b.ox||0)))<.04
                                                     &&Math.abs(b.z/100-(spec.z+(b.oz||0)))<.04):null
    property var shown:live||box
    property bool custom:kind==="esfera"||kind==="cilindro"||kind==="cono"
    property color wireColor:colliderSelected?"#ffe26b":trig?"#ffb454":dyn?"#ff6e8c":"#4be6b4"
    property real thickness:colliderSelected?3.2:1.8

    position:Qt.vector3d((spec.x||0)*100+(shown.x||shown.ox||0)*100,
                         (spec.y||0)*100+(shown.y||shown.oy||0)*100,
                         (spec.z||0)*100+(shown.z||shown.oz||0)*100)
    eulerRotation:Qt.vector3d((shown.rx||0)*57.29578,(shown.ry||0)*57.29578,(shown.rz||0)*57.29578)
    visible:active

    Model {
        id:fill;source:({esfera:"#Sphere",cilindro:"#Cylinder",cono:"#Cone"})[root.kind]||"#Cube"
        scale:Qt.vector3d(root.shown.w,root.shown.h,root.shown.d).times(100)
        materials:DefaultMaterial{
            diffuseColor:root.wireColor
            opacity:root.colliderSelected?.11:.045
            lighting:DefaultMaterial.NoLighting
            cullMode:Material.NoCulling
        }
    }
    // Bordes individuales: doce aristas de la caja, sin afectar al resto de la escena.
    Node {visible:root.active&&!root.custom
        Repeater3D {
            model:["x","y","z"]
            delegate:Node {
                required property string modelData
                property bool ex:modelData==="x"
                property bool ey:modelData==="y"
                property real len:(ex?root.shown.w:ey?root.shown.h:root.shown.d)*100
                property vector3d axis:Qt.vector3d(ex?1:0,ey?1:0,ex||ey?0:1)
                Repeater3D {
                    model:4
                    Node {
                        required property int index
                        property int ca:(index&1)?1:-1
                        property int cb:(index&2)?1:-1
                        property real px:(ey?ca*root.shown.w:ex?0:ca*root.shown.w)*50
                        property real py:(ex?cb*root.shown.h:ey?0:-cb*root.shown.h)*50
                        property real pz:((ey ? cb * root.shown.d : (ex ? ca * root.shown.d : cb * root.shown.d))) * 50
                        position:Qt.vector3d(px,py,pz)
                        rotation:axis.zAxis?Qt.vector3d(0,0,0):axis.yAxis?Qt.vector3d(90,0,0):Qt.vector3d(0,0,90)
                        Model {
                            source:"#Cube";scale:Qt.vector3d(root.thickness,len,root.thickness)
                            materials:DefaultMaterial{diffuseColor:root.wireColor;opacity:root.colliderSelected?1:.55;lighting:DefaultMaterial.NoLighting}
                        }
                    }
                }
            }
        }
    }

    // Tiradores 3D para escalar o desplazar la colisión seleccionada arrastrando.
    Node {visible:root.editor&&root.colliderSelected
        Repeater3D {
            model:3
            Node {
                required property int index
                property vector3d dir:[Qt.vector3d(1,0,0),Qt.vector3d(0,1,0),Qt.vector3d(0,0,1)][index]
                property real half:root.shown[["w","h","d"][index]]*50
                property real sign:handle.push?1:-1
                position:dir.times((root.editor&&handle.push?half+6:half+6)*sign)
                Model {
                    source:"#Sphere";scale:Qt.vector3d(6,6,6)
                    materials:DefaultMaterial{diffuseColor:["#ff899c","#70dfaf","#81afff"][index];lighting:DefaultMaterial.NoLighting}
                }
                MouseArea {
                    id:handle;anchors.fill:parent;hoverEnabled:true
                    property real start:0;property real base:0;property bool push:false
                    cursorShape:Qt.SizeAllCursor
                    onClicked:m=>{if(m.modifiers&Qt.ShiftModifier)push=!push}
                    onPressed:m=>{
                        start=mapToItem(arena,m.x,m.y).y;push=!!(m.modifiers&Qt.ShiftModifier)
                        base=push?root.box[["x","y","z"][index]]||0:root.box[["w","h","d"][index]]||1
                    }
                    onPositionChanged:m=>{
                        if(!pressed)return
                        let delta=(mapToItem(arena,m.x,m.y).y-start)*distance*.004
                        if(win.snap)delta=Math.round(delta/.5)*.5
                        if(push)win.collisionOffset(index,base+delta)
                        else win.setCollider(["ancho","alto","fondo"][index],Math.max(.01,base+delta*2))
                    }
                }
            }
        }
    }
}
