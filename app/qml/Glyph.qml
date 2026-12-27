import QtQuick
import QtQuick.Shapes

Shape {
    id: glyph
    required property string path
    required property color tint
    implicitWidth: 24
    implicitHeight: 24
    ShapePath {
        fillColor: "transparent"
        strokeColor: glyph.tint
        strokeWidth: 1.8
        capStyle: ShapePath.RoundCap
        joinStyle: ShapePath.RoundJoin
        PathSvg { path: glyph.path }
    }
}
