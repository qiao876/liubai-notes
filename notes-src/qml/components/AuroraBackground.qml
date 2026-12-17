import QtQuick

Item {
    Rectangle {
        anchors.fill: parent
        gradient: Gradient {
            GradientStop {
                position: 0
                color: "#e9eeff"
            }
            GradientStop {
                position: 0.52
                color: "#f4eaff"
            }
            GradientStop {
                position: 1
                color: "#e8f6ff"
            }
        }
    }
    Canvas {
        id: lights
        anchors.fill: parent
        onWidthChanged: requestPaint()
        onHeightChanged: requestPaint()
        onPaint: {
            const c = getContext("2d");
            c.reset();
            const spots = [[0.08, 0.12, 0.58, "#7085b9ff"], [0.88, 0.18, 0.48, "#65e2afff"], [0.72, 0.94, 0.55, "#608fddea"]];
            for (const p of spots) {
                const x = width * p[0], y = height * p[1], r = Math.max(width, height) * p[2];
                const g = c.createRadialGradient(x, y, 0, x, y, r);
                g.addColorStop(0, p[3]);
                g.addColorStop(1, "transparent");
                c.fillStyle = g;
                c.fillRect(0, 0, width, height);
            }
        }
    }
}
