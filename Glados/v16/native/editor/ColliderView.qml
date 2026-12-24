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
    property bool huge:(shown.w*shown.h*shown.d)>500000
    property color wireColor:colliderSelected?"#ffe26b":trig?"#ffb454":dyn?"#ff6e8c":"#4be6b4"

    position:Qt.vector3d((spec.x||0)*100+(shown.x||shown.ox||0)*100,
                         (spec.y||0)*100+(shown.y||shown.oy||0)*100,
                         (spec.z||0)*100+(shown.z||shown.oz||0)*100)
    eulerRotation:Qt.vector3d((shown.rx||0)*57.29578,(shown.ry||0)*57.29578,(shown.rz||0)*57.29578)
    visible:active&&!huge

    property var wire:active&&!huge?motor.wireBox(shown.w,shown.h,shown.d):null
    Model {
        visible:!!root.wire
        geometry:root.wire
        castsShadows:false
        receivesShadows:false
        materials:DefaultMaterial{
            diffuseColor:root.wireColor
            lighting:DefaultMaterial.NoLighting
        }
    }

    // Manijas visuales para moldear el tamaño (ejes X/Y/Z).
    Node {
        visible:root.colliderSelected&&!playing
        Model {
            source:"#Cube";position:Qt.vector3d(root.shown.w*50,0,0)
            scale:Qt.vector3d(.08,.08,.08)
            materials:DefaultMaterial{diffuseColor:"#ff899c";lighting:DefaultMaterial.NoLighting}
        }
        Model {
            source:"#Cube";position:Qt.vector3d(0,root.shown.h*50,0)
            scale:Qt.vector3d(.08,.08,.08)
            materials:DefaultMaterial{diffuseColor:"#70dfaf";lighting:DefaultMaterial.NoLighting}
        }
        Model {
            source:"#Cube";position:Qt.vector3d(0,0,root.shown.d*50)
            scale:Qt.vector3d(.08,.08,.08)
            materials:DefaultMaterial{diffuseColor:"#81afff";lighting:DefaultMaterial.NoLighting}
        }
    }
}
