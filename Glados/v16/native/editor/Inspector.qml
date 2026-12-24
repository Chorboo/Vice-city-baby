import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ScrollView {
    id:ins
    contentWidth:availableWidth;clip:true
    property var savedTransform:null
    property string objectId:obj?.uid||""
    onObjectIdChanged:contentItem.contentY=0
    function applyTransform(values){
        if(!obj)return
        let a=items.slice()
        a[selected]=Object.assign({},obj,values)
        const ids=new Set([obj.uid])
        for(let pass=0;pass<a.length;pass++){
            let size=ids.size
            for(let i=0;i<a.length;i++){
                let o=a[i]
                if(!o.padre||!ids.has(o.padre)||ids.has(o.uid))continue
                ids.add(o.uid)
                a[i]=Object.assign({},o,{x:o.x+values.x-obj.x,y:o.y+values.y-obj.y,z:o.z+values.z-obj.z})
            }
            if(size===ids.size)break
        }
        editCopy(a)
    }
    component Section:ColumnLayout {
        id:s
        property string title
        property string symbol
        property bool expanded:true
        property bool tools:false
        default property alias fields:body.data
        Layout.fillWidth:true;spacing:0
        Rectangle {
            Layout.fillWidth:true;implicitHeight:27;color:hover.hovered?"#213249":"#1c293c"
            HoverHandler{id:hover}
            Glyph{x:6;anchors.verticalCenter:parent.verticalCenter;name:s.expanded?"down":"right";width:13}
            Glyph{x:24;anchors.verticalCenter:parent.verticalCenter;name:s.symbol;ink:"#aa9dfa"}
            Label{x:46;anchors.verticalCenter:parent.verticalCenter;text:s.title;font.weight:Font.DemiBold}
            MouseArea{anchors.fill:parent;onClicked:s.expanded=!s.expanded}
            Row {
                visible:s.tools;anchors.right:parent.right;anchors.rightMargin:4;anchors.verticalCenter:parent.verticalCenter
                BarButton {symbol:"rotate";flat:true;hint:"Restablecer posición, giro y dimensiones"
                    onClicked:ins.applyTransform({x:0,y:0,z:0,rot:[0,0,0],ancho:1,alto:1,fondo:1})}
                BarButton {symbol:"more";flat:true;hint:"Copiar o pegar transformación"
                    onClicked:toolbar.show(this,ins.savedTransform?["Copiar transformación","Pegar transformación"]:["Copiar transformación"],(_,i)=>{
                        if(i)ins.applyTransform(ins.savedTransform)
                        else ins.savedTransform={x:obj.x,y:obj.y,z:obj.z,rot:(obj.rot||[0,0,0]).slice(),ancho:obj.ancho||1,alto:obj.alto||1,fondo:obj.fondo||1}
                    })}
            }
        }
        ColumnLayout {
            id:body;visible:s.expanded;Layout.fillWidth:true;Layout.margins:8;spacing:4
        }
    }
    component Value:Entry {
        property string field
        property bool number:true
        property int axis:-1
        property var fallback:number?0:""
        property var raw:axis>=0?(obj?.rot?.[axis]||0)*180/Math.PI:obj?.[field]??fallback
        property string display:number?String(+Number(raw).toFixed(4)):String(raw)
        Layout.fillWidth:true;Layout.minimumWidth:30
        text:display
        onEditingFinished:{
            if(obj&&text!==display){
                const n=number?Number(text.replace(",",".")):text
                if(!number)setProp(field,n)
                else if(isFinite(n)&&text.trim()){
                    if(axis>=0){
                        let r=(obj.rot||[0,0,0]).slice();r[axis]=n*Math.PI/180;setProp("rot",r)
                    }else setProp(field,["ancho","alto","fondo"].includes(field)?Math.max(.001,n):n)
                }
            }
            text=Qt.binding(()=>display)
        }
        ToolTip.visible:hovered&&!activeFocus&&number
        ToolTip.delay:550;ToolTip.text:String(raw)
    }
    component NumField:RowLayout {
        id:nf
        property string caption
        property string colKey
        property string objKey
        property real fallback:0
        property bool positive:false
        property real maximum:1000000
        property real minValue:0
        Layout.fillWidth:true
        property var raw:colData(obj)?.[colKey]??obj?.[objKey]??fallback
        Label{text:nf.caption;Layout.preferredWidth:80;color:"#abbaD0"}
        Entry {
            Layout.fillWidth:true;text:String(+Number(nf.raw).toFixed(4))
            onEditingFinished:{
                let v=Number(text.replace(",","."))
                if(obj&&isFinite(v)&&text.trim())win.collision(nf.colKey,Math.min(nf.maximum,Math.max(nf.minValue,v)))
                text=Qt.binding(()=>String(+Number(nf.raw).toFixed(4)))
            }
        }
    }
    component Field:RowLayout {
        id:f
        property string caption
        property alias field:val.field
        property alias numeric:val.number
        property alias fallback:val.fallback
        property bool swatch:false
        Layout.fillWidth:true
        Label{text:f.caption;Layout.preferredWidth:80;color:"#abbaD0"}
        Rectangle {
            visible:f.swatch;implicitWidth:34;implicitHeight:20;radius:4
            color:f.swatch&&/^#[a-f\d]{6}$/i.test(val.text)?val.text:"#829adc"
            MouseArea{anchors.fill:parent;cursorShape:Qt.PointingHandCursor
                onClicked:{let chosen=motor.pickColor(parent.color);if(chosen)setProp(f.field,chosen)}}
        }
        Value{id:val}
    }
    component Flag:BarButton {
        property string field
        lit:!!obj?.[field];Layout.fillWidth:true
        onClicked:setProp(field,!lit)
    }
    ColumnLayout {
        width:ins.availableWidth;spacing:0
        ColumnLayout {
            visible:!obj;Layout.fillWidth:true;Layout.margins:14;spacing:10
            Label {text:"Escena actual";font.weight:Font.DemiBold;font.pixelSize:14}
            Label {text:items.length+" objetos   ·   "+items.filter(o=>o.modelo).length+" con modelo";color:"#a6b6ce"}
            Label {text:"Selecciona un objeto en la escena o en la jerarquía para editar sus propiedades.";Layout.fillWidth:true;wrapMode:Text.Wrap;color:"#a6b6ce"}
            BarButton {text:"Crear objeto";symbol:"plus";onClicked:toolbar.create(this)}
            BarButton {text:"Ajustes de escena";symbol:"controls";onClicked:command("Mundo")}
        }
        ColumnLayout {
            visible:!!obj;Layout.fillWidth:true;spacing:0
            RowLayout {
                Layout.fillWidth:true;Layout.margins:8;spacing:3
                Glyph {name:"cube";ink:"#59e4c4";width:18}
                Value {field:"nombre";number:false;font.weight:Font.DemiBold}
                BarButton {flat:true;symbol:"focus";hint:"Encuadrar · F";onClicked:frameObject()}
                BarButton {flat:true;symbol:"copy";hint:"Duplicar · Ctrl+D";enabled:!["camara","jugador"].includes(obj?.tipo);onClicked:toolbar.execute("Editar","Duplicar")}
                BarButton {flat:true;symbol:"delete";ink:"#f890a2";hint:"Eliminar";onClicked:win.remove()}
            }
            RowLayout {
                Layout.fillWidth:true;Layout.leftMargin:9;Layout.rightMargin:9;Layout.bottomMargin:9
                Label{text:"Capa";color:"#9fadc4"}
                Value{field:"capa";number:false;placeholderText:"Default"}
                Label{text:"Etiqueta";color:"#9fadc4"}
                Value{field:"etiqueta";number:false;placeholderText:"Sin etiqueta"}
            }
            Label {
                visible:!!obj?.modelo&&!(obj.pieza>=0)&&motor.character(obj.modelo)
                Layout.fillWidth:true;wrapMode:Text.Wrap;padding:7;color:"#66dfc4"
                text:{let rev=win.modelRevision;return visible?motor.characterInfo(obj.modelo):""}
            }
            Section {
                title:"Transformación";symbol:"move";tools:true
                Repeater {
                    model:["Posición","Giro °","Tamaño"]
                    delegate:RowLayout {
                        id:vec;required property int index;required property string modelData
                        Layout.fillWidth:true;spacing:4
                        Label{text:vec.modelData;Layout.preferredWidth:51;color:"#abbad0"}
                        Repeater {
                            model:3
                            Value {
                                required property int index
                                field:vec.index===2?["ancho","alto","fondo"][index]:"xyz"[index]
                                axis:vec.index===1?index:-1;fallback:vec.index===2?1:0
                                leftPadding:17;font.pixelSize:11
                                Label {x:5;anchors.verticalCenter:parent.verticalCenter;text:"XYZ"[index];font.pixelSize:10;font.bold:true;color:["#ff899c","#70dfaf","#81afff"][index]}
                            }
                        }
                    }
                }
            }
            Section {
                title:"Material";symbol:"material"
                Field {caption:"Color base";field:obj?.pieza>=0?"colorNativo":"color";numeric:false;swatch:true
                    fallback:obj?.pieza>=0?String(nodes.objectAt(selected)?.part?.color||obj?.color||"#829adc"):"#829adc"}
                Field {caption:"Metal";field:"metalico"}
                Field {caption:"Rugosidad";field:"rugosidad";fallback:.65}
                Field {caption:"Opacidad";field:"opacidad";fallback:1}
                Field {caption:"Emisión";field:"emision";numeric:false}
            }
            Section {
                title:"Iluminación";symbol:"sun"
                Field {caption:"Intensidad";field:"luz"}
                Field {caption:"Color de luz";field:"colorLuz";numeric:false;swatch:true;fallback:"#ffdfaa"}
                Field {caption:"Sombras";field:"sombra";numeric:false}
            }
            Section {
                title:"Colisiones";symbol:"cube"
                RowLayout {
                    BarButton {text:"Activa";lit:colData(obj)?.activa!==false;
                        onClicked:collisionToggle(colData(obj)?.activa===false)}
                    BarButton {text:"Sólida";lit:colData(obj)?.solido??obj?.solido??true
                        onClicked:colData(obj)?.solido===undefined?setProp("solido",!obj?.solido):setCollider("solido",!colData(obj).solido)}
                    BarButton {text:"Dinámica";lit:colData(obj)?.dinamico??obj?.dinamico??false
                        onClicked:colData(obj)?.dinamico===undefined?setProp("dinamico",!obj?.dinamico):setCollider("dinamico",!colData(obj).dinamico)}
                }
                RowLayout {
                    BarButton {text:"Trigger";symbol:"trigger";lit:!!colData(obj)?.trigger;onClicked:win.collision("trigger",!colData(obj)?.trigger)}
                    BarButton {text:"Ver colisiones";lit:win.collisions;onClicked:win.collisions=!win.collisions}
                    BarButton {text:"Modelar colisión";symbol:"cube";lit:colliderEdit;onClicked:colliderEdit=!colliderEdit}
                }
                RowLayout {
                    BarButton {
                        text:"Poner Box Collider";symbol:"cube";lit:(colData(obj)?.forma||"")=="caja"
                        onClicked:{
                            // Un grupo no recibe una caja envolvente: Unity añade
                            // colliders a sus objetos hijos, nunca bloquea el
                            // interior completo con un collider del padre.
                            if(obj?.forma==="vacio"||win.hasChildren(selected)){
                                win.organize("Box Collider a hijos")
                                return
                            }
                            win.collision("activa",true)
                            win.collision("solido",true)
                            win.collision("forma","caja")
                            if(colData(obj)?.ancho===undefined&&colData(obj)?.alto===undefined&&colData(obj)?.fondo===undefined)
                                win.collisionDimensions(obj.ancho||1,obj.alto||1,obj.fondo||1)
                            win.colliderEdit=true
                            win.frameObject()
                            win.status="Box collider: ajusta tamaño, desplazamiento y giro en el Inspector"
                        }
                    }
                    BarButton {
                        text:"Quitar collider";flat:true
                        onClicked:{win.collision("activa",false);win.status="Colisión desactivada en este objeto"}
                    }
                }
                RowLayout {
                    BarButton {
                        visible:win.hasChildren(selected)
                        text:"Aplicar Box Colliders a los hijos";symbol:"folder"
                        onClicked:win.organize("Box Collider a hijos")
                    }
                }
                RowLayout {
                    Label{text:"Forma";Layout.fillWidth:true;color:"#9fadc4"}
                    BarButton {
                        property var shapes:["caja","esfera","cilindro","cono","malla"]
                        text:(colData(obj)?.forma||(obj?.colision==="malla"||obj?.modelo?"malla":"caja"))+"    ▾";Layout.preferredWidth:145
                        onClicked:toolbar.show(this,shapes,k=>setCollider("forma",k))
                    }
                }
                RowLayout {
                    Label{text:"Tamaño de la colisión";Layout.fillWidth:true;color:"#9fadc4";font.weight:Font.DemiBold}
                    BarButton{symbol:"focus";flat:true;hint:"Igualar colisión al tamaño visual"
                        onClicked:collisionDimensions(obj.ancho||1,obj.alto||1,obj.fondo||1)}
                }
                RowLayout {
                    Repeater {
                        model:["ancho","alto","fondo"]
                        Entry {
                            required property string modelData
                            Layout.fillWidth:true;placeholderText:modelData.toUpperCase()
                            text:String(colData(obj)?.[modelData]??(obj?.colision==="malla"?"":obj?.[modelData]??1))
                            onEditingFinished:{
                                let v=Number(text.replace(",","."))
                                if(obj&&isFinite(v)&&text.trim())setCollider(modelData,Math.max(.001,v))
                                text=Qt.binding(()=>String(colData(obj)?.[modelData]??(obj?.colision==="malla"?"":obj?.[modelData]??1)))
                            }
                        }
                    }
                }
                RowLayout {
                    Label{text:"Desplazamiento";Layout.fillWidth:true;color:"#9fadc4";font.weight:Font.DemiBold}
                    BarButton{symbol:"rotate";flat:true;hint:"Centrar colisión en el objeto";onClicked:setCollider("pos",undefined)}
                }
                RowLayout {
                    Repeater {
                        model:3
                        Entry {
                            required property int index
                            Layout.fillWidth:true;placeholderText:"XYZ"[index]
                            text:String(colData(obj)?.pos?.[index]??0)
                            onEditingFinished:{
                                let v=Number(text.replace(",","."))
                                if(obj&&isFinite(v)&&text.trim())collisionOffset(index,v)
                                text=Qt.binding(()=>String(colData(obj)?.pos?.[index]??0))
                            }
                        }
                    }
                }
                RowLayout {
                    Label{text:"Giro de la colisión °";Layout.fillWidth:true;color:"#9fadc4";font.weight:Font.DemiBold}
                    BarButton{symbol:"rotate";flat:true;hint:"Quitar giro";onClicked:setCollider("rot",undefined)}
                }
                RowLayout {
                    Repeater {
                        model:3
                        Entry {
                            required property int index
                            Layout.fillWidth:true;placeholderText:"XYZ"[index]
                            text:String(+((colData(obj)?.rot?.[index]||0)*180/Math.PI).toFixed(2))
                            onEditingFinished:{
                                let v=Number(text.replace(",","."))
                                if(obj&&isFinite(v)&&text.trim())collisionRot(index,v)
                                text=Qt.binding(()=>String(+((colData(obj)?.rot?.[index]||0)*180/Math.PI).toFixed(2)))
                            }
                        }
                    }
                }
                Section {
                    title:"Física del cuerpo";symbol:"pulse";expanded:false
                    NumField {caption:"Gravedad";colKey:"gravedad";objKey:"gravedad";fallback:1}
                    NumField {caption:"Masa";colKey:"masa";objKey:"masa";fallback:1;minValue:.001}
                    NumField {caption:"Rebote";colKey:"rebote";objKey:"rebote";maximum:1}
                    NumField {caption:"Fricción";colKey:"friccion";objKey:"friccion";fallback:4}
                    RowLayout {
                        Label{text:"Velocidad inicial";Layout.fillWidth:true;color:"#9fadc4"}
                        Repeater {
                            model:3
                            Entry {
                                required property int index
                                Layout.fillWidth:true;placeholderText:"XYZ"[index]
                                text:String(colData(obj)?.velocidad?.[index]??0)
                                onEditingFinished:{
                                    let vec=(colData(obj)?.velocidad||[0,0,0]).slice()
                                    let v=Number(text.replace(",","."))
                                    vec[index]=isFinite(v)?v:0
                                    if(vec.some(n=>n))win.collision("velocidad",vec)
                                    else win.collision("velocidad",undefined)
                                    text=Qt.binding(()=>String(colData(obj)?.velocidad?.[index]??0))
                                }
                            }
                        }
                    }
                }
                Section {
                    title:"Capas y máscaras";symbol:"layers";expanded:false
                    RowLayout {
                        Label{text:"Capa";Layout.fillWidth:true;color:"#9fadc4"}
                        Entry{id:layerMask;Layout.preferredWidth:56;text:String(colData(obj)?.capa??1)}
                        Label{text:"Máscara";color:"#9fadc4"}
                        Entry{id:maskBits;Layout.preferredWidth:80;text:String(colData(obj)?.mascara??65535)}
                        BarButton{symbol:"focus";hint:"Aplicar capa y máscara";onClicked:{
                            let l=Number(layerMask.text),m=Number(maskBits.text)
                            win.collision("capa",isFinite(l)&&l?Math.max(1,Math.min(16,Math.floor(l))):1)
                            win.collision("mascara",isFinite(m)&&m?Math.max(1,Math.min(65535,Math.floor(m))):65535)
                        }}
                    }
                    Label{text:"Capas 1..16 · máscara en bits (65535 = todas)";font.pixelSize:10;color:"#8fa1bd";wrapMode:Text.Wrap}
                }
            }
            Section {
                title:"Visibilidad y datos";symbol:"layers"
                Flag {text:"Oculto en escena";field:"oculto"}
                Field {caption:"Mensaje";field:"mensaje";numeric:false}
            }
            Section {
                title:"Comportamiento";symbol:"pulse"
                BarButton {
                    property var kinds:["ninguno","girar","flotar","moneda","enemigo","peligro","curacion","trampolin","acelerador","portal","teletransporte","checkpoint","puerta","mensaje","meta"]
                    text:(obj?.comportamiento||"ninguno")+"    ▾";Layout.fillWidth:true
                    onClicked:toolbar.show(this,kinds,k=>setProp("comportamiento",k))
                }
                Field {caption:"Velocidad";field:"velocidad";visible:["girar","flotar","enemigo","puerta","moneda"].includes(obj?.comportamiento)}
                Field {caption:"Alcance";field:"alcance";visible:obj?.comportamiento==="enemigo"}
                Field {caption:obj?.comportamiento==="curacion"?"Curación":"Daño";field:"dano";visible:["enemigo","peligro","curacion"].includes(obj?.comportamiento)}
                Field {caption:"Fuerza";field:"fuerza";visible:obj?.comportamiento==="trampolin"}
                Field {caption:"Puntos";field:"puntos";visible:obj?.comportamiento==="moneda"}
                Field {caption:"Requisito";field:"requisito";visible:obj?.comportamiento==="puerta"}
                Field {caption:"Destino";field:"destino";numeric:false;visible:obj?.comportamiento==="teletransporte"}
                BarButton {visible:!!obj?.rotulo;text:"Texto del rótulo";onClicked:setProp("rotulo",Object.assign({},obj.rotulo,{texto:motor.input("Texto",obj.rotulo.texto)}))}
            }
            Section {
                title:"Personaje y acciones";symbol:"code"
                BarButton {symbol:"upload";text:"Asignar modelo";Layout.fillWidth:true;onClicked:win.assignModel()}
                RowLayout {
                    Label{text:"Rol";Layout.fillWidth:true;color:"#9fadc4"}
                    BarButton{text:"Jugador";lit:obj?.tipo==="jugador";onClicked:setProp("tipo","jugador")}
                    BarButton{text:"Enemigo";lit:obj?.tipo==="enemigo";onClicked:setProp("tipo","enemigo")}
                    BarButton{text:"NPC";lit:obj?.tipo==="npc";onClicked:setProp("tipo","npc")}
                }
                RowLayout {
                    BarButton {text:"Acciones";Layout.fillWidth:true;onClicked:toolbar.execute("Componente","Acciones del objeto")}
                    BarButton {text:"Editar script";Layout.fillWidth:true;onClicked:codePage("")}
                }
                BarButton {text:"Añadir componente";symbol:"plus";Layout.fillWidth:true;onClicked:toolbar.show(this,toolbar.actions.Componente,k=>toolbar.execute("Componente",k))}
            }
        }
    }
}
