"""Clip Studio Paint deep-charcoal QSS theme and 4-column studio layout for Krita."""

from pathlib import Path
from PyQt5.QtCore import Qt
from PyQt5.QtWidgets import QApplication, QDockWidget, QToolBar

CSP_DARK_QSS = """
/* Clip Studio Paint Pro Deep-Charcoal Theme for Krita */
QMainWindow, QWidget {
    background-color: #2b2b2b;
    color: #d4d4d4;
    font-size: 11px;
}

QMainWindow::separator {
    background-color: #181818;
    width: 2px;
    height: 2px;
}

QDockWidget {
    border: 1px solid #1a1a1a;
    color: #cfcfcf;
    titlebar-close-icon: none;
}

QDockWidget::title {
    background-color: #242424;
    padding: 2px 6px;
    border-bottom: 1px solid #161616;
    font-size: 10px;
    font-weight: 600;
    color: #bdbdbd;
    text-align: left;
}

QTabBar::tab {
    background-color: #232323;
    color: #9e9e9e;
    border: 1px solid #181818;
    border-bottom: none;
    padding: 3px 8px;
    margin-right: 1px;
    font-size: 10px;
}

QTabBar::tab:selected {
    background-color: #323232;
    color: #ececec;
    border-top: 2px solid #4a7eb5;
}

QTabBar::tab:hover:!selected {
    background-color: #2c2c2c;
    color: #dcdcdc;
}

QToolBar {
    background-color: #252525;
    border-bottom: 1px solid #161616;
    spacing: 2px;
    padding: 2px 4px;
}

QToolButton, QPushButton {
    background-color: #343434;
    color: #dcdcdc;
    border: 1px solid #1e1e1e;
    border-radius: 2px;
    padding: 3px 6px;
}

QToolButton:hover, QPushButton:hover {
    background-color: #404040;
    border-color: #505050;
}

QToolButton:pressed, QPushButton:pressed,
QToolButton:checked, QPushButton:checked {
    background-color: #3a608a;
    border-color: #5889be;
    color: #ffffff;
}

QToolBar QToolButton {
    background-color: transparent;
    border: 1px solid transparent;
    padding: 3px;
    margin: 0px 1px;
}

QToolBar QToolButton:hover {
    background-color: #3b3b3b;
    border-color: #4c4c4c;
}

QToolBar QToolButton:checked {
    background-color: #3a608a;
    border-color: #5889be;
}

QSlider::groove:horizontal {
    height: 6px;
    background: #1b1b1b;
    border: 1px solid #141414;
    border-radius: 3px;
}

QSlider::sub-page:horizontal {
    background: #4b7db3;
    border-radius: 3px;
}

QSlider::handle:horizontal {
    background: #d8d8d8;
    border: 1px solid #1a1a1a;
    width: 11px;
    height: 11px;
    margin: -3px 0;
    border-radius: 5px;
}

QScrollBar:vertical {
    background: #1e1e1e;
    width: 8px;
    margin: 0;
}

QScrollBar::handle:vertical {
    background: #484848;
    min-height: 20px;
    border-radius: 3px;
}

QScrollBar::handle:vertical:hover {
    background: #5c5c5c;
}

QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical,
QScrollBar::add-line:horizontal, QScrollBar::sub-line:horizontal {
    height: 0px;
    width: 0px;
}

QScrollBar:horizontal {
    background: #1e1e1e;
    height: 8px;
    margin: 0;
}

QScrollBar::handle:horizontal {
    background: #484848;
    min-width: 20px;
    border-radius: 3px;
}

QMenuBar {
    background-color: #202020;
    color: #d0d0d0;
    border-bottom: 1px solid #141414;
    padding: 1px 0px;
}

QMenuBar::item {
    padding: 3px 8px;
}

QMenuBar::item:selected {
    background-color: #3a608a;
    color: #ffffff;
}

QMenu {
    background-color: #282828;
    color: #dedede;
    border: 1px solid #161616;
}

QMenu::item:selected {
    background-color: #3a608a;
    color: #ffffff;
}

QLineEdit, QSpinBox, QDoubleSpinBox, QComboBox {
    background-color: #1c1c1c;
    color: #e0e0e0;
    border: 1px solid #353535;
    border-radius: 2px;
    padding: 1px 4px;
}

QGroupBox {
    border: 1px solid #1c1c1c;
    margin-top: 6px;
    padding-top: 6px;
    font-size: 10px;
    color: #a8a8a8;
}

QGroupBox::title {
    subcontrol-origin: margin;
    left: 6px;
    padding: 0 3px;
}
"""

