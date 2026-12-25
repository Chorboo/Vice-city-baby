import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Rectangle {
    id:dock;color:"#121d2d";clip:true
    property int clipIndex:0
    property bool collapsed:false
    property bool characterMode:win.isActor(obj)&&!!obj?.modelo
    property bool transformMode:false
    property alias motionPanel:motions
    onCollapsedChanged:if(collapsed)restore()
    Connections {target:win;function onBottomChanged(){dock.collapsed=false}}
    property var track:obj?.anims?.[clipIndex]||null
    property real time:0
    property bool preview:false
    property int targetIndex:selected
    onTargetIndexChanged:{preview=false;time=0;clipIndex=0;transformMode=false}
    property int lastSample:-1
    function restore(){
        preview=false
        if(lastSample>=0&&nodes.objectAt(lastSample))nodes.objectAt(lastSample).reset()
        lastSample=-1
    }
    Connections {
        target:win
        function onBottomChanged(){if(win.bottom!==3)dock.restore()}
        function onSelectedChanged(){dock.restore()}
        function onPlayingChanged(){if(win.playing)dock.restore()}
    }
    function prefab(path,seen=[]){
        if(seen.includes(path)||seen.length>32)throw Error("Referencia circular: "+path)
        const doc=JSON.parse(motor.text(path))
        if(doc.basePrefab)return Object.assign({},prefab(doc.basePrefab,seen.concat(path)),doc.cambios)
        if(!doc.prefab)throw Error("No es un prefab: "+path)
        return doc.prefab
    }
    function variant(){
        if(!obj?.prefabOrigen){win.status="Inserta un prefab y modifica su instancia primero";return}
        try{
            const base=prefab(obj.prefabOrigen),changes={}
            for(let key of Object.keys(obj)){
                if(["uid","padre","prefabOrigen"].includes(key))continue
                if(JSON.stringify(obj[key])!==JSON.stringify(base[key]))changes[key]=obj[key]
            }
            const name=motor.input("Guardar variante",obj.nombre+" variante")
            if(name&&motor.store(folder+name+".json",JSON.stringify({basePrefab:obj.prefabOrigen,cambios:changes}),false,false))refresh()
        }catch(e){win.status=String(e)}
    }
    function activate(n){
        let p=folder+n
        if(n.endsWith("/")){folder=p;refresh();return}
        if(/\.(java|txt|csv|srt|vtt)$/i.test(n)){codePage(p);return}
        if(/\.json$/i.test(n)){
            try{
                const value=JSON.parse(motor.text(p))
                if(value.objetos)win.load(motor.localPath(p))
                else if(value.prefab||value.basePrefab)insert(Object.assign({},prefab(p),{uid:motor.uid(),prefabOrigen:p,padre:""}))
                else if(value.material&&obj)for(let k in value.material)setProp(k,value.material[k])
                else codePage(p)
            }catch(e){win.status=String(e)}
            return
        }
        if(/\.glb$/i.test(n))add(n,p)
        else if(/\.(png|jpe?g|webp)$/i.test(n)&&obj)setProp("imagenNativa",p)
        else if(/\.(wav|ogg|mp3|flac)$/i.test(n)&&obj)setProp("audio",{clip:p,alIniciar:true,volumen:1})
        else win.status="Selecciona un objeto para aplicar el recurso"
    }
    function create(k){
        if(!file&&!save(false))return
        let n=motor.input("Nombre",k==="Carpeta"?"Nueva carpeta":"MiScript")
        if(!n||n.includes("/"))return
        if(k==="Script"&&!/^[a-zA-Z_]\w*$/.test(n)){win.status="Nombre de clase Java inválido";return}
        const source=k==="Script"?motor.templateJava("script",n):""
        if(k==="Script")n+=".java"
        if(motor.store(folder+n,source,k==="Carpeta",false)){refresh();if(k==="Script")codePage(folder+n)}
    }
    function change(values){
        const clips=(obj.anims||[]).slice()
        clips[clipIndex]=Object.assign({},track,values);setProp("anims",clips)
    }
    function key(){
        const keys=track.claves.filter(k=>Math.abs(k.t-time)>.005)
        keys.push({t:time,x:obj.x,y:obj.y,z:obj.z,rot:obj.rot||[0,0,0],ancho:obj.ancho,alto:obj.alto,fondo:obj.fondo,suave:"lineal"})
        keys.sort((a,b)=>a.t-b.t);change({claves:keys})
    }
    function sample(index,c,t){
        if(!c?.claves?.length)return
        if(!playing)lastSample=index
        let n=nodes.objectAt(index)
        if(!n)return
        let a=c.claves[0],b=a
        for(let key of c.claves){b=key;if(key.t>=t)break;a=key}
        let f=a===b?0:Math.min(1,Math.max(0,(t-a.t)/(b.t-a.t)))
        if(a.curva==="paso")f=f<1?0:1
        if(a.curva==="suave")f=f*f*(3-2*f)
        if(a.curva==="entrada")f*=f
        if(a.curva==="salida")f=1-(1-f)*(1-f)
        const mix=(x,y)=>x+(y-x)*f
        n.position=Qt.vector3d(mix(a.x,b.x),mix(a.y,b.y),mix(a.z,b.z)).times(100)
        n.turn([0,1,2].map(i=>mix(a.rot[i],b.rot[i])))
        const o=items[index]
        n.scale=Qt.vector3d(mix(a.ancho,b.ancho)/(o.ancho||1),mix(a.alto,b.alto)/(o.alto||1),mix(a.fondo,b.fondo)/(o.fondo||1))
    }
    FrameAnimation {
        running:dock.preview&&editing&&win.bottom===3&&!!dock.track&&!motions.visible
        onTriggered:{dock.time=(dock.time+frameTime)%Math.max(.01,dock.track.duracion);dock.sample(selected,dock.track,dock.time)}
    }
    ColumnLayout {
        anchors.fill:parent;spacing:2
        Rectangle {
            Layout.fillWidth:true;height:29;color:"#101b2b"
            Row {Repeater {
                model:["Proyecto","Consola","Rendimiento","Animator"]
                BarButton {required property int index;required property string modelData;symbol:["folder","console","pulse","key"][index];text:modelData;tab:true;lit:win.bottom===index;onClicked:{dock.collapsed=false;win.bottom=index}}
            }}
            BarButton {anchors.right:parent.right;anchors.rightMargin:36;text:"Director";symbol:"camera";onClicked:studio.open()}
            BarButton {anchors.right:parent.right;anchors.verticalCenter:parent.verticalCenter;symbol:"down";rotation:dock.collapsed?180:0;flat:true;hint:dock.collapsed?"Expandir panel":"Contraer panel";onClicked:dock.collapsed=!dock.collapsed}
        }
        RowLayout{
            visible:win.bottom===0&&!dock.collapsed;Layout.fillWidth:true;Layout.leftMargin:5;Layout.rightMargin:5;spacing:5
            BarButton{symbol:"plus";text:"Crear";onClicked:toolbar.show(this,["Carpeta","Script"],k=>dock.create(k))}
            BarButton{symbol:"upload";text:"Importar";onClicked:toolbar.execute("Archivo","Importar archivos…")}
            Entry{id:filter;placeholderText:"Buscar en el proyecto";Layout.fillWidth:true;Layout.preferredHeight:22}
            Slider{id:zoom;from:58;to:140;value:68;Layout.preferredWidth:100}
        }
        RowLayout{
            visible:win.bottom===0&&!dock.collapsed;Layout.fillHeight:true;Layout.fillWidth:true;spacing:1
            Rectangle{
                color:"#151f30";Layout.preferredWidth:Math.min(win.width*.32,leftSize);Layout.fillHeight:true
                ListView{
                    anchors.fill:parent;clip:true;model:["Proyecto"].concat(folder?[".."]:[]).concat(files.filter(f=>f.endsWith("/")))
                    delegate:Rectangle{
                        required property string modelData;required property int index
                        width:ListView.view.width;height:20;color:index===0?"#1d4b4c":"transparent"
                        Label{anchors.centerIn:undefined;leftPadding:index?17:4;text:"▱  "+modelData.replace(/\/$/,"")}
                        MouseArea{anchors.fill:parent;onClicked:{folder=index===0?"":modelData===".."?folder.replace(/[^/]+\/$/,""):folder+modelData;refresh()}}
                    }
                }
            }
            ColumnLayout{
                Layout.fillWidth:true;Layout.fillHeight:true
                Label{Layout.fillWidth:true;leftPadding:7;text:"Proyecto   "+folder;verticalAlignment:Text.AlignVCenter;height:22}
                GridView{
                    id:grid;Layout.fillWidth:true;Layout.fillHeight:true;clip:true
                    model:files.filter(f=>f.toLowerCase().includes(filter.text.toLowerCase()))
                    cellWidth:zoom.value;cellHeight:zoom.value+10
                    ScrollBar.vertical:ScrollBar{}
                    delegate:Rectangle{
                        required property string modelData
                        width:grid.cellWidth;height:grid.cellHeight;color:hover.hovered?"#24374c":"transparent"
                        HoverHandler{id:hover}
                        Canvas {
                            anchors.centerIn:parent;anchors.verticalCenterOffset:-9;width:zoom.value*.5;height:width
                            visible:modelData.endsWith("/")||modelData.endsWith(".glb")
                            onPaint:{
                                let c=getContext("2d");c.reset();c.scale(width/40,height/40)
                                c.lineWidth=2.2;c.strokeStyle=modelData.endsWith("/")?"#a99cf4":"#60dbbf";c.lineJoin="round";c.beginPath()
                                if(modelData.endsWith("/")){
                                    c.moveTo(3,8);c.lineTo(15,8);c.lineTo(21,14);c.lineTo(37,14);c.lineTo(37,33);c.lineTo(3,33);c.closePath()
                                }else{
                                    c.moveTo(20,2);c.lineTo(36,11);c.lineTo(36,29);c.lineTo(20,38);c.lineTo(4,29);c.lineTo(4,11);c.closePath()
                                    c.moveTo(4,11);c.lineTo(20,20);c.lineTo(36,11);c.moveTo(20,20);c.lineTo(20,38)
                                }
                                c.stroke()
                            }
                        }
                        Text {visible:!modelData.endsWith("/")&&!modelData.endsWith(".glb");anchors.centerIn:parent;anchors.verticalCenterOffset:-9;color:"#dadada";font.pixelSize:zoom.value*.44
                            text:modelData.endsWith(".java")?"{}":"▤"}
                        Label{width:parent.width-8;x:4;anchors.bottom:parent.bottom;anchors.bottomMargin:7;text:modelData.replace(/\/$/,"");elide:Text.ElideRight;horizontalAlignment:Text.AlignHCenter}
                        MouseArea{
                            anchors.fill:parent;acceptedButtons:Qt.LeftButton|Qt.RightButton
                            onDoubleClicked:dock.activate(modelData)
                            onClicked:m=>{
                                win.status=folder+modelData
                                if(m.button===Qt.RightButton){
                                    let name=folder+modelData
                                    if(/\.glb$/i.test(name))toolbar.show(this,["Añadir modelo","Separar en piezas"],(_,i)=>i?splitAsset(name):add(modelData,name))
                                    if(/\.java$/i.test(name))toolbar.show(this,obj?["Abrir en VS Code","Asignar al objeto","Quitar del objeto"]:["Abrir en VS Code"],(_,i)=>{
                                        if(!i){motor.openCode(name);return}
                                        setProp("scripts",i===2?(obj.scripts||[]).filter(s=>s!==name):Array.from(new Set((obj.scripts||[]).concat([name]))))
                                    })
                                }
                            }
                        }
                    }
                }
            }
        }
        ScrollView{
            visible:win.bottom===1&&!dock.collapsed;Layout.fillWidth:true;Layout.fillHeight:true
            TextArea{readOnly:true;text:consoleText;selectByMouse:true;font.family:"monospace";wrapMode:TextEdit.Wrap}
        }
        ColumnLayout {
            visible:win.bottom===2&&!dock.collapsed;Layout.fillHeight:true;Layout.fillWidth:true;Layout.margins:10
            RowLayout {
                Glyph{name:"pulse";ink:"#57dfbf"}
                Label{text:gpu;Layout.fillWidth:true;elide:Text.ElideRight;color:"#aabbd2"}
                BarButton {symbol:"controls";text:"Gráficos";onClicked:graphics.open()}
            }
            RowLayout {
                Layout.fillWidth:true;Layout.fillHeight:true;spacing:16
                Repeater {
                    model:["FPS","Fotograma","Resolución","Objetos","Dibujos"]
                    Column {
                        required property int index;required property string modelData
                        spacing:3;visible:index!==4||view.renderStats.drawCallCount>0
                        Label{text:modelData;color:"#92a5bf";font.pixelSize:11}
                        Label {
                            text:[view.renderStats.fps||"—",view.renderStats.frameTime.toFixed(2)+" ms",view.effectiveTextureSize.width+" × "+view.effectiveTextureSize.height+(fsr?"  FSR 1":""),items.length,view.renderStats.drawCallCount][index]
                            font.pixelSize:16;font.weight:Font.DemiBold;color:index===0?"#62ebcb":"#dce7f7"
                        }
                    }
                }
                Canvas {
                    id:plot;Layout.fillWidth:true;Layout.fillHeight:true;visible:dock.width>730
                    property var samples:[]
                    Timer {
                        running:plot.visible&&editing;interval:250;repeat:true
                        onTriggered:{plot.samples=plot.samples.slice(-119).concat([view.renderStats.fps]);plot.requestPaint()}
                    }
                    onPaint:{
                        let c=getContext("2d");c.reset()
                        let high=Math.max(60,...samples)*1.1
                        c.strokeStyle="#263950";c.lineWidth=1;c.beginPath()
                        for(let i=1;i<=4;i++){c.moveTo(0,i*height/4);c.lineTo(width,i*height/4)}
                        c.stroke();c.strokeStyle="#58debc";c.lineWidth=1.6;c.beginPath()
                        samples.forEach((v,i)=>{let x=width*(1-(samples.length-i-1)/119),y=(height-2)*(1-v/high);if(i)c.lineTo(x,y);else c.moveTo(x,y)})
                        c.stroke()
                    }
                    Label {text:"FPS   /   30 s";font.pixelSize:10;color:"#8aa1be";anchors.right:parent.right;anchors.bottom:parent.bottom}
                }
            }
        }
        MotionPanel {
            id:motions;visible:win.bottom===3&&!dock.collapsed&&dock.characterMode&&!dock.transformMode
            Layout.fillWidth:true;Layout.fillHeight:true;Layout.margins:6
            onTransformRequested:dock.transformMode=true
        }
        ColumnLayout {
            visible:win.bottom===3&&!dock.collapsed&&!motions.visible;Layout.fillWidth:true;Layout.fillHeight:true;Layout.margins:8
            RowLayout {
                BarButton {visible:dock.characterMode;text:"Personaje";symbol:"play";onClicked:{dock.restore();dock.transformMode=false}}
                Label{text:obj?"Animación de transformación · "+obj.nombre:"Selecciona un objeto para animar"}
            }
            RowLayout {
                enabled:!!obj
                BarButton{text:"＋ Animación";onClicked:{
                    let name=motor.input("Nombre de la animación","Animación "+((obj.anims||[]).length+1))
                    if(name){let a=(obj.anims||[]).concat([{nombre:name,duracion:2,modo:"bucle",inicio:"jugar",claves:[]}]);setProp("anims",a);dock.clipIndex=a.length-1;dock.key()}
                }}
                ComboBox{Layout.preferredWidth:135;Layout.preferredHeight:24;model:(obj?.anims||[]).map(c=>c.nombre);currentIndex:dock.clipIndex;onActivated:{dock.restore();dock.time=0;dock.clipIndex=currentIndex}}
                BarButton{text:"◆ Guardar clave";enabled:!!dock.track;onClicked:dock.key()}
                BarButton{text:dock.preview?"■ Detener":"▷ Reproducir";enabled:!!dock.track;onClicked:{dock.preview=!dock.preview;if(!dock.preview)nodes.objectAt(selected).reset()}}
                BarButton{text:"Duración";enabled:!!dock.track;onClicked:{let t=Number(motor.input("Duración en segundos",String(dock.track.duracion)));if(t>0)dock.change({duracion:t})}}
                BarButton{symbol:"more";hint:"Modo y claves";enabled:!!dock.track;onClicked:toolbar.show(this,["Bucle","Una vez","Vaivén","Eliminar clave actual"],(_,i)=>{
                    dock.restore()
                    if(i===3)dock.change({claves:dock.track.claves.filter(k=>Math.abs(k.t-dock.time)>.005)})
                    else dock.change({modo:["bucle","una","vaiven"][i]})
                })}
            }
            RowLayout {
                Label{text:dock.time.toFixed(2)+" s"}
                Slider{Layout.fillWidth:true;enabled:!!dock.track;from:0;to:dock.track?.duracion||2;value:dock.time;onMoved:{dock.time=value;dock.sample(selected,dock.track,value)}}
            }
            ListView {
                Layout.fillWidth:true;Layout.preferredHeight:26;clip:true;spacing:4;orientation:ListView.Horizontal
                model:dock.track?.claves||[]
                delegate:BarButton{required property var modelData;symbol:"key";lit:Math.abs(dock.time-modelData.t)<.005;text:modelData.t.toFixed(2);onClicked:{dock.time=modelData.t;dock.sample(selected,dock.track,dock.time)}}
            }
            Item{Layout.fillHeight:true}
        }
    }
}
