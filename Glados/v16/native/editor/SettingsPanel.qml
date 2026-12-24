import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Item {
    id:settings
    property var fields:({
        "Jugador":[["Andar","jugador","andar",3.5],["Correr","jugador","correr",7]],
        "Cámara":[["Campo visual","", "fov",60],["Plano lejano","vista","far",1000]],
        "Mundo":[["Gravedad","mundo","gravedad",-20],["Salto","mundo","salto",7],["Capa del jugador","mundo","capa",1],["Máscara del jugador","mundo","mascara",65535]],
        "Físicas":[["Radio","mundo","radio",.35],["Altura","mundo","altoCuerpo",2],["Escalón","mundo","escalon",.45],["Gravedad del mundo","mundo","gravedad",-20]],
        "Jugabilidad":[["Velocidad del tiempo","mundo","escalaTiempo",1],["Límite de caída","mundo","caidaLimite",-20]],
        "Iluminación":[["Brillo solar","","solNativo",1.5],["Luz ambiente","vista","ambiente",.47],["Elevación sol","vista","elevacion",48],["Azimut sol","vista","azimut",-34],
            ["Emisión global","vista","emisionGlobal",.52],["Luces de neón","vista","lucesEmisivas",0],
            ["Sombras","vista","sombras",true],["Cascadas · Alto / TAA","vista","cascadas",true],["Alcance sombras (m)","vista","distanciaSombras",120],
            ["Sesgo sombra","vista","sesgoSombra",12],["Suavidad sombra","vista","suavidadSombra",2],
            ["Oclusión ambiental","vista","ao",28],["Radio AO (m)","vista","radioAO",2],
            ["Muestras RTX","raytracing","muestras",1],["Rebotes RTX","raytracing","rebotes",2],["Distancia RTX","raytracing","distancia",100],["Reflejos RTX","raytracing","reflejos",true],["Sombras RTX","raytracing","sombras",true]],
        "Cielo":[["Color del fondo","vista","fondo","#232b39"],["Mostrar cielo","vista","mostrarCielo",false],["Giro HDR","vista","giroHDR",0]],
        "Niebla":[["Densidad","vista","niebla",0],["Color","vista","nieblaColor","#596575"],["Inicio","vista","nieblaCerca",10],["Fin","vista","nieblaLejos",120]],
        "Render":[["Bloom","efectos","bloom",false],["Intensidad","efectos","fuerza",.5],["Umbral bloom","efectos","umbralBloom",1.25],["Exposición","vista","exposicion",1],
            ["FXAA","efectos","fxaa",false],["Nitidez","efectos","nitidez",.12],
            ["Reflejos SSR","efectos","ssr",false],["Pasos SSR","efectos","pasosSSR",48],
            ["Iluminación SSGI","efectos","ssgi",false],["Rebote GI","efectos","reboteGI",4],
            ["Profundidad de campo","efectos","dof",false],["Foco","efectos","dofFoco",18],
            ["Viñeta","efectos","vineta",false],["Contraste","efectos","contraste",1],["Saturación","efectos","saturacion",1]],
        "Rendimiento":[["Resolución adaptable","","adaptativa",false],["FPS objetivo","","fpsObjetivo",60],["Escala mínima (%)","","resolucionMinima",60],["FSR 1","","fsrNativo",false]],
        "Audio":[["Volumen general","audio","volumen",1]]
    })
    ScrollView {
        visible:side===1;anchors.fill:parent;clip:true;contentWidth:availableWidth
        ColumnLayout {
            width:parent.width;spacing:4
            GridLayout {
                Layout.fillWidth:true;columns:settings.width<282?2:3;columnSpacing:3;rowSpacing:3
                Repeater {
                    model:toolbar.sections
                    BarButton {
                        required property string modelData
                        Layout.fillWidth:true;Layout.preferredWidth:85;horizontalPadding:2;font.pixelSize:11
                        text:toolbar.display(modelData);lit:section===modelData
                        onClicked:command(modelData)
                    }
                }
            }
            Label {text:toolbar.display(section);font.weight:Font.DemiBold;color:"#b6a8ff";padding:6}
            Repeater {
                model:settings.fields[section]||[]
                RowLayout {
                    required property var modelData
                    property string group:modelData[1]
                    property string key:modelData[2]
                    property var val:(group?project[group]:project)?.[key]??modelData[3]
                    function change(v){if(group)setting(group,Object.assign({},project[group],{[key]:v}));else setting(key,v)}
                    Layout.fillWidth:true;Layout.margins:2
                    Label{text:modelData[0];Layout.fillWidth:true}
                    BarButton {visible:typeof modelData[3]==="boolean";lit:!!parent.val;text:lit?"Sí":"No";Layout.preferredWidth:45;onClicked:parent.change(!lit)}
                    Entry{
                        visible:typeof modelData[3]!=="boolean";Layout.preferredWidth:108;text:String(parent.val)
                        onEditingFinished:{
                            let v=typeof modelData[3]==="number"?Number(text.replace(",",".")):text
                            if(v!==parent.val&&(typeof v!=="number"||isFinite(v)))parent.change(v)
                            text=Qt.binding(()=>String(parent.val))
                        }
                    }
                }
            }
            RowLayout {
                visible:section==="Cielo"||section==="Iluminación";Layout.fillWidth:true;Layout.margins:2
                Label {text:"Perfil";Layout.fillWidth:true}
                ComboBox {Layout.preferredHeight:25;Layout.preferredWidth:140;model:win.looks;currentIndex:win.look;onActivated:setting("perfilLuz",currentIndex)}
            }
            RowLayout {
                visible:section==="Cielo";Layout.fillWidth:true;Layout.margins:2
                Label {text:"Entorno HDR";Layout.fillWidth:true}
                BarButton {text:project.entornoHDR?"Cambiar":"Importar";Layout.preferredWidth:72;onClicked:win.importMap("entornoHDR")}
                BarButton {visible:!!project.entornoHDR;symbol:"delete";onClicked:setting("entornoHDR","")}
            }
            RowLayout {
                visible:section==="Render";Layout.fillWidth:true;Layout.margins:2
                Label {text:"Tonemap";Layout.fillWidth:true}
                ComboBox {Layout.preferredHeight:25;Layout.preferredWidth:140;model:["ACES","Filmic","Hejl-Dawson","Lineal"];currentIndex:project.tono??0;onActivated:setting("tono",currentIndex)}
            }
            ComboBox {Layout.preferredHeight:25;visible:section==="Interfaz";Layout.fillWidth:true;model:toolbar.layouts;currentIndex:layoutIndex;onActivated:layoutPreset(currentIndex)}
            CheckBox {visible:section==="Depuración";text:"Mostrar estadísticas";checked:stats;onClicked:stats=checked}
            CheckBox {visible:section==="Depuración";text:"Mostrar colisiones";checked:collisions;onClicked:collisions=checked}
            Label {Layout.fillWidth:true;wrapMode:Text.Wrap;padding:8;text:gpu;color:"#b9c9de"}
        }
    }
    ColumnLayout {
        visible:side===2;anchors.fill:parent;anchors.margins:9
        Label {text:"Asistente · Anthropic";font.bold:true}
        Entry{id:keyField;Layout.fillWidth:true;echoMode:TextInput.Password;placeholderText:"Clave API · solo durante esta sesión"}
        Entry{id:modelName;Layout.fillWidth:true;text:"claude-sonnet-5-6";placeholderText:"Modelo"}
        Label {Layout.fillWidth:true;wrapMode:Text.Wrap;text:"Al enviar, solo tu consulta se comparte con Anthropic. Se aplican las tarifas de tu cuenta."}
        ScrollView {Layout.fillWidth:true;Layout.fillHeight:true
            TextArea {id:reply;readOnly:true;selectByMouse:true;wrapMode:TextEdit.Wrap}
        }
        TextArea {id:prompt;Layout.fillWidth:true;Layout.preferredHeight:100;placeholderText:"Escribe tu consulta…";wrapMode:TextEdit.Wrap}
        BarButton {id:send;text:"Enviar";Layout.fillWidth:true;onClicked:{enabled=false;reply.text="Esperando respuesta…";motor.ask(keyField.text,modelName.text,prompt.text)}}
        Connections {target:motor;function onAnswer(text){reply.text=text;send.enabled=true}}
    }
}
