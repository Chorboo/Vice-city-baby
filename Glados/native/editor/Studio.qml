import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Dialog {
    id:studioWindow
    title:playing?"Partida · Audio e idiomas":"Director · Secuencias y narrativa"
    width:Math.min(win.width-40,1020);height:Math.min(win.height-50,640)
    x:(win.width-width)/2;y:win.height-height-20
    modal:playing
    standardButtons:Dialog.Close
    property string sequence:""
    property string dialogue:""
    property int track:-1
    property int line:-1
    property real zoom:60
    property var config:project.director?.[sequence]||({})
    property var tracks:config.pistas||[]
    property var lines:project.dialogos?.[dialogue]||[]
    property var kinds:["camara","transformacion","animacion","audio","voz","subtitulo","evento","propiedad","visible","fundido","hud","secuencia"]
    property var langs:Array.from(new Set(["es","en"].concat(Object.keys(project.traducciones||{}),director.language,director.voices)))
    property string feedback:""
    onOpened:{
        tabs.currentIndex=playing?3:0
        sequence=Object.keys(project.director||{})[0]||""
        dialogue=Object.keys(project.dialogos||{})[0]||""
        track=-1;line=-1;feedback=""
        if(!playing){
            director.mix=project.mezcla||{};director.language=project.idiomas?.texto||"es"
            director.voices=project.idiomas?.voz||director.language;director.interfaceLanguage=project.idiomas?.interfaz||director.language
        }
    }
    onClosed:{if(director.preview)director.finish(false)}
    function store(key,name,value){
        if(!editing||!name)return
        if(director.preview)director.finish(false)
        setting(key,Object.assign({},project[key]||{},{[name]:value}))
    }
    function change(values){store("director",sequence,Object.assign({},config,values))}
    function update(i,value){
        const all=tracks.slice()
        if(value?.claves)value.claves.sort((a,b)=>a.t-b.t)
        if(value)all[i]=Object.assign({},all[i]||{},value)
        else all.splice(i,1)
        change({pistas:all})
        track=value?i:-1
        clipData.text=JSON.stringify(all[track]||{},null,2)
    }
    function insertClip(kind){
        const c={tipo:kind,t:+scrub.value.toFixed(3),duracion:2,destino:obj?.uid||""}
        switch(kind){
        case "camara":c.transicion=.4;c.fov=60;break
        case "transformacion":c.claves=obj?.anims?.[0]?.claves||[key(0),key(2)];break
        case "animacion":c.clip=0;break
        case "voz":case "audio":c.clip=obj?.audio?.clip||"";c.volumen=1;c.entrada=0;c.salida=0;break
        case "subtitulo":c.valor="TEXTO";c.quien="";break
        case "evento":c.accion="evento";c.valor="marca";c.permanente=false;break
        case "propiedad":c.campo="luz";c.desde=0;c.valor=2;break
        case "fundido":c.desde=0;c.valor=1;break
        case "secuencia":c.valor="";break
        default:c.valor=true
        }
        update(tracks.length,c)
    }
    function key(t){
        return {t,x:obj?.x||0,y:obj?.y||0,z:obj?.z||0,rot:obj?.rot||[0,0,0],ancho:obj?.ancho||1,alto:obj?.alto||1,fondo:obj?.fondo||1}
    }
    function editLine(i,value){
        let all=lines.slice()
        if(value)all[i]=value
        else all.splice(i,1)
        store("dialogos",dialogue,all)
        line=value?i:-1;lineData.text=JSON.stringify(all[line]||{},null,2)
    }
    function readJson(input,callback){
        try{const data=JSON.parse(input.text);if(!data||Array.isArray(data)||typeof data!=="object")throw Error("Se necesita un objeto");callback(data);feedback="Aplicado"}
        catch(e){feedback=String(e)}
    }
    function subtitles(text){
        const result=[]
        function seconds(v){return v.replace(",",".").split(":").reduce((t,s)=>60*t+Number(s),0)}
        for(let block of text.replace(/\r/g,"").split(/\n\s*\n/)){
            let m=block.match(/([\d:.,]+)\s+-->\s+([\d:.,]+)[^\n]*\n([\s\S]+)/)
            if(!m)continue
            let t=seconds(m[1]),d=seconds(m[2])-t
            if(d>0&&t>=0)result.push({tipo:"subtitulo",t,duracion:d,valor:m[3].trim()})
        }
        return result
    }
    function csv(text){
        let rows=[],row=[],value="",quoted=false
        for(let i=0;i<=text.length;i++){
            let c=text[i]??"\n"
            if(c==='"'){
                if(quoted&&text[i+1]==='"'){value+='"';i++}
                else quoted=!quoted
            }else if(!quoted&&(c===","||c==="\n")){
                row.push(value);value=""
                if(c==="\n"){if(row[0])rows.push(row);row=[]}
            }else if(c!=="\r")value+=c
        }
        if(quoted||rows.length<2)throw Error("CSV inválido: id,es,en,…")
        let data=JSON.parse(JSON.stringify(project.traducciones||{})),head=rows.shift()
        for(let r of rows)for(let j=1;j<head.length;j++){
            if(!r[j])continue
            const lang=head[j]
            if(!/^[a-z]{2,3}(-[\w]+)*$/i.test(lang))throw Error("Idioma inválido")
            if(!data[lang])data[lang]={}
            data[lang][r[0]]=r[j]
        }
        setting("traducciones",data)
    }
    function exportCsv(){
        const langs=Object.keys(project.traducciones||{}),keys=new Set()
        for(let lang of langs)for(let key of Object.keys(project.traducciones[lang]))keys.add(key)
        const quote=x=>'"'+String(x??"").replace(/"/g,'""')+'"'
        const rows=[["id"].concat(langs)]
        for(let key of keys)rows.push([key].concat(langs.map(l=>project.traducciones[l][key])))
        const name=motor.input("Archivo CSV nuevo","textos.csv")
        if(name&&motor.store(name,rows.map(r=>r.map(quote).join(",")).join("\n"),false,false))refresh()
    }
    component JsonBox:ScrollView {
        property alias text:field.text
        Layout.fillHeight:true;Layout.fillWidth:true;clip:true
        TextArea {id:field;font.family:"monospace";selectByMouse:true;wrapMode:TextEdit.Wrap}
    }
    ColumnLayout {
        anchors.fill:parent
        TabBar {
            id:tabs;Layout.fillWidth:true
            Repeater {
                model:["Pistas","Diálogos","Traducciones","Mezclador","Accesibilidad","Estado"]
                TabButton {required property string modelData;required property int index;text:modelData;enabled:!playing||index>=3}
            }
        }
        StackLayout {
            Layout.fillHeight:true;Layout.fillWidth:true;currentIndex:tabs.currentIndex
            ColumnLayout {
                RowLayout {
                    ComboBox {model:Object.keys(project.director||{});currentIndex:model.indexOf(sequence);onActivated:{director.finish(false);sequence=currentText;track=-1}}
                    BarButton {text:"+ Secuencia";onClicked:{
                        let name=motor.input("Nueva secuencia","")
                        if(name&&!project.director?.[name]){store("director",name,{duracion:10,pistas:[]});sequence=name;track=-1}
                    }}
                    Label {text:"Duración (s)"}
                    SpinBox {from:1;to:7200;editable:true;value:config.duracion||10;onValueModified:change({duracion:value})}
                    CheckBox {text:"Al iniciar";checked:!!config.inicio;onClicked:change({inicio:checked})}
                    CheckBox {text:"Conservar";checked:!!config.conservar;onClicked:change({conservar:checked})}
                    CheckBox {text:"Bloquear";checked:config.bloquear!==false;onClicked:change({bloquear:checked})}
                }
                RowLayout {
                    enabled:!!sequence
                    ComboBox {id:kind;model:kinds}
                    BarButton {text:"+ Pista";onClicked:insertClip(kind.currentText)}
                    BarButton {text:"SRT / VTT";onClicked:{
                        const clips=subtitles(motor.text(motor.input("Ruta del recurso de subtítulos","")))
                        if(clips.length)change({pistas:tracks.concat(clips),duracion:Math.max(config.duracion,Math.ceil(clips.at(-1).t+clips.at(-1).duracion))})
                        else feedback="No se encontraron subtítulos."
                    }}
                    BarButton {text:director.previewPlaying?"Pausa":"Vista previa";onClicked:{
                        if(!director.preview)director.play(sequence,true)
                        director.previewPlaying=!director.previewPlaying
                    }}
                    BarButton {text:"Parar";onClicked:director.finish(false)}
                    Slider {id:scrub;Layout.fillWidth:true;from:0;to:config.duracion||10;value:director.cursor
                        onMoved:{let t=value;if(!director.preview)director.play(sequence,true);director.seek(t)}}
                    Label {text:scrub.value.toFixed(2)+" s"}
                }
                RowLayout {
                    Layout.fillHeight:true
                    ColumnLayout {
                        Layout.fillWidth:true
                        Label {text:"Selecciona un objeto y añade una pista. Arrastra los bloques para cambiar el inicio."}
                        Flickable {
                            id:lanes;clip:true;Layout.fillHeight:true;Layout.fillWidth:true
                            contentWidth:Math.max(width,(config.duracion||10)*zoom+140);contentHeight:tracks.length*36+30
                            ScrollBar.horizontal:ScrollBar{}
                            ScrollBar.vertical:ScrollBar{}
                            Repeater {
                                model:tracks
                                Rectangle {
                                    id:lane;required property var modelData;required property int index
                                    y:index*36;width:lanes.contentWidth;height:34;color:track===index?"#285350":"#172339"
                                    Label {x:6;anchors.verticalCenter:parent.verticalCenter;text:lane.modelData.tipo}
                                    Rectangle {
                                        x:120+lane.modelData.t*zoom;width:Math.max(14,lane.modelData.duracion*zoom);height:30;y:2;radius:4
                                        color:({audio:"#875628",voz:"#885486",camara:"#336ab0",evento:"#933e59"})[lane.modelData.tipo]||"#257b72"
                                        Label {anchors.centerIn:parent;width:parent.width-8;elide:Text.ElideRight;text:lane.modelData.destino||String(lane.modelData.valor||lane.modelData.clip||lane.modelData.tipo)}
                                        MouseArea {
                                            anchors.fill:parent;drag.target:parent;drag.axis:Drag.XAxis;drag.minimumX:120
                                            onPressed:{track=lane.index;clipData.text=JSON.stringify(lane.modelData,null,2)}
                                            onReleased:{let t=Math.round((parent.x-120)/zoom*30)/30;if(Math.abs(t-lane.modelData.t)>.001)studioWindow.update(lane.index,{t})}
                                        }
                                    }
                                }
                            }
                            Rectangle {x:120+scrub.value*zoom;width:2;height:parent.contentHeight;color:"#ffbb71"}
                        }
                        RowLayout {
                            Label {text:"Zoom"} Slider {from:10;to:220;value:60;onMoved:zoom=value}
                            CheckBox {text:"Ocultar HUD";checked:!!config.ocultarHUD;onClicked:change({ocultarHUD:checked})}
                            CheckBox {text:"Bucle";checked:!!config.bucle;onClicked:change({bucle:checked})}
                        }
                    }
                    ColumnLayout {
                        Layout.preferredWidth:320;Layout.fillHeight:true;enabled:track>=0
                        Label {text:"Propiedades del clip · segundos"}
                        RowLayout {
                            visible:tracks[track]?.tipo==="transformacion"
                            ComboBox {id:curve;model:["lineal","suave","paso","entrada","salida"]}
                            BarButton {text:"+ Clave";enabled:obj?.uid===tracks[track]?.destino;onClicked:{
                                let c=tracks[track],t=Math.max(0,Math.min(c.duracion,scrub.value-c.t))
                                const k=Object.assign(key(t),{curva:curve.currentText})
                                studioWindow.update(track,{claves:c.claves.filter(x=>Math.abs(x.t-t)>.001).concat([k])})
                            }}
                        }
                        JsonBox {id:clipData}
                        RowLayout {
                            BarButton {text:"Aplicar";onClicked:readJson(clipData,v=>studioWindow.update(track,v))}
                            BarButton {text:"Duplicar";onClicked:studioWindow.update(tracks.length,tracks[track])}
                            BarButton {text:"Eliminar";onClicked:studioWindow.update(track,null)}
                        }
                    }
                }
            }
            ColumnLayout {
                RowLayout {
                    ComboBox {model:Object.keys(project.dialogos||{});currentIndex:model.indexOf(dialogue);onActivated:{dialogue=currentText;line=-1}}
                    BarButton {text:"+ Diálogo";onClicked:{
                        const id=motor.input("Nombre del diálogo","")
                        if(id&&!project.dialogos?.[id]){store("dialogos",id,[]);dialogue=id;line=-1}
                    }}
                    BarButton {enabled:!!dialogue;text:"+ Frase";onClicked:editLine(lines.length,{quien:obj?.nombre||"",texto:"TEXTO",voz:{es:"",en:""},auto:false,duracion:3,opciones:[]})}
                    BarButton {enabled:line>=0;text:"+ Respuesta";onClicked:readJson(lineData,v=>{v.opciones=(v.opciones||[]).concat([{texto:"OPCION",siguiente:-1,evento:""}]);editLine(line,v)})}
                }
                RowLayout {
                    ListView {
                        Layout.fillHeight:true;Layout.preferredWidth:360;clip:true;model:lines
                        delegate:ItemDelegate {
                            required property int index;required property var modelData;width:ListView.view.width
                            text:index+" · "+modelData.quien+": "+director.trText(modelData.texto);highlighted:line===index
                            onClicked:{line=index;lineData.text=JSON.stringify(modelData,null,2)}
                        }
                    }
                    JsonBox {id:lineData}
                }
                RowLayout {
                    Label {text:"siguiente: número de frase (−1 para salir)";Layout.fillWidth:true}
                    BarButton {enabled:line>=0;text:"Aplicar";onClicked:readJson(lineData,v=>editLine(line,v))}
                    BarButton {enabled:line>=0;text:"Eliminar";onClicked:editLine(line,null)}
                }
            }
            ColumnLayout {
                Label {text:"Tablas por idioma. CSV: id,es,en,fr,… · Las claves también sirven para acciones y subtítulos."}
                JsonBox {id:translations;text:JSON.stringify(project.traducciones||{es:{},en:{}},null,2)}
                RowLayout {
                    BarButton {text:"Aplicar";onClicked:readJson(translations,v=>setting("traducciones",v))}
                    BarButton {text:"Importar CSV";onClicked:{
                        try{csv(motor.text(motor.input("Ruta CSV en proyecto","textos.csv")));translations.text=JSON.stringify(project.traducciones,null,2)}
                        catch(e){feedback=String(e)}
                    }}
                    BarButton {text:"Exportar CSV";onClicked:exportCsv()}
                }
            }
            ColumnLayout {
                Repeater {
                    model:director.buses
                    RowLayout {
                        id:channel;required property string modelData;property real gain:director.mix[modelData]??1
                        Label {text:channel.modelData;Layout.preferredWidth:130}
                        Slider {Layout.fillWidth:true;from:0;to:1;value:channel.gain;onMoved:director.volume(channel.modelData,value)}
                        Label {text:Math.round(channel.gain*100)+" %";Layout.preferredWidth:65}
                        BarButton {text:"Silencio";lit:channel.gain===0;onClicked:director.volume(channel.modelData,channel.gain?0:1)}
                    }
                }
                BarButton {visible:editing;text:"Guardar mezcla en proyecto";onClicked:setting("mezcla",director.mix)}
            }
            ColumnLayout {
                Repeater {
                    model:["interfaceLanguage","language","voices"]
                    RowLayout {
                        id:locale;required property int index;required property string modelData
                        Label {text:["Interfaz","Subtítulos","Voces"][locale.index];Layout.preferredWidth:140}
                        ComboBox {model:langs;currentIndex:model.indexOf(director[locale.modelData]);onActivated:director[locale.modelData]=currentText}
                    }
                }
                CheckBox {text:"Mostrar subtítulos";checked:director.subtitles;onClicked:director.subtitles=checked}
                CheckBox {text:"Nombre del hablante";checked:director.names;onClicked:director.names=checked}
                CheckBox {text:"Descripciones de sonidos";checked:director.descriptions;onClicked:director.descriptions=checked}
                RowLayout {
                    Label {text:"Tamaño"} Slider {from:12;to:44;stepSize:1;value:director.fontSize;onMoved:director.fontSize=value}
                    Label {text:"Fondo"} Slider {from:0;to:1;value:director.opacityText;onMoved:director.opacityText=value}
                }
                BarButton {visible:editing;text:"Guardar idiomas predeterminados";onClicked:setting("idiomas",{interfaz:director.interfaceLanguage,texto:director.language,voz:director.voices,base:project.idiomas?.base||"es"})}
            }
            ColumnLayout {
                CheckBox {text:"Registrar eventos en consola";checked:gameplay.debug;onClicked:gameplay.debug=checked}
                ScrollView {
                    Layout.fillWidth:true;Layout.fillHeight:true
                    TextArea {readOnly:true;text:JSON.stringify({partida:gameplay.gameState,historial:director.history},null,2)+"\n"+win.consoleText}
                }
            }
        }
        Label {text:feedback;color:"#ffcc8a";Layout.fillWidth:true;wrapMode:Text.Wrap}
    }
}
