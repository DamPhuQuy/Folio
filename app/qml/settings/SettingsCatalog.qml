pragma ComponentBehavior: Bound

import QtQuick

QtObject {
    required property FolioSettings settings
    readonly property var sections: ["General", "Appearance", "Writing", "Cursor", "Paper", "Storage & Recovery"]
    readonly property var pens: ["Calligraphy", "Pen", "Highlighter"]
    readonly property var tools: ["Calligraphy", "Pen", "Eraser", "Highlighter", "Select", "Line", "Arrow", "Rectangle", "Ellipse", "Text", "Laser"]
    readonly property var cursorTools: ["Calligraphy", "Pen", "Highlighter", "Eraser"]
    readonly property var devices: ["Mouse", "Stylus"]
    readonly property var fields: build(settings.themeNames)

    // Show the values used by the ink engine while preserving saved Custom settings.
    readonly property var effective: {
        const values = Object.assign({}, settings.values)
        for (const pen of pens) {
            const p = pen.toLowerCase()
            const preset = values[p + "Preset"]
            if (preset !== "custom") {
                const numbers = preset === "responsive" ? [3, 2, 8] : preset === "smooth" ? [15, 6, 25] : [9, 4, 18]
                values[p + "Smoothing"] = numbers[0]
                values[p + "Trail"] = numbers[1]
                values[p + "Settle"] = numbers[2]
            }
            const curve = values[p + "Curve"]
            if (curve !== "custom")
                values[p + "Midpoint"] = curve === "soft" ? 75 : curve === "firm" ? 25 : 50
        }
        return values
    }

    function build(themes) {
        const list = []
        let section = "General"
        let filter = ""
        function add(key, label, keywords, options, labels) {
            list.push({ key, label, section, filter, keywords, options, labels })
        }
        function number(key, label, keywords, min, max, step, suffix) {
            add(key, label, keywords, { min, max, step, suffix })
        }
        add("startup", "On startup", "khoi dong phien tab restore previous session",
            ["continue", "blank", "restore"], ["Continue last document", "New blank document", "Restore previous session"])
        add("reduceMotion", "Reduce motion", "giam chuyen dong animation")
        add("highContrast", "High contrast", "tuong phan accessibility")
        section = "Appearance"
        add("theme", "Theme", "giao dien chu de toi sang dark light", ["System", "Light", "Dark", "Paper", "Graphite"].concat(themes))
        add("adaptivePaper", "Adaptive Paper", "giay toi dark original paper")
        add("accent", "Accent", "mau nhan selection", "color")
        add("desk", "Around the page", "mau nen desk", "color")
        add("toolbar", "Toolbar", "mau thanh cong cu", "color")
        add("sidebar", "Sidebar", "mau thu vien", "color")
        add("layout", "Workspace", "bo cuc tap trung focus", ["Standard", "Minimal", "Focus"])
        add("scale", "Interface scale", "ty le giao dien zoom", [85, 90, 100, 110, 125, 150],
            ["85%", "90%", "100%", "110%", "125%", "150%"])
        add("density", "Spacing", "mat do khoang cach", ["Comfortable", "Compact"])
        add("iconSize", "Icon size", "kich thuoc bieu tuong", ["Small", "Medium", "Large"])
        add("pageSide", "Page controls", "vi tri dieu huong trang", ["Left", "Right"])
        add("tabBar", "Tabs", "thanh the", ["Auto", "Always", "Hidden"])
        add("focusPosition", "Focus handle", "tap trung diem cham", ["Left", "Center", "Right"])
        section = "Writing"
        add("rememberLastUsed", "Remember last used", "nho cong cu gan nhat")
        add("defaultTool", "Default tool", "but mac dinh", tools.map((_, i) => i), tools)
        number("eraserWidth", "Eraser diameter", "tay xoa duong kinh", 1, 30, 0.5, " mm")
        add("segmentEraser", "Erase segments", "tay theo doan whole stroke")
        add("lassoMode", "Lasso selection", "chon vung box")
        for (const pen of pens) {
            filter = pen
            const p = pen.toLowerCase()
            const h = p === "highlighter"
            number(p + "Width", "Width", "do day thickness size net but", h ? 1 : 0.1, h ? 20 : 4, h ? 0.5 : 0.1, " mm")
            add(p + "Color", "Ink color", "mau muc", "color")
            for (let i = 1; i <= 3; ++i)
                add(p + "Quick" + i, "Quick color " + i, "mau nhanh", "color")
            if (h) number("highlighterOpacity", "Highlight opacity", "do dam to sang", 5, 80, 1, "%")
            add(p + "Preset", "Feel", "cam giac viet preset", ["natural", "responsive", "smooth", "custom"],
                ["Natural", "Responsive", "Smooth", "Custom"])
            number(p + "Smoothing", "Smoothing", "lam muot", 0, 30, 1, " ms")
            number(p + "Trail", "Maximum trail", "do bam dau but", 0, 12, 1, " px")
            number(p + "Settle", "Settling time", "on dinh", 1, 50, 1, " ms")
            add(p + "Pressure", "Use pen pressure", "luc nhan")
            add(p + "Curve", "Pressure curve", "duong cong luc", ["linear", "soft", "firm", "custom"],
                ["Linear", "Soft", "Firm", "Custom"])
            number(p + "Midpoint", "Pressure at midpoint", "luc diem giua", 0, 100, 1, "%")
            number(p + "Minimum", "Minimum pressure", "nguong luc", 0, 20, 1, "%")
            number(p + "Sensitivity", "Sensitivity", "do nhay", 25, 200, 1, "%")
            number(p + "TaperStart", "Taper start", "thuon dau net", 0, 100, 1, "%")
            number(p + "TaperEnd", "Taper end", "thuon cuoi net", 0, 100, 1, "%")
        }
        filter = "Pen buttons"
        for (const i of [1, 2]) {
            add("button" + i + "Action", "Button " + i, "nut than but nut hong", ["eraser", "lasso", "pan", "undo", "redo", "switch", "off"],
                ["Eraser", "Lasso", "Pan", "Undo", "Redo", "Switch pens", "Off"])
            add("button" + i + "Mode", "Button " + i + " mode", "giu chuyen doi nut but", ["hold", "toggle"], ["Hold", "Toggle"])
        }
        section = "Cursor"
        for (const device of devices) {
            for (const tool of cursorTools) {
                filter = device + " " + tool
                const p = device.toLowerCase() + tool
                add(p + "Style", "Cursor", "con tro kieu", ["default", "dot", "ring", "crosshair", "outline", "hidden"],
                    ["Default", "Dot", "Ring", "Crosshair", "Brush outline", "Hidden"])
                number(p + "Size", "Size", "kich thuoc", 4, 64, 1, " px")
                number(p + "Border", "Border", "vien", 1, 4, 1, " px")
                number(p + "Opacity", "Opacity", "do trong suot", 10, 100, 1, "%")
                add(p + "Color", "Cursor color", "mau con tro", "color")
                add(p + "Contrast", "Contrast outline", "tuong phan", ["auto", "on", "off"], ["Auto", "On", "Off"])
                add(p + "Hover", "Show while hovering", "re but")
                add(p + "Contact", "Show on contact", "cham but")
                add(p + "Zoom", "Follow page zoom", "phong to")
            }
        }
        section = "Paper"
        filter = ""
        add("paperSize", "Page size", "kho giay", ["letter", "legal", "tabloid", "a0", "a1", "a2", "a3", "a4", "a5", "a6", "a7", "a8"],
            ["Letter", "Legal", "Tabloid", "A0", "A1", "A2", "A3", "A4", "A5", "A6", "A7", "A8"])
        add("paperOrientation", "Orientation", "huong trang", ["portrait", "landscape"], ["Portrait", "Landscape"])
        add("paperPattern", "Pattern and spacing", "kieu giay khoang cach dong ke",
            ["blank", "ruled", "ruled10", "ruled15", "ruled20", "ruled30", "ruled40", "dotted10", "dotted20", "graph",
                "isometric", "math", "math10", "math15", "math20", "math30", "math40", "music", "todo"],
            ["Blank", "Ruled", "Ruled 10", "Ruled 15", "Ruled 20", "Ruled 30", "Ruled 40", "Dots 10", "Dots 20",
                "Graph", "Isometric", "Math", "Math 10", "Math 15", "Math 20", "Math 30", "Math 40", "Music", "To-do"])
        add("paperColor", "Paper color", "mau giay", "color")
        add("paperMargins", "Margin lines", "duong le")
        add("alwaysDefaultPaper", "Always use default paper", "mac dinh them trang")
        return list
    }
}
