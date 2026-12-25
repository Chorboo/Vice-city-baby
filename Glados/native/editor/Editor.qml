import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick3D
import QtQuick3D.Helpers
import QtQuick3D.AssetUtils
import QtQuick3D.Particles3D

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
    Gameplay {id:gameplay}
    Director {id:director}
    Studio {id:studio}
    property bool jumpPending:false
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
        return colData(o)?.forma||(o?.colision==="malla"||(o?.modelo&&!(o.pieza>=0))?"malla":"caja")
    }
    function isActor(o){return ["jugador","enemigo","npc"].includes(o?.tipo)}
    function eligible(o){return !!o&&(o.tipo==="camara"||isActor(o)||o.forma!=="vacio")}
    property var childMap:{
        let map=new Map()
        items.forEach((o,i)=>{if(o.padre){if(!map.has(o.padre))map.set(o.padre,[]);map.get(o.padre).push(i)}})
        return map
    }
    function hasChildren(i){return childMap.has(items[i]?.uid)}
    function collisionHas(o){
        let c=colData(o)
        if(o?.tipo==="camara")return c?.forma==="caja"&&c.activa!==false&&c.solido!==false
        return eligible(o)&&o.activo!==false&&c?.activa!==false&&!!(c?.trigger||(c?.solido??o.solido??!isActor(o))||(c?.dinamico??o.dinamico))
    }
    function targets(indices){
        let queue=indices.slice(),seen=new Set(),parts=[],groups=[]
        for(let k=0;k<queue.length;k++){
            let i=queue[k],o=items[i]
            if(!o||seen.has(i))continue
            seen.add(i)
            // Una selección explícita afecta al actor, nunca a su esqueleto.
            if(isActor(o)||o.tipo==="camara"){if(indices.includes(i))parts.push(i);continue}
            if(hasChildren(i))queue.push(...childMap.get(o.uid))
            if(o.forma==="vacio")groups.push(i)
            else if(eligible(o))parts.push(i)
        }
        return {parts,groups}
    }
    property var batch:targets(selection)
    property bool grouped:selection.length>1||(obj?.forma==="vacio"&&!isActor(obj)&&obj.tipo!=="camara")
    property bool boxSelected:!grouped&&collisionHas(obj)&&collisionShape(obj)==="caja"
    property var boxDraft:null
    function colliderBox(o){
        const c=colData(o)||{}
        return {size:["ancho","alto","fondo"].map(k=>Math.max(.001,c[k]??(o?.tipo==="camara"?.25:o?.[k]??1))),
                pos:c.pos||[0,0,0],rot:c.rot||[0,0,0]}
    }
    function boxValues(b){return {ancho:b.size[0],alto:b.size[1],fondo:b.size[2],pos:b.pos,rot:b.rot}}
    function updateCollision(values){
        if(!obj||!editing)return
        setProp("colision",Object.assign({forma:collisionShape(obj)},colData(obj)||{},values))
    }
    function collision(k,v){updateCollision({[k]:v})}
    function applyColliders(kind){
        if(!editing||!obj)return
        const list=items.slice(),set=batch
        if(!set.parts.length){status="Selecciona una pieza con geometría";return}
        for(let i of set.groups)list[i]=Object.assign({},items[i],{solido:false,colision:{activa:false,solido:false}})
        let boxes=0,meshes=0
        for(let i of set.parts){
            const o=items[i],prev=colData(o)||{},remove=kind==="none"
            const mesh=kind==="malla"&&o.tipo!=="camara"&&!isActor(o)&&!!o.modelo&&!(prev.dinamico??o.dinamico)
            const c=Object.assign({},prev,{activa:!remove,solido:!remove,forma:mesh?"malla":"caja"})
            if(remove){c.trigger=false;c.dinamico=false}
            else if(mesh){meshes++;for(let k of ["ancho","alto","fondo","pos","rot"])delete c[k]}
            else {
                boxes++;Object.assign(c,boxValues(colliderBox(o)))
                if(isActor(o)||o.tipo==="camara"){c.trigger=false;c.dinamico=false}
            }
            list[i]=Object.assign({},o,{solido:!remove,colision:c})
        }
        editCopy(list);colliderEdit=kind==="caja"&&!grouped;collisions=false
        if(colliderEdit)page=0
        status=kind==="none"?set.parts.length+" colisiones quitadas":boxes+(boxes===1?" caja · ":" cajas · ")+meshes+(meshes===1?" malla":" mallas")+" · Ctrl+Z para deshacer"
    }
    property bool stats: false
    property bool lights: true
    readonly property var looks:["Clásico","Estudio","Día","Atardecer","Neón"]
    readonly property int look:Math.max(0,Math.min(4,project.perfilLuz??1))
    readonly property real sunPower:project.solNativo??[1.5,1.25,1.7,1.35,.46][look]
    readonly property real sunAngle:Math.max(0,Math.min(90,project.vista?.elevacion??[48,48,55,14,32][look]))
    readonly property real ambientPower:Math.max(0,project.vista?.ambiente??[.6,.47,.68,.52,.4][look])
    readonly property bool skyVisible:project.vista?.mostrarCielo??(look>=2||!!project.entornoHDR)
    readonly property real emissionGain:Math.max(0,project.vista?.emisionGlobal??[1,.52,.45,.5,.38][look])
    readonly property bool useProbe:lights&&quality>0&&(look!==0||!!project.entornoHDR)
    readonly property var skyTop:["#526586","#577097","#3869aa","#54487e","#121634"]
    readonly property var horizon:["#dce4ef","#e4e9f4","#badcf9","#ffad78","#764991"]
    readonly property var sunlight:["#ffffff","#fff2df","#fff5e0","#ffae70","#97b7ff"]
    property var textureCache:({})
    Component {id:mapTexture;Texture {generateMipmaps:true;mipFilter:Texture.Linear}}
    function textureFor(url){
        if(!url||!String(url))return null
        let key=String(url)
        if(!textureCache[key])textureCache[key]=mapTexture.createObject(meshRoot,{source:url})
        return textureCache[key]
    }
    function importMap(key){
        if(!file&&!save(false))return
        let hdr=key==="entornoHDR",name=motor.importTexture(hdr)
        if(!name)return
        if(hdr)setting(key,name)
        else{
            let change={[key]:name}
            if(key==="mapaORM")Object.assign(change,{metalico:1,rugosidad:1,pbrEditado:true})
            if(key==="mapaEmision"&&(!obj.emision||obj.emision==="#000000"))change.emision="#ffffff"
            let a=items.slice();a[selected]=Object.assign({},obj,change);editCopy(a)
        }
        refresh()
    }
    // Aproximación de luz indirecta para emisores estáticos. Limitar el
    // número de luces y evitar que piezas del mismo rótulo ocupen todas.
    property var accents:[]
    function updateAccents(){
        const limit=Math.min(4,Math.max(0,Math.floor(project.vista?.lucesEmisivas??(look===4?4:0))))
        let pool=[],chosen=[],userLights=0
        if(lights&&limit&&quality>=2){
            for(let i=0;i<items.length;i++){
                const o=items[i],n=nodes.objectAt(i)
                if(!n||!n.visible)continue
                if(o.luz>0)userLights++
                if(o.dinamico||o.forma==="vacio"||isActor(o))continue
                const c=n.surface.emission,peak=Math.max(c.x,c.y,c.z)
                if(peak<.8)continue
                const area=Math.max(.01,o.ancho*o.alto,o.ancho*o.fondo,o.alto*o.fondo)
                const rank=Math.min(30,peak)*Math.sqrt(Math.min(16,area))*(1.1-Math.min(c.x,c.y,c.z)/peak)
                pool.push({i,rank,color:Qt.rgba(Math.sqrt(c.x/peak),Math.sqrt(c.y/peak),Math.sqrt(c.z/peak),1),pos:n.position})
            }
            pool.sort((a,b)=>b.rank-a.rank)
            for(let e of pool){
                if(chosen.length>=Math.min(limit,7-userLights))break
                if(chosen.every(a=>a.pos.minus(e.pos).length()>220))chosen.push(e)
            }
        }
        accents=chosen
    }
    onProjectChanged:Qt.callLater(updateAccents)
    onLightsChanged:Qt.callLater(updateAccents)
    onLayersChanged:Qt.callLater(updateAccents)
    onPlayingChanged: {colliderEdit=false;page=playing?1:0;Qt.callLater(updateAccents)}
    property bool effects: true
    property bool sound: true
    property bool flat: false
    property int shade: 0
    property string folder: ""
    property var files: []
    property string scriptFile: ""
    property int codeRevision:0
    property string originalCode:""
    property bool codeChanged:sourceText.text!==originalCode
    function clearEditor(){
        gameplay.stop()
        for(let texture of Object.values(textureCache))texture.destroy()
        textureCache={}
        page=0;scriptFile="";originalCode="";sourceText.text=""
        layers=[];folded={};locked=false;clipboard=[]
    }
    property string consoleText: ""
    property string section: "Mundo"
    property int revision: 0
    property int modelRevision:0
    function collisionMode(){if(colliderEdit){colliderEdit=false;return}collisions=!collisions}
    Connections {target:motor;function onModelReady(){win.modelRevision++}}
    property bool editing: !playing&&!soloJuego
    property var cameraObject: items.find(o=>o.tipo==="camara"&&o.activo!==false&&o.principal)||items.find(o=>o.tipo==="camara"&&o.activo!==false)
    property int cameraCount: items.filter(o=>o.tipo==="camara"&&o.activo!==false).length
    property var playerObject: items.find(o=>o.tipo==="jugador")
    onStatusChanged: consoleText=(consoleText+"\n"+new Date().toLocaleTimeString()+"   "+status).slice(-20000)
    onSelectedChanged:{boxDraft=null;colliderEdit=false;extra=[];if(selected>=0)side=0}
    function select(i,ctrl){
        if(locked||ctrl&&i<0)return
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
    function scriptComponents(o){
        if(!o)return []
        let rows=[]
        if(isActor(o))rows.push({kind:"control",title:"Control del personaje",path:o.controlJava||""})
        if(o.comportamientoJava||(o.comportamiento&&o.comportamiento!=="ninguno")||o.vaivenX||o.vaivenY||o.vaivenZ)
            rows.push({kind:"comportamiento",title:"Comportamiento · "+(o.comportamiento||"movimiento"),path:o.comportamientoJava||""})
        for(let path of o.scripts||[])if(path.endsWith(".java"))
            rows.push({kind:"script",title:path.split("/").pop(),path})
        return rows
    }
    function openComponent(row,external){
        if(!obj||!editing)return
        if(codeChanged){page=2;status="Aplica o descarta el código pendiente";return}
        let path=row.path
        if(!path){
            if(!file&&!save(false))return
            path=row.kind==="attach"?motor.attachScript():motor.createScript(row.kind,obj.nombre||"objeto","")
            if(!path)return
            const change={}
            if(["control","comportamiento"].includes(row.kind))change[row.kind+"Java"]=path
            else{
                if((obj.scripts||[]).includes(path)){status="Este script ya está vinculado";return}
                change.scripts=(obj.scripts||[]).concat([path])
            }
            const list=items.slice();list[selected]=Object.assign({},obj,change);editCopy(list);refresh()
            status="Script vinculado · Ctrl+S para guardar el proyecto"
        }
        if(external)motor.openCode(path)
        else codePage(path)
    }
    function codePage(name){
        if(codeChanged){page=2;status="Aplica o descarta los cambios del código abierto";return}
        if(!name&&!obj){status="Selecciona un objeto o abre un script del proyecto";return}
        if(!name){
            const row=scriptComponents(obj).find(r=>r.path)
            if(!row&&!file){status="Guarda el proyecto para crear un componente Java";return}
            openComponent(row||{kind:"script"},false);return
        }
        scriptFile=name;originalCode=motor.text(name);sourceText.text=originalCode;page=2
    }
    function applyCode(){
        if(!scriptFile)return false
        if(motor.text(scriptFile)!==originalCode){status="El archivo cambió fuera de Glados. Recarga antes de guardar.";return false}
        if(!motor.store(scriptFile,sourceText.text,false,true)){status="No se pudo guardar el archivo";return false}
        codeRevision++
        originalCode=sourceText.text;status=scriptFile?"Código guardado":"Código aplicado al objeto";return true
    }
    function capture(){
        let path=motor.capture()
        if(path)view.grabToImage(result=>status=result.saveToFile(path)?"Captura guardada: "+path:"No se pudo guardar la captura")
    }
    function command(name){
        if(name==="Director"){studio.open();return}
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
    property int quality: Math.max(0,Math.min(2,project.calidadNativa ?? 2))
    property int gameFps: playing&&!paused?Math.max(0,project.limiteFPS??0):0
    property real factor: Math.max(.5,Math.min(1.5,project.escalaNativa ?? 1))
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
    onActiveChanged: {
        if(!active){keys={};if(playing&&!prueba)paused=true}
        else if(scriptFile&&!codeChanged&&editing&&page===2)codePage(scriptFile)
    }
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
        if((k==="metalico"||k==="rugosidad")&&obj.pieza>=0){
            const mat=nodes.objectAt(selected)?.surface
            if(mat?.legacy)Object.assign(copy[selected],{metalico:mat.metalness,rugosidad:mat.roughness,[k]:v})
            copy[selected].pbrEditado=true
        }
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
        if(type==="jugador"&&items.some(o=>o.tipo===type)){status="Ya existe "+kind;return}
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
        if(cam){
            const p=items.find(o=>o.tipo==="jugador")
            v.x=(p?.x??0)+.45;v.y=(p?.y??1)+1.15;v.z=(p?.z??0)+2.6
        }
        insert(Object.assign(v,presets[kind]||{}))
        if(actor)status=kind+" creado · selecciónalo y pulsa Asignar modelo"
    }
    function assignModel(){
        if(!obj||!editing)return
        let source=motor.pickModel(file)
        if(!source)return
        if(!file&&!save(false))return
        let name=motor.importCharacterModel(source)
        if(name&&name!==obj.modelo){
            let list=items.slice()
            list[selected]=Object.assign({},obj,{modelo:name,pieza:-1,movimientos:{}})
            editCopy(list);status="Modelo asignado a "+(obj.nombre||"Personaje")
        }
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
        data.objetos.forEach((o,i)=>{if(!o.uid)o.uid="#"+i})
        clearEditor();selected=-1;file=motor.path();project=data;history=[];future=[];dirty=false;folder="";refresh()
        if(!soloJuego){
            let first=items.find(o=>o.modelo&&o.pieza>=0)
            if(first){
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
            gameplay.stop();motor.stop();playing=false;paused=false;keys={};previous={};message=""
            yaw=beforePlay[0];pitch=beforePlay[1];distance=beforePlay[2];focusPoint=beforePlay[3]
            for(let i=0;i<items.length;i++){let n=nodes.objectAt(i);n.overrides={};n.reset()}
            status="Simulación detenida";return true
        }
        if(codeChanged&&!applyCode())return false
        if(director.preview)director.finish(false)
        if(!motor.ready(project))return false
        player=items.findIndex(o=>o.tipo==="jugador"&&o.activo!==false)
        cameraIndex=cameraCount?items.findIndex(o=>o.uid===cameraObject.uid):-1
        if(cameraIndex<0){status="Añade una cámara antes de jugar";return false}
        if(!motor.begin(project))return false
        beforePlay=[yaw,pitch,distance,focusPoint]
        const c=items[cameraIndex]
        yaw=0;pitch=0
        focusPoint=Qt.vector3d(c.x,c.y,c.z)
        locals=[];for(let i=0;i<items.length;i++)if(items[i].acciones)locals.push(i)
        actors=items.map((o,i)=>({index:i,type:o.tipo||""})).filter(a=>isActor(items[a.index])&&items[a.index].activo!==false)
        controlled=Math.max(0,actors.findIndex(a=>a.type==="jugador"))
        playTime=0;animated=[]
        health=project.jugador?.vida??100;score=0;boost=0;checkpoint=items[player]
        interactive=[]
        items.forEach((o,i)=>{
            if(o.activo!==false&&((o.comportamiento&&o.comportamiento!=="ninguno")||o.vaivenX||o.vaivenY||o.vaivenZ||o.audio?.alTocar||o.comportamientoJava))
                interactive.push({index:i,near:false})
        })
        items.forEach((o,i)=>{let c=o.anims?.find(t=>t.inicio==="jugar"&&t.claves?.length);if(c)animated.push([i,c])})
        playing=true;paused=false;keys={};previous={};arena.forceActiveFocus()
        jumpPending=false;switchActor(controlled);gameplay.start();updateCameraBox();return true
    }
    function switchActor(n){
        if(!playing||!actors.length)return
        controlled=((n%actors.length)+actors.length)%actors.length
        player=actors[controlled].index
        const o=items[player],node=nodes.objectAt(player)
        motor.setPlayer(player,node?node.position.times(.01):Qt.vector3d(o.x,o.y,o.z))
        checkpoint=o
        focusPoint=node?node.position.times(.01):Qt.vector3d(o.x,o.y,o.z)
        status="Controlando: "+(o.nombre||"Personaje")
    }
    function code(k){
        if(k===Qt.Key_Space)return "Space"
        if(k===Qt.Key_Shift)return "ShiftLeft"
        if(k>=Qt.Key_A&&k<=Qt.Key_Z)return "Key"+String.fromCharCode(k)
        if(k>=Qt.Key_0&&k<=Qt.Key_9)return "Digit"+String.fromCharCode(k)
        return ({[Qt.Key_Up]:"ArrowUp",[Qt.Key_Down]:"ArrowDown",[Qt.Key_Left]:"ArrowLeft",[Qt.Key_Right]:"ArrowRight"})[k]||""
    }
    function behaviors(dt,rows){
        if(!interactive.length)return
        for(let state of interactive){
            const i=state.index,o=items[i],n=nodes.objectAt(i)
            if(!n||!n.visible||i===player)continue
            let pos=n.position.times(.01),delta=focusPoint.minus(pos)
            let near=player>=0&&Math.abs(delta.x)<o.ancho/2+.5&&Math.abs(delta.z)<o.fondo/2+.5&&Math.abs(delta.y)<o.alto/2+1.1
            const enter=near&&!state.near
            state.near=near
            if(enter&&o.audio?.alTocar)n.syncAudio(true)
            const result=motor.behavior(i,{x:pos.x,y:pos.y,z:pos.z,giro:n.eulerRotation.y/57.29578,
                visible:n.visible,dx:delta.x,dz:delta.z,cerca:near,entrar:enter,tiempo:playTime,
                hayRival:actors.length>1,vida:health,maxVida:project.jugador?.vida??100,puntos:score},dt)
            if(![result.x,result.y,result.z,result.giro,result.vida,result.puntos].every(Number.isFinite))continue
            if(result.x!==pos.x||result.y!==pos.y||result.z!==pos.z){
                n.position=Qt.vector3d(result.x,result.y,result.z).times(100)
                if(!o.dinamico)motor.moveCollider(i,n.position.times(.01))
            }
            if(Math.abs(result.giro*57.29578-n.eulerRotation.y)>.0001)n.eulerRotation.y=result.giro*57.29578
            if(result.visible!==n.visible)n.visible=result.visible
            health=result.vida;score=result.puntos
            if(result.impulso)motor.jump(result.impulso)
            if(result.acelerar)boost=playTime+result.acelerar
            if(result.guardarPosicion)checkpoint={x:o.x,y:o.y+o.alto/2+1,z:o.z}
            if(result.destino)motor.respawn(result.destino)
            if(result.buscarDestino){
                let target=items.find(t=>t.nombre===result.buscarDestino)
                if(target)motor.respawn({x:target.x,y:target.y+target.alto/2+1.2,z:target.z})
            }
            if(result.mensaje){message=result.mensaje;paused=true}
            gameplay.sync(i)
        }
    }
    function updateGame(dt){
        const pad=motor.gamepad()
        if(pad[13]&&!startHeld)paused=!paused
        startHeld=!!pad[13]
        if(paused)return
        dt=Math.min(.25,dt)*Math.max(.01,Math.min(3,project.mundo?.escalaTiempo??1))*gameplay.timeScale
        playTime+=dt
        const pressed=b=>!!keys[b[0]]||(b[1]>=0&&!!pad[b[1]+4])
        const axis=i=>Math.abs(pad[i])>(project.entrada?.zona??.18)?pad[i]:0
        if(!director.locked){yaw-=axis(2)*dt*120;pitch=Math.max(-85,Math.min(85,pitch-axis(3)*dt*90))}
        const control=motor.control(player,{teclado:keys,mando:pad,ejeX:axis(0),ejeZ:axis(1),anterior:previous,
            ajustes:Object.assign({lanzar:["KeyQ",3],omitir:["Space",0]},project.entrada?.acciones||{},items[player]?.acciones||{}),
            andar:project.jugador?.andar??3.5,correr:project.jugador?.correr??7},dt)
        if(!control.acciones){paused=true;message="La sesión Java se ha detenido. Revisa la consola.";return}
        const a=control.acciones
        for(let i of locals)for(let n in items[i].acciones)a[i+":"+n]=i===player?!!a[n]:pressed(items[i].acciones[n])
        const x=Number.isFinite(control.x)?control.x:0,z=Number.isFinite(control.z)?control.z:0
        const r=Math.atan2(-cam.forward.x,-cam.forward.z),s=player<0||director.locked?0:playTime<boost?2:1
        gameplay.accumulator+=dt
        if(control.salto&&!director.locked)jumpPending=true
        let changes=[]
        while(gameplay.accumulator>=1/60){
            gameplay.accept(motor.session("physics",{dt:1/60,poses:changes}))
            changes=motor.tick(1/60,s*(x*Math.cos(r)+z*Math.sin(r)),s*(z*Math.cos(r)-x*Math.sin(r)),jumpPending,a,previous)
            jumpPending=false;gameplay.accumulator-=1/60
        }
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
            const t=playTime-(pair[2]||0)
            assets.sample(pair[0],c,c.modo==="una"?Math.min(t,d):c.modo==="vaiven"?d-Math.abs(t%(2*d)-d):t%d)
            motor.moveCollider(pair[0],gameplay.pos(pair[0]))
            gameplay.sync(pair[0])
        }
        behaviors(dt,changes)
        for(let actor of actors){
            const node=nodes.objectAt(actor.index),motion=node?.motion
            if(!motion||!node.visible)continue
            const p=node.position,last=motion.lastPosition
            const moving=last&&Math.hypot(p.x-last.x,p.z-last.z)>.001
            const controlledHere=actor.index===player
            motion.step(dt,moving,controlledHere&&a.correr,controlledHere?a:{},controlledHere?previous:{})
            motion.lastPosition=p
        }
        if((health<=0||focusPoint.y<(project.mundo?.caidaLimite??-20))&&player>=0){motor.respawn(checkpoint);health=project.jugador?.vida??100}
        const consumed=gameplay.frame(dt,a,previous,changes)
        if(!consumed)for(let i of locals)if(items[i].mensaje&&a[i+":usar"]&&!previous[i+":usar"]&&nodes.objectAt(i).position.times(.01).minus(focusPoint).length()<3){
            message=items[i].mensaje;paused=true;break
        }
        if(!consumed&&!paused&&a.usar&&!previous.usar)for(let i=0;i<items.length;i++){
            let o=items[i]
            if(!o.acciones?.usar&&o.mensaje&&nodes.objectAt(i).position.times(.01).minus(focusPoint).length()<3){
                message=o.mensaje;paused=true;break
            }
        }
        previous=a
        updateCameraBox()
    }
    property real safeDistance: -1
    function updateCameraBox(){
        // Distancia solicitada y distancia libre son independientes.
        safeDistance=playing&&rig.follow&&collisionHas(cameraObject)
            ?motor.cameraDistance(rig.position.times(.01),rig.mapDirectionToScene(rig.arm),cam.sceneRotation,colData(cameraObject)):-1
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
            const goal=Math.max(24,Math.min(240,project.fpsObjetivo??60))
            const minimum=Math.max(.5,Math.min(1,(project.resolucionMinima??60)/100))
            adaptive=Math.min(1,Math.max(minimum,adaptive+(fps<goal*.8?-.08:fps>=goal*.96?.04:0)))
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
    Shortcut {sequence:"Tab";enabled:playing&&!paused&&!director.locked;onActivated:switchActor(controlled+1)}
    Shortcut {sequence:"Backtab";enabled:playing&&!paused&&!director.locked;onActivated:switchActor(controlled-1)}
    Shortcut {sequence:"F5";enabled:!soloJuego;onActivated:run()}
    Shortcut {sequence:"Esc";enabled:playing&&!studio.visible&&!graphics.visible;onActivated:{message="";paused=!paused;keys={};arena.forceActiveFocus()}}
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
                        Tool {visible:arena.width>685;text:win.looks[win.look]+"  ▾";hint:"Perfil de iluminación";onClicked:toolbar.show(this,win.looks,(_,i)=>setting("perfilLuz",i))}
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
                            Label {text:(scriptFile||"Código")+(codeChanged?" *":"");Layout.fillWidth:true;elide:Text.ElideRight}
                            Tool {text:"VS Code";visible:scriptFile.endsWith(".java");onClicked:if(!codeChanged||applyCode())motor.openCode(scriptFile)}
                            Tool {text:"Descartar";visible:codeChanged;onClicked:{sourceText.text=originalCode;if(scriptFile)codePage(scriptFile)}}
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
                    id:view;anchors.fill:parent;camera:director.useCamera?shot:flat&&page===0&&!playing?ortho:cam
                    PerspectiveCamera {
                        id:shot
                        position:director.pose(director.cameraNode?.position||Qt.vector3d(0,0,0),false).plus(director.jitter)
                        eulerRotation:director.pose(director.cameraNode?.eulerRotation||Qt.vector3d(0,0,0),true)
                        fieldOfView:Math.min(160,Math.max(1,director.fov));clipNear:5;clipFar:cam.clipFar
                    }
                    explicitTextureWidth:Math.max(1,Math.round(width*Screen.devicePixelRatio*factor*(playing?adaptive:1)))
                    explicitTextureHeight:Math.max(1,Math.round(height*Screen.devicePixelRatio*factor*(playing?adaptive:1)))
                    environment:ExtendedSceneEnvironment {
                        id:world
                        lightProbe:!win.useProbe?null:project.entornoHDR?panorama:sky
                        property Texture panorama:Texture {
                            mappingMode:Texture.LightProbe
                            source:project.entornoHDR?motor.url(project.entornoHDR):""
                        }
                        property Texture sky:Texture {
                            mappingMode:Texture.LightProbe
                            textureData:ProceduralSkyTextureData {
                                textureQuality:ProceduralSkyTextureData.SkyTextureQualityMedium
                                skyTopColor:win.skyTop[win.look];skyHorizonColor:win.horizon[win.look]
                                groundHorizonColor:skyHorizonColor
                                groundBottomColor:win.look===4?"#100e21":"#414052"
                                sunColor:win.sunlight[win.look];sunEnergy:win.look===4?0:3
                                sunLatitude:win.sunAngle
                                sunLongitude:project.vista?.azimut??-34
                            }
                        }
                        probeExposure:win.ambientPower
                        probeOrientation:Qt.vector3d(0,project.vista?.giroHDR??0,0)
                        specularAAEnabled:quality>=2
                        ditheringEnabled:win.effects&&quality>0
                        sharpnessAmount:win.effects&&!win.fsr?Math.max(0,Math.min(1,project.efectos?.nitidez??.12)):0
                        glowEnabled:win.effects&&!!project.efectos?.bloom
                        glowStrength:Math.min(2,(project.efectos?.fuerza??.25)*2.8)
                        glowBlendMode:ExtendedSceneEnvironment.Additive
                        glowLevel:31;glowIntensity:.28
                        glowHDRMinimumValue:Math.max(.05,project.efectos?.umbralBloom??1.25)
                        glowQualityHigh:quality>=2
                        glowUseBicubicUpscale:quality>=2
                        exposure:project.vista?.exposicion??1
                        fxaaEnabled:win.effects&&!!project.efectos?.fxaa
                        vignetteEnabled:win.effects&&!!project.efectos?.vineta
                        ssrEnabled:win.effects&&!!project.efectos?.ssr
                        ssrMaxSteps:Math.max(8,Math.min(128,project.efectos?.pasosSSR??48))
                        ssgiEnabled:win.effects&&!!project.efectos?.ssgi
                        ssgiIndirectLightBoost:Math.max(1,Math.min(20,project.efectos?.reboteGI??4))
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
                        backgroundMode:win.useProbe&&win.skyVisible?SceneEnvironment.SkyBox:SceneEnvironment.Color
                        clearColor:project.vista?.fondo||"#232b39"
                        antialiasingMode:quality===0?SceneEnvironment.NoAA:SceneEnvironment.MSAA
                        antialiasingQuality:quality===1?SceneEnvironment.Medium:SceneEnvironment.High
                        tonemapMode:[SceneEnvironment.TonemapModeAces,SceneEnvironment.TonemapModeFilmic,SceneEnvironment.TonemapModeHejlDawson,SceneEnvironment.TonemapModeLinear][project.tono??0]??SceneEnvironment.TonemapModeAces
                        aoStrength:win.effects&&quality>=2&&!ssgiEnabled?Math.max(0,Math.min(100,project.vista?.ao??28)):0
                        aoDistance:Math.max(1,(project.vista?.radioAO??2)*100);aoDither:true
                    }
                    Model {
                        visible:editing&&page===0&&showGrid;castsShadows:false;receivesShadows:false
                        position:Qt.vector3d(Math.round(focusPoint.x)*100,0,Math.round(focusPoint.z)*100)
                        eulerRotation.x:-90
                        geometry:GridGeometry {horizontalLines:151;verticalLines:151;horizontalStep:100;verticalStep:100}
                        materials:DefaultMaterial {lighting:DefaultMaterial.NoLighting;diffuseColor:"#a5a5a5";opacity:.32}
                    }
                    Node {
                        id:rig
                        property bool game:(playing||page===1)&&cameraCount>0
                        property int initial:items.findIndex(o=>o.tipo==="jugador"&&o.activo!==false)
                        property int subject:playing?player:initial
                        property bool follow:game&&subject>=0&&!!items[subject]&&cameraObject.seguir!==false
                        function point(o){return Qt.vector3d(o.x,o.y,o.z)}
                        function aim(i){
                            const o=items[i],node=i<nodes.count?nodes.objectAt(i):null
                            const k=(cameraObject.alturaMira??90)/100
                            const h=o.alto||1,b=node?.modelBounds
                            // Los GLB pueden tener el pivote en los pies o en el centro.
                            const y=b&&b.y>b.x?(b.x+(b.y-b.x)*k)*h:(k-.5)*h
                            return Qt.vector3d(0,y,0)
                        }
                        property int base:initial>=0?initial:subject
                        property vector3d arm:follow?point(cameraObject).minus(point(items[base])).minus(aim(base)):Qt.vector3d(0,0,0)
                        property real radius:follow?arm.length():0
                        position:(!game?focusPoint.times(100):!follow?point(cameraObject).times(100):
                            (playing?focusPoint:point(items[subject])).plus(aim(subject)).times(100)).plus(playing?director.jitter:Qt.vector3d(0,0,0))
                        // La órbita solo aporta el movimiento del ratón/mando.
                        // El brazo determina la posición, nunca el giro manual.
                        eulerRotation:game&&!playing?Qt.vector3d(0,0,0):Qt.vector3d(pitch,yaw,0)
                        OrthographicCamera {id:ortho;z:distance*100;horizontalMagnification:6/distance;verticalMagnification:6/distance;clipFar:500000}
                        PerspectiveCamera {
                            id:cam
                            position:!rig.game?Qt.vector3d(0,0,distance*100):
                                rig.arm.times(100*(playing&&safeDistance>=0&&rig.radius>0?safeDistance/rig.radius:1))
                            eulerRotation:{
                                if(!rig.game)return Qt.vector3d(0,0,0)
                                const r=cameraObject.rot||[0,0,0],a=rig.arm
                                if(rig.follow&&cameraObject.apuntarJugador===true&&rig.radius>0)
                                    return Qt.vector3d(-Math.atan2(a.y,Math.hypot(a.x,a.z)),Math.atan2(a.x,a.z),r[2]).times(180/Math.PI)
                                return Qt.vector3d(r[0],r[1],r[2]).times(180/Math.PI)
                            }
                            clipNear:5;clipFar:Math.max(10000,(project.vista?.far||1000)*100)
                            fieldOfView:rig.game?(cameraObject.fov||project.fov||60):project.fov||60;frustumCullingEnabled:true
                        }
                    }
                    DirectionalLight {
                        eulerRotation:Qt.vector3d(-win.sunAngle,project.vista?.azimut??-34,0)
                        color:win.sunlight[win.look]
                        brightness:lights?win.sunPower:0
                        ambientColor:!lights?"white":win.useProbe?"#171a22":"#656c7a"
                        castsShadow:lights&&quality>0&&project.vista?.sombras!==false
                        shadowMapFar:Math.max(5,Math.min(1000,project.vista?.distanciaSombras??120))*100
                        lockShadowmapTexels:true
                        shadowBias:Math.max(0,project.vista?.sesgoSombra??12)
                        pcfFactor:Math.max(.1,project.vista?.suavidadSombra??2)
                        csmNumSplits:quality>=2&&project.vista?.cascadas!==false?1:0
                        csmSplit1:.18;csmBlendRatio:.1
                        softShadowQuality:quality>=2?Light.PCF8:Light.PCF4
                        shadowMapQuality:quality>1?Light.ShadowMapQualityHigh:Light.ShadowMapQualityMedium
                    }
                    Node {id:meshRoot}
                    Repeater3D {
                        model:win.accents
                        delegate:PointLight {
                            required property var modelData
                            position:modelData.pos;color:modelData.color
                            brightness:Math.min(7,1.8+Math.sqrt(modelData.rank))
                            quadraticFade:.7;linearFade:.15
                        }
                    }
                    Repeater3D {
                        id:nodes;model:items.length
                        delegate:Node {
                            id:entity;required property int index
                            property var overrides:({})
                            property var spec:Object.keys(overrides).length?Object.assign({},items[index],overrides):(items[index]||{})
                            property bool split:!!spec.modelo&&spec.pieza>=0
                            property bool custom:!spec.modelo&&!!spec.forma&&!["caja","cilindro","cono","esfera","vacio"].includes(spec.forma)
                            property var part:split?motor.mesh(spec.modelo,spec.pieza,meshRoot):custom?motor.mesh(":/forms/"+spec.forma,0,meshRoot):null
                            property bool layerOff:editing&&win.layers.includes(spec.capa||"Default")
                            property bool layerOn:!layerOff
                            onLayerOffChanged:reset()
                            property int objectIndex:index
                            property bool marker:spec.tipo==="camara"
                            Loader3D {
                                active:entity.marker&&editing&&page===0&&gizmos&&entity.objectIndex===selected&&
                                    !(entity.spec.apuntarJugador&&entity.spec.seguir!==false&&rig.initial>=0)
                                sourceComponent:Component {
                                    Node {
                                        // La cámara de Qt mira hacia su eje local -Z.
                                        Model {
                                            source:"#Cube";z:-75;scale:Qt.vector3d(.018,.018,.9)
                                            castsShadows:false
                                            materials:DefaultMaterial {lighting:DefaultMaterial.NoLighting;diffuseColor:"#58ffda"}
                                        }
                                        Model {
                                            source:"#Cone";z:-130;eulerRotation.x:-90;scale:Qt.vector3d(.13,.22,.13)
                                            castsShadows:false
                                            materials:DefaultMaterial {lighting:DefaultMaterial.NoLighting;diffuseColor:"#58ffda"}
                                        }
                                    }
                                }
                            }
                            function turn(r){eulerRotation=Qt.vector3d(r[0]*57.29578,r[1]*57.29578,r[2]*57.29578)}
                            function reset(){
                                position=Qt.vector3d((spec.x||0)*100,(spec.y||0)*100,(spec.z||0)*100)
                                turn(spec.rot||[0,0,0])
                                scale=Qt.vector3d(1,1,1)
                                visible=spec.activo!==false&&spec.visible!==false&&!spec.oculto&&!layerOff
                            }
                            onSpecChanged:if(!playing&&!director.preview)reset()
                            Component.onCompleted:reset()
                            property alias surface:surfaceMaterial
                            Model {
                                castsShadows:entity.spec.sombra!==false&&!entity.marker
                                visible:(!entity.spec.modelo||entity.split)&&(!entity.marker||page===0&&gizmos&&!director.preview&&!playing)&&entity.spec.forma!=="vacio"
                                pickable:!playing
                                source:entity.split||entity.custom?"":({"esfera":"#Sphere","cilindro":"#Cylinder","cono":"#Cone"})[entity.spec.forma]||"#Cube"
                                geometry:entity.part?.geometry||null
                                scale:entity.marker?Qt.vector3d(.45,.32,.6):Qt.vector3d(entity.spec.ancho||1,entity.spec.alto||1,entity.spec.fondo||1).times(entity.split||entity.custom?100:1)
                                materials:Surface {id:surfaceMaterial;ownerNode:entity}
                            }
                            Loader3D {
                                active:entity.spec.luz>0&&lights
                                sourceComponent:entity.spec.foco?spot:bulb
                                Component {
                                    id:bulb
                                    PointLight {
                                        brightness:entity.spec.luz;color:entity.spec.colorLuz||"#ffdfaa"
                                        quadraticFade:entity.spec.alcanceLuz>0?16/Math.pow(entity.spec.alcanceLuz,2):1
                                        castsShadow:!!entity.spec.sombraLuz&&quality>0
                                        shadowMapFar:(entity.spec.alcanceLuz||20)*100
                                    }
                                }
                                Component {
                                    id:spot
                                    SpotLight {
                                        brightness:entity.spec.luz;color:entity.spec.colorLuz||"#ffdfaa"
                                        quadraticFade:entity.spec.alcanceLuz>0?16/Math.pow(entity.spec.alcanceLuz,2):1
                                        coneAngle:Math.max(1,Math.min(175,entity.spec.conoLuz??55))
                                        innerConeAngle:coneAngle*.65
                                        castsShadow:!!entity.spec.sombraLuz&&quality>0
                                        shadowMapFar:(entity.spec.alcanceLuz||20)*100
                                    }
                                }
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
                            property alias boxNode:colliderNode
                            ColliderView {id:colliderNode;spec:entity.spec;index:entity.index}
                            function syncAudio(contact=false){
                                if(playing&&spec.activo!==false&&spec.audio?.clip&&(contact||spec.audio.alIniciar))
                                    director.audio(spec.audio,index,"object:"+index)
                            }
                            property string fullModel:!split&&spec.modelo?spec.modelo:""
                            property url optimizedSource:{
                                let revision=win.modelRevision,projectFile=win.file
                                return fullModel?motor.modelUrl(fullModel):""
                            }
                            property var motion:modelLoader.item?.controller||null
                            property vector2d modelBounds:win.isActor(spec)&&fullModel?motor.actorBounds(optimizedSource):Qt.vector2d(0,0)
                            Loader3D {
                                id:modelLoader
                                active:!!entity.fullModel&&!!entity.optimizedSource.toString()&&entity.visible
                                sourceComponent:Component {
                                    RuntimeLoader {
                                        id:runtimeModel
                                        property MotionPlayer controller:MotionPlayer {entityNode:entity}
                                        function setupTracks(){
                                            if(status===RuntimeLoader.Success&&win.isActor(entity.spec))controller.initialize(runtimeModel)
                                        }
                                        Component.onCompleted:Qt.callLater(setupTracks)
                                        onSourceChanged:{controller.tracks=[];Qt.callLater(setupTracks)}
                                        source:entity.optimizedSource
                                        scale:Qt.vector3d(100*(entity.spec.ancho||1),100*(entity.spec.alto||1),100*(entity.spec.fondo||1))
                                        onStatusChanged:if(status===RuntimeLoader.Success)Qt.callLater(setupTracks);else if(status===RuntimeLoader.Error)Qt.callLater(()=>{
                                            if(status===RuntimeLoader.Error){
                                                win.status=entity.fullModel+": "+errorString
                                                if(uiTest)console.error("Error GLB",errorString)
                                            }
                                        })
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
                        if(paused||playing&&director.locked)return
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
                Gizmo {anchors.fill:parent;visible:editing&&page===0&&gizmos&&!colliderEdit}
                BoxHandles {id:handles;anchors.fill:parent;visible:editing&&page===0&&boxSelected&&colliderEdit}
                Rectangle {
                    visible:playing&&actors.length>1&&!director.locked&&!director.hideHud;anchors.top:parent.top;anchors.horizontalCenter:parent.horizontalCenter
                    anchors.topMargin:8;color:"#0e1a2a";radius:5;border.color:"#2c465e"
                    Row {anchors.margins:5;spacing:4;Repeater {
                        model:actors
                        BarButton {required property var modelData;required property int index
                            text:items[modelData.index]?.nombre||"Personaje";symbol:index===controlled?"play":"";lit:index===controlled
                            onClicked:switchActor(index)}
                    }}
                }
                Label {visible:playing&&!director.hideHud;anchors.top:parent.top;anchors.right:parent.right;anchors.margins:15;text:director.trText("Vida")+" "+Math.ceil(health)+"   ·   "+director.trText("Puntos")+" "+score+(actors.length>1?"   ·   Tab cambia personaje":"");font.pixelSize:14;color:"white"}
                Rectangle {anchors.fill:parent;color:"black";opacity:director.fade;visible:opacity>0}
                ColumnLayout {
                    anchors.horizontalCenter:parent.horizontalCenter;anchors.bottom:parent.bottom;anchors.bottomMargin:36
                    width:parent.width*.75;visible:(playing||director.preview)&&!paused
                    Label {
                        visible:!!gameplay.prompt&&!director.locked;Layout.alignment:Qt.AlignHCenter
                        text:gameplay.prompt;padding:8;font.pixelSize:17;color:"white";background:Rectangle{color:"#bf10151f";radius:6}
                    }
                    ProgressBar {visible:gameplay.progress>0&&!director.locked;value:gameplay.progress;Layout.alignment:Qt.AlignHCenter}
                    Label {
                        visible:director.subtitles&&!!director.caption
                        Layout.fillWidth:true;horizontalAlignment:Text.AlignHCenter;wrapMode:Text.Wrap;padding:8
                        text:(director.names&&director.speaker?director.trText(director.speaker,director.language)+": ":"")+director.trText(director.caption,director.language)
                        font.pixelSize:director.fontSize;color:"white";background:Rectangle{color:"black";opacity:director.opacityText;radius:5}
                    }
                    Repeater {
                        model:director.options
                        Button {required property var modelData;Layout.alignment:Qt.AlignHCenter;text:director.trText(modelData.texto);onClicked:{director.next(modelData);arena.forceActiveFocus()}}
                    }
                    Label {visible:!!director.sequence;Layout.alignment:Qt.AlignRight;text:director.trText("Espacio · Omitir")}
                }
                Label {anchors.left:parent.left;anchors.top:parent.top;anchors.margins:14;visible:stats&&!soloJuego;text:(view.renderStats.fps?view.renderStats.fps+" FPS":"En reposo")+"   ·   "+view.effectiveTextureSize.width+" × "+view.effectiveTextureSize.height+(fsr?"  FSR 1":"");color:"white"}
                Rectangle {
                    visible:playing&&paused;anchors.fill:parent;color:"#b010131a"
                    MouseArea {anchors.fill:parent}
                    ColumnLayout {
                        anchors.centerIn:parent;spacing:12;width:320
                        Label {text:director.trText(message||"Pausa");font.pixelSize:22;wrapMode:Text.Wrap;Layout.fillWidth:true}
                        Tool {text:director.trText("Continuar");Layout.fillWidth:true;onClicked:{paused=false;message="";arena.forceActiveFocus()}}
                        Tool {text:director.trText("Gráficos");Layout.fillWidth:true;onClicked:graphics.open()}
                        Tool {text:director.trText("Audio, idiomas y partida");Layout.fillWidth:true;onClicked:studio.open()}
                        RowLayout {
                            Tool {text:director.trText("Guardar partida");Layout.fillWidth:true;onClicked:gameplay.save()}
                            Tool {text:director.trText("Cargar partida");Layout.fillWidth:true;onClicked:gameplay.load()}
                        }
                        Tool {text:director.trText(soloJuego?"Salir":"Volver al editor");Layout.fillWidth:true;onClicked:soloJuego?Qt.quit():run()}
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
    function checkDrag(){
        const b=colliderBox(obj)
        if(b.size[1]<=obj.alto||Math.abs(b.pos[1]-(b.size[1]-obj.alto)/2)>.0001||history.length!==2){Qt.exit(25);return}
        console.log("Arrastre comprobado",b.size[1],b.pos[1])
    }
    function frameObject(){if(obj){focusPoint=Qt.vector3d(obj.x,obj.y,obj.z);distance=2.5*Math.max(obj.ancho||1,obj.alto||1,obj.fondo||1)}}
    Dialog {
        id:graphics;title:"Gráficos Vulkan";modal:true;anchors.centerIn:parent;width:400;standardButtons:Dialog.Close
        ColumnLayout {
            anchors.fill:parent
            Label {text:gpu;Layout.fillWidth:true;wrapMode:Text.Wrap;color:"#91ced5"}
            RowLayout {
                Layout.fillWidth:true
                Label {text:"Iluminación";Layout.fillWidth:true}
                ComboBox {Layout.preferredHeight:26;model:win.looks;currentIndex:win.look;onActivated:setting("perfilLuz",currentIndex)}
            }
            Label {text:"Antialiasing y sombras"}
            ComboBox {Layout.preferredHeight:26;Layout.fillWidth:true;model:["Bajo · sin sombras","Medio · MSAA 2×","Alto · MSAA 4× + AO"];currentIndex:quality;onActivated:setting("calidadNativa",currentIndex)}
            RowLayout {
                Label {text:"Límite de FPS";Layout.fillWidth:true}
                ComboBox {model:["Sin límite","30","45","60","75","90","120","144","165","240"]
                    currentIndex:project.limiteFPS?model.indexOf(String(project.limiteFPS)):0
                    onActivated:setting("limiteFPS",Number(currentText)||0)}
            }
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
                page=0;selected=1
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
            if(Qt.application.arguments.includes("--garage")){
                if(!soloJuego){
                    studio.open()
                    const cues=studio.subtitles("WEBVTT\n\n00:01.100 --> 00:02.500\nUno\n\n2\n00:00:03,000 --> 00:00:04,000\nDos")
                    if(cues.length!==2||cues[0].t!==1.1||cues[1].valor!=="Dos"){Qt.exit(69);return}
                    studio.csv('id,es,en\nTEST,"uno, dos",test')
                    if(director.trText("TEST","es")!=="uno, dos"||director.trText("TEST","fr")!=="uno, dos"){Qt.exit(70);return}
                    undo()
                    director.play("Entrada",true);director.seek(1.5)
                    if(Math.abs(gameplay.pos(6).y-2.5)>.01){Qt.exit(61);return}
                    director.finish(false);studio.close()
                    if(!motor.exportGame(project,destinoPrueba)||!run()){Qt.exit(62);return}
                }
                function frames(count,input){
                    keys=input
                    for(let k=0;k<count;k++)updateGame(1/60)
                }
                frames(1,{KeyE:true})
                if(director.options.length!==2){console.error(gameplay.prompt,status);Qt.exit(63);return}
                director.next(director.options[0])
                frames(2,{})
                frames(40,{KeyE:true})
                if(gameplay.gameState["item:llave"]!==1){console.error(gameplay.prompt,status);Qt.exit(64);return}
                frames(44,{KeyW:true});frames(1,{KeyE:true})
                if(!director.useCamera){console.error(gameplay.prompt,focusPoint,status);Qt.exit(65);return}
                if(soloJuego)frames(190,{})
                else frames(1,{Space:true})
                if(gameplay.gameState["quest:garaje"]!=="completada"||director.locked){Qt.exit(66);return}
                run()
                if(!run()){Qt.exit(67);return}
                gameplay.load()
                if(gameplay.gameState["quest:garaje"]!=="completada"||gameplay.pos(6).y<3.49||nodes.objectAt(5).visible){Qt.exit(68);return}
                console.log("Garaje Java comprobado",soloJuego)
                Qt.exit(0);return
            }
            if(Qt.application.arguments.includes("--script-components")&&destinoPrueba&&file===destinoPrueba+"/componentes.json"){
                selected=1
                openComponent({kind:"control"},false)
                sourceText.text=sourceText.text.replace("KeyW","KeyI")
                if(!applyCode()){Qt.exit(51);return}
                selected=3;setProp("comportamiento","flotar")
                openComponent({kind:"comportamiento"},false)
                sourceText.text=sourceText.text.replace("0.5 * Math.sin","1.5 * Math.sin")
                if(!applyCode()){Qt.exit(52);return}
                openComponent({kind:"script"},false)
                sourceText.text=sourceText.text.replace('if (game.down("usar"))','if (game.pressed("usar")) self.rotate(1,0,0); if(false)')
                if(!applyCode()||!save(false)){Qt.exit(53);return}
                load(file)
                if(!run()){Qt.exit(54);return}
                keys={KeyW:true};updateGame(.016)
                if(Math.abs(focusPoint.z)>.001){Qt.exit(55);return}
                keys={KeyI:true,KeyE:true}
                for(let i=0;i<15;i++)updateGame(.016)
                let n=nodes.objectAt(3)
                if(focusPoint.z>-.2||n.y<100||n.eulerRotation.x<50){Qt.exit(56);return}
                run()
                if(!motor.exportGame(project,destinoPrueba)){Qt.exit(57);return}
                console.log("Componentes Java comprobados")
                selected=1
            }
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
            if(Qt.application.arguments.includes("--colliders")){
                if(!grouped){toolbar.execute("Componente","Box Collider");frameObject()}
                else applyColliders("malla")
            }
            if(Qt.application.arguments.includes("--actor-box")){
                for(let index of [5,7,8]){
                    select(index,false);toolbar.execute("Componente","Box Collider")
                    if(!boxSelected||!colliderEdit){Qt.exit(30);return}
                }
                select(5,false)
                updateCollision({ancho:.8,alto:1.6,fondo:1.4,pos:[0,-.2,.2]})
                if(!run()){Qt.exit(31);return}
                let row
                for(let i=0;i<180;i++)row=motor.tick(1/60,0,-3,false,{},{} )[0]
                if(Math.abs(row[2]-1)>.01||Math.abs(row[3]+3)>.02){console.error(row);Qt.exit(32);return}
                switchActor(1)
                for(let i=0;i<120;i++)row=motor.tick(1/60,3,0,false,{},{} )[0]
                if(Math.abs(row[1]-3)>.02||Math.abs(row[2]-1)>.01){console.error(row);Qt.exit(33);return}
                run()
                console.log("Cajas de personajes comprobadas")
            }
            if(Qt.application.arguments.includes("--camera-test")){
                select(items.findIndex(o=>o.tipo==="camara"),false)
                // Una cámara lateral con giro propio no debe recentrarse al controlar al actor.
                const original={x:obj.x,y:obj.y,z:obj.z,rot:obj.rot}
                inspector.applyTransform({x:3,y:4,z:5,rot:[-.3,.2,.1]})
                const marker=nodes.objectAt(selected),expected=marker.scenePosition
                const forward=marker.forward,up=marker.up
                function matches(offset){
                    return cam.scenePosition.minus(expected.plus(offset)).length()<.02&&
                        cam.forward.dotProduct(forward)>.99999&&cam.up.dotProduct(up)>.99999
                }
                page=1
                if(!matches(Qt.vector3d(0,0,0))||!run()||!matches(Qt.vector3d(0,0,0))){Qt.exit(65);return}
                const origin=focusPoint.times(1)
                keys={KeyW:true}
                for(let i=0;i<8;i++)updateGame(1/60)
                if(!matches(focusPoint.minus(origin).times(100))){
                    console.error("Seguimiento",expected,cam.scenePosition,origin,focusPoint,cam.forward,forward,cam.up,up,yaw,pitch)
                    Qt.exit(66);return
                }
                run()
                inspector.applyTransform(original)
                setProp("apuntarJugador",true)
                toolbar.execute("Componente","Box Collider")
                if(!boxSelected||!run()){console.error(selected,boxSelected,status,JSON.stringify(obj));Qt.exit(61);return}
                const start=rig.point(cameraObject),target=rig.position.times(.01)
                console.log("Cámara",start,target,cam.scenePosition.times(.01),safeDistance,rig.radius)
                if(Math.abs(target.y-1.8)>.002||cam.scenePosition.times(.01).minus(start).length()>.002||
                   cam.forward.dotProduct(target.minus(start).normalized())<.999){Qt.exit(62);return}
                run()
                setProp("z",-6)
                if(!run()||safeDistance<5||safeDistance>=5.5){Qt.exit(63);return}
                run()
                applyColliders("none")
                if(!run()||Math.abs(cam.scenePosition.z+600)>.02){Qt.exit(64);return}
                console.log("Encuadre y colisión de cámara comprobados")
            }
            if(Qt.application.arguments.includes("--door")){
                select(1,false);select(2,true)
                if(batch.parts.length!==2){Qt.exit(26);return}
                applyColliders("caja")
                if(!items[1].colision.activa||!items[2].colision.activa){Qt.exit(27);return}
                undo();select(0,false);applyColliders("caja")
                if(items[0].colision.activa||batch.parts.length!==3||!run()){Qt.exit(28);return}
                let result
                for(let i=0;i<180;i++)result=motor.tick(1/60,0,-3,false,{},{} )[0]
                console.log("Puerta comprobada",result[2],result[3])
                if(Math.abs(result[2]-1)>.01||Math.abs(result[3]+3.15)>.02){Qt.exit(29);return}
                run()
            }
            if(Qt.application.arguments.includes("--verify")){
                if(!run()){console.error(status);Qt.exit(21);return}
                let result
                for(let i=0;i<180;i++)result=motor.tick(1/60,0,0,false,{},{} )[0]
                console.log("Prueba de suelo",result[2],"cuerpos",motor.bodyCount())
                if(!isFinite(result[2])||result[2]<items[player].y-2){Qt.exit(22);return}
                run()
            }
            if(Qt.application.arguments.includes("--frame")){frameObject();focusPoint.y+=.9;yaw=8;pitch=-5}
            if(Qt.application.arguments.includes("--animator")){
                bottom=3;assets.collapsed=false
                Qt.callLater(()=>{
                    const panel=assets.motionPanel
                    if(!panel.tracks.length){console.error("Sin pistas");Qt.exit(34);return}
                    panel.assign(0);panel.change({start:0,end:Math.min(1,panel.duration)})
                    panel.slotKey="walk";panel.assign(panel.tracks.length-1)
                    panel.slotKey="action:usar";panel.assign(0)
                    const m=panel.controller
                    m.reset();m.step(.1,false,false,{},{})
                    if(m.state!=="idle"){Qt.exit(35);return}
                    m.step(.2,true,false,{},{})
                    if(m.state!=="walk"||m.activeClip!==panel.tracks.length-1){Qt.exit(36);return}
                    m.step(.1,true,false,{usar:true},{})
                    if(m.state!=="action:usar"||m.activeClip!==0){Qt.exit(37);return}
                    console.log("Animator comprobado",panel.tracks.length,m.tracks[0].timeline.currentFrame)
                    m.step(panel.duration+1,false,false,{usar:true},{usar:true})
                    m.step(.1,false,false,{usar:true},{usar:true})
                    if(m.state!=="idle"||m.tracks[0].timeline.currentFrame!==100){Qt.exit(38);return}
                    if(Qt.application.arguments.includes("--test-input")){
                        panel.slotKey="run";panel.assign(0)
                        panel.change({mezcla:.2,capa:{clip:1,peso:.5,huesos:["Root"]},eventos:[{t:.01,nombre:"paso"}]})
                        if(!run()){Qt.exit(39);return}
                        keys={KeyW:true}
                        for(let i=0;i<6;i++)updateGame(.016)
                        if(m.state!=="walk"){console.error("Walk",m.state);Qt.exit(40);return}
                        keys={KeyW:true,ShiftLeft:true};updateGame(.016)
                        if(m.state!=="run"){Qt.exit(41);return}
                        keys={KeyE:true};updateGame(.016)
                        if(m.state!=="action:usar"){Qt.exit(42);return}
                        console.log("Entrada Animator comprobada")
                        run()
                    }
                    panel.slotKey="idle";panel.preview=true
                })
            }
            if(Qt.application.arguments.includes("--small")){win.width=960;win.height=600;command("Render")}
            if(Qt.application.arguments.includes("--menu"))toolbar.openGroup(toolbar,"Ventana")}
    }
    Component.onCompleted: {
        if(rutaInicial)load(rutaInicial)
        if(editing&&!prueba&&!uiTest)restoreWorkspace()
        if(soloJuego) {run();if(!playing)Qt.exit(4)}
        else if(prueba){
            add("Suelo");add("Jugador");add("Cámara");add("Esfera");setProp("x",3)
            setProp("comportamiento","girar")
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
