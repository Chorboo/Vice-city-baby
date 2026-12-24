import QtQuick
import QtQuick3D

Node {
    id:root
    required property var spec
    required property int index
    property bool current:index===win.selected
    property var box:(current&&win.boxDraft)||win.colliderBox(spec)
    position:Qt.vector3d(box.pos[0],box.pos[1],box.pos[2]).times(100)
    eulerRotation:Qt.vector3d(box.rot[0],box.rot[1],box.rot[2]).times(180/Math.PI)
    visible:win.collisionHas(spec)&&win.collisionShape(spec)==="caja"&&
            (win.collisions||(!playing&&page===0&&win.selection.includes(index)))
    Model {
        visible:root.visible&&!(root.current&&colliderEdit&&boxSelected&&page===0)
        geometry:visible?motor.wireBox(meshRoot):null
        scale:Qt.vector3d(root.box.size[0],root.box.size[1],root.box.size[2])
        castsShadows:false;receivesShadows:false
        materials:DefaultMaterial {
            lighting:DefaultMaterial.NoLighting
            diffuseColor:root.spec.colision?.trigger?"#ffb454":(root.spec.colision?.dinamico??root.spec.dinamico)?"#ff889a":"#56ffac"
        }
    }
}
