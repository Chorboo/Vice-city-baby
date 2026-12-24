import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Rectangle {
    id:bar
    color:"#383838"
    property var templates:["Jugador","Cámara","Suelo","Vacío","Cubo","Esfera","Cilindro","Cono","Cubo físico","Pelota","Muro","Plataforma","Escalera","Habitación","Torre de cajas","Luz puntual","Fuente de partículas","Cartel"]
    property var sections:["Jugador","Cámara","Entrada","Mundo","Físicas","Jugabilidad","Iluminación","Cielo","Niebla","Gráficos","Render","Rendimiento","Audio","Interfaz","Depuración"]
    property var actions:({
        "Archivo":["Nuevo proyecto","Nueva escena","Abrir proyecto…","Proyectos","Abrir carpeta","Guardar","Guardar como…","Importar archivos…","Importar Blender","Exportar juego Linux…","Captura"],
        "Editar":["Deshacer","Rehacer","Cortar","Copiar","Pegar","Duplicar","Borrar","Seleccionar todo","Deseleccionar","Teclado y mando","Preferencias"],
        "Objeto":templates,
        "Componente":["Añadir script","Acciones del objeto","Cuerpo dinámico","Colisión","Luz","Partículas","Mensaje","Animator"],
        "Herramientas":["Vista RTX","Agrupar","Desagrupar","Apoyar en el suelo","Ajustar a la rejilla","Alinear X","Alinear Y","Alinear Z","Distribuir X","Distribuir Y","Distribuir Z","Repetir en matriz","Repetir en círculo","Esparcir 10 copias","Color aleatorio","Guardar prefab","Guardar material"],
        "Ventana":sections.concat(["Proyecto","Consola","Rendimiento panel","Animator","Inspector","IA"]),
        "Render RTX":["Vista RTX","Iluminación","Gráficos","Render","Rendimiento"],
        "Ayuda":["Atajos de teclado","Guía de scripts","Acerca de Glados"]
    })
    property var layouts:["Predeterminada","Escena amplia","Inspector ancho","Proyecto grande","Solo escena"]
    property var entries:[]
    property var chosen
    function show(anchor,list,fn){
        let p=anchor.mapToItem(win.contentItem,0,anchor.height)
        entries=list;chosen=fn
        menu.x=Math.max(2,Math.min(p.x,win.width-menu.width-4));menu.y=p.y
        menu.open()
    }
    function create(anchor){show(anchor,templates,k=>make(k))}
    function make(k){
        if(["Escalera","Torre de cajas","Habitación"].includes(k)){
            let a=items.slice()
            for(let i=0;i<5;i++){
                let part=k==="Habitación"?[
                  [0,1.5,-5,10,3,.3],[-5,1.5,0,.3,3,10],[5,1.5,0,.3,3,10],[-3,1.5,5,4,3,.3],[3,1.5,5,4,3,.3]][i]:
                  k==="Escalera"?[i,(i+1)*.2,0,1,(i+1)*.4,3]:[0,.5+i,0,1,1,1]
                a.push({nombre:k+" "+(i+1),uid:motor.uid(),x:part[0],y:part[1],z:part[2],ancho:part[3],alto:part[4],fondo:part[5],
                    solido:true,dinamico:k==="Torre de cajas",rot:[0,0,0],forma:"caja"})
            }
            editCopy(a);selected=a.length-1
        }else add(k)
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
            if(dirty&&!motor.discard())return
            motor.clear();file="";selected=-1;project={version:3,objetos:[]};dirty=false;history=[];future=[];folder="";refresh();win.status="Proyecto vacío";page=0;break
        case "Nueva escena":selected=-1;editCopy([]);break
        case "Abrir proyecto…":win.load("");break
        case "Proyectos":projectList.model=motor.projects();projectsDialog.open();break
        case "Abrir carpeta":motor.reveal();break
        case "Guardar":save(false);break
        case "Guardar como…":save(true);break
        case "Importar archivos…":if(file||save(false)){motor.importFiles();folder="";refresh();win.bottom=0}break
        case "Importar Blender":importAsset(true);break
        case "Exportar juego Linux…":if(cameraObject)motor.exportGame(project,"");else win.status="Añade una cámara";break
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
        case "Añadir script":codePage("");break
        case "Acciones del objeto":if(obj){inputDialog.local=true;inputDialog.open()}break
        case "Cuerpo dinámico":setProp("dinamico",true);break
        case "Colisión":setProp("solido",true);break
        case "Luz":setProp("luz",3);break
        case "Partículas":setProp("particulas",{cantidad:200,vida:2,tamano:.1,velocidad:4,dispersion:.5,gravedad:-6,color:"#67baff"});break
        case "Mensaje":if(obj)setProp("mensaje",motor.input("Texto de interacción",obj.mensaje||""));break
        case "Vista RTX":graphics.open();break
        case "Apoyar en el suelo":organize("Suelo");break
        case "Ajustar a la rejilla":organize("Rejilla");break
        case "Color aleatorio":organize("Color");break
        case "Repetir en matriz":case "Repetir en círculo":case "Esparcir 10 copias":
            copyItems();paste(k.startsWith("Esparcir")?10:Math.min(200,Number(motor.input("Cantidad de copias","5"))),k.endsWith("círculo")?"circulo":k.startsWith("Esparcir")?"azar":"");break
        case "Guardar prefab":case "Guardar material":
            if(obj&&(file||save(false))){
                let n=motor.input("Nombre del recurso",obj.nombre)
                if(n&&motor.store(folder+n+".json",JSON.stringify(k==="Guardar prefab"?{prefab:obj}:{material:{color:obj.color,metalico:obj.metalico,rugosidad:obj.rugosidad}}),false,false))refresh()
            }break
        case "Atajos de teclado":info(k,"Ctrl+O   Abrir    ·    Ctrl+S   Guardar\nCtrl+Z / Y   Deshacer / Rehacer\nCtrl+D   Duplicar    ·    Ctrl+G   Agrupar\nCtrl+K   Buscar    ·    F5   Jugar / detener\nEsc   Pausa    ·    Ctrl+clic   Selección múltiple\nRatón derecho   Orbitar    ·    Central   Desplazar\nRueda   Zoom    ·    Doble clic   Encuadrar");break
        case "Guía de scripts":info(k,"Selecciona un objeto y abre Código. Pulsa Aplicar código antes de jugar.\n\nif (api.accion('usar')) objeto.rot[1] += dt;\n\nAcciones: api.accion, api.pulsada, api.soltada.\nVariables: objeto, personaje.position, dt.");break
        case "Acerca de Glados":info(k,"Glados 16 · C++ / Qt Quick 3D\n"+gpu);break
        default:if(group==="Herramientas")organize(k);else command(k)
        }
    }
    Row {
        x:4;spacing:0
        Repeater {
            model:Object.keys(bar.actions)
            BarButton {
                required property string modelData
                text:modelData;flat:true;enabled:editing
                onClicked:bar.show(this,bar.actions[text],k=>bar.execute(modelData,k))
            }
        }
    }
    Rectangle {y:23;width:parent.width;height:1;color:"#242424"}
    Row {
        x:6;y:29;spacing:1;enabled:editing
        Repeater {
            model:["✋","✥","⟳","↗"]
            BarButton {required property int index;required property string modelData;text:modelData;hint:["Mano","Mover","Rotar","Escalar"][index];lit:tool===index;implicitWidth:30;font.pixelSize:15;onClicked:tool=index}
        }
        Item{width:12;height:1}
        BarButton{text:centered?"Centro":"Pivote";onClicked:{centered=!centered;if(centered)frameObject();else focusPoint=Qt.vector3d(0,0,0)}}
        BarButton{text:globalAxes?"Global":"Local";onClicked:globalAxes=!globalAxes}
        BarButton{text:"Imán";lit:snap;onClicked:snap=!snap}
    }
    Row {
        y:29;x:Math.max(318,bar.width*.425-width/2);spacing:1
        BarButton{text:playing?"■":"▷";lit:playing;hint:"Jugar / detener · F5";implicitWidth:32;onClicked:run()}
        BarButton{text:"Ⅱ";lit:paused;enabled:playing;implicitWidth:32;onClicked:{paused=!paused;arena.forceActiveFocus()}}
        BarButton{text:"▷|";hint:"Avanzar un fotograma";implicitWidth:32;enabled:playing;onClicked:{paused=false;updateGame(1/60);paused=true}}
    }
    Row {
        anchors.right:parent.right;anchors.rightMargin:7;y:29;spacing:5;enabled:editing
        Repeater {
            model:["Importar Blender","Proyectos","Guardar","Buscar (Ctrl+K)","Capas","Disposición"]
            BarButton {
                required property string modelData;text:modelData
                onClicked:{
                    if(text.startsWith("Buscar"))bar.search()
                    else if(text==="Disposición")bar.show(this,bar.layouts,(_,i)=>layoutIndex=i)
                    else if(text==="Capas"){
                        let names=Array.from(new Set(["Default","Entorno","Jugabilidad","Luces","Efectos"].concat(items.map(o=>o.capa||"Default"))))
                        bar.show(this,names.map(n=>(layers.includes(n)?"□  ":"✓  ")+n),(_,i)=>layers=layers.includes(names[i])?layers.filter(n=>n!==names[i]):layers.concat([names[i]]))
                    }else bar.execute("Archivo",text)
                }
            }
        }
    }
    Popup {
        id:menu;parent:win.contentItem;width:226;height:Math.min(win.height-100,bar.entries.length*26+8);padding:4
        contentItem:ListView {
            clip:true;model:bar.entries
            delegate:ItemDelegate {
                required property string modelData;required property int index
                width:ListView.view.width;height:26;text:modelData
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
            TextField {id:query;Layout.fillWidth:true;placeholderText:"Escribe para buscar…"}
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
