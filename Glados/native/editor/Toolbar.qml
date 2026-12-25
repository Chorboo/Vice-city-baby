import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Rectangle {
    id:bar
    color:"#141f30"
    property var library:motor.templates()
    property var templates:library.categorias.reduce((a,g)=>a.concat(g[1]),[]).concat(["Enemigo","NPC"]).filter(n=>n!=="Generador de bolas")
    property var sections:["Jugador","Cámara","Entrada","Mundo","Físicas","Jugabilidad","Iluminación","Cielo","Niebla","Gráficos","Render","Rendimiento","Audio","Interfaz","Depuración"]
    property var actions:({
        "Archivo":["Nuevo proyecto","Nueva escena","Abrir proyecto…","Proyectos","Abrir carpeta","Guardar","Guardar como…","Importar archivos…","Importar Blender","Importar animaciones JSON","Exportar animaciones JSON","Exportar juego Linux…","Captura"],
        "Editar":["Deshacer","Rehacer","Cortar","Copiar","Pegar","Duplicar","Borrar","Seleccionar todo","Deseleccionar","Teclado y mando","Preferencias"],
        "Objeto":templates,
        "Componente":["Añadir script","Acciones del objeto","Cuerpo dinámico","Box Collider","Luz","Partículas","Mensaje","Animator"],
        "Herramientas":["Vista RTX","Agrupar","Desagrupar","Apoyar en el suelo","Ajustar a la rejilla","Alinear X","Alinear Y","Alinear Z","Distribuir X","Distribuir Y","Distribuir Z","Repetir en matriz","Repetir en círculo","Esparcir 10 copias","Color aleatorio","Guardar prefab","Guardar variante","Guardar material"],
        "Ventana":sections.concat(["Proyecto","Consola","Rendimiento panel","Animator","Director","Inspector","IA"]),
        "Render RTX":["Vista RTX","Iluminación","Gráficos","Render","Rendimiento"],
        "Ayuda":["Atajos de teclado","Guía de scripts","Acerca de Glados"]
    })
    property var layouts:["Predeterminada","Escena amplia","Inspector ancho","Proyecto grande","Solo escena"]
    property var entries:[]
    property var chosen
    function show(anchor,list,fn){
        let p=anchor.mapToItem(win.contentItem,0,anchor.height)
        entries=list;chosen=fn
        menu.x=Math.max(2,Math.min(p.x,win.width-menu.width-4));menu.y=Math.max(0,Math.min(p.y,win.height-menu.height-4))
        menu.open()
    }
    function create(anchor){openGroup(anchor,"Objeto")}
    function closeMenus(){grouped.close();menu.close()}
    function workspaceMenu(anchor){
        let list=layouts.slice()
        if(layoutIndex!==4)list.push("Guardar al iniciar")
        if(motor.workspace().length)list.push("Recuperar disposición","Olvidar disposición")
        show(anchor,list,(k,i)=>{
            if(i<layouts.length){layoutPreset(i);return}
            if(k==="Recuperar disposición"){restoreWorkspace();return}
            let saveLayout=k==="Guardar al iniciar"
            let values=saveLayout?[leftSize,rightSize,dockSize,side,win.bottom,assets.collapsed]:[]
            win.status=motor.storeWorkspace(values)?(saveLayout?"Disposición guardada para el próximo inicio":"Disposición de inicio eliminada"):"No se pudo guardar la preferencia"
        })
    }
    function make(k){
        if(["Jugador","Cámara","Suelo","Enemigo","NPC"].includes(k)){add(k);return}
        let list=library.plantillas[k]
        if(!list)return
        let a=items.slice()
        for(let v of list)a.push(Object.assign({nombre:k,uid:motor.uid(),x:0,y:.5,z:0,ancho:1,alto:1,fondo:1,rot:[0,0,0],
            forma:"caja",solido:true,activo:true,visible:true,velocidad:2,fuerza:13,dano:30,alcance:12,puntos:1,props:{}},v))
        editCopy(a);selected=a.length-1
        if(k==="Emisor de sonido")win.status="Importa un audio y haz doble clic en él para asignarlo."
        if(k==="Enemigo"||k==="NPC")win.status=k+": selecciónalo y pulsa Asignar modelo para elegir su personaje."
    }
    function views(anchor){
        show(anchor,["Perspectiva","Frontal","Superior","Derecha","Encuadrar selección"],(k,i)=>{
            if(i===4){frameObject();return}
            flat=i>0;pitch=[-24,0,-89.99,0][i];yaw=[32,0,0,90][i]
        })
    }
    function search(){query.text="";searchDialog.open();query.forceActiveFocus()}
    function info(title,text){helpDialog.title=title;helpText.text=text;helpDialog.open()}
    function execute(group,k){
        if(group==="Objeto"){make(k);return}
        if(group==="Ventana"){command(k);return}
        switch(k){
        case "Nuevo proyecto":
            if((dirty||codeChanged)&&!motor.discard())return
            clearEditor()
            motor.clear();file="";selected=-1;project={version:3,objetos:[]};dirty=false;history=[];future=[];folder="";refresh();win.status="Proyecto vacío";page=0;break
        case "Nueva escena":if(codeChanged&&!motor.discard())return;clearEditor();selected=-1;editCopy([]);break
        case "Abrir proyecto…":win.load("");break
        case "Proyectos":projectList.model=motor.projects();projectsDialog.open();break
        case "Abrir carpeta":motor.reveal();break
        case "Guardar":save(false);break
        case "Guardar como…":save(true);break
        case "Importar archivos…":if(file||save(false)){motor.importFiles();folder="";refresh();win.bottom=0}break
        case "Importar Blender":importAsset(true);break
        case "Exportar animaciones JSON":{
            let clips=(selection.length?selection.map(i=>items[i]):items).filter(o=>o.anims?.length).map(o=>({uid:o.uid,nombre:o.nombre,anims:o.anims}))
            win.status=motor.exportAnimations(clips)?"Animaciones exportadas":"Sin animaciones o exportación cancelada";break
        }
        case "Importar animaciones JSON":{
            let list=items.slice(),count=0
            for(let clip of motor.importAnimations()){
                let i=list.findIndex(o=>o.uid===clip.uid)
                if(i<0)i=list.findIndex(o=>o.nombre===clip.nombre)
                if(i<0)i=selected
                if(i>=0&&Array.isArray(clip.anims)){list[i]=Object.assign({},list[i],{anims:clip.anims});count++}
            }
            if(count)editCopy(list)
            win.status=count+" animaciones importadas";break
        }
        case "Exportar juego Linux…":if(codeChanged&&!applyCode())return;if(cameraObject)motor.exportGame(project,"");else win.status="Añade una cámara";break
        case "Captura":win.capture();break
        case "Deshacer":undo();break
        case "Rehacer":undo(true);break
        case "Copiar":copyItems();break
        case "Cortar":copyItems();if(clipboard.length===selection.length)win.remove();break
        case "Pegar":paste(1,"");break
        case "Duplicar":copyItems();paste(1,"");break
        case "Borrar":win.remove();break
        case "Seleccionar todo":selected=items.length?0:-1;extra=items.map((_,i)=>i).slice(1);break
        case "Deseleccionar":selected=-1;break
        case "Teclado y mando":command("Entrada");break
        case "Preferencias":command("Interfaz");break
        case "Añadir script":if(obj)win.openComponent({kind:"script"},false);else win.status="Selecciona un objeto";break
        case "Acciones del objeto":if(obj){inputDialog.local=true;inputDialog.open()}break
        case "Cuerpo dinámico":setProp("dinamico",true);break
        case "Box Collider":
            if(!obj||!batch.parts.length){win.status="Selecciona un personaje o una pieza";break}
            applyColliders("caja");win.side=0;inspector.showCollider();break
        case "Luz":setProp("luz",3);break
        case "Partículas":setProp("particulas",{cantidad:200,vida:2,tamano:.1,velocidad:4,dispersion:.5,gravedad:-6,color:"#67baff"});break
        case "Mensaje":if(obj)setProp("mensaje",motor.input("Texto de interacción",obj.mensaje||""));break
        case "Vista RTX":graphics.open();break
        case "Apoyar en el suelo":organize("Suelo");break
        case "Ajustar a la rejilla":organize("Rejilla");break
        case "Color aleatorio":organize("Color");break
        case "Repetir en matriz":case "Repetir en círculo":case "Esparcir 10 copias":
            copyItems();paste(k.startsWith("Esparcir")?10:Math.min(200,Number(motor.input("Cantidad de copias","5"))),k.endsWith("círculo")?"circulo":k.startsWith("Esparcir")?"azar":"");break
        case "Guardar variante":assets.variant();break
        case "Guardar prefab":case "Guardar material":
            if(obj&&(file||save(false))){
                let n=motor.input("Nombre del recurso",obj.nombre)
                if(n&&motor.store(folder+n+".json",JSON.stringify(k==="Guardar prefab"?{prefab:obj}:{material:{color:obj.color,metalico:obj.metalico,rugosidad:obj.rugosidad}}),false,false))refresh()
            }break
        case "Atajos de teclado":info(k,"Ctrl+O   Abrir    ·    Ctrl+S   Guardar\nCtrl+Z / Y   Deshacer / Rehacer\nCtrl+D   Duplicar    ·    Ctrl+G   Agrupar\nCtrl+K   Buscar    ·    F5   Jugar / detener\nEsc   Pausa    ·    Mayús o Ctrl + clic   Selección múltiple\nRatón derecho   Orbitar    ·    Central   Desplazar\nRueda   Zoom    ·    Doble clic   Encuadrar");break
        case "Guía de scripts":info(k,"Java 25+ · Inspector → Scripts → Nuevo script. El nombre de la clase pública debe coincidir con el archivo.\n\nExtiende glados.Script. Usa onReady(), onInteract(Entity actor), onUpdate(double dt), game.find(uid), game.emit(nombre, valor), after(segundos, tarea).\n\nDeclara propiedades con // @props {\"velocidad\":2}. Aplica cambios y pulsa F5 para compilar.");break
        case "Acerca de Glados":info(k,"Glados 16 · C++ / Qt Quick 3D\n"+gpu);break
        default:if(group==="Herramientas")organize(k);else command(k)
        }
    }
    property var groups:[]
    function openGroup(anchor,key){
        let list=actions[key]
        if(key==="Ventana")groups=[["Paneles",list.slice(15)],["Escena",list.slice(0,6)],["Imagen y sistema",list.slice(6,15)]]
        else if(key==="Objeto")groups=library.categorias.map(g=>[g[0],g[1].filter(n=>templates.includes(n))])
        else if(key==="Herramientas")groups=[["Organizar",list.slice(0,5)],["Ajustar",list.slice(5,11)],["Crear",list.slice(11)]]
        else if(key==="Archivo")groups=[["Proyecto",list.slice(0,7)],["Recursos y salida",list.slice(7)]]
        else {show(anchor,list,k=>execute(key,k));return}
        grouped.x=Math.max(4,Math.min(anchor.mapToItem(win.contentItem,0,0).x,win.width-grouped.width-5))
        grouped.y=Math.min(anchor.mapToItem(win.contentItem,0,anchor.height).y,win.height-grouped.height-4)
        grouped.groupName=key;grouped.open()
    }
    function display(k){return k==="Rendimiento panel"?"Monitor de rendimiento":k==="Rendimiento"?"Optimización":k}
    component Rule:Rectangle {width:1;height:16;color:"#314056";anchors.verticalCenter:parent.verticalCenter}
    Rectangle{width:parent.width;height:27;color:"#0d1624"}
    Row {
        x:10;height:27;spacing:1;enabled:editing
        Glyph {name:"mark";ink:"#59e4c4";width:19;anchors.verticalCenter:parent.verticalCenter}
        Label {text:"GLADOS";font.bold:true;font.letterSpacing:1.6;font.pixelSize:11;leftPadding:5;rightPadding:12;anchors.verticalCenter:parent.verticalCenter}
        Rule{}
        Repeater {
            model:Object.keys(bar.actions)
            BarButton {required property string modelData;text:modelData;flat:true;height:27;onClicked:bar.openGroup(this,text)}
        }
    }
    Row {
        height:27;anchors.right:parent.right;anchors.rightMargin:10;spacing:9
        Label {visible:bar.width>1120;text:file?file.split("/").slice(-2,-1)[0]:"Sin guardar";elide:Text.ElideMiddle;width:150;horizontalAlignment:Text.AlignRight;anchors.verticalCenter:parent.verticalCenter;color:"#9db0c9"}
        BarButton {anchors.verticalCenter:parent.verticalCenter;symbol:"search";height:21;text:"Buscar                     Ctrl+K";enabled:editing;onClicked:bar.search()}
    }
    Row {
        x:7;y:31;spacing:2;enabled:editing
        Repeater {
            model:["hand","move","rotate","scale"]
            BarButton {required property int index;required property string modelData;symbol:modelData;flat:true;hint:["Mano","Mover","Rotar","Escalar"][index];lit:tool===index;onClicked:tool=index}
        }
        Rule{}
        BarButton{text:centered?"Centro":"Pivote";flat:true;onClicked:{centered=!centered;if(centered)frameObject();else focusPoint=Qt.vector3d(0,0,0)}}
        BarButton{text:globalAxes?"Global":"Local";flat:true;onClicked:globalAxes=!globalAxes}
        BarButton{symbol:"snap";flat:true;hint:"Imán";lit:snap;onClicked:snap=!snap}
        Rule{}
        BarButton{symbol:"undo";flat:true;hint:"Deshacer · Ctrl+Z";onClicked:undo()}
        BarButton{symbol:"redo";flat:true;hint:"Rehacer · Ctrl+Y";onClicked:undo(true)}
    }
    Row {
        y:31;anchors.horizontalCenter:parent.horizontalCenter;spacing:3
        BarButton{symbol:playing?"stop":"play";primary:true;hint:"Jugar / detener · F5";implicitWidth:39;onClicked:run()}
        BarButton{symbol:"pause";hint:"Pausa";lit:paused;enabled:playing;onClicked:{paused=!paused;arena.forceActiveFocus()}}
        BarButton{symbol:"step";hint:"Avanzar un fotograma";enabled:playing;onClicked:{paused=false;updateGame(1/60);paused=true}}
    }
    Row {
        anchors.right:parent.right;anchors.rightMargin:7;y:31;spacing:3;enabled:editing
        Repeater {
            model:["Proyectos","Importar Blender","Guardar","Capas","Disposición"]
            BarButton {
                required property int index;required property string modelData
                text:bar.width<1190&&index!==2?"":modelData;symbol:["folder","upload","save","layers","layout"][index];hint:modelData;flat:index!==2
                onClicked:{
                    if(modelData==="Disposición")bar.workspaceMenu(this)
                    else if(modelData==="Capas"){
                        let names=Array.from(new Set(["Default","Entorno","Jugabilidad","Luces","Efectos"].concat(items.map(o=>o.capa||"Default"))))
                        bar.show(this,names.map(n=>(layers.includes(n)?"□  ":"✓  ")+n),(_,i)=>layers=layers.includes(names[i])?layers.filter(n=>n!==names[i]):layers.concat([names[i]]))
                    }else bar.execute("Archivo",modelData)
                }
            }
        }
    }
    component Panel:Rectangle {color:"#182538";border.color:"#354860";radius:6}
    component Option:ItemDelegate {
        required property string modelData
        height:24;padding:6;hoverEnabled:true
        background:Rectangle{color:parent.hovered?"#244454":"transparent";radius:3}
        contentItem:Label{text:bar.display(parent.modelData);verticalAlignment:Text.AlignVCenter;color:parent.hovered?"#70eed2":"#d5e0ef"}
    }
    Popup {
        id:grouped;parent:win.contentItem;padding:8;background:Panel{}
        property string groupName
        contentItem:Row {
            spacing:7
            Repeater {
                model:bar.groups
                delegate:Column {
                    required property var modelData
                    width:grouped.groupName==="Archivo"?186:166
                    Label{text:modelData[0].toUpperCase();font.pixelSize:10;font.bold:true;font.letterSpacing:1;color:"#62dfc4";padding:6;height:26}
                    Repeater {
                        model:parent.modelData[1]
                        Option{width:parent.width;onClicked:{grouped.close();bar.execute(grouped.groupName,modelData)}}
                    }
                }
            }
        }
    }
    Popup {
        id:menu;parent:win.contentItem;width:205;height:Math.min(win.height-100,bar.entries.length*24+10);padding:5;background:Panel{}
        onOpened:contentItem.positionViewAtBeginning()
        contentItem:ListView {
            clip:true;model:bar.entries
            ScrollBar.vertical:ScrollBar{}
            delegate:Option {
                required property int index;width:ListView.view.width
                onClicked:{menu.close();bar.chosen(modelData,index)}
            }
        }
    }
    Dialog {
        id:helpDialog;parent:win.contentItem;anchors.centerIn:parent;modal:true;width:475;standardButtons:Dialog.Close
        Label{id:helpText;width:parent.width;wrapMode:Text.Wrap;lineHeight:1.55}
    }
    Dialog {
        id:projectsDialog;parent:win.contentItem;anchors.centerIn:parent;modal:true;width:550;height:410;title:"Proyectos"
        ColumnLayout {
            anchors.fill:parent
            ListView {
                id:projectList;clip:true;Layout.fillHeight:true;Layout.fillWidth:true
                delegate:ItemDelegate {required property string modelData;width:ListView.view.width;text:modelData;onClicked:{projectsDialog.close();win.load(modelData)}}
            }
            BarButton{text:"Abrir desde otra carpeta…";onClicked:{projectsDialog.close();win.load("")}}
        }
    }
    Dialog {
        id:searchDialog;parent:win.contentItem;anchors.centerIn:parent;modal:true;width:480;height:410;title:"Buscar objetos y comandos"
        ColumnLayout {
            anchors.fill:parent
            Entry {id:query;Layout.fillWidth:true;placeholderText:"Escribe para buscar…"}
            ListView {
                Layout.fillWidth:true;Layout.fillHeight:true;clip:true
                model:{
                    let a=items.map((o,i)=>[o.nombre||"Objeto",i])
                    for(let group in bar.actions)for(let k of bar.actions[group])a.push([group+"  /  "+k,-1,group,k])
                    return a.filter(r=>r[0].toLowerCase().includes(query.text.toLowerCase()))
                }
                delegate:ItemDelegate {
                    required property var modelData;width:ListView.view.width;height:28;text:modelData[0]
                    onClicked:{searchDialog.close();if(modelData[1]>=0){selected=modelData[1];frameObject()}else bar.execute(modelData[2],modelData[3])}
                }
            }
        }
    }
}
