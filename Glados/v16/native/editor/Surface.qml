import QtQuick
import QtQuick3D

PrincipledMaterial {
    required property var ownerNode
    readonly property var data3d:ownerNode.part
    readonly property var spec:ownerNode.spec
    readonly property bool imported:ownerNode.split && (spec.usarPBR ?? true)
    // Los proyectos antiguos rellenaban todos los materiales con 0 y 0.7.
    readonly property bool legacy:imported && spec.metalico===0 && spec.rugosidad===.7 && !spec.pbrEditado
    readonly property var packedMap:spec.mapaORM?win.textureFor(motor.url(spec.mapaORM)):null
    readonly property color tint:spec.emision||"#000000"
    readonly property vector3d lightColor:Qt.vector3d(tint.r*tint.r,tint.g*tint.g,tint.b*tint.b)
    readonly property vector3d emission:(data3d?.emissive||Qt.vector3d(0,0,0)).plus(lightColor).times(Math.max(0,spec.brilloEmision??1))
    function unit(x){return Math.max(0,Math.min(1,x))}
    baseColor:spec.colorNativo||data3d?.color||spec.color||"#829adc"
    cullMode:Material.NoCulling
    baseColorMap:win.textureFor(spec.imagenNativa?motor.url(spec.imagenNativa):data3d?.texture)
    normalMap:win.textureFor(spec.mapaNormal?motor.url(spec.mapaNormal):imported?data3d?.normalMap:null)
    normalStrength:Math.max(0,spec.intensidadNormal??data3d?.normalStrength??1)
    roughnessMap:packedMap||win.textureFor(imported?data3d?.roughMap:null)
    metalnessMap:packedMap||win.textureFor(imported?data3d?.metalMap:null)
    occlusionMap:packedMap||win.textureFor(imported?data3d?.aoMap:null)
    roughnessChannel:Material.G
    metalnessChannel:Material.B
    occlusionChannel:Material.R
    roughness:unit((legacy?undefined:spec.rugosidad)??(imported?data3d?.rough:undefined)??.65)
    metalness:unit((legacy?undefined:spec.metalico)??(imported?data3d?.metal:undefined)??0)
    clearcoatAmount:unit(spec.barniz??0)
    clearcoatRoughnessAmount:unit(spec.rugosidadBarniz??.16)
    transmissionFactor:unit(spec.transmision??0)
    indexOfRefraction:Math.max(1,Math.min(2.5,spec.ior??1.5))
    opacity:unit(spec.opacidad??1)*(imported&&data3d?.alphaMode==="BLEND"?(data3d?.opacity??1):1)
    alphaMode:opacity<1?PrincipledMaterial.Blend:imported&&data3d?.alphaMode==="MASK"?PrincipledMaterial.Mask:
              imported&&data3d?.alphaMode==="BLEND"?PrincipledMaterial.Blend:PrincipledMaterial.Default
    alphaCutoff:data3d?.cutoff??.5
    emissiveMap:win.textureFor(spec.mapaEmision?motor.url(spec.mapaEmision):imported?data3d?.emissionMap:null)
    // Comprimir los picos antes del bloom sin recortar cada canal por separado.
    readonly property real peak:Math.max(emission.x,emission.y,emission.z)*win.emissionGain
    readonly property real gain:win.emissionGain/(win.look===0?1:1+Math.max(0,peak-1)*.25)
    emissiveFactor:emission.times(gain).plus(win.editing&&win.selection.includes(ownerNode.index)?Qt.vector3d(.08,.15,.25):Qt.vector3d(0,0,0))
}
