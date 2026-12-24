import QtQuick
import QtQuick.Controls
Button {
    id: b
    property bool lit:false
    property bool tab:false
    property string hint:""
    implicitHeight:23
    implicitWidth:Math.ceil(contentItem.implicitWidth)+horizontalPadding*2
    horizontalPadding:tab?11:7
    padding:1
    opacity:enabled?1:.48
    ToolTip.visible:hovered&&hint!==""
    ToolTip.text:hint
    ToolTip.delay:500
    background:Rectangle{
        radius:2;border.width:b.flat||b.tab?0:1;border.color:b.lit?"#265274":"#242424"
        color:b.down?"#25547a":b.hovered?"#606060":b.tab?(b.lit?"#3b3b3b":"transparent"):b.lit?"#316795":b.flat?"transparent":"#505050"
    }
    contentItem:Text{
        text:b.text;font:b.font;color:b.lit?"#ffffff":"#dedede"
        horizontalAlignment:Text.AlignHCenter;verticalAlignment:Text.AlignVCenter
    }
}