CSP_LIGHT_QSS = """
/* Clip Studio Paint Light UI Theme for Krita */
QMainWindow, QWidget {
    background-color: #d8d8d8;
    color: #1f1f1f;
    font-size: 11px;
}

QDockWidget {
    border: 1px solid #a8a8a8;
    color: #1f1f1f;
}

QDockWidget::title {
    background-color: #c8c8c8;
    padding: 2px 6px;
    border-bottom: 1px solid #a5a5a5;
    font-size: 10px;
    font-weight: 600;
}

QTabBar::tab {
    background-color: #c6c6c6;
    color: #333333;
    border: 1px solid #a4a4a4;
    border-bottom: none;
    padding: 3px 8px;
    font-size: 10px;
}

QTabBar::tab:selected {
    background-color: #e4e4e4;
    color: #000000;
    border-top: 2px solid #2f78c4;
}

QToolButton, QPushButton {
    background-color: #e6e6e6;
    color: #1f1f1f;
    border: 1px solid #a5a5a5;
    border-radius: 2px;
    padding: 3px 6px;
}

QToolButton:checked, QPushButton:checked {
    background-color: #2f78c4;
    border-color: #215b98;
    color: #ffffff;
}
"""


def apply_csp_theme(mode: str = "dark") -> None:
    """Apply Clip Studio Paint inspired stylesheet to Krita's QApplication."""
    qapp = QApplication.instance()
    if qapp is None:
        return
    if mode == "dark":
        qapp.setStyleSheet(CSP_DARK_QSS)
    elif mode == "light":
        qapp.setStyleSheet(CSP_LIGHT_QSS)
    else:
        qapp.setStyleSheet("")


def _index_dockers(qwin):
    """Return dict of all QDockWidgets indexed by objectName, plus dump diagnostics."""
    by_name = {}
    all_docks = qwin.findChildren(QDockWidget)
    lines = []
    for dock in all_docks:
        obj = dock.objectName()
        title = dock.windowTitle()
        if obj:
            by_name[obj] = dock
        lines.append(f"{obj} | {title}")

    try:
        log_path = Path.home() / "AppData" / "Roaming" / "krita" / "csp_studio_dockers.log"
        log_path.write_text("\n".join(sorted(lines)), encoding="utf-8")
    except Exception:
        pass

    return by_name, all_docks


def _resolve_docker(by_name, all_docks, candidates, title_keywords=()):
    """Find a docker by exact objectName candidates, or fallback by title keywords."""
    for name in candidates:
        if name in by_name:
            return by_name[name]
    lowered = [k.lower() for k in title_keywords]
    if lowered:
        for dock in all_docks:
            title = (dock.windowTitle() or "").lower()
            obj = (dock.objectName() or "").lower()
            if any(k in title or k in obj for k in lowered):
                return dock
    return None


