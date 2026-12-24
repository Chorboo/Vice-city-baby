import QtQuick
import QtQuick3D

Node {
    id:root
    required property var spec
    required property int index
    property bool editor:!playing&&colliderEdit&&page===0
    property bool debug:playing&&collisions
    // En modo edición Unity muestra únicamente el collider del objeto
    // seleccionado; en modo depuración sí muestra todos los cuerpos.
    property bool active:(editor&&colliderSelected)||debug
    property bool trig:!!spec.colision?.trigger
    property bool dyn:!!spec.colision?.dinamico||!!spec.dinamico
    property bool colliderSelected:editor&&selection.includes(index)
    property string kind:collisionShape(spec)
    property var box:colliderBox(spec)
    // Los cuerpos de físicas devuelven coordenadas globales, pero este nodo
    // cuelga del objeto. Convertirlas a locales evita el doble desplazamiento.
    property var live:debug?win.colliderShapes.find(b=>b.id===index)||win.colliderShapes.find(b=>Math.abs(b.x/100-(spec.x+(b.ox||0)))<.04
                                                     &&Math.abs(b.y/100-(spec.y+(b.oy||0)))<.04
                                                     &&Math.abs(b.z/100-(spec.z+(b.oz||0)))<.04):null
    property var shown:live||box
    property real localX:live?(live.x/100-(spec.x||0)):((shown.x||shown.ox)||0)
    property real localY:live?(live.y/100-(spec.y||0)):((shown.y||shown.oy)||0)
    property real localZ:live?(live.z/100-(spec.z||0)):((shown.z||shown.oz)||0)
    property bool huge:(shown.w*shown.h*shown.d)>500000
    property color wireColor:colliderSelected?"#ffe26b":trig?"#ffb454":dyn?"#ff6e8c":"#4be6b4"

    position:Qt.vector3d(localX*100,localY*100,localZ*100)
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
