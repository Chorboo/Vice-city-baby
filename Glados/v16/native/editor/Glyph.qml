import QtQuick
import QtQuick.Shapes

Item {
    id:g
    property string name:""
    property color ink:"#abbcd2"
    implicitWidth:15;implicitHeight:width
    Shape {
        width:24;height:24;scale:g.width/24;transformOrigin:Item.TopLeft
        preferredRendererType:Shape.CurveRenderer
        ShapePath {
            strokeColor:g.ink;fillColor:"transparent";strokeWidth:1.75
            capStyle:ShapePath.RoundCap;joinStyle:ShapePath.RoundJoin
            PathSvg {path:({
                mark:"M20 6L12 2 3 7V17L12 22 21 17V11H12V15H16L12 17 7 14V9L12 6 16 8",
                cube:"M12 2L21 7V17L12 22 3 17V7Z M3 7L12 12 21 7M12 12V22",
                tree:"M4 3H10V9H4ZM14 14H20V20H14ZM7 9V17H14",
                folder:"M2 5H9L12 8H22V19H2Z",
                search:"M17 10A7 7 0 1 1 3 10A7 7 0 1 1 17 10M15 15L21 21",
                save:"M4 3H16L21 8V21H3V3ZM8 3V9H16V3M7 21V14H17V21",
                upload:"M3 15V20H21V15M12 15V3M6 9L12 3 18 9",
                layers:"M2 7L12 2 22 7 12 12ZM2 12L12 17 22 12M2 17L12 22 22 17",
                layout:"M2 4H22V20H2ZM16 4V20M2 14H16",
                play:"M6 3L21 12 6 21Z",pause:"M8 5V19M16 5V19",step:"M4 5L15 12 4 19ZM19 5V19",stop:"M5 5H19V19H5Z",
                move:"M12 2V22M2 12H22M9 5L12 2 15 5M9 19L12 22 15 19M5 9L2 12 5 15M19 9L22 12 19 15",
                rotate:"M4 10A8.5 8.5 0 1 1 5 17M3 4V11H10",
                scale:"M3 3H9M3 3V21H21V15M12 12L21 3M14 3H21V10",
                hand:"M7 12V5Q9 2 11 5V11V3Q13 1 15 4V11V6Q18 4 18 7V12V9Q21 8 21 11V16L17 22H9L2 12Q3 9 7 12",
                snap:"M4 4V13A8 8 0 0 0 20 13V4H15V13A3 3 0 0 1 9 13V4ZM4 8H9M15 8H20",
                undo:"M4 10H14Q21 10 21 19M10 4L4 10 10 16",redo:"M20 10H10Q3 10 3 19M14 4L20 10 14 16",
                grid:"M3 3H21V21H3ZM9 3V21M15 3V21M3 9H21M3 15H21",
                sun:"M17 12A5 5 0 1 1 7 12A5 5 0 1 1 17 12M12 2V4M12 20V22M2 12H4M20 12H22M5 5L6 6M18 18L19 19M5 19L6 18M18 6L19 5",
                audio:"M3 9H7L13 4V20L7 15H3ZM16 8Q20 12 16 16M19 5Q25 12 19 19",
                star:"M10 3Q10 12 2 13Q10 14 10 22Q11 14 19 13Q11 12 10 3ZM19 2V8M16 5H22",
                camera:"M2 7H7L9 4H15L17 7H22V20H2ZM16 13A4 4 0 1 1 8 13A4 4 0 1 1 16 13",
                pulse:"M2 12H7L10 4 14 20 17 12H22",
                code:"M7 6L2 12 7 18M17 6L22 12 17 18M14 3L10 21",
                console:"M4 5L11 12 4 19M13 19H21",
                key:"M12 3L21 12 12 21 3 12Z",
                controls:"M3 6H8M12 6H21M3 12H14M18 12H21M3 18H6M10 18H21M8 4V8H12V4ZM14 10V14H18V10ZM6 16V20H10V16Z",
                lock:"M5 10H19V21H5ZM8 10V7A4 4 0 1 1 16 7V10M12 14V17",
                unlock:"M5 10H19V21H5ZM8 10V7A4 4 0 1 1 16 7M12 14V17",
                material:"M21 12A9 9 0 1 1 3 12A9 9 0 1 1 21 12M4 14Q13 16 17 5",
                plus:"M12 5V19M5 12H19",down:"M6 9L12 15 18 9",right:"M9 6L15 12 9 18",
                focus:"M8 3H3V8M16 3H21V8M3 16V21H8M16 21H21V16M9 9H15V15H9Z",
                copy:"M9 9H21V21H9ZM5 15H3V3H15V5",
                delete:"M3 6H21M9 6V3H15V6M6 6L7 21H17L18 6M10 10V17M14 10V17",
                sphere:"M21 12A9 9 0 1 1 3 12A9 9 0 1 1 21 12M3 12C6 6 18 6 21 12M3 12C6 18 18 18 21 12M12 3C15 6 15 18 12 21M12 3C9 6 9 18 12 21",
                trigger:"M12 2L20 6V18L12 22 4 18V6ZM8 12H16M12 8V16",
                more:"M5 12H6M11 12H12M17 12H18"
            })[g.name]||""}
        }
    }
}
