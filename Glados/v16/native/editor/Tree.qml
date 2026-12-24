import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
Rectangle {
    color:"#151f30";clip:true
    ColumnLayout {
        anchors.fill:parent;spacing:2
        Rectangle {
            Layout.fillWidth:true;height:29;color:"#101b2b"
            BarButton {symbol:"tree";text:"Jerarquía";lit:true;tab:true}
        }
        RowLayout {
            Layout.fillWidth:true;Layout.leftMargin:4;Layout.rightMargin:4
            BarButton {symbol:"plus";text:"Crear";onClicked:toolbar.create(this)}
            Entry {id:filter;placeholderText:"Buscar o t:etiqueta";Layout.fillWidth:true;Layout.preferredHeight:22}
        }
        ListView {
            id:tree;Layout.fillWidth:true;Layout.fillHeight:true;clip:true
            ScrollBar.vertical:ScrollBar{}
            model:{
                let q=filter.text.toLowerCase(),children=new Map(),rows=[],ids=new Set(items.map(o=>o.uid))
                items.forEach((o,i)=>{
                    let p=ids.has(o.padre)?o.padre:""
                    if(!children.has(p))children.set(p,[])
                    children.get(p).push(i)
                })
                let seen=new Set()
                function walk(parent,depth){
                    for(let i of children.get(parent)||[]){
                        if(seen.has(i))continue
                        seen.add(i)
                        let o=items[i],group=children.has(o.uid),key=q.startsWith("t:")?o.etiqueta:o.nombre
                        if(!q||(key||"").toLowerCase().includes(q.startsWith("t:")?q.slice(2):q))rows.push([i,q?0:depth,group])
                        if(group&&(q||!folded[o.uid]))walk(o.uid,depth+1)
                    }
                }
                walk("",0);return rows
            }
            delegate:Rectangle {
                required property var modelData
                property int idx:modelData[0]
                property var entry:items[idx]||({})
                width:tree.width;height:19
                color:selection.includes(idx)?"#1d4b4c":hover.hovered?"#25364c":"transparent"
                HoverHandler{id:hover}
                Label {
                    anchors.fill:parent;leftPadding:4+modelData[1]*14;rightPadding:10
                    verticalAlignment:Text.AlignVCenter;elide:Text.ElideRight
                    text:(modelData[2]?(folded[entry.uid]?"▸  ▱  ":"▾  ▱  "):"    ⬡  ")+(entry.nombre||"Objeto")
                    color:entry.oculto?"#888":"#d2dded"
                }
                MouseArea{
                    anchors.fill:parent;acceptedButtons:Qt.LeftButton|Qt.RightButton
                    onClicked:m=>{
                        if(modelData[2]&&m.x<24+14*modelData[1]){folded=Object.assign({},folded,{[entry.uid]:!folded[entry.uid]});return}
                        win.select(idx,m.modifiers&Qt.ControlModifier);arena.forceActiveFocus()
                        if(m.button===Qt.RightButton)toolbar.show(this,["Duplicar","Borrar","Agrupar","Desagrupar","Añadir script"],k=>toolbar.execute("Herramientas",k))
                    }
                    onDoubleClicked:frameObject()
                }
            }
        }
    }
}
