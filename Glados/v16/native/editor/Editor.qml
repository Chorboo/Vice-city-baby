import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick3D
import QtQuick3D.Helpers
import QtQuick3D.AssetUtils
import QtQuick3D.Particles3D
import QtMultimedia

ApplicationWindow {
    id: win
    width: 1498; height: 902; minimumWidth: 960; minimumHeight: 600
    visible: true; color: "#080f19"
    title: (dirty?"* ":"")+"Glados 16   /   "+(file||"Sin guardar")+"   ·   Vulkan"
    palette.window: "#151f30"; palette.windowText: "#dbe5f4"; palette.base: "#0d1624"
    palette.button: "#25354a"; palette.buttonText: "#ededed"; palette.text: "#eeeeee"
    palette.highlight: "#206557"; palette.highlightedText: "white"; palette.placeholderText: "#8497b1"
    font.family:"Adwaita Sans";font.pixelSize:12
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
    property var future: []
    property var clipboard: []
    property var extra: []
    property var selection: selected<0?[]:[selected].concat(extra.filter(i=>i!==selected&&i<items.length))
    property var folded: ({})
    property var layers: []
    property int tool: 1
    property int side: 0
    property int page: 0
    property int bottom: 0
    property int layoutIndex: 0
    property var sizes: [[214,320,186],[180,270,150],[220,460,240],[230,330,420],[0,0,0]][layoutIndex]
    property real leftSize:sizes[0]
    property real rightSize:sizes[1]
    property real dockSize:sizes[2]
    function layoutPreset(i){layoutIndex=i;leftSize=sizes[0];rightSize=sizes[1];dockSize=sizes[2];assets.collapsed=false}
    function restoreWorkspace(){
        let w=motor.workspace()
        if(w.length!==6)return
        layoutPreset(0)
        leftSize=Math.max(165,w[0]);rightSize=Math.max(250,w[1]);dockSize=Math.max(126,w[2])
        side=w[3];bottom=w[4];assets.collapsed=w[5]
    }
    property bool snap: false
    property bool globalAxes: true
    property bool centered: true
    property bool locked: false
    property bool showGrid: true
    property bool gizmos: true
    property bool collisions: false
    property bool colliderEdit: false
    function colData(o){
        return typeof o?.colision==="object"&&o.colision?o.colision:null
    }
    function collisionShape(o){
        let c=colData(o)
        if(c)return c.forma||(o?.modelo&&o.pieza===undefined?"malla":"caja")
        return o?.colision==="malla"?"malla":"caja"
    }
    function hasChildren(index){
        if(index<0||!items[index])return false
        const uid=items[index].uid
        return items.some(o=>o.padre===uid)
    }
    function collisionHas(o){
        if(!o||o.activo===false||o.tipo==="camara"||o.forma==="vacio")return false
        let c=colData(o)
        if(c)return c.activa!==false&&(c.solido??o.solido??true)&&!c.trigger
        return !!o.solido
    }
    property var partCache:({})
    function meshBox(name){
        if(!name||partCache[name])return partCache[name]||null
        let count=motor.part(name,-1).count
        if(!count||count>1500)return null
        let lo=[1e9,1e9,1e9],hi=[-1e9,-1e9,-1e9]
        for(let i=0;i<count;i++){
            let p=motor.part(name,i)
            for(let k=0;k<3;k++){lo[k]=Math.min(lo[k],p[k]);hi[k]=Math.max(hi[k],p[k])}
        }
        let box={w:hi[0]-lo[0],h:hi[1]-lo[1],d:hi[2]-lo[2],
                 cx:(hi[0]+lo[0])/2,cy:(hi[1]+lo[1])/2,cz:(hi[2]+lo[2])/2}
        partCache=Object.assign({},partCache,{[name]:box})
        return box
    }
    function colliderBox(o){
        let c=colData(o)||{}
        let has=c.ancho!==undefined||c.alto!==undefined||c.fondo!==undefined
        return {w:has?(c.ancho??o.ancho??1):(o.ancho??1),
                h:has?(c.alto??o.alto??1):(o.alto??1),
                d:has?(c.fondo??o.fondo??1):(o.fondo??1),
                x:c.pos?.[0]??0,y:c.pos?.[1]??0,z:c.pos?.[2]??0,
                rx:c.rot?.[0]??0,ry:c.rot?.[1]??0,rz:c.rot?.[2]??0}
    }
    function setCollider(k,v){
        if(!obj||playing)return
        collision(k,v)
        if(v===undefined&&!Object.keys(obj.colision||{}).length)setProp("colision",undefined)
    }
    property bool stats: false
    property bool lights: true
    property bool effects: true
    property bool sound: true
    property bool flat: false
    property int shade: 0
    property string folder: ""
    property var files: []
    property string scriptFile: ""
    property string scriptUid: ""
    property var scriptTarget:scriptUid?items.find(o=>o.uid===scriptUid):null
    property string originalCode:""
    property bool codeChanged:sourceText.text!==originalCode
    function clearEditor(){
        page=0;scriptFile="";scriptUid="";originalCode="";sourceText.text=""
        layers=[];folded={};locked=false;clipboard=[]
    }
    property string consoleText: ""
    property string section: "Mundo"
    property int revision: 0
    property int modelRevision:0
    property var colliderShapes:[]
    function collision(k,v){
        if(!obj||playing)return
        const current=Object.assign({},obj.colision||{})
        if(v===undefined){delete current[k];if(!Object.keys(current).length){setProp("colision",undefined);return}}
        else current[k]=v
        setProp("colision",current)
    }
    function collisionDimensions(w,h,d){collision("ancho",w);collision("alto",h);collision("fondo",d)}
    function collisionMode(){
        if(playing){collisions=!collisions;return}
        colliderEdit=!colliderEdit
        if(colliderEdit)status="Editor de colisiones: elige un volumen y modela sus cuadros"
    }
    function collisionRot(axis,degrees){
        let c=Object.assign({},obj?.colision||{})
        let r=(c.rot||[0,0,0]).slice();r[axis]=degrees*Math.PI/180;c.rot=r
        setProp("colision",c)
    }
    property var dragStart:null
    property string dragOriginal:""
    property bool dragChanged:false
    // Arrastrar una cara redimensiona manteniendo fija la cara opuesta,
    // igual que el BoxCollider de Unity. Mayús mueve el volumen completo.
    function setColliderDraft(c){
        if(!obj||playing)return
        let copy=items.slice()
        copy[selected]=Object.assign({},obj,{colision:c})
        project=Object.assign({},project,{objetos:copy})
        dragChanged=true
    }
    function finishCollisionDrag(){
        if(dragStart&&dragChanged){
            history.push(dragOriginal)
            if(history.length>30)history.shift()
            dirty=true
        }
        dragStart=null;dragChanged=false;dragOriginal=""
    }
    function collisionDrag(axis,delta,push,faceSign){
        if(!dragStart)return
        const baseSize=dragStart.size[axis]||1
        const basePos=dragStart.pos[axis]||0
        let c=Object.assign({},colData(obj)||{})
        let p=(c.pos||[0,0,0]).slice()
        if(push){
            p[axis]=basePos+delta;c.pos=p
            setColliderDraft(c)
        }
        else {
            c[["ancho","alto","fondo"][axis]]=Math.max(.01,baseSize+delta*2)
            p[axis]=basePos+delta;c.pos=p
            setColliderDraft(c)
        }
    }
    function collisionDragStart(){
        if(!obj)return
        let b=colliderBox(obj)
        dragStart={pos:[b.x,b.y,b.z],size:[b.w,b.h,b.d],y:dragHandle.y}
        dragOriginal=JSON.stringify(project);dragChanged=false
    }
    function collisionOffset(axis,value){
        let c=Object.assign({},obj?.colision||{})
        let p=(c.pos||[0,0,0]).slice();p[axis]=value;c.pos=p
        setProp("colision",c)
    }
    function collisionToggle(enabled){
        if(!obj)return
        if(enabled){
            collision("activa",true);setProp("solido",true)
        }else{
            let current=Object.assign({},colData(obj)||{},{activa:false,solido:false})
            setProp("colision",current)
        }
    }
    function refreshColliders(){
        colliderShapes=playing?motor.collisionState():[]
    }
    Connections {target:win;function onPlayingChanged(){refreshColliders()}}
    FrameAnimation {running:playing&&collisions;onTriggered:refreshColliders()}
    Connections {target:motor;function onModelReady(){win.modelRevision++}}
    property bool editing: !playing&&!soloJuego
    property var cameraObject: items.find(o=>o.tipo==="camara"&&o.activo!==false)
    property int cameraCount: items.filter(o=>o.tipo==="camara"&&o.activo!==false).length
    property var playerObject: items.find(o=>o.tipo==="jugador")
    onStatusChanged: consoleText=(consoleText+"\n"+new Date().toLocaleTimeString()+"   "+status).slice(-20000)
    onSelectedChanged:{extra=[];if(selected>=0)side=0}
    onPlayingChanged:if(playing)page=1;else page=0
    function select(i,ctrl){
        if(locked)return
        let keep=selection.slice()
        if(ctrl&&keep.includes(i)){keep=keep.filter(n=>n!==i);selected=keep.shift()??-1;extra=keep}
        else{selected=i;extra=ctrl?keep:[]}
    }
    function refresh(){files=motor.list(folder);revision++}
    function editCopy(list){
        remember();project=Object.assign({},project,{objetos:list})
    }
    function copyItems(){
        clipboard=selection.map(i=>items[i]).filter(o=>!["jugador","camara"].includes(o.tipo))
    }
    function paste(count,kind){
        if(!clipboard.length||!editing)return
        let a=items.slice()
        for(let k=1;k<=count;k++){
            let ids={}
            for(let o of clipboard)ids[o.uid]=motor.uid()
            for(let o of clipboard){
                let angle=2*Math.PI*k/count
                let x=kind==="circulo"?4*Math.cos(angle):kind==="azar"?Math.random()*12-6:k*(o.ancho||1)
                let z=kind==="circulo"?4*Math.sin(angle):kind==="azar"?Math.random()*12-6:0
                a.push(Object.assign({},o,{uid:ids[o.uid],padre:ids[o.padre]||o.padre||"",x:o.x+x,z:o.z+z,nombre:o.nombre+" copia"}))
            }
        }
        editCopy(a);selected=a.length-1
    }
    function organize(action){
        if(!obj||!editing)return
        let a=items.slice(),s=selection.slice(),key=action.slice(-1).toLowerCase()
        if(action==="Box Collider a hijos"){
            let roots=new Set(selection.map(i=>items[i]?.uid).filter(Boolean))
            let changed=0
            // El padre lógico no debe tener collider: una caja envolvente
            // bloquearía todo el interior del modelo/grupo.
            for(let i of selection){
                if(!a[i]||!hasChildren(i))continue
                let parent=Object.assign({},a[i])
                let parentCol=(parent.colision&&typeof parent.colision==="object")?Object.assign({},parent.colision):{}
                parentCol.activa=false;parentCol.solido=false
                parent.colision=parentCol;parent.solido=false
                a[i]=parent
            }
            for(let i=0;i<a.length;i++){
                let o=Object.assign({},a[i])
                let p=a[i].padre, hit=false, guard=0
                while(p&&guard++<64){
                    if(roots.has(p)){hit=true;break}
                    let parentObj=a.find(o=>o.uid===p); p=parentObj?.padre||""
                }
                if(!hit||o.forma==="vacio"||o.tipo==="camara"||o.tipo==="jugador")continue
                let col=(o.colision&&typeof o.colision==="object")?Object.assign({},o.colision):{}
                col.activa=true; col.solido=true; col.forma="caja"
                if(col.ancho===undefined)col.ancho=o.ancho??1
                if(col.alto===undefined)col.alto=o.alto??1
                if(col.fondo===undefined)col.fondo=o.fondo??1
                o.colision=col; o.solido=true
                a[i]=o; changed++
            }
            if(!changed){status="Ese grupo no tiene hijos";return}
            editCopy(a);colliderEdit=true
            status="Box collider aplicado a "+changed+" objetos"
            return
        }
        let parent=motor.uid()
        if(action==="Agrupar")a.push({uid:parent,nombre:"Grupo",forma:"vacio",x:obj.x,y:obj.y,z:obj.z,solido:false})
        if(action.startsWith("Distribuir"))s.sort((i,j)=>a[i][key]-a[j][key])
        for(let n=0;n<s.length;n++){
            let i=s[n],o=Object.assign({},a[i])
            if(action==="Agrupar")o.padre=parent
            else if(action==="Desagrupar")o.padre=""
            else if(action==="Suelo")o.y=o.alto/2
            else if(action==="Rejilla")for(let k of ["x","y","z"])o[k]=Math.round(o[k])
            else if(action==="Color")o.color="#"+Math.floor(Math.random()*16777216).toString(16).padStart(6,"0")
            else if(action.startsWith("Alinear"))o[key]=obj[key]
            else if(s.length>1)o[key]=a[s[0]][key]+(a[s[s.length-1]][key]-a[s[0]][key])*n/(s.length-1)
            a[i]=o
        }
        editCopy(a)
    }
    function importAsset(split){
        if(!file&&!save(false))return
        let name=motor.importModel()
        if(!name)return
        if(split)splitAsset(name)
        else add("Modelo",name)
        folder="modelos/";bottom=0;refresh()
    }
    function splitAsset(name){
        if(motor.character(name)){
            add(name.split("/").pop(),name)
            status="Personaje pesado: se mantiene el esqueleto en una sola pieza"
            return
        }
        let n=motor.part(name,-1).count
        if(!n){status="Modelo sin piezas compatibles";return}
        let a=items.slice(),uid=motor.uid()
        a.push({uid:uid,nombre:name.split("/").pop(),forma:"vacio",solido:false,x:0,y:0,z:0})
        for(let i=0;i<n;i++){
            let p=motor.part(name,i)
            a.push({uid:motor.uid(),nombre:p.nombre||"Pieza "+i,padre:uid,modelo:name,pieza:i,forma:"caja",x:p.x,y:p.y,z:p.z,
                ancho:p.ancho,alto:p.alto,fondo:p.fondo,rot:[0,0,0],solido:true,visible:true,activo:true,colision:"malla"})
        }
        editCopy(a);selected=a.length-n-1;status=n+" piezas importadas"
    }
    function codePage(name){
        if(codeChanged){page=2;status="Aplica o descarta los cambios del código abierto";return}
        if(!name&&!obj){status="Selecciona un objeto o abre un script del proyecto";return}
        scriptUid=name?"":obj.uid;scriptFile=name||"";originalCode=name?motor.text(name):(obj.codigoNativo||"");sourceText.text=originalCode;page=2
    }
    function applyCode(){
        if(scriptFile){if(!motor.store(scriptFile,sourceText.text,false,true)){status="No se pudo guardar el archivo";return false}}
        else {
            if(!scriptTarget){status="El objeto original ya no existe";return false}
            let a=items.slice()
            a[items.findIndex(o=>o.uid===scriptUid)]=Object.assign({},scriptTarget,{codigoNativo:sourceText.text})
            editCopy(a)
        }
        originalCode=sourceText.text;status=scriptFile?"Código guardado":"Código aplicado al objeto";return true
    }
    function capture(){
        let path=motor.capture()
        if(path)view.grabToImage(result=>status=result.saveToFile(path)?"Captura guardada: "+path:"No se pudo guardar la captura")
    }
    function command(name){
        if(layoutIndex===4)layoutPreset(0)
        if(name==="Proyecto"||name==="Consola"||name==="Rendimiento panel"||name==="Animator"){
            assets.collapsed=false;bottom=["Proyecto","Consola","Rendimiento panel","Animator"].indexOf(name)
        }else if(name==="Entrada"){inputDialog.local=false;inputDialog.open()}
        else if(name==="Gráficos"||name==="Render RTX")graphics.open()
        else if(name==="Inspector"||name==="IA")side=name==="IA"?2:0
        else {side=1;section=name}
    }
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
    property var animated: []
    property real playTime:0
    property var interactive:[]
    property var actors:[]
    property int controlled:-1
    property var checkpoint
    property real health:100
    property int score:0
    property real boost:0
    property string message: ""
    Connections { target: motor; function onNotice(text){win.status=text;console.log(text)} }
    onClosing: close => { if((dirty||codeChanged) && !prueba && !motor.discard())close.accepted=false }
    onActiveChanged: if(!active){ keys={}; if(playing&&!prueba)paused=true }
    function remember(){
        future=[]
        history.push(JSON.stringify(project))
        if(history.length>30)history.shift()
        dirty=true
    }
    function undo(redo){
        let from=redo?future:history,to=redo?history:future
        if(!playing&&from.length){to.push(JSON.stringify(project));selected=-1;project=JSON.parse(from.pop());dirty=true}
    }
    function setProp(k,v){
        if(!obj || playing || obj[k]===v)return
        remember()
        const copy=items.slice()
        copy[selected]=Object.assign({},obj,{[k]:v})
        if(["x","y","z"].includes(k)){
            let parents=new Set([obj.uid])
            for(let n=0;n<items.length;n++){
                let added=false
                for(let i=0;i<items.length;i++)if(items[i].padre&&parents.has(items[i].padre)&&!parents.has(items[i].uid)){
                    parents.add(items[i].uid);added=true
                    copy[i]=Object.assign({},items[i],{[k]:items[i][k]+v-obj[k]})
                }
                if(!added)break
            }
        }
        if(k==="tipo"&&v==="jugador")for(let i=0;i<copy.length;i++)if(i!==selected&&copy[i].tipo==="jugador")
            copy[i]=Object.assign({},copy[i],{tipo:""})
        project=Object.assign({},project,{objetos:copy})
    }
    function setting(k,v){
        if(!soloJuego)remember()
        project=Object.assign({},project,{[k]:v})
        adaptive=1
    }
    function add(kind,model){
        const actor=kind==="Enemigo"||kind==="NPC"
        const type=({"Jugador":"jugador","Cámara":"camara","Suelo":"suelo"})[kind]||(actor?kind.toLowerCase():"")
        if((type==="jugador"||type==="camara")&&items.some(o=>o.tipo===type)){status="Ya existe "+kind;return}
        const floor=type==="suelo",person=type==="jugador"||actor,cam=type==="camara"
        const v={uid:motor.uid(),nombre:kind,tipo:type,forma:({"Esfera":"esfera","Cilindro":"cilindro","Cono":"cono"})[kind]||"caja",
            x:0,y:floor?-.1:person?1:cam?4:.5,z:cam?8:0,ancho:floor?25:person?.7:1,alto:floor?.2:person?2:1,fondo:floor?25:person?.7:1,
            rot:[0,0,0],color:floor?"#596372":person?"#ef9754":cam?"#78d8ba":"#739ad6",
            activo:true,visible:true,solido:!person&&!cam&&!model,dinamico:false,modelo:model||"",pieza:-1,props:{}}
        const presets={"Vacío":{forma:"vacio",solido:false},"Luz puntual":{luz:3,y:3,colorLuz:"#ffdfaa",forma:"vacio",solido:false},
            "Fuente de partículas":{forma:"vacio",solido:false,particulas:{cantidad:300,tamano:.12,color:"#66bbff",vida:1.5,velocidad:5,dispersion:.6,gravedad:-6}},
            "Pelota":{forma:"esfera",dinamico:true,y:4,rebote:.85},"Cubo físico":{dinamico:true,y:3},
            "Plataforma":{ancho:6,alto:.4,fondo:6},"Muro":{ancho:6,alto:3,fondo:.4,y:1.5},
            "Cartel":{mensaje:"Bienvenido",ancho:2,fondo:.2,y:1.4}}
        if(actor){v.tipo=type;v.comportamiento=kind==="Enemigo"?"enemigo":"ninguno"}
        insert(Object.assign(v,presets[kind]||{}))
        if(actor)status=kind+" creado · selecciónalo y pulsa Asignar modelo"
    }
    function assignModel(){
        if(!obj||!editing)return
        let source=motor.pickModel(file)
        if(!source)return
        if(!file&&!save(false))return
        let name=motor.importCharacterModel(source)
        if(name){setProp("modelo",name);status="Modelo asignado a "+(obj.nombre||"Personaje")}
    }
    function insert(v){
        remember();project=Object.assign({},project,{objetos:items.concat([v])});selected=items.length-1
    }
    function remove(){
        if(!obj||playing)return
        remember();let gone=new Set(selection),a=items.filter((o,i)=>!gone.has(i)); selected=-1
        project=Object.assign({},project,{objetos:a})
    }
    function load(f){
        if((dirty||codeChanged)&&!motor.discard())return
        const data=motor.open(f)
        if(!data.objetos){if(soloJuego)Qt.exit(3);return}
        clearEditor();selected=-1;file=motor.path();project=data;history=[];future=[];dirty=false;folder="";refresh()
        if(!soloJuego){
            let first=items.find(o=>o.modelo&&o.pieza>=0)
            if(first&&!colliderEdit){
                let group=items.filter(o=>o.modelo===first.modelo)
                let min=Math.min(...group.map(o=>o.y-o.alto/2))
                let tops=group.map(o=>o.y+o.alto/2).sort((a,b)=>a-b)
                let max=tops[group.length>50?Math.floor(group.length*.93):group.length-1]
                let center=items.find(o=>o.uid===first.padre)||first
                focusPoint=Qt.vector3d(center.x+(max-min)*.17,(min+max)*.5,center.z)
                distance=Math.max(6,(max-min)*1.22);pitch=-16;yaw=31
            }
        }
        status="Abierto · "+file
    }
    function save(as){
        if(playing)return false
        if(codeChanged&&!applyCode())return false
        if(!motor.save(project,as))return false
        dirty=false;file=motor.path();refresh();status="Guardado · "+file;return true
    }
    function run(){
        if(playing){
            motor.stop();playing=false;paused=false;keys={};previous={};message=""
            yaw=beforePlay[0];pitch=beforePlay[1];distance=beforePlay[2];focusPoint=beforePlay[3]
            for(let i=0;i<items.length;i++)nodes.objectAt(i).reset()
            status="Simulación detenida";return true
        }
        if(codeChanged&&!applyCode())return false
        if(!motor.ready(project))return false
        player=items.findIndex(o=>o.tipo==="jugador"&&o.activo!==false)
        cameraIndex=cameraCount?items.findIndex(o=>o.tipo==="camara"&&o.activo!==false):-1
        if(cameraIndex<0){status="Añade una cámara antes de jugar";return false}
        if(!motor.begin(project))return false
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
        actors=items.map((o,i)=>({index:i,type:o.tipo||""})).filter(a=>["jugador","enemigo","npc"].includes(a.type))
        controlled=Math.max(0,actors.findIndex(a=>a.type==="jugador"))
        playTime=0;animated=[]
        health=project.jugador?.vida??100;score=0;boost=0;checkpoint=items[player]
        interactive=[]
        items.forEach((o,i)=>{
            if(o.activo!==false&&((o.comportamiento&&o.comportamiento!=="ninguno")||o.vaivenX||o.vaivenY||o.vaivenZ||o.audio?.alTocar))
                interactive.push({index:i,near:false})
        })
        items.forEach((o,i)=>{let c=o.anims?.find(t=>t.inicio==="jugar"&&t.claves?.length);if(c)animated.push([i,c])})
        playing=true;paused=false;keys={};previous={};arena.forceActiveFocus()
        switchActor(controlled);return true
    }
    function switchActor(n){
        if(!playing||!actors.length)return
        controlled=((n%actors.length)+actors.length)%actors.length
        player=actors[controlled].index
        const o=items[player],node=nodes.objectAt(player)
        motor.setPlayer(o)
        if(node){
            focusPoint=node.position.times(.01)
            yaw=node.eulerRotation.y;pitch=Math.max(-85,Math.min(85,node.eulerRotation.x))
        }
        status="Controlando: "+(o.nombre||"Personaje")
    }
    function code(k){
        if(k===Qt.Key_Space)return "Space"
        if(k===Qt.Key_Shift)return "ShiftLeft"
        if(k>=Qt.Key_A&&k<=Qt.Key_Z)return "Key"+String.fromCharCode(k)
        if(k>=Qt.Key_0&&k<=Qt.Key_9)return "Digit"+String.fromCharCode(k)
        return ({[Qt.Key_Up]:"ArrowUp",[Qt.Key_Down]:"ArrowDown",[Qt.Key_Left]:"ArrowLeft",[Qt.Key_Right]:"ArrowRight"})[k]||""
    }
    function behaviors(dt){
        if(!interactive.length)return
        for(let state of interactive){
            const i=state.index,o=items[i],n=nodes.objectAt(i),c=o.comportamiento
            if(!n||!n.visible)continue
            let pos=n.position.times(.01),delta=focusPoint.minus(pos)
            let near=player>=0&&Math.abs(delta.x)<o.ancho/2+.5&&Math.abs(delta.z)<o.fondo/2+.5&&Math.abs(delta.y)<o.alto/2+1.1
            const enter=near&&!state.near
            state.near=near
            if(enter&&o.audio?.alTocar)n.syncAudio(true)
            if(c==="girar"||c==="moneda")n.eulerRotation.y+=dt*(o.velocidad||2)*57.29578
            if(c==="moneda"&&near){n.visible=false;score+=o.puntos||1}
            if(c==="curacion"&&near){n.visible=false;health=Math.min(project.jugador?.vida??100,health+(o.dano||30))}
            if((c==="peligro"||(c==="enemigo"&&o.tipo!=="enemigo"))&&near)health-=dt*(o.dano||30)
            if(c==="enemigo"&&o.tipo==="enemigo"&&actors.length>1){
                let target=actors[(controlled+1)%actors.length],t=items[target.index]
                delta=Qt.vector3d(t.x,t.y,t.z).minus(pos);delta.y=0
                if(delta.length()>.8&&delta.length()<(o.alcance||12)){
                    n.position=n.position.plus(delta.normalized().times(dt*100*(o.velocidad||2)))
                    if(o.modelo)n.eulerRotation.y=Math.atan2(-delta.x,-delta.z)*57.29578
                    if(o.solido&&!o.dinamico)motor.moveCollider(i,n.position.times(.01))
                }
                if(delta.length()<1.1&&near)health-=dt*(o.dano||30)
            }
            if(c==="trampolin"&&enter)motor.jump(o.fuerza||13)
            if(c==="acelerador"&&near)boost=playTime+1
            if(c==="checkpoint"&&enter)checkpoint={x:o.x,y:o.y+o.alto/2+1,z:o.z}
            if(c==="portal"&&enter)motor.respawn({x:0,y:9,z:0})
            if(c==="teletransporte"&&enter){
                let target=items.find(t=>t.nombre===o.destino)
                if(target)motor.respawn({x:target.x,y:target.y+target.alto/2+1.2,z:target.z})
            }
            if(c==="meta"&&enter){message="Meta alcanzada · "+score+" puntos";paused=true}
            if(c==="puerta"&&score>=(o.requisito??0))n.y=Math.min(100*(o.y+o.alto),n.y+dt*100*(o.velocidad||2))
            if(c==="flotar")n.y=100*(o.y+.5*Math.sin(playTime*(o.velocidad||2)))
            if(o.vaivenX||o.vaivenY||o.vaivenZ){
                let t=Math.sin(playTime*(o.ritmo||1))
                n.position=Qt.vector3d(o.x+t*(o.vaivenX||0),o.y+t*(o.vaivenY||0),o.z+t*(o.vaivenZ||0)).times(100)
            }
            if(o.solido&&!o.dinamico)motor.moveCollider(i,n.position.times(.01))
        }
    }
    function updateGame(dt){
        const pad=motor.gamepad()
        if(pad[13]&&!startHeld)paused=!paused
        startHeld=!!pad[13]
        if(paused)return
        dt*=Math.max(.01,Math.min(3,project.mundo?.escalaTiempo??1))
        playTime+=dt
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
        if(playTime<boost)s*=2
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
        for(let pair of animated){
            let c=pair[1],d=Math.max(.01,c.duracion)
            assets.sample(pair[0],c,c.modo==="una"?Math.min(playTime,d):c.modo==="vaiven"?d-Math.abs(playTime%(2*d)-d):playTime%d)
        }
        behaviors(dt)
        if((health<=0||focusPoint.y<(project.mundo?.caidaLimite??-20))&&player>=0){motor.respawn(checkpoint);health=project.jugador?.vida??100}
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
    component Tool: BarButton {}
    component Heading: Label {
        color:"#9aaec9";font.bold:true;font.pixelSize:11;font.letterSpacing:1.2
        topPadding:10;bottomPadding:5
    }
    Shortcut {sequence:"Ctrl+S";enabled:!playing;onActivated:save(false)}
    Shortcut {sequence:"Ctrl+O";enabled:!playing;onActivated:load("")}
    Shortcut {sequence:"Ctrl+Z";enabled:!playing;onActivated:undo()}
    Shortcut {sequence:"Ctrl+Y";enabled:editing;onActivated:undo(true)}
    Shortcut {sequence:"Ctrl+D";enabled:editing;onActivated:{copyItems();paste(1,"")}}
    Shortcut {sequence:"Ctrl+G";enabled:editing;onActivated:organize("Agrupar")}
    Shortcut {sequence:"Ctrl+K";enabled:editing;onActivated:toolbar.search()}
    Shortcut {sequence:"Delete";enabled:editing&&arena.activeFocus;onActivated:remove()}
    Shortcut {sequence:"Ctrl+C";enabled:editing&&arena.activeFocus;onActivated:copyItems()}
    Shortcut {sequence:"Ctrl+V";enabled:editing&&arena.activeFocus;onActivated:paste(1,"")}
    Shortcut {sequence:"Ctrl+X";enabled:editing&&arena.activeFocus;onActivated:toolbar.execute("Editar","Cortar")}
    Shortcut {sequence:"Ctrl+A";enabled:editing&&arena.activeFocus;onActivated:toolbar.execute("Editar","Seleccionar todo")}
    Shortcut {sequence:"F";enabled:editing&&arena.activeFocus;onActivated:frameObject()}
    Shortcut {sequence:"Tab";enabled:playing;onActivated:switchActor(controlled+1)}
    Shortcut {sequence:"Backtab";enabled:playing;onActivated:switchActor(controlled-1)}
    Shortcut {sequence:"F5";enabled:!soloJuego;onActivated:run()}
    Shortcut {sequence:"Esc";enabled:playing;onActivated:{message="";paused=!paused;keys={};arena.forceActiveFocus()}}
    ColumnLayout {
        anchors.fill:parent;spacing:1
        Toolbar {id:toolbar;visible:!soloJuego;Layout.fillWidth:true;Layout.preferredHeight:58}
        RowLayout {
            Layout.fillWidth:true;Layout.fillHeight:true;spacing:5
            ColumnLayout {
              Layout.fillWidth:true;Layout.fillHeight:true;spacing:4
              RowLayout {
                Layout.fillWidth:true;Layout.fillHeight:true;spacing:4
                Tree {
                    visible:editing&&sizes[0]>0;Layout.preferredWidth:Math.min(win.width*.32,leftSize);Layout.fillHeight:true
                    MouseArea {anchors.right:parent.right;width:4;height:parent.height;cursorShape:Qt.SplitHCursor
                        onPositionChanged:m=>{if(pressed)leftSize=Math.max(165,Math.min(win.width*.32,mapToItem(win.contentItem,m.x,0).x))}}
                }
                ColumnLayout {
                  Layout.fillWidth:true;Layout.fillHeight:true;spacing:0
                  Rectangle {
                    visible:editing;Layout.fillWidth:true;Layout.preferredHeight:29;color:"#101b2b";clip:true
                    Row {
                        id:pages
                        Repeater {
                            model:["Escena","Juego","Código"]
                            Tool {required property int index;required property string modelData;text:arena.width<350?"":modelData;hint:modelData;symbol:arena.width>580||arena.width<350?["cube","play","code"][index]:"";tab:true;lit:page===index
                                onClicked:if(index===2)codePage("");else if(index===1&&!cameraCount)status="Añade una cámara para previsualizar";else page=index}
                        }
                    }
                    Row {
                        id:sceneTools;anchors.right:parent.right;anchors.rightMargin:4;visible:page===0;spacing:2;y:3
                        property bool small:arena.width<715
                        property var modes:["Sombreado","Alambre","Color base","Normales","Metal","Rugosidad"]
                        property var names:["2D","Luces","Audio","Efectos","Rejilla","Gizmos","Colisiones","Estadísticas","Captura"]
                        property var toggles:[win.flat,lights,sound,win.effects,showGrid,gizmos,collisions||colliderEdit,stats,false]
                        function toggle(i){
                            switch(i){
                            case 0:win.flat=!win.flat;break
                            case 1:lights=!lights;break
                            case 2:sound=!sound;break
                            case 3:win.effects=!win.effects;break
                            case 4:showGrid=!showGrid;break
                            case 5:gizmos=!gizmos;break
                            case 6:collisionMode();break
                            case 7:stats=!stats;break
                            case 8:win.capture();break
                            }
                        }
                        Tool {text:arena.width>470?sceneTools.modes[shade]+"  ▾":"";symbol:"material";hint:"Sombreado";onClicked:toolbar.show(this,sceneTools.modes,(_,i)=>shade=i)}
                        Tool {text:"Vista  ▾";flat:true;onClicked:toolbar.views(this)}
                        Repeater {
                            model:sceneTools.small?0:9
                            Tool {required property int index;symbol:["","sun","audio","star","grid","move","cube","pulse","camera"][index];text:index===0?"2D":"";flat:true;lit:sceneTools.toggles[index];hint:sceneTools.names[index];onClicked:sceneTools.toggle(index)}
                        }
                        Tool {visible:sceneTools.small;symbol:"more";onClicked:toolbar.show(this,sceneTools.names.map((n,i)=>(sceneTools.toggles[i]?"✓  ":"")+n),(_,i)=>sceneTools.toggle(i))}
                    }
                  }
                  Rectangle {
                    visible:editing&&page===2;Layout.fillWidth:true;Layout.fillHeight:true;color:"#101b2b"
                    ColumnLayout{
                        anchors.fill:parent;anchors.margins:5
                        RowLayout {
                            Label {text:(scriptFile||scriptTarget?.nombre||"Código")+(codeChanged?" *":"");Layout.fillWidth:true;elide:Text.ElideRight}
                            Tool {text:"Descartar";visible:codeChanged;onClicked:sourceText.text=originalCode}
                            Tool {text:"Aplicar código";onClicked:applyCode()}
                            Tool {text:"Escena";onClicked:page=0}
                        }
                        ScrollView {Layout.fillWidth:true;Layout.fillHeight:true;TextArea {id:sourceText;font.family:"monospace";selectByMouse:true}}
                    }
                  }
            Item {
                id:arena;Layout.fillWidth:true;Layout.fillHeight:true;clip:true;focus:true
                visible:page!==2||playing
                Keys.onPressed:e=>{if(playing&&!e.isAutoRepeat&&code(e.key)){keys[code(e.key)]=true;e.accepted=true}}
                Keys.onReleased:e=>{if(!e.isAutoRepeat)keys[code(e.key)]=false}
                View3D {
                    id:view;anchors.fill:parent;camera:flat&&page===0?ortho:cam
                    explicitTextureWidth:Math.max(1,Math.round(width*Screen.devicePixelRatio*factor*(playing?adaptive:1)))
                    explicitTextureHeight:Math.max(1,Math.round(height*Screen.devicePixelRatio*factor*(playing?adaptive:1)))
                    environment:ExtendedSceneEnvironment {
                        glowEnabled:win.effects&&!colliderEdit&&!!project.efectos?.bloom
                        glowStrength:Math.min(2,(project.efectos?.fuerza??.25)*2.8)
                        glowBlendMode:ExtendedSceneEnvironment.Additive
                        glowLevel:31;glowIntensity:.28
                        exposure:project.vista?.exposicion??1
                        fxaaEnabled:win.effects&&!!project.efectos?.fxaa
                        vignetteEnabled:win.effects&&!!project.efectos?.vineta
                        ssrEnabled:win.effects&&!!project.efectos?.ssr
                        ssgiEnabled:win.effects&&!!project.efectos?.ssgi
                        depthOfFieldEnabled:win.effects&&!!project.efectos?.dof
                        depthOfFieldFocusDistance:(project.efectos?.dofFoco??18)*100
                        colorAdjustmentsEnabled:win.effects
                        adjustmentContrast:project.efectos?.contraste??1
                        adjustmentSaturation:project.efectos?.saturacion??1
                        fog:Fog {
                            enabled:win.effects&&(project.vista?.niebla||0)>0
                            density:project.vista?.niebla||0;color:project.vista?.nieblaColor||"#596575"
                            depthEnabled:true;depthNear:(project.vista?.nieblaCerca??10)*100;depthFar:(project.vista?.nieblaLejos??120)*100
                        }
                        debugSettings:DebugSettings {
                            wireframeEnabled:shade===1&&page===0
                            materialOverride:page!==0?DebugSettings.None:[DebugSettings.None,DebugSettings.None,DebugSettings.BaseColor,DebugSettings.Normals,DebugSettings.Metalness,DebugSettings.Roughness][shade]
                        }
                        backgroundMode:SceneEnvironment.Color
                        clearColor:project.vista?.fondo||"#232b39"
                        antialiasingMode:quality===0||quality===3?SceneEnvironment.NoAA:SceneEnvironment.MSAA
                        antialiasingQuality:quality===1?SceneEnvironment.Medium:SceneEnvironment.High
                        temporalAAEnabled:quality===3
                        temporalAAMode:SceneEnvironment.TAAMotionVector
                        tonemapMode:SceneEnvironment.TonemapModeAces
                        aoStrength:win.effects&&quality>=2?28:0;aoDistance:200;aoDither:true
                    }
                    Model {
                        visible:editing&&page===0&&showGrid;castsShadows:false;receivesShadows:false
                        position:Qt.vector3d(Math.round(focusPoint.x)*100,0,Math.round(focusPoint.z)*100)
                        eulerRotation.x:-90
                        geometry:GridGeometry {horizontalLines:151;verticalLines:151;horizontalStep:100;verticalStep:100}
                        materials:DefaultMaterial {lighting:DefaultMaterial.NoLighting;diffuseColor:"#a5a5a5";opacity:.32}
                    }
                    Node {
                        property bool preview:page===1&&!playing&&cameraCount>0
                        position:preview?Qt.vector3d(cameraObject.x,cameraObject.y,cameraObject.z).times(100):focusPoint.times(100)
                        eulerRotation:preview?Qt.vector3d((cameraObject.rot?.[0]||0)*57.29578,(cameraObject.rot?.[1]||0)*57.29578,0):Qt.vector3d(pitch,yaw,0)
                        OrthographicCamera {id:ortho;z:distance*100;horizontalMagnification:6/distance;verticalMagnification:6/distance;clipFar:500000}
                        PerspectiveCamera {
                            id:cam;z:parent.preview?0:distance*100;clipNear:5;clipFar:Math.max(10000,(project.vista?.far||1000)*100)
                            fieldOfView:project.fov||60;frustumCullingEnabled:true
                        }
                    }
                    DirectionalLight {
                        eulerRotation:Qt.vector3d(-48,-34,0);brightness:lights?(project.solNativo??1.5):0;ambientColor:lights?"#656c7a":"white"
                        castsShadow:quality>0&&project.vista?.sombras!==false;shadowMapFar:12000
                        shadowMapQuality:quality>1?Light.ShadowMapQualityHigh:Light.ShadowMapQualityMedium
                    }
                    Node {id:meshRoot}
                    Repeater3D {
                        id:nodes;model:items.length
                        delegate:Node {
                            id:entity;required property int index
                            property var spec:items[index]||({})
                            property bool split:!!spec.modelo&&spec.pieza>=0
                            property bool custom:!spec.modelo&&!!spec.forma&&!["caja","cilindro","cono","esfera","vacio"].includes(spec.forma)
                            property var part:split?motor.mesh(spec.modelo,spec.pieza,meshRoot):custom?motor.mesh(":/forms/"+spec.forma,0,meshRoot):null
                            property bool layerOff:editing&&win.layers.includes(spec.capa||"Default")
                            property bool layerOn:!layerOff
                            onLayerOffChanged:reset()
                            property int objectIndex:index
                            property bool marker:spec.tipo==="camara"
                            function turn(r){eulerRotation=Qt.vector3d(r[0]*57.29578,r[1]*57.29578,r[2]*57.29578)}
                            function reset(){
                                position=Qt.vector3d((spec.x||0)*100,(spec.y||0)*100,(spec.z||0)*100)
                                turn(spec.rot||[0,0,0])
                                scale=Qt.vector3d(1,1,1)
                                visible=spec.activo!==false&&spec.visible!==false&&!spec.oculto&&!layerOff
                            }
                            onSpecChanged:reset()
                            Component.onCompleted:reset()
                            Model {
                                motionVectorEnabled:quality===3
                                // Modelar colisión no oculta el objeto: el collider se
                                // edita superpuesto, como en Unity.
                                visible:(!entity.spec.modelo||entity.split)&&(!entity.marker||page===0&&gizmos)&&entity.spec.forma!=="vacio"
                                pickable:!playing
                                source:entity.split||entity.custom?"":({"esfera":"#Sphere","cilindro":"#Cylinder","cono":"#Cone"})[entity.spec.forma]||"#Cube"
                                geometry:entity.part?.geometry||null
                                scale:entity.marker?Qt.vector3d(.45,.32,.6):Qt.vector3d(entity.spec.ancho||1,entity.spec.alto||1,entity.spec.fondo||1).times(entity.split||entity.custom?100:1)
                                materials:PrincipledMaterial {
                                    baseColor:entity.spec.colorNativo||entity.part?.color||entity.spec.color||"#829adc"
                                    cullMode:Material.NoCulling
                                    baseColorMap:image.source.toString()?image:null
                                    property Texture image:Texture {source:entity.spec.imagenNativa?motor.url(entity.spec.imagenNativa):(entity.part?.texture||"")}
                                    metalness:entity.spec.metalico||0;roughness:entity.spec.rugosidad??.65
                                    emissiveFactor:(entity.part?.emissive||Qt.vector3d(0,0,0)).plus(editing&&selection.includes(entity.index)?Qt.vector3d(.08,.15,.25):Qt.vector3d(0,0,0))
                                }
                            }
                            Loader3D {
                                active:entity.spec.luz>0&&lights
                                sourceComponent:Component {PointLight{brightness:entity.spec.luz;color:entity.spec.colorLuz||"#ffdfaa"}}
                            }
                            Loader3D {
                                active:!!entity.spec.rotulo
                                sourceComponent:Component {
                                    Node{
                                        y:(entity.spec.rotulo.altura||1)*100
                                        Text{text:entity.spec.rotulo.texto;color:entity.spec.rotulo.color||"white";font.pixelSize:32;x:-width/2}
                                    }
                                }
                            }
                            Loader3D {
                                active:!!entity.spec.particulas&&win.effects
                                sourceComponent:Component {
                                    ParticleSystem3D {
                                        property var p:entity.spec.particulas
                                        paused:win.paused
                                        SpriteParticle3D{id:sparks;maxAmount:Math.min(3000,p.cantidad);color:p.color;particleScale:p.tamano*42}
                                        ParticleEmitter3D {
                                            particle:sparks;emitRate:sparks.maxAmount/Math.max(.1,p.vida);lifeSpan:p.vida*1000
                                            velocity:VectorDirection3D {direction:Qt.vector3d(0,p.velocidad*100,0);directionVariation:Qt.vector3d(p.dispersion*300,60,p.dispersion*300)}
                                        }
                                        Gravity3D{magnitude:Math.abs(p.gravedad)*100;direction:Qt.vector3d(0,Math.sign(p.gravedad),0)}
                                    }
                                }
                            }
                            ColliderView {
                                spec:entity.spec;index:entity.index
                                visible:!!entity.layerOn&&!!collisionHas(entity.spec)&&((colliderEdit&&page===0)||(playing&&collisions))
                            }
                            property var audioPlayer:null
                            function syncAudio(contact=false){
                                if(!playing||spec.activo===false||!spec.audio?.clip||!motor.localPath(spec.audio.clip)){if(audioPlayer){audioPlayer.stop();audioPlayer.destroy();audioPlayer=null}return}
                                if(!contact&&!spec.audio.alIniciar&&!audioPlayer)return
                                if(!contact&&audioPlayer&&audioPlayer.playbackState===MediaPlayer.StoppedState)return
                                if(contact&&audioPlayer)audioPlayer.stop()
                                if(!audioPlayer)audioPlayer=soundClip.createObject(entity,{source:motor.url(spec.audio.clip),loops:spec.audio.bucle?-1:1,level:spec.audio.volumen??1})
                                if(win.paused)audioPlayer.pause();else audioPlayer.play()
                            }
                            Connections {target:win;function onPlayingChanged(){entity.syncAudio()}function onPausedChanged(){entity.syncAudio()}}
                            property string fullModel:!split&&spec.modelo?spec.modelo:""
                            property url optimizedSource:{
                                let revision=win.modelRevision,projectFile=win.file
                                return fullModel?motor.modelUrl(fullModel):""
                            }
                            Loader3D {
                                active:!!entity.fullModel&&!!entity.optimizedSource.toString()&&entity.visible
                                sourceComponent:Component {
                                    RuntimeLoader {
                                        source:entity.optimizedSource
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
                        if(!playing&&((m.buttons&Qt.MiddleButton)||(tool===0&&m.buttons&Qt.LeftButton)))focusPoint=focusPoint.plus(cam.right.times((lastX-m.x)*distance*.0018)).plus(cam.up.times((m.y-lastY)*distance*.0018))
                        lastX=m.x;lastY=m.y
                    }
                    onClicked:m=>{
                        if(playing||m.button!==Qt.LeftButton||tool===0||page!==0)return
                        let node=view.pick(m.x,m.y).objectHit
                        while(node&&node.objectIndex===undefined)node=node.parent
                        win.select(node?node.objectIndex:-1,!!(m.modifiers&(Qt.ShiftModifier|Qt.ControlModifier)))
                    }
                    onWheel:e=>{if(!playing)distance=Math.min(3000,Math.max(.4,distance*Math.exp(-e.angleDelta.y*.001)))}
                }
                Gizmo {anchors.fill:parent;visible:editing&&page===0&&gizmos}
                Item {
                    id:dragHandle;visible:colliderEdit&&editing&&page===0&&!!obj
                    property int axis:0
                    property bool push:false
                    property real startX:0
                    property real startY:0
                    property real sign:1
                    function facePos(axis,sign){
                        let node=obj?nodes.objectAt(selected):null
                        if(!node)return Qt.vector3d(-9999,-9999,0)
                        let b=colliderBox(obj)
                        let center=node.position.plus(Qt.vector3d((b.x||0)*100,(b.y||0)*100,(b.z||0)*100))
                        let off=[Qt.vector3d(b.w*50,0,0),Qt.vector3d(0,b.h*50,0),Qt.vector3d(0,0,b.d*50)][axis].times(sign)
                        let p=view.mapFrom3DScene(center.plus(off))
                        return Qt.vector3d(p.x,p.y,1)
                    }
                    function faceDir(axis){
                        let node=obj?nodes.objectAt(selected):null
                        if(!node)return Qt.vector2d(0,-1)
                        let b=colliderBox(obj)
                        let center=node.position.plus(Qt.vector3d((b.x||0)*100,(b.y||0)*100,(b.z||0)*100))
                        let off=[Qt.vector3d(b.w*50,0,0),Qt.vector3d(0,b.h*50,0),Qt.vector3d(0,0,b.d*50)][axis]
                        let a=view.mapFrom3DScene(center), c=view.mapFrom3DScene(center.plus(off))
                        let d=Qt.vector2d(c.x-a.x,c.y-a.y)
                        let l=Math.sqrt(d.x*d.x+d.y*d.y)||1
                        return Qt.vector2d(d.x/l,d.y/l)
                    }
                    Repeater {
                        model:6
                        Rectangle {
                            id:handle
                            required property int index
                            property int axis:Math.floor(index/2)
                            property real faceSign:index%2===0?1:-1
                            property vector3d p:dragHandle.facePos(axis,faceSign)
                            x:p.x-7;y:p.y-7;z:2;width:14;height:14;radius:3
                            color:["#ff899c","#70dfaf","#81afff"][axis]
                            border.color:"white";border.width:1;opacity:.95
                            MouseArea{
                                anchors.fill:parent;hoverEnabled:true;cursorShape:Qt.SizeAllCursor
                                onPressed:m=>{
                                    dragHandle.axis=handle.axis;dragHandle.push=!!(m.modifiers&Qt.ShiftModifier);dragHandle.sign=handle.faceSign
                                    let pt=mapToItem(arena,m.x,m.y);dragHandle.startX=pt.x;dragHandle.startY=pt.y
                                    collisionDragStart()
                                }
                                onPositionChanged:m=>{
                                    if(!pressed)return
                                    let pt=mapToItem(arena,m.x,m.y)
                                    let dx=pt.x-dragHandle.startX, dy=pt.y-dragHandle.startY
                                    let dir=dragHandle.faceDir(handle.axis)
                                    let along=(dx*dir.x+dy*dir.y)*handle.faceSign*distance*.004
                                    collisionDrag(handle.axis,along,dragHandle.push,handle.faceSign)
                                }
                                onReleased:finishCollisionDrag()
                            }
                        }
                    }
                    // Centro: desplazar colisión.
                    Rectangle {
                        property vector3d p:{
                            let node=obj?nodes.objectAt(selected):null
                            if(!node)return Qt.vector3d(-9999,-9999,0)
                            let b=colliderBox(obj)
                            let center=node.position.plus(Qt.vector3d((b.x||0)*100,(b.y||0)*100,(b.z||0)*100))
                            let sp=view.mapFrom3DScene(center);return Qt.vector3d(sp.x,sp.y,1)
                        }
                        x:p.x-6;y:p.y-6;z:3;width:12;height:12;radius:6
                        color:"#ffe26b";border.color:"white"
                        visible:!!obj
                        MouseArea{
                            anchors.fill:parent;hoverEnabled:true;cursorShape:Qt.SizeAllCursor
                            onPressed:m=>{
                                dragHandle.axis=1;dragHandle.push=true;dragHandle.sign=1
                                let p=mapToItem(arena,m.x,m.y);dragHandle.startX=p.x;dragHandle.startY=p.y
                                collisionDragStart()
                            }
                            onPositionChanged:m=>{
                                if(!pressed)return
                                // arrastre vertical mueve Y; con Shift usa eje X/Z no disponible aquí -> usa inspector.
                                let p=mapToItem(arena,m.x,m.y)
                                let dy=p.y-dragHandle.startY
                                collisionDrag(1,-dy*distance*.004,true)
                            }
                            onReleased:finishCollisionDrag()
                        }
                    }
                }

                Rectangle {
                    visible:playing&&actors.length>1;anchors.top:parent.top;anchors.horizontalCenter:parent.horizontalCenter
                    anchors.topMargin:8;color:"#0e1a2a";radius:5;border.color:"#2c465e"
                    Row {anchors.margins:5;spacing:4;Repeater {
                        model:actors
                        BarButton {required property var modelData;required property int index
                            text:items[modelData.index]?.nombre||"Personaje";symbol:index===controlled?"play":"";lit:index===controlled
                            onClicked:switchActor(index)}
                    }}
                }
                Label {visible:playing;anchors.top:parent.top;anchors.right:parent.right;anchors.margins:15;text:"Vida "+Math.ceil(health)+"   ·   Puntos "+score+(actors.length>1?"   ·   Tab cambia personaje":"");font.pixelSize:14;color:"white"}
                Label {anchors.left:parent.left;anchors.top:parent.top;anchors.margins:14;visible:stats&&!soloJuego;text:(view.renderStats.fps?view.renderStats.fps+" FPS":"En reposo")+"   ·   "+view.effectiveTextureSize.width+" × "+view.effectiveTextureSize.height+(fsr?"  FSR 1":"");color:"white"}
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
                }
              }
              Assets {
                  id:assets;Layout.fillWidth:true;Layout.preferredHeight:collapsed?29:Math.min(dockSize,win.height*.55);Layout.maximumHeight:collapsed?29:win.height*.55;visible:editing&&sizes[2]>0
                  MouseArea {anchors.top:parent.top;height:4;width:parent.width;cursorShape:Qt.SplitVCursor
                      onPositionChanged:m=>{if(pressed)dockSize=Math.max(126,Math.min(win.height*.55,win.height-22-mapToItem(win.contentItem,0,m.y).y))}}
              }
            }
            Rectangle {
                visible:editing&&sizes[1]>0;Layout.preferredWidth:Math.min(rightSize,win.width*.36);Layout.fillHeight:true;color:"#151f30"
                MouseArea {z:10;width:4;height:parent.height;cursorShape:Qt.SplitHCursor
                    onPositionChanged:m=>{if(pressed)rightSize=Math.max(250,Math.min(win.width*.36,win.width-mapToItem(win.contentItem,m.x,0).x))}}
                Rectangle {
                    height:29;width:parent.width;color:"#101b2b"
                    Row {Repeater {model:["Inspector","Escena","IA"]
                        Tool {required property int index;required property string modelData;symbol:rightSize>305?["controls","layers","star"][index]:"";text:modelData;tab:true;lit:side===index;onClicked:side=index}
                    }}
                    Tool {anchors.right:parent.right;anchors.verticalCenter:parent.verticalCenter;symbol:locked?"lock":"unlock";flat:true;hint:"Bloquear selección";lit:locked;onClicked:locked=!locked}
                }
                SettingsPanel {anchors.fill:parent;anchors.topMargin:32;anchors.leftMargin:6;anchors.rightMargin:6;visible:side!==0}
                Inspector {id:inspector;anchors.fill:parent;anchors.topMargin:30;visible:side===0}
            }
        }
        Rectangle {
            visible:!soloJuego;Layout.fillWidth:true;Layout.preferredHeight:21;color:"#101b2b"
            RowLayout {
                anchors.fill:parent;anchors.leftMargin:14;anchors.rightMargin:14
                Label {text:status;Layout.fillWidth:true;elide:Text.ElideRight;color:"#cedbeb";font.pixelSize:12}
                Label {text:items.length+" objetos     /     "+selection.length+" en selección       •   Vulkan";color:"#63dbbf";font.pixelSize:12}
            }
        }
    }
    function frameObject(){if(obj){focusPoint=Qt.vector3d(obj.x,obj.y,obj.z);distance=2.5*Math.max(obj.ancho||1,obj.alto||1,obj.fondo||1)}}
    Component {
        id:soundClip
        MediaPlayer {
            id:playerAudio
            property real level:1
            audioOutput:AudioOutput {muted:!sound;volume:playerAudio.level*(project.audio?.volumen??1)}
        }
    }
    Dialog {
        id:graphics;title:"Gráficos Vulkan";modal:true;anchors.centerIn:parent;width:400;standardButtons:Dialog.Close
        ColumnLayout {
            anchors.fill:parent
            Label {text:gpu;Layout.fillWidth:true;wrapMode:Text.Wrap;color:"#91ced5"}
            Label {text:"Antialiasing y sombras"}
            ComboBox {Layout.preferredHeight:26;Layout.fillWidth:true;model:["Bajo · sin sombras","Medio · MSAA 2×","Alto · MSAA 4× + AO","Temporal · TAA + AO"];currentIndex:quality;onActivated:setting("calidadNativa",currentIndex)}
            Label {text:"Resolución interna   "+Math.round(factor*100)+" %"}
            Slider {Layout.fillWidth:true;from:.5;to:1.5;stepSize:.05;value:factor;onPressedChanged:if(!pressed)setting("escalaNativa",value)}
            CheckBox {text:"Adaptar resolución durante el juego";checked:!!project.adaptativa;onClicked:setting("adaptativa",checked)}
            CheckBox {text:"FSR 1 · EASU + RCAS por debajo del 100 %";checked:!!project.fsrNativo;onClicked:setting("fsrNativo",checked)}
            Heading {text:"INSTANTÁNEA VULKAN RTX";visible:!playing}
            ComboBox {Layout.preferredHeight:26;id:rtMode;visible:!playing;Layout.fillWidth:true;model:motor.modes()}
            Tool {visible:!playing;text:"Abrir vista RTX";Layout.fillWidth:true;onClicked:{
                graphics.close();motor.raytrace(project,cam.sceneTransform,cam.fieldOfView,rtMode.currentIndex)
            }}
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
            ComboBox {Layout.preferredHeight:26;id:action;Layout.fillWidth:true;editable:true;model:Object.keys(Object.assign({},bindings,project.entrada?.acciones,inputDialog.local?obj?.acciones:{}));onActivated:inputDialog.refresh()}
            Label {text:"Pulsa una tecla (A–Z, 0–9, espacio, Mayús o flechas)"}
            Entry {id:key;Layout.fillWidth:true;readOnly:true;Keys.onPressed:e=>{text=code(e.key);e.accepted=true}}
            Label {text:"Botón del mando · −1 desactiva"}
            SpinBox {id:button;from:-1;to:15}
        }
    }
    Timer {
        id:panelTest;interval:85;repeat:true;running:uiTest&&!!rutaInicial&&Qt.application.arguments.includes("--panels")
        property int step:0
        onTriggered:{
            if(step===0){win.select(1,false);win.select(2,true);toolbar.execute("Editar","Duplicar")}
            if(step===1){undo();undo(true);undo();selected=1;command("Animator")}
            if(step===2)command("Consola")
            if(step===3)command("Rendimiento panel")
            if(step===4){bottom=0;side=2;page=1}
            if(step===5){
                page=0;codePage("")
                if(items.length>=3&&scriptUid){
                    const other=items[2].codigoNativo
                    sourceText.text="// prueba de selección";selected=2
                    if(!applyCode()||items[1].codigoNativo!==sourceText.text||items[2].codigoNativo!==other){
                        Qt.exit(13);return
                    }
                    undo();selected=1
                }
            }
            if(step===6){page=0;side=1;section="Iluminación"}
            if(step===7){section="Render";tool=2}
            if(step===8){side=0;tool=3;flat=true}
            if(step===9&&obj){
                const x=obj.x
                inspector.applyTransform({x:x+1,y:obj.y,z:obj.z})
                if(obj.x!==x+1){Qt.exit(14);return}
                undo();assets.collapsed=true
            }
            if(step===10){assets.collapsed=false;toolbar.openGroup(toolbar,"Ventana")}
            if(step===11){toolbar.closeMenus();flat=false;tool=1;selected=-1;extra=[];dirty=false;console.log("Paneles comprobados",items.length);stop()}
            step++
        }
    }
    Timer {
        interval:1200;running:uiTest&&Qt.application.arguments.includes("--inspect")
        onTriggered:{selected=Math.min(items.length-1,Number(Qt.application.arguments.find(a=>a.startsWith("--index="))?.slice(8)||0));bottom=2
            if(Qt.application.arguments.includes("--play")){
                if(!run()){Qt.exit(15);return}
                if(actors.length<3){Qt.exit(16);return}
                switchActor(controlled+1)
                if(items[player].tipo!=="enemigo"){Qt.exit(17);return}
                switchActor(controlled+1)
                if(items[player].tipo!=="npc"){Qt.exit(18);return}
                switchActor(controlled+1)
                if(items[player].tipo!=="jugador"){Qt.exit(19);return}
                console.log("Cambio de personaje correcto:",actors.length,"actores")
                run()
            }
            if(Qt.application.arguments.includes("--colliders")){colliderEdit=true;selected=Math.min(items.length-1,Number(Qt.application.arguments.find(a=>a.startsWith("--index="))?.slice(8)||0));frameObject();distance=Math.max(distance,14)}
            if(Qt.application.arguments.includes("--verify")){
                run()
                if(motor.collisionState().length<100){Qt.exit(21);return}
            }
            if(Qt.application.arguments.includes("--frame")){frameObject();focusPoint.y+=.9;yaw=8;pitch=-5}
            if(Qt.application.arguments.includes("--small")){win.width=960;win.height=600;command("Render")}
            if(Qt.application.arguments.includes("--menu"))toolbar.openGroup(toolbar,"Ventana")}
    }
    Component.onCompleted: {
        if(rutaInicial)load(rutaInicial)
        if(editing&&!prueba&&!uiTest)restoreWorkspace()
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
