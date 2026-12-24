import QtQuick
import QtQuick.Controls
Button {
    id: b
    property bool lit:false
    property bool tab:false
    property string hint:""
    property string symbol:""
    property bool primary:false
    property color ink:primary?"#092722":lit?"#65ead0":hovered?"white":"#c0cde0"
    implicitHeight:tab?29:23
    implicitWidth:Math.ceil(contentItem.implicitWidth)+horizontalPadding*2
    horizontalPadding:tab?10:7
    padding:1
    opacity:enabled?1:.48
    ToolTip.visible:hovered&&hint!==""
    ToolTip.text:hint
    ToolTip.delay:500
    background:Rectangle{
        radius:b.tab?0:4
        color:b.primary?(b.hovered?"#88ffe0":"#58dfbf"):b.down?"#305569":b.hovered?"#29394f":b.lit?(b.tab?"#182939":"#19423f"):b.flat||b.tab?"transparent":"#202e42"
        Rectangle{visible:b.tab&&b.lit;anchors.bottom:parent.bottom;width:parent.width;height:2;color:"#59e4c4"}
    }
    contentItem:Item{
        implicitWidth:line.implicitWidth;implicitHeight:16
        Row {
            id:line;anchors.centerIn:parent;spacing:5
            Glyph {visible:b.symbol!=="";name:b.symbol;ink:b.ink;anchors.verticalCenter:parent.verticalCenter}
            Text {visible:!!b.text;text:b.text;font:b.font;color:b.ink;anchors.verticalCenter:parent.verticalCenter}
        }
    }
}
