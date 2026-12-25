import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ScrollView {
    id:ins
    contentWidth:availableWidth;clip:true
    property var savedTransform:null
    property string objectId:obj?.uid||""
    onObjectIdChanged:contentItem.contentY=0
    function showCollider(){
        colliderSection.expanded=true
        Qt.callLater(()=>contentItem.contentY=Math.max(0,Math.min(colliderSection.y,contentItem.contentHeight-availableHeight)))
    }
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
    component Options:ColumnLayout {
        id:options
        required property var values
        property var choices:({})
        signal changed(var updated)
        Layout.fillWidth:true
        Repeater {
            model:Object.keys(options.values||{})
            RowLayout {
                id:option
                required property string modelData
                property var value:options.values[modelData]
                property var choices:options.choices[modelData]
                function save(v){
                    if(v!==value)options.changed(Object.assign({},options.values,{[modelData]:v}))
                }
                Label {text:option.modelData;Layout.preferredWidth:86;elide:Text.ElideRight;color:"#abbaD0"}
                CheckBox {visible:typeof option.value==="boolean";checked:option.value===true;onClicked:option.save(checked)}
                ComboBox {
                    visible:!!option.choices;Layout.fillWidth:true;Layout.preferredHeight:26
                    model:option.choices||[];currentIndex:model.indexOf(option.value)
                    onActivated:option.save(currentText)
                }
                Entry {
                    visible:!option.choices&&typeof option.value!=="boolean"
                    Layout.fillWidth:true
                    property string display:typeof option.value==="string"?option.value:JSON.stringify(option.value)??""
                    text:display
                    onEditingFinished:{
                        if(text!==display){
                            try{
                                const v=typeof option.value==="string"?text:JSON.parse(text)
                                if(typeof v===typeof option.value)option.save(v)
                            }catch(e){win.status="Valor no válido: "+option.modelData}
                        }
                        text=Qt.binding(()=>display)
                    }
                }
                BarButton {
                    text:"…";visible:typeof option.value==="string"&&!option.choices;hint:"Vincular objeto por UID"
                    onClicked:toolbar.show(this,["Sin vínculo"].concat(items.map(o=>o.nombre)),(_,i)=>option.save(i?items[i-1].uid:""))
                }
            }
        }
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
        property alias raw:val.raw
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
            Entry {
                Layout.fillWidth:true;Layout.leftMargin:9;Layout.rightMargin:9
                placeholderText:"Grupos separados por comas"
                text:(obj?.grupos||[]).join(", ")
                onEditingFinished:if(obj&&text!==(obj.grupos||[]).join(", "))setProp("grupos",text.split(",").map(g=>g.trim()).filter(Boolean))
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
                visible:obj?.tipo==="camara";title:"Encuadre de juego";symbol:"camera"
                BarButton {text:"Cámara principal";lit:obj?.uid===cameraObject?.uid;onClicked:editCopy(items.map(o=>o.tipo==="camara"?Object.assign({},o,{principal:o.uid===obj.uid}):o))}
                Field {caption:"FOV plano";field:"fov";fallback:60}
                CheckBox {text:"Acompañar al personaje";checked:obj?.seguir!==false;onClicked:setProp("seguir",checked)}
                CheckBox {text:"Apuntar al personaje";visible:obj?.seguir!==false;checked:obj?.apuntarJugador===true;onClicked:setProp("apuntarJugador",checked)}
                RowLayout {
                    visible:obj?.seguir!==false&&obj?.apuntarJugador===true
                    Label {text:"Altura de mira (%)";Layout.fillWidth:true}
                    Value {field:"alturaMira";fallback:90}
                }
                Label {Layout.fillWidth:true;wrapMode:Text.Wrap;color:"#9fadc4"
                    text:obj?.seguir!==false&&obj?.apuntarJugador===true
                        ?"La mira automática sustituye el giro X/Y. Usa 90 % para la cabeza u 80 % para los hombros."
                        :"Juego usa la posición y el giro de la cámara. La flecha indica hacia dónde mira."}
            }
            Section {
                id:colliderSection
                symbol:"cube";visible:grouped||eligible(obj)
                title:grouped?"Colisiones · "+batch.parts.length+" piezas":boxSelected?"Box Collider":"Colisión"
                ColumnLayout {
                    visible:grouped;Layout.fillWidth:true
                    Label {Layout.fillWidth:true;wrapMode:Text.Wrap;color:"#b7c8de"
                        text:batch.parts.filter(i=>collisionHas(items[i])&&collisionShape(items[i])==="caja").length+" cajas · "+batch.parts.filter(i=>collisionHas(items[i])&&collisionShape(items[i])==="malla").length+" mallas"}
                    BarButton {text:"Malla exacta por pieza";symbol:"cube";primary:true;Layout.fillWidth:true;onClicked:applyColliders("malla")}
                    Label {Layout.fillWidth:true;wrapMode:Text.Wrap;color:"#9fadc4";text:"Para puertas e interiores usa mallas. Las cajas rellenan los huecos. Las piezas dinámicas o sin modelo usan caja."}
                    BarButton {text:"Box Collider por pieza";symbol:"plus";Layout.fillWidth:true;onClicked:applyColliders("caja")}
                    BarButton {text:"Quitar de la selección";Layout.fillWidth:true;onClicked:applyColliders("none")}
                }
                ColumnLayout {
                    visible:!grouped;Layout.fillWidth:true
                    RowLayout {
                        BarButton {text:boxSelected?(colliderEdit?"Terminar edición":"Editar caja"):"Añadir Box Collider";symbol:boxSelected?"cube":"plus";Layout.fillWidth:true;primary:true
                            onClicked:{if(!boxSelected)applyColliders("caja");else {colliderEdit=!colliderEdit;collisions=false}page=0;arena.forceActiveFocus()}}
                        BarButton {symbol:"rotate";hint:"Ajustar al objeto";visible:boxSelected;onClicked:updateCollision(boxValues(colliderBox(Object.assign({},obj,{colision:null}))))}
                        BarButton {symbol:"delete";hint:"Quitar colisión";visible:collisionHas(obj);onClicked:applyColliders("none")}
                    }
                    Label {
                        visible:isActor(obj);Layout.fillWidth:true;wrapMode:Text.Wrap;color:"#9fadc4"
                        text:boxSelected?"Al controlar este personaje se usa su caja.":"Sin caja propia, el personaje usa las medidas de Mundo al controlarlo."
                    }
                    RowLayout {
                        visible:!isActor(obj)&&obj?.tipo!=="camara"
                        Label {text:"Forma";color:"#9fadc4";Layout.fillWidth:true}
                        BarButton {text:(collisionHas(obj)?collisionShape(obj):"Ninguna")+"   ▾";Layout.preferredWidth:135
                            onClicked:toolbar.show(this,["caja","esfera","cilindro","cono","malla"],k=>{
                                if(k==="caja"||k==="malla")applyColliders(k)
                                else {colliderEdit=false;updateCollision({activa:true,solido:true,forma:k})}
                            })}
                    }
                    RowLayout {
                        BarButton {text:"Activa";lit:collisionHas(obj);onClicked:{if(isActor(obj))applyColliders(lit?"none":"caja");else {colliderEdit=false;updateCollision({activa:!lit,solido:!lit})}}}
                        BarButton {visible:!isActor(obj)&&obj?.tipo!=="camara";text:"Trigger";lit:!!colData(obj)?.trigger;onClicked:collision("trigger",!lit)}
                        BarButton {visible:!isActor(obj)&&obj?.tipo!=="camara";text:"Dinámica";lit:colData(obj)?.dinamico??obj?.dinamico??false;onClicked:collision("dinamico",!lit)}
                    }
                    Repeater {
                        model:collisionHas(obj)&&collisionShape(obj)!=="malla"?3:0
                        RowLayout {
                            id:vectorRow;required property int index
                            property string field:["pos","size","rot"][index]
                            property var values:(boxDraft||colliderBox(obj))[field]
                            Layout.fillWidth:true;spacing:3
                            Label {text:["Centro","Tamaño","Giro °"][vectorRow.index];Layout.preferredWidth:51;color:"#b5c6dc"}
                            Repeater {
                                model:3
                                Entry {
                                    required property int index
                                    property real unit:vectorRow.index===2?180/Math.PI:1
                                    property string shown:String(+(vectorRow.values[index]*unit).toFixed(4))
                                    Layout.fillWidth:true;Layout.minimumWidth:36;leftPadding:16;text:shown
                                    Label {x:4;anchors.verticalCenter:parent.verticalCenter;text:"XYZ"[index];color:["#ff899c","#70dfaf","#81afff"][index]}
                                    onEditingFinished:{
                                        let v=Number(text.replace(",","."))/unit
                                        if(text.trim()&&isFinite(v)&&text!==shown&&obj){
                                            let b=colliderBox(obj),arr=b[vectorRow.field].slice()
                                            arr[index]=vectorRow.index===1?Math.max(.001,v):v
                                            b[vectorRow.field]=arr;updateCollision(boxValues(b))
                                        }
                                        text=Qt.binding(()=>shown)
                                    }
                                }
                            }
                        }
                    }
                    Label {visible:colliderEdit&&boxSelected;Layout.fillWidth:true;wrapMode:Text.Wrap;color:"#73dfc1";text:"Arrastra una cara para ajustar. Mayús desplaza la caja. Esc termina."}
                }
                BarButton {text:"Ver todas las cajas";lit:collisions;onClicked:collisionMode();Layout.fillWidth:true}
                Section {
                    visible:!grouped&&!isActor(obj)&&obj?.tipo!=="camara";title:"Física del cuerpo";symbol:"pulse";expanded:false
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
                    visible:!grouped;title:"Capas y máscaras";symbol:"layers";expanded:false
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
                title:"Material";symbol:"material"
                Field {caption:"Color base";field:obj?.pieza>=0?"colorNativo":"color";numeric:false;swatch:true
                    fallback:obj?.pieza>=0?String(nodes.objectAt(selected)?.part?.color||obj?.color||"#829adc"):"#829adc"}
                Field {caption:"Metal";field:"metalico";raw:nodes.objectAt(selected)?.surface?.metalness??0}
                Field {caption:"Rugosidad";field:"rugosidad";raw:nodes.objectAt(selected)?.surface?.roughness??.65}
                Field {caption:"Opacidad";field:"opacidad";fallback:1}
                Field {caption:"Emisión";field:"emision";numeric:false;swatch:true;fallback:"#000000"}
                Field {caption:"Intensidad";field:"brilloEmision";fallback:1}
                BarButton {text:"Proyectar sombras";Layout.fillWidth:true;lit:obj?.sombra!==false;onClicked:setProp("sombra",!lit)}
            }
            Section {
                title:"Superficie PBR";symbol:"layers";expanded:false
                BarButton {visible:obj?.pieza>=0;text:"Mapas del GLB";Layout.fillWidth:true;lit:obj?.usarPBR!==false;onClicked:setProp("usarPBR",!lit)}
                Repeater {
                    model:[["Color","imagenNativa"],["Normales","mapaNormal"],["ORM","mapaORM"],["Emisión","mapaEmision"]]
                    RowLayout {
                        id:maps
                        required property var modelData
                        property string key:modelData[1]
                        property string path:obj?.[key]||""
                        Layout.fillWidth:true
                        Label {text:maps.modelData[0];Layout.preferredWidth:80;color:"#abbad0"}
                        BarButton {Layout.fillWidth:true;text:maps.path?"Sustituir":"Asignar";hint:maps.path||"Elegir textura";onClicked:win.importMap(maps.key)}
                        BarButton {visible:!!maps.path;symbol:"delete";hint:"Quitar mapa";onClicked:setProp(maps.key,"")}
                    }
                }
                Label {text:"ORM · R: oclusión, G: rugosidad, B: metal";color:"#90a5bf";font.pixelSize:10;wrapMode:Text.Wrap;Layout.fillWidth:true}
                Field {caption:"Normal";field:"intensidadNormal";fallback:1}
                Field {caption:"Barniz";field:"barniz"}
                Field {caption:"Aspereza";field:"rugosidadBarniz";fallback:.16}
                Field {caption:"Transmisión";field:"transmision"}
                Field {caption:"Refracción";field:"ior";fallback:1.5}
            }
            Section {
                title:"Iluminación";symbol:"sun"
                Field {caption:"Intensidad";field:"luz"}
                Field {caption:"Color de luz";field:"colorLuz";numeric:false;swatch:true;fallback:"#ffdfaa"}
                Field {caption:"Alcance (m)";field:"alcanceLuz";visible:obj?.luz>0}
                Flag {text:"Foco dirigido";field:"foco";visible:obj?.luz>0}
                Field {caption:"Cono (°)";field:"conoLuz";fallback:55;visible:obj?.luz>0&&!!obj?.foco}
                Flag {text:"Sombras de la luz";field:"sombraLuz";visible:obj?.luz>0}
            }
            Section {
                title:"Visibilidad y datos";symbol:"layers"
                Flag {text:"Oculto en escena";field:"oculto"}
                Field {caption:"Mensaje";field:"mensaje";numeric:false}
            }
            Section {
                title:"Interacción y eventos";symbol:"key";expanded:!!obj?.interaccion
                property var actions:["evento","recoger","equipar","agarrar","arrastrar","soltar","empujar","propiedad","mover","animacion","audio","dialogo","secuencia","mensaje","camara","mision","guardar","tiempo","sacudida"]
                id:interactions
                BarButton {
                    text:obj?.interaccion?"Quitar interacción":"Añadir interacción"
                    onClicked:setProp("interaccion",obj.interaccion?null:{tipo:"pulsar",texto:"Usar",accion:"evento",valor:"usado"})
                }
                Options {
                    values:obj?.interaccion?Object.assign({tipo:"pulsar",texto:"Usar",tecla:"usar",distancia:2.5,angulo:45,mirar:false,vision:false,prioridad:0,duracion:1,pulsos:3,espera:0,requisito:"",aviso:"",accion:"evento",destino:"",valor:"",campo:""},obj.interaccion):{}
                    choices:({tipo:["pulsar","mantener","repetir","soltar","auto"],accion:interactions.actions})
                    onChanged:v=>setProp("interaccion",v)
                }
                Repeater {
                    model:obj?.eventos||[]
                    ColumnLayout {
                        id:rule
                        required property int index
                        required property var modelData
                        Options {
                            values:rule.modelData
                            choices:({cuando:["ready","interact","enter","exit","collision","leave","grab","drop","animation","sequenceEnd"],accion:interactions.actions})
                            onChanged:v=>{let list=obj.eventos.slice();list[rule.index]=v;setProp("eventos",list)}
                        }
                        BarButton {text:"Eliminar acción";onClicked:setProp("eventos",obj.eventos.filter((_,i)=>i!==rule.index))}
                    }
                }
                BarButton {text:"+ Evento";onClicked:setProp("eventos",(obj.eventos||[]).concat([{cuando:"interact",accion:"evento",valor:"",destino:"",campo:"",retraso:0}]))}
            }
            Section {
                title:"Fuente de audio";symbol:"audio";expanded:false
                BarButton {text:obj?.audio?"Quitar fuente":"Añadir fuente";onClicked:setProp("audio",obj.audio?null:{clip:""})}
                Options {
                    values:obj?.audio?Object.assign({clip:"",canal:"Efectos",espacial:true,minimo:1,maximo:25,volumen:1,velocidad:1,bucle:false,alIniciar:false,alTocar:false},obj.audio):{}
                    choices:({canal:director.buses})
                    onChanged:v=>setProp("audio",v)
                }
                RowLayout {
                    visible:!!obj?.audio
                    BarButton {text:"Escuchar";onClicked:director.audio(obj.audio,selected,"test")}
                    BarButton {text:"Detener";onClicked:director.stopAudio("test")}
                }
            }
            Section {
                title:"Scripts · Java 25+";symbol:"code"
                Repeater {
                    model:win.scriptComponents(obj)
                    ColumnLayout {
                        id:rowJava
                        required property var modelData
                        property string path:modelData.path
                        property bool disabled:(obj?.scriptsPausados||[]).includes(path)
                        Layout.fillWidth:true;spacing:2
                        Label {Layout.fillWidth:true;elide:Text.ElideMiddle;text:rowJava.modelData.title;color:rowJava.disabled?"#8895ac":"#70ddc9";font.weight:Font.DemiBold}
                        Label {visible:!!rowJava.path;Layout.fillWidth:true;elide:Text.ElideMiddle;text:rowJava.path;font.pixelSize:11;color:"#9faec8"}
                        Options {
                            values:{
                                let rev=win.codeRevision
                                return rowJava.path?Object.assign({},motor.schema(rowJava.path),obj?.atributos?.[rowJava.path]||{}):{}
                            }
                            onChanged:v=>setProp("atributos",Object.assign({},obj.atributos||{},{[rowJava.path]:v}))
                        }
                        RowLayout {
                            spacing:3;Layout.fillWidth:true
                            BarButton {text:"Editar";Layout.fillWidth:true;onClicked:win.openComponent(rowJava.modelData,false)}
                            BarButton {text:"VS Code";Layout.fillWidth:true;onClicked:win.openComponent(rowJava.modelData,true)}
                            BarButton {
                                visible:rowJava.modelData.kind==="script"
                                text:rowJava.disabled?"Activar":"Pausar"
                                onClicked:{
                                    const list=obj.scriptsPausados||[]
                                    setProp("scriptsPausados",rowJava.disabled?list.filter(p=>p!==rowJava.path):list.concat([rowJava.path]))
                                }
                            }
                            BarButton {
                                visible:!!rowJava.path;symbol:rowJava.modelData.kind==="script"?"delete":"rotate"
                                hint:rowJava.modelData.kind==="script"?"Desvincular sin borrar el archivo":"Restaurar función del motor"
                                onClicked:{
                                    if(rowJava.modelData.kind==="script")setProp("scripts",obj.scripts.filter(p=>p!==rowJava.path))
                                    else setProp(rowJava.modelData.kind+"Java","")
                                }
                            }
                        }
                    }
                }
                RowLayout {
                    Layout.fillWidth:true
                    BarButton {text:"Nuevo script";symbol:"plus";Layout.fillWidth:true;onClicked:win.openComponent({kind:"script"},false)}
                    BarButton {text:"Vincular .java";Layout.fillWidth:true;onClicked:win.openComponent({kind:"attach"},false)}
                }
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
