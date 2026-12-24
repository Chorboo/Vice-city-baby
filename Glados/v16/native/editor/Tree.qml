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
            Row {
                anchors.right:parent.right;anchors.rightMargin:5;anchors.verticalCenter:parent.verticalCenter
                Label {text:tree.count;anchors.verticalCenter:parent.verticalCenter;color:"#8599b6";font.pixelSize:11}
                BarButton {symbol:"more";flat:true;hint:"Organizar jerarquía"
                    onClicked:toolbar.show(this,["Contraer todo","Expandir todo","Mostrar selección"],(_,i)=>{
                        let f={}
                        if(i===0)for(let o of items)if(o.padre)f[o.padre]=true
                        folded=f
                        if(i===2&&obj){
                            filter.text=""
                            Qt.callLater(()=>tree.positionViewAtIndex(tree.model.findIndex(row=>row[0]===selected),ListView.Center))
                        }
                    })}
            }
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
                property int indent:4+modelData[1]*13
                Glyph {visible:modelData[2];x:parent.indent;anchors.verticalCenter:parent.verticalCenter;width:13;name:folded[entry.uid]?"right":"down"}
                Glyph {x:parent.indent+16;anchors.verticalCenter:parent.verticalCenter;width:13
                    name:modelData[2]?"folder":entry.tipo==="camara"?"camera":entry.luz?"sun":entry.particulas?"star":"cube"
                    ink:selection.includes(idx)?"#69f0d1":modelData[2]?"#b5a3ff":"#829bbb"}
                Label {
                    anchors.fill:parent;leftPadding:parent.indent+34;rightPadding:10
                    verticalAlignment:Text.AlignVCenter;elide:Text.ElideRight
                    text:entry.nombre||"Objeto"
                    color:entry.oculto?"#728299":selection.includes(idx)?"#a0ffeb":"#d2dded"
                }
                    MouseArea{
                        anchors.fill:parent;acceptedButtons:Qt.LeftButton|Qt.RightButton
                        onClicked:m=>{
                        if(m.button===Qt.LeftButton&&modelData[2]&&m.x<24+14*modelData[1]){
                            win.select(idx,!!(m.modifiers&(Qt.ShiftModifier|Qt.ControlModifier)))
                            folded=Object.assign({},folded,{[entry.uid]:!folded[entry.uid]})
                            arena.forceActiveFocus()
                            return
                        }
                        if(m.button!==Qt.RightButton||!selection.includes(idx))win.select(idx,!!(m.modifiers&(Qt.ShiftModifier|Qt.ControlModifier)))
                        arena.forceActiveFocus()
                        if(m.button===Qt.RightButton){
                            let menu=["Duplicar","Borrar","Agrupar","Desagrupar","Añadir script"]
                            if(batch.parts.length)menu.push("Box Collider","Malla exacta por pieza","Quitar colisión")
                            toolbar.show(this,menu,k=>{
                                if(k==="Malla exacta por pieza")win.applyColliders("malla")
                                else if(k==="Quitar colisión")win.applyColliders("none")
                                else toolbar.execute("Herramientas",k)
                            })
                        }
                    }
                    onDoubleClicked:frameObject()
                }
            }
        }
    }
}
