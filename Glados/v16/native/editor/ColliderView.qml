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
    property bool huge:(shown.w*shown.h*shown.d)>8000
    property bool custom:kind==="esfera"||kind==="cilindro"||kind==="cono"
    signal handleDrag(int axis,real delta,bool push)
    property color wireColor:colliderSelected?"#ffe26b":trig?"#ffb454":dyn?"#ff6e8c":"#4be6b4"
    property real thickness:colliderSelected?2.6:1.2

    position:Qt.vector3d((spec.x||0)*100+(shown.x||shown.ox||0)*100,
                         (spec.y||0)*100+(shown.y||shown.oy||0)*100,
                         (spec.z||0)*100+(shown.z||shown.oz||0)*100)
    eulerRotation:Qt.vector3d((shown.rx||0)*57.29578,(shown.ry||0)*57.29578,(shown.rz||0)*57.29578)
    visible:active

    Node {visible:root.active&&!root.custom&&!root.huge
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
                        property real px:ex?0:ca*root.shown.w*50
                        property real py:ey?0:cb*root.shown.h*50
                        property real pz:(!ex&&!ey)?0:((ey?cb:ca)*root.shown.d*50)
                        position:Qt.vector3d(px,py,pz)
                        rotation:ex?Qt.vector3d(0,0,0):ey?Qt.vector3d(90,0,0):Qt.vector3d(0,0,90)
                        Model {
                            source:"#Cube";scale:Qt.vector3d(root.thickness,len,root.thickness)
                            rotation:ex?Qt.vector3d(0,0,90):Qt.vector3d(0,0,0)
                            materials:DefaultMaterial{diffuseColor:root.wireColor;opacity:root.colliderSelected?1:.55;lighting:DefaultMaterial.NoLighting}
                        }
                    }
                }
            }
        }
    }

    // Tiradores 3D para escalar o desplazar la colisión seleccionada arrastrando.
}
