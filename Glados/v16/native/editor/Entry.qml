import QtQuick
import QtQuick.Controls
TextField {
    id:e
    implicitHeight:23
    implicitWidth:85
    padding:3;leftPadding:7;rightPadding:5
    selectByMouse:true;clip:true
    color:"#dbe6f5";placeholderTextColor:"#8193ac"
    background:Rectangle{
        radius:4;color:e.activeFocus?"#0c1826":"#0d1624"
        border.color:e.activeFocus?"#52dabc":e.hovered?"#50617a":"#253349"
    }
}