def apply_csp_layout(krita_app) -> bool:
    """Arrange Krita dockers to match the 4-column Clip Studio Paint Pro layout.

    Left outer column:   Color Set (Palette) -> Tool Sliders -> Brush Size
    Left inner column:   Tool Property (+ Tool Options) -> Align/Distribute (+ Quick Access)
    Center:              Canvas
    Right inner column:  Tool (ToolBox) -> Sub Tool (Brush Presets)
    Right outer column:  Color Wheel -> Intermediate Color (+ Navigator) -> Layer
    """
    window = krita_app.activeWindow()
    if window is None:
        return False
    qwin = window.qwindow()
    if qwin is None:
        return False

    # Hide Krita's redundant default toolbars so only the clean CSP icon Command Bar shows
    for tb in qwin.findChildren(QToolBar):
        if tb.objectName() != "csp_studio_command_bar":
            tb.setVisible(False)

    by_name, all_docks = _index_dockers(qwin)

    # Resolve native Krita dockers robustly across Krita 5.2 / 5.3
    d_palette = _resolve_docker(
        by_name, all_docks,
        ["PaletteDocker", "palette_docker"],
        ["paleta", "palette"],
    )
    d_tool_sliders = _resolve_docker(by_name, all_docks, ["csp_studio_tool_sliders"])
    d_brush_size = _resolve_docker(by_name, all_docks, ["csp_studio_brush_size"])

    d_tool_prop = _resolve_docker(by_name, all_docks, ["csp_studio_tool_property"])
    d_tool_opts = _resolve_docker(
        by_name, all_docks,
        ["sharedtooldocker", "ToolOptions"],
        ["opciones de la herramienta", "tool options"],
    )
    d_arrange = _resolve_docker(
        by_name, all_docks,
        ["ArrangeDocker"],
        ["ordenar", "arrange", "align"],
    )
    d_quick_access = _resolve_docker(by_name, all_docks, ["csp_studio_quick_access"])

    d_toolbox = _resolve_docker(
        by_name, all_docks,
        ["ToolBox"],
        ["caja de herramientas", "toolbox"],
    )
    d_presets = _resolve_docker(
        by_name, all_docks,
        ["PresetDocker"],
        ["preajustes de pincel", "brush presets"],
    )

    d_color_wheel = _resolve_docker(
        by_name, all_docks,
        ["ColorSelectorNg", "AdvancedColorSelector"],
        ["selector de color avanzado", "advanced color selector"],
    )
    d_intermediate = _resolve_docker(by_name, all_docks, ["csp_studio_intermediate_color"])
    d_overview = _resolve_docker(
        by_name, all_docks,
        ["OverviewDocker"],
        ["vista general", "overview"],
    )
    d_layers = _resolve_docker(
        by_name, all_docks,
        ["KisLayerBox", "LayerBox"],
        ["capas", "layers"],
    )

    keep = {
        d for d in (
            d_palette, d_tool_sliders, d_brush_size,
            d_tool_prop, d_tool_opts, d_arrange, d_quick_access,
            d_toolbox, d_presets,
            d_color_wheel, d_intermediate, d_overview, d_layers,
        )
        if d is not None
    }

    for dock in all_docks:
        if dock not in keep:
            dock.setVisible(False)

    def place(dock, area):
        if dock is not None:
            dock.setFloating(False)
            dock.setVisible(True)
            qwin.addDockWidget(area, dock)
        return dock

    # --- LEFT SIDE (2 columns) ---
    # Column 1 (far left): Color Set -> Tool Sliders -> Brush Size
    left_c1_top = place(d_palette, Qt.LeftDockWidgetArea)
    left_c1_mid = place(d_tool_sliders, Qt.LeftDockWidgetArea)
    left_c1_bot = place(d_brush_size, Qt.LeftDockWidgetArea)

    # Column 2 (inner left): Tool Property (+ Tool Options) -> Align/Distribute (+ Quick Access)
    left_c2_top = place(d_tool_prop, Qt.LeftDockWidgetArea)
    place(d_tool_opts, Qt.LeftDockWidgetArea)
    left_c2_bot = place(d_arrange or d_quick_access, Qt.LeftDockWidgetArea)
    if d_arrange and d_quick_access:
        place(d_quick_access, Qt.LeftDockWidgetArea)

    # Split left into 2 horizontal columns
    left_col1_anchor = left_c1_top or left_c1_mid or left_c1_bot
    if left_col1_anchor and left_c2_top:
        qwin.splitDockWidget(left_col1_anchor, left_c2_top, Qt.Horizontal)

    # Stack Column 1 vertically
    if left_c1_top and left_c1_mid:
        qwin.splitDockWidget(left_c1_top, left_c1_mid, Qt.Vertical)
    if (left_c1_mid or left_c1_top) and left_c1_bot:
        qwin.splitDockWidget(left_c1_mid or left_c1_top, left_c1_bot, Qt.Vertical)

    # Stack Column 2 vertically & tabify secondary dockers
    if left_c2_top and d_tool_opts:
        qwin.tabifyDockWidget(left_c2_top, d_tool_opts)
        left_c2_top.raise_()
    if left_c2_top and left_c2_bot:
        qwin.splitDockWidget(left_c2_top, left_c2_bot, Qt.Vertical)
    if d_arrange and d_quick_access:
        qwin.tabifyDockWidget(d_arrange, d_quick_access)
        d_arrange.raise_()

    # --- RIGHT SIDE (2 columns) ---
    # Column 3 (inner right): Tool -> Sub Tool (Brush Presets)
    right_c1_top = place(d_toolbox, Qt.RightDockWidgetArea)
    right_c1_bot = place(d_presets, Qt.RightDockWidgetArea)

    # Column 4 (far right): Color Wheel -> Intermediate Color (+ Overview) -> Layer
    right_c2_top = place(d_color_wheel, Qt.RightDockWidgetArea)
    right_c2_mid = place(d_intermediate or d_overview, Qt.RightDockWidgetArea)
    if d_intermediate and d_overview:
        place(d_overview, Qt.RightDockWidgetArea)
    right_c2_bot = place(d_layers, Qt.RightDockWidgetArea)

    # Split right into 2 horizontal columns (inner right | far right)
    right_col1_anchor = right_c1_top or right_c1_bot
    right_col2_anchor = right_c2_top or right_c2_mid or right_c2_bot
    if right_col1_anchor and right_col2_anchor:
        qwin.splitDockWidget(right_col1_anchor, right_col2_anchor, Qt.Horizontal)

    # Stack Inner Right vertically
    if right_c1_top and right_c1_bot:
        qwin.splitDockWidget(right_c1_top, right_c1_bot, Qt.Vertical)

    # Stack Far Right vertically & tabify Overview with Intermediate Color
    if right_c2_top and right_c2_mid:
        qwin.splitDockWidget(right_c2_top, right_c2_mid, Qt.Vertical)
    if d_intermediate and d_overview:
        qwin.tabifyDockWidget(d_intermediate, d_overview)
        d_intermediate.raise_()
    if (right_c2_mid or right_c2_top) and right_c2_bot:
        qwin.splitDockWidget(right_c2_mid or right_c2_top, right_c2_bot, Qt.Vertical)

    # Set clean CSP proportions (widths & heights)
    try:
        if left_col1_anchor and left_c2_top:
            qwin.resizeDocks([left_col1_anchor, left_c2_top], [155, 195], Qt.Horizontal)
        if right_col1_anchor and right_col2_anchor:
            qwin.resizeDocks([right_col1_anchor, right_col2_anchor], [190, 225], Qt.Horizontal)

        if left_c1_top and left_c1_mid and left_c1_bot:
            qwin.resizeDocks([left_c1_top, left_c1_mid, left_c1_bot], [420, 88, 220], Qt.Vertical)
        if left_c2_top and left_c2_bot:
            qwin.resizeDocks([left_c2_top, left_c2_bot], [430, 240], Qt.Vertical)
        if right_c1_top and right_c1_bot:
            qwin.resizeDocks([right_c1_top, right_c1_bot], [200, 520], Qt.Vertical)
        if right_c2_top and right_c2_mid and right_c2_bot:
            qwin.resizeDocks([right_c2_top, right_c2_mid, right_c2_bot], [210, 175, 340], Qt.Vertical)
    except Exception:
        pass

    return True
