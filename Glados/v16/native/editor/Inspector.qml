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
        id:v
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
            }
            Section {
                title:"Iluminación";symbol:"sun"
                Field {caption:"Intensidad";field:"luz"}
                Field {caption:"Color de luz";field:"colorLuz";numeric:false;swatch:true;fallback:"#ffdfaa"}
            }
            Section {
                title:"Física y visibilidad";symbol:"cube"
                RowLayout {
                    Flag {text:"Sólido";field:"solido"}
                    Flag {text:"Dinámico";field:"dinamico"}
                    Flag {text:"Oculto";field:"oculto"}
                }
                Field {caption:"Rebote";field:"rebote"}
                Field {caption:"Fricción";field:"friccion"}
            }
            Section {
                title:"Comportamiento";symbol:"pulse"
                BarButton {
                    property var kinds:["ninguno","girar","flotar","moneda","enemigo","peligro","curacion","trampolin","acelerador","portal","teletransporte","checkpoint","puerta","mensaje","meta"]
                    text:(obj?.comportamiento||"ninguno")+"    ▾";Layout.fillWidth:true
                    onClicked:toolbar.show(this,kinds,k=>setProp("comportamiento",k))
                }
                Field {caption:"Mensaje";field:"mensaje";numeric:false}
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
