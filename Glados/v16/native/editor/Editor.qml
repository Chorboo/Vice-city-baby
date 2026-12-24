import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick3D
import QtQuick3D.Helpers
import QtQuick3D.AssetUtils

ApplicationWindow {
    id: win
    width: 1380; height: 830; minimumWidth: 960; minimumHeight: 600
    visible: true; color: "#101217"
    title: (dirty?"* ":"")+"Glados 16   /   "+(file||"Sin guardar")+"   ·   Vulkan"
    palette.window: "#20242c"; palette.windowText: "#e1e6f0"; palette.base: "#13161d"
    palette.button: "#303643"; palette.buttonText: "#e5ebf5"; palette.text: "#edf0f7"
    palette.highlight: "#436895"; palette.highlightedText: "white"; palette.placeholderText: "#929bad"
    font.pixelSize: 13
    property string gpu: ""
    property string file: ""
    property var project: ({version:3,objetos:[]})
    property var items: project.objetos
    property int selected: -1
    property var obj: items[selected] || null
    property bool dirty: false
    property bool playing: false
    property bool paused: false
    property int player: -1
    property int cameraIndex: -1
    property real yaw: 32
    property real pitch: -24
    property real distance: 14
    property vector3d focusPoint: Qt.vector3d(0,0,0)
    property var history: []
    property var keys: ({})
    property var previous: ({})
    property var bindings: ({avanzar:["KeyW",12],retroceder:["KeyS",13],izquierda:["KeyA",14],derecha:["KeyD",15],saltar:["Space",0],correr:["ShiftLeft",1],usar:["KeyE",2]})
    property bool startHeld: false
    property string status: "Proyecto vacío · Añade objetos desde Crear"
    property int quality: project.calidadNativa ?? 2
    property real factor: project.escalaNativa ?? 1
    property real adaptive: 1
    property bool fsr: !!project.fsrNativo && factor*(playing?adaptive:1)<.999
    property var beforePlay
    property var locals: []
    property string message: ""
    Connections { target: motor; function onNotice(text){win.status=text;console.log(text)} }
    onClosing: close => { if(dirty && !prueba && !motor.discard())close.accepted=false }
    onActiveChanged: if(!active){ keys={}; if(playing&&!prueba)paused=true }
    function remember(){
        history.push(JSON.stringify(project))
        if(history.length>30)history.shift()
        dirty=true
    }
    function undo(){
        if(!playing&&history.length){selected=-1;project=JSON.parse(history.pop());dirty=true}
    }
    function setProp(k,v){
        if(!obj || playing || obj[k]===v)return
        remember()
        const copy=items.slice()
        copy[selected]=Object.assign({},obj,{[k]:v})
        project=Object.assign({},project,{objetos:copy})
    }
    function setting(k,v){
        if(!soloJuego)remember()
        project=Object.assign({},project,{[k]:v})
        adaptive=1
    }
    function add(kind,model){
        const type=({"Jugador":"jugador","Cámara":"camara","Suelo":"suelo"})[kind]||""
        if((type==="jugador"||type==="camara")&&items.some(o=>o.tipo===type)){status="Ya existe "+kind;return}
        const floor=type==="suelo",person=type==="jugador",cam=type==="camara"
        const v={uid:motor.uid(),nombre:kind,tipo:type,forma:({"Esfera":"esfera","Cilindro":"cilindro","Cono":"cono"})[kind]||"caja",
            x:0,y:floor?-.1:person?1:cam?4:.5,z:cam?8:0,ancho:floor?25:person?.7:1,alto:floor?.2:person?2:1,fondo:floor?25:person?.7:1,
            rot:[0,0,0],color:floor?"#596372":person?"#ef9754":cam?"#78d8ba":"#739ad6",
            activo:true,visible:true,solido:!person&&!cam&&!model,dinamico:false,modelo:model||"",pieza:-1,props:{}}
        insert(v)
    }
    function insert(v){
        remember();project=Object.assign({},project,{objetos:items.concat([v])});selected=items.length-1
    }
    function remove(){
        if(!obj||playing)return
        remember();let a=items.slice();a.splice(selected,1); selected=-1
        project=Object.assign({},project,{objetos:a})
    }
    function load(f){
        if(dirty&&!motor.discard())return
        const data=motor.open(f)
        if(!data.objetos){if(soloJuego)Qt.exit(3);return}
        selected=-1;file=motor.path();project=data;history=[];dirty=false
        status="Abierto · "+file
    }
    function save(as){
        if(playing)return false
        if(!motor.save(project,as))return false
        dirty=false;file=motor.path();status="Guardado · "+file;return true
    }
    function run(){
        if(playing){
            motor.stop();playing=false;paused=false;keys={};previous={};message=""
            yaw=beforePlay[0];pitch=beforePlay[1];distance=beforePlay[2];focusPoint=beforePlay[3]
            for(let i=0;i<items.length;i++)nodes.objectAt(i).reset()
            status="Simulación detenida";return
        }
        player=items.findIndex(o=>o.tipo==="jugador"&&o.activo!==false)
        cameraIndex=items.findIndex(o=>o.tipo==="camara"&&o.activo!==false)
        if(cameraIndex<0){status="Añade una cámara antes de jugar";return}
        if(!motor.begin(project))return
        beforePlay=[yaw,pitch,distance,focusPoint]
        const c=items[cameraIndex],p=items[player]
        yaw=(c.rot?.[1]||0)*57.29578;pitch=(c.rot?.[0]||0)*57.29578
        if(p){
            const dx=c.x-p.x,dy=c.y-p.y,dz=c.z-p.z
            distance=Math.max(1,Math.hypot(dx,dy,dz))
            yaw=Math.atan2(dx,dz)*57.29578;pitch=-Math.asin(Math.max(-1,Math.min(1,dy/distance)))*57.29578
            focusPoint=Qt.vector3d(p.x,p.y,p.z)
        }else{focusPoint=Qt.vector3d(c.x,c.y,c.z);distance=0}
        locals=[];for(let i=0;i<items.length;i++)if(items[i].acciones)locals.push(i)
        playing=true;paused=false;keys={};previous={};arena.forceActiveFocus()
    }
    function code(k){
        if(k===Qt.Key_Space)return "Space"
        if(k===Qt.Key_Shift)return "ShiftLeft"
        if(k>=Qt.Key_A&&k<=Qt.Key_Z)return "Key"+String.fromCharCode(k)
        if(k>=Qt.Key_0&&k<=Qt.Key_9)return "Digit"+String.fromCharCode(k)
        return ({[Qt.Key_Up]:"ArrowUp",[Qt.Key_Down]:"ArrowDown",[Qt.Key_Left]:"ArrowLeft",[Qt.Key_Right]:"ArrowRight"})[k]||""
    }
    function updateGame(dt){
        const pad=motor.gamepad()
        if(pad[13]&&!startHeld)paused=!paused
        startHeld=!!pad[13]
        if(paused)return
        const pressed=b=>!!keys[b[0]]||(b[1]>=0&&!!pad[b[1]+4])
        const map=Object.assign({},bindings,project.entrada?.acciones||{},items[player]?.acciones||{})
        let a={}
        for(let n in map)a[n]=pressed(map[n])
        for(let i of locals)for(let n in items[i].acciones)a[i+":"+n]=pressed(items[i].acciones[n])
        const axis=i=>Math.abs(pad[i])>(project.entrada?.zona??.18)?pad[i]:0
        yaw-=axis(2)*dt*120;pitch=Math.max(-85,Math.min(85,pitch-axis(3)*dt*90))
        let x=Number(a.derecha)-Number(a.izquierda)+axis(0)
        let z=Number(a.retroceder)-Number(a.avanzar)+axis(1)
        let r=yaw*Math.PI/180,s=player<0?0:(a.correr?(project.jugador?.correr??7):(project.jugador?.andar??3.5))/Math.max(1,Math.hypot(x,z))
        const changes=motor.tick(Math.min(.05,dt),s*(x*Math.cos(r)+z*Math.sin(r)),s*(z*Math.cos(r)-x*Math.sin(r)),a.saltar&&!previous.saltar,a,previous)
        for(let row of changes){
            if(row[0]<0&&player<0)continue
            let node=nodes.objectAt(row[0]<0?player:row[0])
            if(!node)continue
            node.position=Qt.vector3d(row[1]*100,row[2]*100,row[3]*100)
            if(row[0]<0||row[0]===player)focusPoint=node.position.times(.01)
            if(row[4])node.turn(row[4])
            if(row.length>5)node.visible=row[5]
        }
        for(let i of locals)if(items[i].mensaje&&a[i+":usar"]&&!previous[i+":usar"]&&nodes.objectAt(i).position.times(.01).minus(focusPoint).length()<3){
            message=items[i].mensaje;paused=true;break
        }
        if(!paused&&a.usar&&!previous.usar)for(let i=0;i<items.length;i++){
            let o=items[i]
            if(!o.acciones?.usar&&o.mensaje&&nodes.objectAt(i).position.times(.01).minus(focusPoint).length()<3){
                message=o.mensaje;paused=true;break
            }
        }
        previous=a
    }
    FrameAnimation {
        running: playing
        onTriggered: updateGame(frameTime)
    }
    Timer {
        interval: 1200;repeat:true;running:playing&&!!project.adaptativa&&!paused
        onTriggered: {
            let fps=view.renderStats.fps
            if(fps<=0)return
            adaptive=Math.min(1,Math.max(.6,adaptive+(fps<48?-.08:fps>=58?.04:0)))
        }
    }
    component Tool: Button {
        implicitHeight: 32; horizontalPadding: 13
        background: Rectangle { radius: 5; color: parent.down?"#456bab":parent.hovered?"#3b4557":"#2a303d" }
    }
    component Heading: Label {
        color:"#9aaec9";font.bold:true;font.pixelSize:11;font.letterSpacing:1.2
        topPadding:10;bottomPadding:5
    }
    component Field: RowLayout {
        required property string caption
        required property string field
        property bool numeric:true
        property int axis:-1
        Layout.fillWidth:true
        Label {text:caption;Layout.preferredWidth:91;color:"#b9c5d6"}
        TextField {
            Layout.fillWidth:true;selectByMouse:true
            property string value: !obj?"":axis<0?String(obj[field]??(numeric?0:"")):String(Math.round((obj.rot?.[axis]||0)*5729.578)/100)
            text:value
            onEditingFinished:{
                let v=numeric?Number(text.replace(",",".")):text
                if(numeric&&!isFinite(v)){text=value;return}
                if(axis>=0){let a=(obj.rot||[0,0,0]).slice();a[axis]=v*Math.PI/180;setProp("rot",a)}
                else setProp(field,v)
                text=Qt.binding(()=>value)
            }
        }
    }
    component Flag: CheckBox {
        required property string field
        checked:obj?obj[field]??false:false
        onClicked:setProp(field,checked)
    }
    Shortcut {sequence:"Ctrl+S";enabled:!playing;onActivated:save(false)}
    Shortcut {sequence:"Ctrl+O";enabled:!playing;onActivated:load("")}
    Shortcut {sequence:"Ctrl+Z";enabled:!playing;onActivated:undo()}
    Shortcut {sequence:"F5";enabled:!soloJuego;onActivated:run()}
    Shortcut {sequence:"Esc";enabled:playing;onActivated:{message="";paused=!paused;keys={};arena.forceActiveFocus()}}
    ColumnLayout {
        anchors.fill:parent;spacing:1
        Rectangle {
            visible:!soloJuego;Layout.fillWidth:true;Layout.preferredHeight:54;color:"#1c2029"
            RowLayout {
                anchors.fill:parent;anchors.margins:10;spacing:7
                Label {text:"GLADOS";font.bold:true;font.letterSpacing:2;font.pixelSize:16;color:"#8fbaff";rightPadding:10}
                Tool {
                    text:"Archivo  ▾";enabled:!playing;onClicked:files.popup()
                    Menu {
                        id:files
                        MenuItem { text:"Nuevo proyecto vacío";onTriggered:{
                            if(dirty&&!motor.discard())return
                            motor.clear();file="";selected=-1;project={version:3,objetos:[]};dirty=false;history=[];status="Proyecto vacío"
                        } }
                        MenuItem {text:"Abrir proyecto…    Ctrl+O";onTriggered:load("")}
                        MenuItem {text:"Guardar como…";onTriggered:save(true)}
                        MenuItem {text:"Exportar juego Linux…";onTriggered:{
                            if(items.some(o=>o.tipo==="camara"&&o.activo!==false))motor.exportGame(project,"")
                            else status="Añade una cámara para exportar"
                        }}
                    }
                }
                Tool {text:"Guardar";enabled:!playing;onClicked:save(false)}
                Tool {
                    text:"+ Crear";enabled:!playing;onClicked:createMenu.popup()
                    Menu {
                        id:createMenu
                        Repeater {
                            model:["Cubo","Esfera","Cilindro","Cono","Suelo","Jugador","Cámara"]
                            MenuItem {required property string modelData;text:modelData;onTriggered:add(modelData)}
                        }
                    }
                }
                Tool {text:"Importar";enabled:!playing;onClicked:{
                    if(!file&&!save(false))return
                    const m=motor.importModel()
                    if(m)add("Modelo",m)
                }}
                Tool {text:"Deshacer";enabled:!playing;onClicked:undo()}
                Item {Layout.fillWidth:true}
                Tool {text:playing?"■  Detener":"▶  Jugar";palette.buttonText:playing?"#ffab98":"#80e5bc";onClicked:run()}
                Tool {text:"Controles";enabled:!playing;onClicked:{inputDialog.local=false;inputDialog.open()}}
                Tool {text:"Gráficos";onClicked:graphics.open()}
            }
        }
        RowLayout {
            Layout.fillWidth:true;Layout.fillHeight:true;spacing:1
            Rectangle {
                visible:!playing;Layout.preferredWidth:204;Layout.fillHeight:true;color:"#1b1f27"
                ColumnLayout {
                    anchors.fill:parent;anchors.margins:10
                    Heading {text:"JERARQUÍA   /   "+items.length}
                    TextField {id:filter;placeholderText:"Buscar objeto";Layout.fillWidth:true}
                    ListView {
                        Layout.fillWidth:true;Layout.fillHeight:true;clip:true;model:items
                        ScrollBar.vertical:ScrollBar{}
                        delegate:Rectangle {
                            required property var modelData
                            required property int index
                            width:ListView.view.width
                            visible:(modelData.nombre||"").toLowerCase().includes(filter.text.toLowerCase())
                            height:visible?32:0;radius:4
                            color:selected===index?"#344f79":hover.hovered?"#2b313c":"transparent"
                            HoverHandler {id:hover}
                            Label {anchors.fill:parent;leftPadding:7;verticalAlignment:Text.AlignVCenter;text:"◇   "+(modelData.nombre||"Objeto");elide:Text.ElideRight}
                            MouseArea {anchors.fill:parent;onClicked:selected=index;onDoubleClicked:frameObject()}
                        }
                    }
                    Tool {text:"Encuadrar selección";enabled:!!obj;Layout.fillWidth:true;onClicked:frameObject()}
                }
            }
            Item {
                id:arena;Layout.fillWidth:true;Layout.fillHeight:true;clip:true;focus:true
                Keys.onPressed:e=>{if(playing&&!e.isAutoRepeat&&code(e.key)){keys[code(e.key)]=true;e.accepted=true}}
                Keys.onReleased:e=>{if(!e.isAutoRepeat)keys[code(e.key)]=false}
                View3D {
                    id:view;anchors.fill:parent;camera:cam
                    explicitTextureWidth:Math.max(1,Math.round(width*Screen.devicePixelRatio*factor*(playing?adaptive:1)))
                    explicitTextureHeight:Math.max(1,Math.round(height*Screen.devicePixelRatio*factor*(playing?adaptive:1)))
                    environment:SceneEnvironment {
                        backgroundMode:SceneEnvironment.Color
                        clearColor:project.vista?.fondo||"#232b39"
                        antialiasingMode:quality===0||quality===3?SceneEnvironment.NoAA:SceneEnvironment.MSAA
                        antialiasingQuality:quality===1?SceneEnvironment.Medium:SceneEnvironment.High
                        temporalAAEnabled:quality===3
                        temporalAAMode:SceneEnvironment.TAAMotionVector
                        tonemapMode:SceneEnvironment.TonemapModeAces
                        aoStrength:quality>=2?28:0;aoDistance:200;aoDither:true
                        InfiniteGrid {visible:!playing;gridInterval:100;gridAxes:true}
                    }
                    Node {
                        position:focusPoint.times(100);eulerRotation:Qt.vector3d(pitch,yaw,0)
                        PerspectiveCamera {
                            id:cam;z:distance*100;clipNear:5;clipFar:Math.max(10000,(project.vista?.far||1000)*100)
                            fieldOfView:project.fov||60;frustumCullingEnabled:true
                        }
                    }
                    DirectionalLight {
                        eulerRotation:Qt.vector3d(-48,-34,0);brightness:1.5;ambientColor:"#656c7a"
                        castsShadow:quality>0&&project.vista?.sombras!==false;shadowMapFar:12000
                        shadowMapQuality:quality>1?Light.ShadowMapQualityHigh:Light.ShadowMapQualityMedium
                    }
                    Repeater3D {
                        id:nodes;model:items.length
                        delegate:Node {
                            id:entity;required property int index
                            property var spec:items[index]||({})
                            property int objectIndex:index
                            property bool marker:spec.tipo==="camara"
                            function turn(r){eulerRotation=Qt.vector3d(r[0]*57.29578,r[1]*57.29578,r[2]*57.29578)}
                            function reset(){
                                position=Qt.vector3d((spec.x||0)*100,(spec.y||0)*100,(spec.z||0)*100)
                                turn(spec.rot||[0,0,0])
                                visible=spec.activo!==false&&spec.visible!==false&&!spec.oculto
                            }
                            onSpecChanged:reset()
                            Component.onCompleted:reset()
                            Model {
                                motionVectorEnabled:quality===3
                                visible:!entity.spec.modelo&&(!entity.marker||!playing)&&entity.spec.forma!=="vacio"
                                pickable:!playing
                                source:({"esfera":"#Sphere","cilindro":"#Cylinder","cono":"#Cone"})[entity.spec.forma]||"#Cube"
                                scale:entity.marker?Qt.vector3d(.45,.32,.6):Qt.vector3d(entity.spec.ancho||1,entity.spec.alto||1,entity.spec.fondo||1)
                                materials:PrincipledMaterial {
                                    baseColor:entity.spec.color||"#829adc"
                                    metalness:entity.spec.metalico||0;roughness:entity.spec.rugosidad??.65
                                    emissiveFactor:!playing&&selected===entity.index?Qt.vector3d(.08,.15,.25):Qt.vector3d(0,0,0)
                                }
                            }
                            Loader3D {
                                active:!!entity.spec.modelo
                                sourceComponent:Component {
                                    RuntimeLoader {
                                        source:motor.url(entity.spec.modelo)
                                        scale:Qt.vector3d(100*(entity.spec.ancho||1),100*(entity.spec.alto||1),100*(entity.spec.fondo||1))
                                        onStatusChanged:if(errorString)win.status=errorString
                                    }
                                }
                            }
                        }
                    }
                }
                ShaderEffect {
                    id:easu;anchors.fill:parent
                    visible:fsr;layer.enabled:fsr
                    property var tDiffuse:fsr?view:null
                    property real fuerza:.6
                    fragmentShader:"qrc:/easu.frag.qsb"
                    layer.effect:ShaderEffect {
                        property var tDiffuse
                        property real fuerza:.6
                        fragmentShader:"qrc:/rcas.frag.qsb"
                    }
                    layer.samplerName:"tDiffuse"
                }
                MouseArea {
                    anchors.fill:parent;acceptedButtons:Qt.AllButtons
                    property real lastX;property real lastY
                    onPressed:m=>{arena.forceActiveFocus();lastX=m.x;lastY=m.y}
                    onPositionChanged:m=>{
                        if(paused)return
                        if(m.buttons&Qt.RightButton){yaw-=(m.x-lastX)*.32;pitch=Math.max(-85,Math.min(85,pitch-(m.y-lastY)*.32))}
                        if(!playing&&(m.buttons&Qt.MiddleButton))focusPoint=focusPoint.plus(cam.right.times((lastX-m.x)*distance*.0018)).plus(cam.up.times((m.y-lastY)*distance*.0018))
                        lastX=m.x;lastY=m.y
                    }
                    onClicked:m=>{
                        if(playing||m.button!==Qt.LeftButton)return
                        let node=view.pick(m.x,m.y).objectHit
                        while(node&&node.objectIndex===undefined)node=node.parent
                        selected=node?node.objectIndex:-1
                    }
                    onWheel:e=>{if(!playing)distance=Math.min(3000,Math.max(.4,distance*Math.exp(-e.angleDelta.y*.001)))}
                }
                Label {visible:!playing;anchors.left:parent.left;anchors.top:parent.top;anchors.margins:14;text:"PERSPECTIVA   /   VULKAN";color:"#a6bfdf";font.pixelSize:11}
                Label {anchors.right:parent.right;anchors.top:parent.top;anchors.margins:14;visible:!soloJuego;text:(view.renderStats.fps?view.renderStats.fps+" FPS":"En reposo")+"   ·   "+view.effectiveTextureSize.width+" × "+view.effectiveTextureSize.height+(fsr?"  FSR 1":"");color:"#a8c9ea"}
                Label {visible:!playing;anchors.horizontalCenter:parent.horizontalCenter;anchors.bottom:parent.bottom;anchors.margins:16;color:"#bac5d7";text:"Derecho: orbitar    ·    Central: desplazar    ·    Rueda: zoom"}
                Rectangle {
                    visible:playing&&paused;anchors.fill:parent;color:"#b010131a"
                    MouseArea {anchors.fill:parent}
                    ColumnLayout {
                        anchors.centerIn:parent;spacing:12;width:320
                        Label {text:message||"Pausa";font.pixelSize:22;wrapMode:Text.Wrap;Layout.fillWidth:true}
                        Tool {text:"Continuar";Layout.fillWidth:true;onClicked:{paused=false;message="";arena.forceActiveFocus()}}
                        Tool {text:"Gráficos";Layout.fillWidth:true;onClicked:graphics.open()}
                        Tool {text:soloJuego?"Salir":"Volver al editor";Layout.fillWidth:true;onClicked:soloJuego?Qt.quit():run()}
                    }
                }
            }
            Rectangle {
                visible:!playing;Layout.preferredWidth:270;Layout.fillHeight:true;color:"#1b1f27"
                ScrollView {
                    anchors.fill:parent;anchors.margins:12;contentWidth:availableWidth;clip:true
                    ColumnLayout {
                        width:parent.width;spacing:5
                        Heading {text:"INSPECTOR"}
                        Label {text:"Selecciona un objeto";visible:!obj;color:"#8e9aaf"}
                        ColumnLayout {
                            visible:!!obj;Layout.fillWidth:true;spacing:4
                            Field {caption:"Nombre";field:"nombre";numeric:false}
                            Heading {text:"TRANSFORMACIÓN"}
                            Repeater {
                                model:["x","y","z","ancho","alto","fondo","rx","ry","rz"]
                                Field {
                                    required property int index
                                    required property string modelData
                                    caption:index<6?modelData.toUpperCase():"Giro "+"XYZ"[index-6]+" °"
                                    field:modelData;axis:index<6?-1:index-6
                                }
                            }
                            Heading {text:"MATERIAL Y FÍSICA"}
                            Field {caption:"Color HEX";field:"color";numeric:false}
                            Field {caption:"Metal";field:"metalico"}
                            Field {caption:"Rugosidad";field:"rugosidad"}
                            Flag {text:"Sólido";field:"solido"}
                            Flag {text:"Dinámico";field:"dinamico"}
                            Flag {text:"Oculto";field:"oculto"}
                            Field {caption:"Mensaje";field:"mensaje";numeric:false}
                            Tool {text:"Acciones del objeto";Layout.fillWidth:true;onClicked:{inputDialog.local=true;inputDialog.open()}}
                            Tool {text:"Editar script";Layout.fillWidth:true;onClicked:{script.text=obj.codigoNativo||"";scriptDialog.open()}}
                            Tool {text:"Duplicar";Layout.fillWidth:true;enabled:obj?.tipo!=="camara"&&obj?.tipo!=="jugador";onClicked:insert(Object.assign({},obj,{uid:motor.uid(),x:obj.x+1,nombre:obj.nombre+" copia"}))}
                            Tool {text:"Eliminar";Layout.fillWidth:true;onClicked:remove()}
                        }
                    }
                }
            }
        }
        Rectangle {
            visible:!soloJuego;Layout.fillWidth:true;Layout.preferredHeight:30;color:"#202733"
            RowLayout {
                anchors.fill:parent;anchors.leftMargin:14;anchors.rightMargin:14
                Label {text:status;Layout.fillWidth:true;elide:Text.ElideRight;color:"#cedbeb";font.pixelSize:12}
                Label {text:"Vulkan   ·   "+gpu;color:"#80d9bd";font.pixelSize:12}
            }
        }
    }
    function frameObject(){if(obj){focusPoint=Qt.vector3d(obj.x,obj.y,obj.z);distance=2.5*Math.max(obj.ancho||1,obj.alto||1,obj.fondo||1)}}
    Dialog {
        id:graphics;title:"Gráficos Vulkan";modal:true;anchors.centerIn:parent;width:400;standardButtons:Dialog.Close
        ColumnLayout {
            anchors.fill:parent
            Label {text:gpu;Layout.fillWidth:true;wrapMode:Text.Wrap;color:"#91ced5"}
            Label {text:"Antialiasing y sombras"}
            ComboBox {Layout.fillWidth:true;model:["Bajo · sin sombras","Medio · MSAA 2×","Alto · MSAA 4× + AO","Temporal · TAA + AO"];currentIndex:quality;onActivated:setting("calidadNativa",currentIndex)}
            Label {text:"Resolución interna   "+Math.round(factor*100)+" %"}
            Slider {Layout.fillWidth:true;from:.5;to:1.5;stepSize:.05;value:factor;onPressedChanged:if(!pressed)setting("escalaNativa",value)}
            CheckBox {text:"Adaptar resolución durante el juego";checked:!!project.adaptativa;onClicked:setting("adaptativa",checked)}
            CheckBox {text:"FSR 1 · EASU + RCAS por debajo del 100 %";checked:!!project.fsrNativo;onClicked:setting("fsrNativo",checked)}
            Heading {text:"INSTANTÁNEA VULKAN RTX";visible:!playing}
            ComboBox {id:rtMode;visible:!playing;Layout.fillWidth:true;model:motor.modes()}
            Tool {visible:!playing;text:"Abrir vista RTX";Layout.fillWidth:true;onClicked:{
                graphics.close();motor.raytrace(project,cam.sceneTransform,cam.fieldOfView,rtMode.currentIndex)
            }}
        }
    }
    Dialog {
        id:scriptDialog;title:"Script por objeto · JavaScript";modal:true;anchors.centerIn:parent;width:620;height:420
        standardButtons:Dialog.Save|Dialog.Cancel
        onAccepted:setProp("codigoNativo",script.text)
        ColumnLayout {
            anchors.fill:parent
            Label {text:"Ejemplo: if (api.accion('usar')) objeto.rot[1] += dt"}
            ScrollView {Layout.fillWidth:true;Layout.fillHeight:true;TextArea {id:script;font.family:"monospace";selectByMouse:true}}
        }
    }
    Dialog {
        id:inputDialog;property bool local:false
        title:local?"Acciones del objeto":"Controles del proyecto";modal:true;anchors.centerIn:parent;width:400
        standardButtons:Dialog.Save|Dialog.Cancel
        function refresh(){
            const b=(local?obj?.acciones:null)?.[action.editText]||project.entrada?.acciones?.[action.editText]||bindings[action.editText]||["",-1]
            key.text=b[0];button.value=b[1]
        }
        onOpened:refresh()
        onAccepted:{
            let a=action.editText.trim()
            if(!a)return
            let map=Object.assign({},local?obj.acciones:project.entrada?.acciones,{[a]:[key.text,button.value]})
            if(local)setProp("acciones",map)
            else setting("entrada",Object.assign({},project.entrada,{acciones:map}))
        }
        ColumnLayout {
            anchors.fill:parent
            Label {text:"Acción existente o nueva"}
            ComboBox {id:action;Layout.fillWidth:true;editable:true;model:Object.keys(Object.assign({},bindings,project.entrada?.acciones,inputDialog.local?obj?.acciones:{}));onActivated:inputDialog.refresh()}
            Label {text:"Pulsa una tecla (A–Z, 0–9, espacio, Mayús o flechas)"}
            TextField {id:key;Layout.fillWidth:true;readOnly:true;Keys.onPressed:e=>{text=code(e.key);e.accepted=true}}
            Label {text:"Botón del mando · −1 desactiva"}
            SpinBox {id:button;from:-1;to:15}
        }
    }
    Component.onCompleted: {
        if(rutaInicial)load(rutaInicial)
        if(soloJuego) {run();if(!playing)Qt.exit(4)}
        else if(prueba){
            add("Suelo");add("Jugador");add("Cámara");add("Esfera");setProp("x",3)
            setProp("codigoNativo","objeto.rot[1]+=dt")
            setting("escalaNativa",.7);setting("fsrNativo",true)
            if(destinoPrueba){
                if(!save(false)){Qt.exit(9);return}
                load(file)
            }
            selected=3
        }
    }
    Timer {
        interval: 600; running: prueba&&!soloJuego
        onTriggered:{
            if(destinoPrueba)motor.raytrace(project,cam.sceneTransform,cam.fieldOfView,3)
            run();keys.KeyW=true
        }
    }
    Timer {
        interval: 2500; running: prueba
        onTriggered: {
            console.log("Vulkan",gpu,playing,view.renderStats.fps,"FPS",nodes.count,"objetos",view.effectiveTextureSize,focusPoint)
            if(!gpu || !playing || nodes.count!==items.length || view.effectiveTextureSize.width<1){Qt.exit(6);return}
            if(!soloJuego){
                if(Math.abs(focusPoint.y-1)>.02||focusPoint.z>-.2||Math.abs(nodes.objectAt(3).eulerRotation.y)<1){Qt.exit(7);return}
                if(destinoPrueba&&!motor.previewOk()){Qt.exit(10);return}
                run()
                if(destinoPrueba&&!motor.exportGame(project,destinoPrueba)){Qt.exit(8);return}
            }
            Qt.quit()
        }
    }
}
