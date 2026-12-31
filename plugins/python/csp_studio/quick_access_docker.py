"""Compact Clip Studio Paint-style Quick Access docker for Krita."""

from krita import DockWidget, Krita
from PyQt5.QtWidgets import (
    QGridLayout,
    QPushButton,
    QTabWidget,
    QVBoxLayout,
    QWidget,
)

from .csp_theme_layout import apply_csp_layout, apply_csp_theme

QUICK_ACCESS_SETS = {
    "Dibujo": [
        ("Deshacer", "edit_undo", "Ctrl+Z"),
        ("Rehacer", "edit_redo", "Ctrl+Y"),
        ("Limpiar", "clear", "Supr"),
        ("Transparente", "erase_action", "C"),
        ("Rellenar", "KritaFill/KisToolFill", "G"),
        ("Cuentagotas", "KritaSelected/KisToolColorSampler", "I"),
        ("Transformar", "KisToolTransform", "Ctrl+T"),
        ("Mover", "KritaTransform/KisToolMove", "K"),
    ],
    "Lienzo": [
        ("Espejo H", "mirror_canvas", "H"),
        ("Rotar Izq", "rotate_canvas_left", "Rotar izquierda"),
        ("Rotar Der", "rotate_canvas_right", "Rotar derecha"),
        ("Rotar 0°", "reset_canvas_rotation", "Reset rotación"),
        ("Zoom 100%", "zoom_to_100pct", "100%"),
        ("Acercar", "view_zoom_in", "Zoom +"),
        ("Alejar", "view_zoom_out", "Zoom -"),
        ("Solo lienzo", "view_show_canvas_only", "Tab"),
    ],
    "Capas": [
        ("Nueva Capa", "add_new_paint_layer", "Nueva capa raster"),
        ("Capa Vector", "add_new_shape_layer", "Nueva capa vector"),
        ("Carpeta", "add_new_group_layer", "Nuevo grupo"),
        ("Combinar ↓", "merge_layer", "Combinar abajo"),
        ("Duplicar", "duplicatelayer", "Duplicar capa"),
        ("Borrar", "remove_layer", "Eliminar capa"),
        ("Deselecc.", "deselect", "Ctrl+D"),
        ("Invertir Sel.", "invert_selection", "Ctrl+Shift+I"),
    ],
}


class CSPQuickAccessDocker(DockWidget):
    """Compact Quick Access panel with no stretched gaps."""

    def __init__(self):
        super().__init__()
        self.setWindowTitle("Quick Access")
        self.setObjectName("csp_studio_quick_access")
        self._build_ui()

    def _build_ui(self):
        root = QWidget(self)
        layout = QVBoxLayout(root)
        layout.setContentsMargins(4, 4, 4, 4)
        layout.setSpacing(4)

        tabs = QTabWidget(root)
        for tab_name, items in QUICK_ACCESS_SETS.items():
            page = QWidget(tabs)
            vbox = QVBoxLayout(page)
            vbox.setContentsMargins(4, 4, 4, 4)
            vbox.setSpacing(4)

            grid = QGridLayout()
            grid.setSpacing(3)
            for idx, (label, action_id, tip) in enumerate(items):
                btn = QPushButton(label, page)
                btn.setToolTip(tip)
                btn.clicked.connect(
                    lambda _checked, aid=action_id: self._trigger(aid)
                )
                grid.addWidget(btn, idx // 2, idx % 2)

            vbox.addLayout(grid)
            vbox.addStretch(1)
            tabs.addTab(page, tab_name)

        layout.addWidget(tabs)

        apply_btn = QPushButton("Reaplicar Layout CSP", root)
        apply_btn.clicked.connect(self._apply_full_csp_ui)
        layout.addWidget(apply_btn)

        self.setWidget(root)

    def _trigger(self, action_id: str):
        action = Krita.instance().action(action_id)
        if action is not None:
            action.trigger()

    def _apply_full_csp_ui(self):
        apply_csp_theme("dark")
        apply_csp_layout(Krita.instance())

    def canvasChanged(self, canvas):
        pass
