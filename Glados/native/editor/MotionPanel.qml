import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ColumnLayout {
    id:panel
    spacing:3
    signal transformRequested()
    property var controller:visible&&selected>=0?nodes.objectAt(selected)?.motion:null
    property var tracks:controller?.tracks||[]
    property var actions:Object.keys(Object.assign({},bindings,project.entrada?.acciones||{},obj?.acciones||{}))
    property string slotKey:"idle"
    property var assigned:obj?.movimientos?.[slotKey]
    property int candidate:0
    property int clip:assigned?.clip??candidate
    property real duration:tracks[clip]?.duration||0
    property real start:assigned?.start??0
    property real end:assigned?.end??duration
    property real cursor:0
    property bool preview:false
    property var owner:null
    property int target:selected
    onTargetChanged:{slotKey="idle";candidate=0;reset()}
    onSlotKeyChanged:{candidate=0;reset()}
    onTracksChanged:reset()
    onVisibleChanged:reset()
    function reset(){
        preview=false;cursor=start
        if(owner){owner.reset();owner=null}
        if(visible)Qt.callLater(showStart)
    }
    function showStart(){if(visible&&duration>0&&!playing)seek(start)}
    function seek(t){
        if(!controller||!duration||playing)return
        owner=controller;controller.inspecting=true
        cursor=Math.max(start,Math.min(end,t));controller.seek(clip,cursor)
    }
    function assign(i){
        if(!tracks[i]?.duration)return
        candidate=i
        let map=Object.assign({},obj.movimientos||{})
        map[slotKey]={clip:i,start:0,end:tracks[i].duration,speed:1,loop:!slotKey.startsWith("action:")}
        setProp("movimientos",map);reset()
    }
    function change(values){
        if(!duration)return
        let map=Object.assign({},obj.movimientos||{})
        let c=Object.assign({clip,start:0,end:duration,speed:1,loop:!slotKey.startsWith("action:")},assigned||{},values)
        if(c.start<0||c.end>duration+.001||c.end-c.start<.001||c.speed<=0||c.speed>8){
            win.status="Comprueba el intervalo y la velocidad (máximo ×8)";return
        }
        c.end=Math.min(duration,c.end);map[slotKey]=c;setProp("movimientos",map)
        seek(cursor)
    }
    function clearSlot(){
        let map=Object.assign({},obj.movimientos||{});delete map[slotKey];setProp("movimientos",map);reset()
    }
    function importClip(){
        if(!obj||!file)return
        let name=motor.importMotion(obj.modelo)
        if(!name)return
        let list=items.slice();list[selected]=Object.assign({},obj,{modelo:name})
        editCopy(list);reset();win.status="Clips añadidos · selecciona el nuevo clip en Animator"
    }
    FrameAnimation {
        running:panel.visible&&panel.preview&&panel.duration>0&&editing
        onTriggered:{
            let t=panel.cursor+frameTime*(panel.assigned?.speed??1)
            if(t>=panel.end){
                if(panel.assigned?.loop??!panel.slotKey.startsWith("action:"))t=panel.start
                else {t=panel.end;panel.preview=false}
            }
            panel.seek(t)
        }
    }
    RowLayout {
        Layout.fillWidth:true;spacing:4
        Label {text:obj?.nombre||"";Layout.maximumWidth:130;elide:Text.ElideRight;font.bold:true;color:"#83e3d2"}
        Repeater {
            model:["Idle","Walk","Run"]
            BarButton {
                required property string modelData
                property string key:modelData.toLowerCase()
                text:modelData+(obj?.movimientos?.[key]?"  •":"");lit:panel.slotKey===key
                onClicked:panel.slotKey=key
            }
        }
        BarButton {
            text:(panel.slotKey.startsWith("action:")?panel.slotKey.slice(7):"Acción")+"  ▾"
            lit:panel.slotKey.startsWith("action:")
            onClicked:toolbar.show(this,panel.actions.map(k=>k+(obj.movimientos?.["action:"+k]?"  •":"")),(_,i)=>panel.slotKey="action:"+panel.actions[i])
        }
        BarButton {text:"Teclas";hint:"Configurar acciones del personaje";onClicked:toolbar.execute("Componente","Acciones del objeto")}
        Item {Layout.fillWidth:true}
        BarButton {text:"Importar GLB / FBX";symbol:"upload";enabled:!!panel.controller;onClicked:panel.importClip()}
        BarButton {text:panel.width>730?"Transformación":"";symbol:"move";hint:"Animación de transformación";onClicked:panel.transformRequested()}
    }
    RowLayout {
        Layout.fillWidth:true;spacing:4
        ComboBox {
            Layout.preferredHeight:24;Layout.fillWidth:true;Layout.minimumWidth:90
            model:panel.tracks.map((c,i)=>(i+1)+" · "+c.name+"  ("+c.duration.toFixed(2)+" s)")
            currentIndex:panel.tracks.length?panel.clip:-1
            displayText:panel.tracks.length?currentText:"Sin clips · importa una animación"
            onActivated:i=>{if(panel.assigned?.clip!==i)panel.assign(i)}
        }
        BarButton {text:panel.assigned?"Quitar":"Asignar";primary:!panel.assigned;enabled:panel.duration>0||!!panel.assigned;onClicked:panel.assigned?panel.clearSlot():panel.assign(panel.clip)}
        Repeater {
            model:["Inicio","Fin","×"]
            RowLayout {
                required property int index
                required property string modelData
                spacing:2
                Label {text:modelData;color:"#a1b3cd"}
                Entry {
                    property string display:String(+[panel.start,panel.end,panel.assigned?.speed??1][index].toFixed(3))
                    Layout.preferredWidth:57;Layout.preferredHeight:23;text:display;enabled:panel.duration>0
                    onEditingFinished:{
                        let v=Number(text.replace(",","."))
                        if(text.trim()&&isFinite(v)&&text!==display)panel.change({[["start","end","speed"][index]]:v})
                        text=Qt.binding(()=>display)
                    }
                }
            }
        }
        BarButton {text:"Bucle";enabled:panel.duration>0;lit:panel.assigned?.loop??!panel.slotKey.startsWith("action:");onClicked:panel.change({loop:!lit})}
    }
    RowLayout {
        Layout.fillWidth:true;enabled:panel.duration>0
        BarButton {symbol:panel.preview?"pause":"play";text:panel.preview?"Pausa":"Probar";onClicked:{if(panel.cursor>=panel.end)panel.seek(panel.start);panel.preview=!panel.preview}}
        BarButton {symbol:"rotate";hint:"Volver al inicio";onClicked:{panel.preview=false;panel.seek(panel.start)}}
        Label {text:panel.cursor.toFixed(2)+" s";Layout.preferredWidth:61}
        Slider {Layout.fillWidth:true;from:panel.start;to:Math.max(panel.start+.001,panel.end);value:panel.cursor;onMoved:{panel.preview=false;panel.seek(value)}}
        BarButton {text:"[ Inicio";hint:"Marcar inicio aquí";onClicked:panel.change({start:panel.cursor})}
        BarButton {text:"Fin ]";hint:"Marcar final aquí";onClicked:panel.change({end:panel.cursor})}
        BarButton {text:"Completo";onClicked:panel.change({start:0,end:panel.duration})}
        BarButton {text:"+ Marca";onClicked:{
            const name=motor.input("Evento de animación","paso")
            if(name)panel.change({eventos:(panel.assigned?.eventos||[]).concat([{t:panel.cursor-panel.start,nombre:name}])})
        }}
        BarButton {text:"Pose";onClicked:{
            const data=Object.assign({mezcla:.15,raiz:"",ik:[],capa:null,eventos:[]},panel.assigned||{})
            const text=motor.input("Estado · mezcla, raíz, capa, IK y marcas",JSON.stringify(data))
            if(text)try{panel.change(JSON.parse(text))}catch(e){win.status=String(e)}
        }}
    }
    Label {
        visible:panel.height>108;Layout.fillWidth:true;elide:Text.ElideRight;color:"#99afcb"
        text:!panel.assigned?"Selecciona un clip y pulsa Asignar. Puedes usar distintos tramos del mismo clip.":panel.slotKey.startsWith("action:")?"Acción: "+panel.slotKey.slice(7)+(panel.assigned.loop?" · Mientras se mantenga pulsada":" · Una vez por pulsación"):"Idle al parar · Walk al caminar · Run al correr · El punto indica una asignación."
    }
    Item {Layout.fillHeight:true}
}
